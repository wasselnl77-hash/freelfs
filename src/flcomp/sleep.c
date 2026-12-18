/* Sleep: what the compositor does when the machine should go to sleep, and when it wakes.
 *
 * Who asks: the Sleep button and the battery warning (the panel runs `flpower suspend`, which signals us with
 * SIGPWR), the lid switch (lid_action), the power button (power_key_action), the sleep key, and the idle timer
 * (idle_suspend_battery_min, idle_suspend_ac_min). All of them end in sleep_request():
 *
 *   1. the screen is locked FIRST (lock_start), so that on wake the lock screen is what shows, never the desktop;
 *   2. we wait until the lock screen has been drawn and flipped (at most 2.5 s, then 0.4 s more so the picture
 *      is really on the panel), because a laptop that wakes and shows the old desktop for one second is a leak;
 *   3. `flpower sleep-now WHY` runs: hooks "pre", sync, "mem" into /sys/power/state, hooks "post". It returns
 *      when the machine is awake again (we watch it with a pidfd).
 *
 * Waking: backend_resumed() (drm.c) throws away page flips that never completed, sets the modes again, reopens
 * the input devices and looks at the connectors once more. It also runs when the sleep was not ours (the clock
 * CLOCK_BOOTTIME runs ahead of CLOCK_MONOTONIC by the time asleep; a timer every 4 s and every key or
 * pointer event compare them).
 *
 * The lid with an external monitor connected only locks (the laptop is probably docked); without one it sleeps.
 * The power button asks (the panel shows Sleep / Restart / Shut down), or sleeps, switches off, or does nothing.
 * Idle sleep waits while a window is fullscreen, while a sound card is playing (/proc/asound), and while a
 * media player says Playing (the panel writes $XDG_RUNTIME_DIR/flpanel-media-playing for that).
 * Every step is written to the compositor's log (flcomp.log); flpower has its own log, /var/log/flpower.log.
 * Tests: FLCOMP_SLEEP_CMD replaces flpower (it gets "sleep-now WHY"), FLCOMP_POWER_SUPPLY the power supply directory.
 * SPDX-License-Identifier: Apache-2.0 */
#include "comp.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <xkbcommon/xkbcommon-keysyms.h>

#define LOCK_WAIT_MS 2500	/* the lock screen is up by then, or we go on without waiting */
#define SETTLE_MS 400		/* after it was drawn: time for the flip to reach the panel */
#define TICK_MS 4000
#define IDLE_EVERY 3		/* every third tick looks at the idle time */

static bool sleeping;
static char why_[16] = "";
static uint32_t req_ms, ready_ms, last_input, last_key;
static struct wl_event_source *poll_timer, *tick_timer, *pid_src;
static pid_t sleep_pid;
static int ticks;
static double base_gap;
static bool postponed_said;

static double clk(clockid_t c)
{
	struct timespec ts;
	clock_gettime(c, &ts);
	return ts.tv_sec + ts.tv_nsec / 1e9;
}

static void say(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void say(const char *fmt, ...)
{
	char buf[300];
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(buf, sizeof buf, fmt, ap);
	va_end(ap);
	fprintf(stderr, "flcomp: sleep: %s\n", buf);
}

static bool has_word(const char *list, const char *w)
{
	size_t n = strlen(w);
	for (const char *s = list; *s;) {
		while (*s == ' ')
			s++;
		const char *e = s;
		while (*e && *e != ' ')
			e++;
		if ((size_t)(e - s) == n && !strncmp(s, w, n))
			return true;
		s = e;
	}
	return false;
}

static const char *sleep_cmd(void)
{
	const char *e = getenv("FLCOMP_SLEEP_CMD");
	return e && *e ? e : "/usr/bin/flpower";
}

/* does the kernel offer a sleep state at all? (the panel hides its Sleep button on the same test) */
bool sleep_supported(void)
{
	if (getenv("FLCOMP_SLEEP_CMD"))
		return true;
	char buf[128] = "";
	FILE *f = fopen("/sys/power/state", "r");
	if (!f)
		return false;
	if (!fgets(buf, sizeof buf, f))
		buf[0] = 0;
	fclose(f);
	buf[strcspn(buf, "\r\n")] = 0;
	return has_word(buf, "mem") || has_word(buf, "freeze");
}

/* ---- power supply: on battery, or plugged in (a machine without a battery counts as plugged in) ---- */

static bool on_battery(void)
{
	const char *dir = getenv("FLCOMP_POWER_SUPPLY");
	if (!dir || !*dir)
		dir = "/sys/class/power_supply";
	DIR *d = opendir(dir);
	if (!d)
		return false;
	struct dirent *e;
	bool bat = false, discharging = false;
	while ((e = readdir(d))) {
		if (strncmp(e->d_name, "BAT", 3))
			continue;
		char path[400], st[32] = "";
		snprintf(path, sizeof path, "%s/%s/status", dir, e->d_name);
		FILE *f = fopen(path, "r");
		if (!f)
			continue;
		if (fgets(st, sizeof st, f)) {
			bat = true;
			if (!strncmp(st, "Discharging", 11))
				discharging = true;
		}
		fclose(f);
	}
	closedir(d);
	return bat && discharging;
}

/* ---- things that say "do not sleep because nobody touched the keyboard" ----------------------------- */

static bool alsa_playing(void)
{
	DIR *d = opendir("/proc/asound");
	if (!d)
		return false;
	struct dirent *c;
	bool run = false;
	while (!run && (c = readdir(d))) {
		if (strncmp(c->d_name, "card", 4))
			continue;
		char cd[300];
		snprintf(cd, sizeof cd, "/proc/asound/%s", c->d_name);
		DIR *cdir = opendir(cd);
		struct dirent *p;
		while (cdir && !run && (p = readdir(cdir))) {
			size_t n = strlen(p->d_name);
			if (strncmp(p->d_name, "pcm", 3) || n < 4 || p->d_name[n - 1] != 'p')
				continue;
			for (int s = 0; s < 8 && !run; s++) {	/* playback streams: pcmNp/subS/status */
				char path[600], line[64];
				snprintf(path, sizeof path, "%s/%s/sub%d/status", cd, p->d_name, s);
				FILE *f = fopen(path, "r");
				if (!f)
					break;
				if (fgets(line, sizeof line, f) && !strncmp(line, "state: RUNNING", 14))
					run = true;
				fclose(f);
			}
		}
		if (cdir)
			closedir(cdir);
	}
	closedir(d);
	return run;
}

static bool media_flag(void)
{
	const char *rt = getenv("XDG_RUNTIME_DIR");
	char path[400];
	struct stat st;
	if (!rt || snprintf(path, sizeof path, "%s/flpanel-media-playing", rt) >= (int)sizeof path)
		return false;
	return stat(path, &st) == 0 && time(NULL) - st.st_mtime < 120;	/* the panel renews it every 30 s */
}

static const char *idle_blocker(void)
{
	struct window *w;
	wl_list_for_each(w, &C.windows, link)
		if (window_visible(w) && w->fullscreen)
			return "a fullscreen window is on top";
	if (alsa_playing())
		return "a sound card is playing";
	if (media_flag())
		return "a media player is playing";
	return NULL;
}

/* ---- the sleep itself -------------------------------------------------------------------------------- */

void idle_poke(void)
{
	uint32_t n = now_ms();
	/* the first sign of life after a sleep we did not start: the clocks tell */
	if (n - last_input > 3000)
		sleep_resume_check();
	last_input = n;
	postponed_said = false;
}

static pid_t spawn_args(const char *const *argv)
{
	pid_t pid = fork();
	if (pid < 0)
		return -1;
	if (pid == 0) {
		sigset_t none;
		sigemptyset(&none);
		sigprocmask(SIG_SETMASK, &none, NULL);
		signal(SIGPIPE, SIG_DFL);
		{ const char *h_ = getenv("HOME"); if (!h_ || !*h_ || chdir(h_) != 0) (void)!chdir("/"); }
		for (int fd = 3; fd < 1024; fd++)
			close(fd);
		execv(argv[0], (char *const *)argv);
		fprintf(stderr, "flcomp: cannot run %s: %s\n", argv[0], strerror(errno));
		_exit(127);
	}
	return pid;
}

static void handle_resume(double slept)
{
	say("awake again after %.0f s; setting the displays and the input up again", slept);
	backend_resumed();
	last_input = now_ms();
	postponed_said = false;
	if (!sleep_pid)
		sleeping = false;
}

/* did the machine sleep since the last look? CLOCK_BOOTTIME counts the time asleep, CLOCK_MONOTONIC does not */
void sleep_resume_check(void)
{
	double gap = clk(CLOCK_BOOTTIME) - clk(CLOCK_MONOTONIC);
	double slept = gap - base_gap;
	base_gap = gap;
	if (slept >= 2.5)
		handle_resume(slept);
}

static int pid_cb(int fd, uint32_t mask, void *data)
{
	int st = 0;
	pid_t r = sleep_pid > 0 ? waitpid(sleep_pid, &st, WNOHANG) : -1;	/* main.c's SIGCHLD may have reaped it */
	if (r == sleep_pid)
		say("%s sleep-now %s ended with status %d", sleep_cmd(), why_, WIFEXITED(st) ? WEXITSTATUS(st) : -1);
	else
		say("%s sleep-now %s ended", sleep_cmd(), why_);
	wl_event_source_remove(pid_src);
	pid_src = NULL;
	close(fd);
	sleep_pid = 0;
	sleeping = false;
	sleep_resume_check();
	last_input = now_ms();	/* waking counts as being there */
	return 0;
}

static void run_sleep(void)
{
	const char *argv[] = {sleep_cmd(), "sleep-now", why_, NULL};
	say("running %s sleep-now %s", argv[0], why_);
	sleep_pid = spawn_args(argv);
	if (sleep_pid < 0) {
		say("fork failed: %s", strerror(errno));
		sleep_pid = 0;
		sleeping = false;
		return;
	}
	int fd = (int)syscall(SYS_pidfd_open, sleep_pid, 0);
	if (fd < 0) {	/* no pidfd (old kernel): the SIGCHLD handler reaps it; the clocks tell when we are awake */
		say("no pidfd: %s", strerror(errno));
		sleep_pid = 0;
		sleeping = false;
		return;
	}
	pid_src = wl_event_loop_add_fd(C.loop, fd, WL_EVENT_READABLE, pid_cb, NULL);
}

static int poll_cb(void *data)
{
	bool lock_wanted = !C.nolock && lock_available();
	bool up = !lock_wanted || (C.locked && C.lock_surf && C.lock_surf->px);
	uint32_t n = now_ms();
	if (up && !ready_ms)
		ready_ms = n;
	bool settled = ready_ms && n - ready_ms >= SETTLE_MS && !backend_busy();
	if (settled || n - req_ms >= LOCK_WAIT_MS + SETTLE_MS) {
		if (!settled)
			say("the lock screen is not up after %u ms: sleeping anyway (the screen is locked)", n - req_ms);
		else
			say("lock screen is up (%u ms)", n - req_ms);
		run_sleep();
		return 0;
	}
	wl_event_source_timer_update(poll_timer, 100);
	return 0;
}

void sleep_request(const char *why)
{
	if (sleeping) {
		say("%s: ignored, already going to sleep", why);
		return;
	}
	if (!sleep_supported()) {
		say("%s: this machine offers no sleep state (/sys/power/state): not sleeping", why);
		if (!C.nolock && lock_available())
			lock_start();
		return;
	}
	say("requested (%s): locking first", why);
	snprintf(why_, sizeof why_, "%s", why);
	if (!strcmp(why, "request")) {	/* flpower suspend says who asked (menu, battery, key, cli) in a file; only fixed words count */
		snprintf(why_, sizeof why_, "cli");
		const char *rt = getenv("XDG_RUNTIME_DIR");
		char path[300], w[16] = "";
		if (rt && snprintf(path, sizeof path, "%s/flpower-why", rt) < (int)sizeof path) {
			FILE *f = fopen(path, "r");
			if (f) {
				if (fgets(w, sizeof w, f)) {
					static const char *const ok[] = {"menu", "lid", "key", "idle", "battery", "desk", "cli", NULL};
					for (int i = 0; ok[i]; i++)
						if (!strcmp(w, ok[i]))
							snprintf(why_, sizeof why_, "%s", w);
				}
				fclose(f);
				unlink(path);
			}
		}
	}
	sleeping = true;
	req_ms = now_ms();
	ready_ms = 0;
	if (!C.nolock && lock_available())
		lock_start();	/* does nothing when it is locked already */
	if (!poll_timer)
		poll_timer = wl_event_loop_add_timer(C.loop, poll_cb, NULL);
	if (!poll_timer) {
		sleeping = false;
		return;
	}
	wl_event_source_timer_update(poll_timer, 50);
}

/* flpower suspend: the caller asks this session */
static int pwr_cb(int sig, void *data)
{
	sleep_request("request");
	return 0;
}

/* ---- the lid, the buttons, idle ------------------------------------------------------------------------ */

static bool external_monitor(void)
{
	static const char *const ext[] = {"HDMI", "DP", "VGA", "DVI", "TV", "Component", "Composite", "S-Video", "DIN", NULL};
	for (int i = 0; i < NOUT; i++) {
		if (!OUT[i].connected || !OUT[i].enabled)
			continue;
		for (int k = 0; ext[k]; k++)
			if (!strncmp(OUT[i].name, ext[k], strlen(ext[k])))
				return true;
	}
	return false;
}

void sleep_lid(bool closed)
{
	say("lid %s (lid_action=%s)", closed ? "closed" : "opened",
	    CF.lid_action == LID_SUSPEND ? "suspend" : CF.lid_action == LID_LOCK ? "lock" : "nothing");
	if (!closed)
		return;
	int act = CF.lid_action;
	if (act == LID_SUSPEND && external_monitor()) {
		say("an external monitor is connected: only locking");
		act = LID_LOCK;
	}
	if (act == LID_SUSPEND) {
		sleep_request("lid");
	} else if (act == LID_LOCK && !C.nolock && lock_available()) {
		lock_start();
	}
}

/* XF86PowerOff and XF86Sleep (seat.c); the key repeat and the second press of a double tap are dropped */
void sleep_key(uint32_t sym)
{
	uint32_t n = now_ms();
	if (n - last_key < 800)
		return;
	last_key = n;
	if (sym == XKB_KEY_XF86Sleep) {
		sleep_request("key");
		return;
	}
	say("power button (power_key_action=%s)", CF.power_key == PK_ASK ? "ask" : CF.power_key == PK_SUSPEND ? "suspend" :
	    CF.power_key == PK_OFF ? "off" : "nothing");
	switch (CF.power_key) {
	case PK_NOTHING:
		return;
	case PK_SUSPEND:
		sleep_request("key");
		return;
	case PK_OFF: {
		const char *argv[] = {"/usr/bin/flpower", "off", NULL};
		spawn_args(argv);
		return;
	}
	default:	/* ask: the panel's window; on the lock screen, at the login screen or without a panel it sleeps */
		if (C.locked || C.nolock || !fl_emit_power_key())
			sleep_request("key");
	}
}

static void idle_look(void)
{
	if (sleeping)
		return;
	bool bat = on_battery();
	int min = bat ? CF.idle_bat : CF.idle_ac;
	if (min <= 0)
		return;
	uint32_t idle = now_ms() - last_input;
	if (idle < (uint32_t)min * 60000u)
		return;
	const char *why = idle_blocker();
	if (why) {
		if (!postponed_said) {
			postponed_said = true;
			say("idle for %u s on %s, but %s: not sleeping", idle / 1000, bat ? "battery" : "AC", why);
		}
		return;
	}
	say("idle for %u s on %s (limit %d min)", idle / 1000, bat ? "battery" : "AC", min);
	sleep_request("idle");
	last_input = now_ms();
}

static int tick_cb(void *data)
{
	sleep_resume_check();
	if (++ticks % IDLE_EVERY == 0)
		idle_look();
	wl_event_source_timer_update(tick_timer, TICK_MS);
	return 0;
}

void sleep_init(void)
{
	last_input = now_ms();
	base_gap = clk(CLOCK_BOOTTIME) - clk(CLOCK_MONOTONIC);
	wl_event_loop_add_signal(C.loop, SIGPWR, pwr_cb, NULL);
	tick_timer = wl_event_loop_add_timer(C.loop, tick_cb, NULL);
	if (tick_timer)
		wl_event_source_timer_update(tick_timer, TICK_MS);
}
