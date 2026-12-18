/* flpower -- what the person at the machine may ask of the power: shut down, restart, and
 * power saving. Installed setuid root, runnable only by the group seat (mode 4750), so the
 * panel can do this without a password. It takes no input beyond these words:
 *
 *   flpower off | restart       poweroff, reboot (exit 0 once init has been told, else a message
 *                               on stderr and a non-zero status)
 *   flpower logout              ends the caller's own desktop session (SIGTERM to the caller's flcomp;
 *                               needs no privilege)
 *   flpower saver on            every CPU: governor powersave, energy preference power
 *                               (what was there is kept in /run/flpower-saver)
 *   flpower saver off           puts that back
 *   flpower suspend [WHY]       sleep (suspend to RAM). With a desktop session of the caller running (flcomp) it only
 *                               asks that session, which locks the screen first and then runs sleep-now; without one
 *                               it sleeps at once. WHY is one of menu lid key idle battery cli (for the log only)
 *   flpower sleep-now [WHY]     the sleep itself: hooks /etc/flpower/sleep.d/ with "pre", sync, "mem" (else "freeze") into
 *                               /sys/power/state, hooks "post". Every step goes to /var/log/flpower.log
 *
 * Power saving only writes two fixed sysfs files per CPU (cpufreq/scaling_governor and
 * cpufreq/energy_performance_preference) with values taken from a fixed list, and only if
 * the kernel says it supports them. Nothing the caller passes ends up in a path or a value.
 * Sleep writes the one fixed word "mem" (or "freeze") into /sys/power/state, and runs only programs that
 * are root-owned and not writable by others, from the root-owned directory /etc/flpower/sleep.d, with the
 * word pre or post and an empty environment. The mode (s2idle or deep) is the kernel's own choice, see
 * /sys/power/mem_sleep and the kernel parameter mem_sleep_default=.
 * Tests: when not running as root, FLPOWER_CPU=DIR replaces /sys/devices/system/cpu and
 * FLPOWER_STATE=FILE replaces /run/flpower-saver, FLPOWER_SYS=DIR /sys/power, FLPOWER_SLEEPD=DIR the hook
 * directory, FLPOWER_LOG=FILE the log and FLPOWER_RUN=DIR /run; a privileged copy ignores all of them.
 * SPDX-License-Identifier: Apache-2.0 */
#include <ctype.h>
#include <dirent.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <time.h>
#include <sys/file.h>
#include <sys/fsuid.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static const char *cpu_dir(void)
{
	const char *e = geteuid() != 0 ? getenv("FLPOWER_CPU") : NULL;
	return e && *e ? e : "/sys/devices/system/cpu";
}

static const char *state_file(void)
{
	const char *e = geteuid() != 0 ? getenv("FLPOWER_STATE") : NULL;
	return e && *e ? e : "/run/flpower-saver";
}

static const char *env_path(const char *name, const char *dflt)
{
	const char *e = geteuid() != 0 ? getenv(name) : NULL;
	return e && *e ? e : dflt;
}

/* ---- the log: /var/log/flpower.log, one line per step, so a laptop report can say what happened ---- */

static FILE *logf_;

static void log_open(void)
{
	if (logf_)
		return;
	const char *path = env_path("FLPOWER_LOG", "/var/log/flpower.log");
	struct stat st;
	if (stat(path, &st) == 0 && st.st_size > 200 * 1024) {
		char old[400];
		snprintf(old, sizeof old, "%s.1", path);
		rename(path, old);
	}
	int fd = open(path, O_WRONLY | O_APPEND | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0644);
	if (fd >= 0)
		logf_ = fdopen(fd, "a");
}

static void logmsg(const char *fmt, ...)
{
	log_open();
	char line[600];
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(line, sizeof line, fmt, ap);
	va_end(ap);
	time_t t = time(NULL);
	struct tm tm;
	char ts[32];
	localtime_r(&t, &tm);
	strftime(ts, sizeof ts, "%Y-%m-%d %H:%M:%S", &tm);
	if (logf_) {
		fprintf(logf_, "%s flpower[%d]: %s\n", ts, (int)getpid(), line);
		fflush(logf_);
	}
}

static int read_line(const char *path, char *out, size_t cap)
{
	FILE *f = fopen(path, "r");
	if (!f)
		return -1;
	if (!fgets(out, (int)cap, f))
		out[0] = 0;
	fclose(f);
	out[strcspn(out, "\r\n")] = 0;
	return 0;
}

static int write_line(const char *path, const char *val)
{
	FILE *f = fopen(path, "w");
	if (!f)
		return -1;
	int r = fprintf(f, "%s\n", val) < 0;
	if (fclose(f))
		r = 1;
	return r ? -1 : 0;
}

/* is word one of the space separated words of list? */
static int has_word(const char *list, const char *word)
{
	size_t n = strlen(word);
	for (const char *s = list; *s;) {
		while (*s == ' ')
			s++;
		const char *e = s;
		while (*e && *e != ' ')
			e++;
		if ((size_t)(e - s) == n && !strncmp(s, word, n))
			return 1;
		s = e;
	}
	return 0;
}

/* the value to restore must be a plain word: letters, digits, '_' and '-' */
static int plain(const char *s)
{
	if (!*s || strlen(s) > 40)
		return 0;
	for (; *s; s++)
		if (!((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') || (*s >= '0' && *s <= '9') || *s == '_' || *s == '-'))
			return 0;
	return 1;
}

static int saver_on(void)
{
	if (access(state_file(), F_OK) == 0)
		return 0; /* already on: keep what was saved the first time */
	DIR *d = opendir(cpu_dir());
	if (!d) {
		perror("flpower: cpu");
		return 1;
	}
	FILE *st = fopen(state_file(), "w");
	if (!st) {
		perror("flpower: state");
		closedir(d);
		return 1;
	}
	struct dirent *e;
	int changed = 0;
	while ((e = readdir(d))) {
		int n;
		char tail;
		if (sscanf(e->d_name, "cpu%d%c", &n, &tail) != 1)
			continue;
		char gov[320], epp[320], buf[400], avail[400] = "", cur[64] = "", curepp[64] = "";
		snprintf(gov, sizeof gov, "%s/%s/cpufreq/scaling_governor", cpu_dir(), e->d_name);
		snprintf(epp, sizeof epp, "%s/%s/cpufreq/energy_performance_preference", cpu_dir(), e->d_name);
		read_line(gov, cur, sizeof cur);
		read_line(epp, curepp, sizeof curepp);
		fprintf(st, "%d %s %s\n", n, plain(cur) ? cur : "-", plain(curepp) ? curepp : "-");
		snprintf(buf, sizeof buf, "%s/%s/cpufreq/scaling_available_governors", cpu_dir(), e->d_name);
		read_line(buf, avail, sizeof avail);
		if (plain(cur) && has_word(avail, "powersave") && strcmp(cur, "powersave") && !write_line(gov, "powersave"))
			changed++;
		snprintf(buf, sizeof buf, "%s/%s/cpufreq/energy_performance_available_preferences", cpu_dir(), e->d_name);
		avail[0] = 0;
		read_line(buf, avail, sizeof avail);
		if (plain(curepp) && has_word(avail, "power") && strcmp(curepp, "power") && !write_line(epp, "power"))
			changed++;
	}
	closedir(d);
	if (fclose(st))
		return 1;
	(void)changed;
	return 0;
}

static int saver_off(void)
{
	FILE *st = fopen(state_file(), "r");
	if (!st)
		return 0; /* never turned on */
	char line[200];
	while (fgets(line, sizeof line, st)) {
		int n;
		char g[64], p[64];
		if (sscanf(line, "%d %63s %63s", &n, g, p) != 3 || n < 0 || n > 4096)
			continue;
		char path[320];
		if (strcmp(g, "-") && plain(g)) {
			snprintf(path, sizeof path, "%s/cpu%d/cpufreq/scaling_governor", cpu_dir(), n);
			write_line(path, g);
		}
		if (strcmp(p, "-") && plain(p)) {
			snprintf(path, sizeof path, "%s/cpu%d/cpufreq/energy_performance_preference", cpu_dir(), n);
			write_line(path, p);
		}
	}
	fclose(st);
	unlink(state_file());
	return 0;
}

/* the caller's own compositor: /proc/PID with our real uid and the name flcomp */
static int logout_session(void)
{
	uid_t me = getuid();
	if (geteuid() == 0 && setresuid(me, me, me) < 0) {
		perror("flpower: cannot drop privileges");
		return 1;
	}
	DIR *d = opendir("/proc");
	if (!d) {
		perror("flpower: /proc");
		return 1;
	}
	struct dirent *e;
	int hit = 0;
	while ((e = readdir(d))) {
		if (!isdigit((unsigned char)e->d_name[0]))
			continue;
		char path[300], comm[64] = "";
		struct stat st;
		snprintf(path, sizeof path, "/proc/%s", e->d_name);
		if (stat(path, &st) < 0 || st.st_uid != me)
			continue;
		snprintf(path, sizeof path, "/proc/%s/comm", e->d_name);
		read_line(path, comm, sizeof comm);
		if (!strcmp(comm, "flcomp") && kill((pid_t)atoi(e->d_name), SIGTERM) == 0)
			hit++;
	}
	closedir(d);
	if (!hit) {
		fputs("flpower: no desktop session of yours is running\n", stderr);
		return 1;
	}
	return 0;
}

/* run ARGV[0] with a clean environment and wait at most SECS for it (then it is killed, also when it
 * hangs inside the kernel: SIGKILL, and we stop waiting after one more second). 0 when it exited 0. */
static int run_wait_fd(const char *const *argv, int secs, int outfd);
static int run_wait(const char *const *argv, int secs)
{
	return run_wait_fd(argv, secs, -1);
}

/* the same, with stdout and stderr of the program on outfd (the log) when that is not -1 */
static int run_wait_fd(const char *const *argv, int secs, int outfd)
{
	if (access(argv[0], X_OK) < 0) {
		fprintf(stderr, "flpower: %s: %s\n", argv[0], strerror(errno));
		return 1;
	}
	pid_t pid = fork();
	if (pid < 0) {
		perror("flpower: fork");
		return 1;
	}
	if (pid == 0) {
		clearenv();
		setenv("PATH", "/usr/sbin:/usr/bin:/sbin:/bin", 1);
		if (outfd >= 0) {
			int dn = open("/dev/null", O_RDONLY);
			if (dn >= 0)
				dup2(dn, 0);
			dup2(outfd, 1);
			dup2(outfd, 2);
		}
		execv(argv[0], (char *const *)argv);
		fprintf(stderr, "flpower: %s: %s\n", argv[0], strerror(errno));
		_exit(127);
	}
	int st = 0, done = 0;
	for (int i = 0; i < secs * 20 + 20 && !done; i++) {
		pid_t r = waitpid(pid, &st, WNOHANG);
		if (r == pid)
			done = 1;
		else if (r < 0 && errno != EINTR)
			return 1;
		else {
			if (i == secs * 20)
				kill(pid, SIGKILL);
			usleep(50000);
		}
	}
	if (!done) {
		fprintf(stderr, "flpower: %s did not finish in %d s\n", argv[0], secs);
		return 1;
	}
	if (!WIFEXITED(st) || WEXITSTATUS(st) != 0) {
		fprintf(stderr, "flpower: %s failed (status %d)\n", argv[0], WIFEXITED(st) ? WEXITSTATUS(st) : -1);
		return 1;
	}
	return 0;
}

/* off (restart = 0) or restart: telling init directly, else the usual way (poweroff/reboot), else the kernel itself after a sync. Each step has a time limit; the last
 * one is the only one that skips the rc scripts. The caller gets a message on stderr and status 1
 * only when every step failed (reboot(2) did not take effect either). */
static int run_power(int restart)
{
	/* telinit: the one message init needs, nothing around it (no wall, no nologin file) */
	const char *a1[] = {"/usr/sbin/telinit", restart ? "6" : "0", NULL};
	if (run_wait(a1, 4) == 0)
		return 0;
	const char *a2[] = {restart ? "/usr/sbin/reboot" : "/usr/sbin/poweroff", NULL};
	fprintf(stderr, "flpower: next: %s\n", a2[0]);
	if (run_wait(a2, 5) == 0)
		return 0;
	fprintf(stderr, "flpower: init does not answer, forcing it\n");
	sync();
	const char *a3[] = {restart ? "/usr/sbin/reboot" : "/usr/sbin/halt", "-f", restart ? "-d" : "-p", NULL};
	if (run_wait(a3, 6) == 0)
		return 0;
	fprintf(stderr, "flpower: the %s did not happen\n", restart ? "restart" : "shut down");
	return 1;
}


/* ---- sleep -------------------------------------------------------------------------------------- */

static const char *const whys[] = {"menu", "lid", "key", "idle", "battery", "desk", "cli", NULL};

static int valid_why(const char *w)
{
	for (int i = 0; whys[i]; i++)
		if (!strcmp(w, whys[i]))
			return 1;
	return 0;
}

static double boottime(clockid_t c)
{
	struct timespec ts;
	clock_gettime(c, &ts);
	return ts.tv_sec + ts.tv_nsec / 1e9;
}

static int cmp_names(const void *a, const void *b)
{
	return strcmp(*(char *const *)a, *(char *const *)b);
}

/* every program of the hook directory with PHASE ("pre" or "post"), in name order. Only a root-owned file that
 * nobody else may write, in a root-owned directory that nobody else may write, is run (the owner is the
 * process's own uid under test). Each gets 10 s; the answer is logged, a failing hook does not stop the sleep. */
static void run_hooks(const char *phase)
{
	const char *dir = env_path("FLPOWER_SLEEPD", "/etc/flpower/sleep.d");
	uid_t owner = geteuid();
	struct stat st;
	if (stat(dir, &st) < 0) {
		logmsg("hooks %s: no directory %s", phase, dir);
		return;
	}
	if (!S_ISDIR(st.st_mode) || st.st_uid != owner || (st.st_mode & 022)) {
		logmsg("hooks %s: %s is not a directory owned by root and closed to others: no hook is run", phase, dir);
		return;
	}
	DIR *d = opendir(dir);
	if (!d)
		return;
	char *names[128];
	int n = 0;
	struct dirent *e;
	while ((e = readdir(d)) && n < 128) {
		if (e->d_name[0] == '.')
			continue;
		names[n] = strdup(e->d_name);
		if (names[n])
			n++;
	}
	closedir(d);
	qsort(names, (size_t)n, sizeof *names, cmp_names);
	for (int i = 0; i < n; i++) {
		char path[512];
		snprintf(path, sizeof path, "%s/%s", dir, names[i]);
		const char *why = NULL;
		if (lstat(path, &st) < 0)
			why = "cannot be read";
		else if (!S_ISREG(st.st_mode))
			why = "not a regular file";
		else if (st.st_uid != owner)
			why = "not owned by root";
		else if (st.st_mode & 022)
			why = "writable by others";
		else if (!(st.st_mode & 0100))
			why = "not executable";
		if (why) {
			logmsg("hook %s %s: skipped (%s)", names[i], phase, why);
			free(names[i]);
			continue;
		}
		const char *argv[] = {path, phase, NULL};
		double t0 = boottime(CLOCK_MONOTONIC);
		int fd = logf_ ? fileno(logf_) : -1;
		int r = run_wait_fd(argv, 10, fd);
		logmsg("hook %s %s: %s (%.1f s)", names[i], phase, r == 0 ? "ok" : "FAILED", boottime(CLOCK_MONOTONIC) - t0);
		free(names[i]);
	}
}

/* what the kernel counted: the log is the place to see a driver that refused */
static void log_suspend_stats(const char *sys)
{
	static const char *const keys[] = {"success", "fail", "failed_freeze", "failed_prepare", "failed_suspend",
	                                   "failed_suspend_late", "failed_suspend_noirq", "failed_resume",
	                                   "failed_resume_early", "failed_resume_noirq", "last_failed_dev", "last_failed_errno",
	                                   "last_hw_sleep", NULL};
	char line[500] = "", v[80], path[400];
	for (int i = 0; keys[i]; i++) {
		snprintf(path, sizeof path, "%s/suspend_stats/%s", sys, keys[i]);
		if (read_line(path, v, sizeof v) < 0 || !v[0])
			continue;
		size_t l = strlen(line);
		snprintf(line + l, sizeof line - l, "%s%s=%s", l ? " " : "", keys[i], v);
	}
	logmsg("suspend_stats: %s", line[0] ? line : "(not offered by this kernel)");
}

static int do_sleep(const char *why)
{
	char pc[64] = "?", path[300];
	umask(022);	/* the log is for the person to read and send in */
	snprintf(path, sizeof path, "/proc/%d/comm", (int)getppid());
	read_line(path, pc, sizeof pc);
	logmsg("sleep-now: why=%s uid=%u parent=%s", why, (unsigned)getuid(), pc);
	if (geteuid() != 0 && !getenv("FLPOWER_SYS")) {
		fputs("flpower: not installed setuid root (the system's file ownership was not applied)\n", stderr);
		logmsg("sleep-now: refused, not setuid root");
		return 1;
	}
	if (geteuid() == 0 && setuid(0) < 0) {
		perror("flpower");
		return 1;
	}
	umask(022);
	char runlock[300];
	snprintf(runlock, sizeof runlock, "%s/flpower-sleep.lock", env_path("FLPOWER_RUN", "/run"));
	int lk = open(runlock, O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
	if (lk >= 0 && flock(lk, LOCK_EX | LOCK_NB) < 0) {
		fputs("flpower: the machine is going to sleep already\n", stderr);
		logmsg("sleep-now: another sleep is running, nothing done");
		return 1;
	}
	const char *sys = env_path("FLPOWER_SYS", "/sys/power");
	char state[200] = "", memsleep[200] = "";
	snprintf(path, sizeof path, "%s/state", sys);
	read_line(path, state, sizeof state);
	snprintf(path, sizeof path, "%s/mem_sleep", sys);
	read_line(path, memsleep, sizeof memsleep);
	logmsg("kernel offers state='%s' mem_sleep='%s' (the one in brackets is used)", state, memsleep[0] ? memsleep : "(none)");
	const char *want = has_word(state, "mem") ? "mem" : has_word(state, "freeze") ? "freeze" : NULL;
	if (!want) {
		fputs("flpower: this machine does not offer sleep (/sys/power/state has neither mem nor freeze)\n", stderr);
		logmsg("sleep-now: no mem and no freeze in %s/state: cannot sleep", sys);
		return 1;
	}
	run_hooks("pre");
	sync();
	snprintf(path, sizeof path, "%s/state", sys);
	int result = -1, err = 0;
	double m0 = boottime(CLOCK_MONOTONIC), b0 = boottime(CLOCK_BOOTTIME);
	for (int attempt = 0; attempt < 2; attempt++) {
		logmsg("writing '%s' to %s now", want, path);
		int fd = open(path, O_WRONLY | O_CLOEXEC);
		if (fd < 0) {
			err = errno;
		} else {
			result = write(fd, want, strlen(want)) < 0 ? -1 : 0;	/* returns when the machine is awake again */
			err = result < 0 ? errno : 0;
			close(fd);
		}
		if (result == 0)
			break;
		logmsg("writing '%s' failed: %s", want, strerror(err));
		if (!strcmp(want, "mem") && has_word(state, "freeze")) {
			want = "freeze";
			logmsg("trying 'freeze' (s2idle) instead");
			continue;
		}
		break;
	}
	double m1 = boottime(CLOCK_MONOTONIC), b1 = boottime(CLOCK_BOOTTIME);
	logmsg("awake again: %s, asleep for %.1f s (boot clock %.1f s, run clock %.1f s)", result == 0 ? "resumed" : "sleep FAILED",
	       (b1 - b0) - (m1 - m0), b1 - b0, m1 - m0);
	log_suspend_stats(sys);
	run_hooks("post");
	logmsg("sleep-now: finished (%s)", result == 0 ? "ok" : "failed");
	if (result < 0)
		fprintf(stderr, "flpower: sleep failed: %s (see /var/log/flpower.log)\n", strerror(err));
	return result == 0 ? 0 : 1;
}

/* Ask the caller's own desktop (flcomp) to lock and then sleep: SIGPWR, only to a flcomp of ours that has a handler for
 * it (SigCgt or SigBlk in /proc: flcomp takes it by signalfd), because an older flcomp would end on it. Number of sessions asked. */
static int ask_desktop(void)
{
	uid_t me = getuid();
	DIR *d = opendir("/proc");
	if (!d)
		return 0;
	struct dirent *e;
	int hit = 0;
	while ((e = readdir(d))) {
		if (!isdigit((unsigned char)e->d_name[0]))
			continue;
		char path[300], comm[64] = "";
		struct stat st;
		snprintf(path, sizeof path, "/proc/%s", e->d_name);
		if (stat(path, &st) < 0 || st.st_uid != me)
			continue;
		snprintf(path, sizeof path, "/proc/%s/comm", e->d_name);
		read_line(path, comm, sizeof comm);
		if (strcmp(comm, "flcomp"))
			continue;
		snprintf(path, sizeof path, "/proc/%s/status", e->d_name);
		FILE *f = fopen(path, "r");
		unsigned long long caught = 0;
		char line[200];
		/* flcomp takes the signal through a signalfd: it is blocked (SigBlk), not caught (SigCgt) */
		while (f && fgets(line, sizeof line, f))
			if (!strncmp(line, "SigCgt:", 7) || !strncmp(line, "SigBlk:", 7))
				caught |= strtoull(line + 7, NULL, 16);
		if (f)
			fclose(f);
		if (!(caught & (1ULL << (SIGPWR - 1)))) {
			logmsg("suspend: the desktop (flcomp %s) is too old to lock before sleeping", e->d_name);
			continue;
		}
		if (kill((pid_t)atoi(e->d_name), SIGPWR) == 0) {
			logmsg("suspend: asked the desktop (flcomp %s) to lock and sleep", e->d_name);
			hit++;
		}
	}
	closedir(d);
	return hit;
}

static int do_suspend(const char *why)
{
	char pc[64] = "?", path[300];
	umask(022);	/* the log is for the person to read and send in */
	snprintf(path, sizeof path, "/proc/%d/comm", (int)getppid());
	read_line(path, pc, sizeof pc);
	logmsg("suspend requested: why=%s uid=%u parent=%s", why, (unsigned)getuid(), pc);
	if (geteuid() == 0 && !getenv("FLPOWER_RUN")) {	/* tell the desktop the reason, in the caller's own runtime directory (written as the caller) */
		setfsuid(getuid());
		char wp[64];
		snprintf(wp, sizeof wp, "/run/user/%u/flpower-why", (unsigned)getuid());
		int wf = open(wp, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW | O_CLOEXEC, 0600);
		if (wf >= 0) {
			if (write(wf, why, strlen(why)) < 0)
				logmsg("could not write %s", wp);
			close(wf);
		}
		setfsuid(0);
	}
	if (ask_desktop() > 0)
		return 0;
	logmsg("suspend: no desktop session to lock first, sleeping at once");
	return do_sleep(why);
}

int main(int argc, char **argv)
{
	/* nothing inherited: the panel's status pipe on fd 3 must not stay open in anything we start */
	for (int fd = 3; fd < 256; fd++)
		close(fd);
	const char *cmd = NULL;
	if (argc == 2 && !strcmp(argv[1], "logout"))
		return logout_session();
	if ((argc == 2 || argc == 3) && (!strcmp(argv[1], "suspend") || !strcmp(argv[1], "sleep-now"))) {
		const char *why = argc == 3 ? argv[2] : "cli";
		if (!valid_why(why)) {
			fputs("usage: flpower suspend|sleep-now [menu|lid|key|idle|battery|desk|cli]\n", stderr);
			return 2;
		}
		return !strcmp(argv[1], "suspend") ? do_suspend(why) : do_sleep(why);
	}
	if (argc == 2 && !strcmp(argv[1], "off"))
		cmd = "off";
	else if (argc == 2 && !strcmp(argv[1], "restart"))
		cmd = "restart";
	else if (argc == 3 && !strcmp(argv[1], "saver") && (!strcmp(argv[2], "on") || !strcmp(argv[2], "off"))) {
		if (geteuid() == 0 && setuid(0) < 0) {
			perror("flpower");
			return 1;
		}
		umask(077);
		return !strcmp(argv[2], "on") ? saver_on() : saver_off();
	}
	if (!cmd) {
		fputs("usage: flpower off|restart|logout|suspend|saver on|saver off\n", stderr);
		return 2;
	}
	if (geteuid() != 0) {
		fputs("flpower: not installed setuid root (the system's file ownership was not applied)\n", stderr);
		return 1;
	}
	if (setuid(0) < 0) {
		perror("flpower");
		return 1;
	}
	logmsg("%s requested: uid=%u", cmd, (unsigned)getuid());
	return run_power(!strcmp(cmd, "restart"));
}
