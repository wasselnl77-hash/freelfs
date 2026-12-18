/* audioout.h -- the sound outputs for flpanel (volume flyout) and flsettings (Sound page): asks `flaudio`
 * SPDX-License-Identifier: Apache-2.0
 *
 * ONE FILE, THREE COPIES: src/flaudio/audioout.h.in is the source; src/flpanel/audioout.h and
 * src/flsettings/audioout.h are copies (each recipe only packs its own directory); `make -C src/flaudio check`
 * fails when they differ. Header only, one user per program (static functions).
 *
 * `flaudio list` / `flaudio set ID` run as a child with a pipe that fl_fd_add watches, so the UI never waits for
 * PipeWire. One child at a time; a request that arrives meanwhile is kept and run next (the latest select wins).
 * The list is cached: a flyout that opens shows the last list at once and the fresh one a moment later.
 */
#ifndef AUDIOOUT_H
#define AUDIOOUT_H
#include <errno.h>
#include <fcntl.h>
#include <flui.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define AO_MAX 8

struct ao_out {
	char id[24];		/* "dev:route", what `flaudio set` takes */
	char type[24];		/* port.type: speaker, headphones, hdmi, ... */
	char desc[80];		/* PipeWire's own description, the fallback label */
	char card[80];
	int avail;		/* 0 no, 1 yes, 2 unknown */
	int active;
};

struct audioout {
	fl_app *app;
	void (*changed)(void *ud);	/* the list or the active output changed */
	void *ud;
	struct ao_out out[AO_MAX];
	int n;
	int fd, job;			/* the running child: its pipe, 0 none / 1 list / 2 set */
	pid_t pid;
	char buf[6144];
	size_t len;
	int want_list;
	char want_set[24];
	int fails;			/* flaudio missing or failing: the list stays empty */
};

static __attribute__((unused)) void ao_pump(struct audioout *a);

static __attribute__((unused)) int ao_avail(const char *s)
{
	return !strcmp(s, "yes") ? 1 : !strcmp(s, "no") ? 0 : 2;
}

/* "44:3<TAB>44<TAB>3<TAB>3<TAB>1<TAB>yes<TAB>1<TAB>headphones<TAB>Headphones<TAB>Card" per line */
static __attribute__((unused)) void ao_parse(struct audioout *a)
{
	struct ao_out neu[AO_MAX];
	int n = 0;
	a->buf[a->len] = 0;
	for (char *line = a->buf, *next; line && *line && n < AO_MAX; line = next) {
		next = strchr(line, '\n');
		if (next)
			*next++ = 0;
		char *f[10];
		int nf = 0;
		for (char *s = line; nf < 10; ) {
			f[nf++] = s;
			char *t = strchr(s, '\t');
			if (!t)
				break;
			*t = 0;
			s = t + 1;
		}
		if (nf < 9)
			continue;
		struct ao_out *o = &neu[n++];
		memset(o, 0, sizeof *o);
		snprintf(o->id, sizeof o->id, "%s", f[0]);
		o->avail = ao_avail(f[5]);
		o->active = f[6][0] == '1';
		snprintf(o->type, sizeof o->type, "%s", f[7]);
		snprintf(o->desc, sizeof o->desc, "%s", f[8]);
		snprintf(o->card, sizeof o->card, "%s", nf > 9 ? f[9] : "");
	}
	int same = n == a->n && !memcmp(neu, a->out, (size_t)n * sizeof *neu);
	memcpy(a->out, neu, (size_t)n * sizeof *neu);
	a->n = n;
	if (!same && a->changed)
		a->changed(a->ud);
}

static __attribute__((unused)) void ao_end(struct audioout *a)
{
	if (a->fd >= 0) {
		fl_fd_remove(a->app, a->fd);
		close(a->fd);
		a->fd = -1;
	}
	if (a->pid > 0) {
		kill(a->pid, SIGKILL); /* a no-op when it has exited */
		waitpid(a->pid, NULL, 0);
		a->pid = 0;
	}
}

static __attribute__((unused)) void ao_ready(void *ud, int fd, short rev)
{
	struct audioout *a = ud;
	for (;;) {
		char tmp[512];
		ssize_t r = read(fd, tmp, sizeof tmp);
		if (r > 0) {
			size_t room = sizeof a->buf - 1 - a->len, k = (size_t)r < room ? (size_t)r : room;
			memcpy(a->buf + a->len, tmp, k);
			a->len += k;
			continue;
		}
		if (r < 0 && (errno == EAGAIN || errno == EINTR))
			return;
		break;
	}
	int job = a->job;
	a->job = 0;
	/* exit status: 127 = flaudio is not installed */
	int st = 0;
	pid_t pid = a->pid;
	fl_fd_remove(a->app, a->fd);
	close(a->fd);
	a->fd = -1;
	a->pid = 0;
	if (pid > 0 && waitpid(pid, &st, 0) == pid)
		a->fails = !(WIFEXITED(st) && WEXITSTATUS(st) == 0);
	if (job == 1) {
		if (!a->fails)
			ao_parse(a);
		else if (a->n) {
			a->n = 0; /* PipeWire went away: no list */
			if (a->changed)
				a->changed(a->ud);
		}
	} else if (job == 2) {
		a->want_list = 1; /* look at what is in use now */
	}
	ao_pump(a);
}

static __attribute__((unused)) void ao_spawn(struct audioout *a, int job, const char *arg)
{
	int fds[2];
	if (pipe2(fds, O_CLOEXEC) < 0)
		return;
	pid_t pid = fork();
	if (pid < 0) {
		close(fds[0]);
		close(fds[1]);
		return;
	}
	if (pid == 0) {
		int nul = open("/dev/null", O_RDWR);
		dup2(fds[1], 1);
		if (nul >= 0) {
			dup2(nul, 0);
			dup2(nul, 2);
		}
		signal(SIGCHLD, SIG_DFL);
		const char *const argv[] = {"flaudio", job == 1 ? "list" : "set", arg, NULL};
		execvp("flaudio", (char *const *)argv);
		_exit(127);
	}
	close(fds[1]);
	fcntl(fds[0], F_SETFL, O_NONBLOCK);
	a->fd = fds[0];
	a->pid = pid;
	a->job = job;
	a->len = 0;
	fl_fd_add(a->app, a->fd, POLLIN, ao_ready, a);
}

static __attribute__((unused)) void ao_pump(struct audioout *a)
{
	if (a->fd >= 0)
		return;
	if (a->want_set[0]) {
		char id[24];
		snprintf(id, sizeof id, "%s", a->want_set);
		a->want_set[0] = 0;
		ao_spawn(a, 2, id);
	} else if (a->want_list) {
		a->want_list = 0;
		ao_spawn(a, 1, NULL);
	}
}

static __attribute__((unused)) void ao_init(struct audioout *a, fl_app *app, void (*changed)(void *), void *ud)
{
	memset(a, 0, sizeof *a);
	a->app = app;
	a->changed = changed;
	a->ud = ud;
	a->fd = -1;
}

static __attribute__((unused)) void ao_refresh(struct audioout *a)
{
	a->want_list = 1;
	ao_pump(a);
}

/* click on output i: it shows as the active one now, flaudio makes it so (and the list is read again after) */
static __attribute__((unused)) void ao_select(struct audioout *a, int i)
{
	if (i < 0 || i >= a->n)
		return;
	for (int k = 0; k < a->n; k++)
		a->out[k].active = k == i;
	snprintf(a->want_set, sizeof a->want_set, "%s", a->out[i].id);
	if (a->changed)
		a->changed(a->ud);
	ao_pump(a);
}

static __attribute__((unused)) void ao_free(struct audioout *a)
{
	ao_end(a);
}

/* the port type in the user's language, else PipeWire's description */
static const char *ao_label(const struct ao_out *o)
{
	return !strcmp(o->type, "speaker") ? _("Speakers")
	       : !strcmp(o->type, "headphones") ? _("Headphones")
	       : !strcmp(o->type, "headset") ? _("Headset")
	       : !strcmp(o->type, "hdmi") || !strcmp(o->type, "displayport") ? _("HDMI / DisplayPort")
	       : !strcmp(o->type, "lineout") ? _("Line out")
	       : o->desc;
}

/* the row's text; the card is added when two rows would read the same (two cards, each with a "Speaker") */
static __attribute__((unused)) void ao_title(const struct audioout *a, int i, char *buf, size_t n)
{
	const struct ao_out *o = &a->out[i];
	snprintf(buf, n, "%s", ao_label(o));
	for (int k = 0; k < a->n; k++)
		if (k != i && !strcmp(ao_label(&a->out[k]), ao_label(o)) && o->card[0]) {
			snprintf(buf, n, "%s (%s)", ao_label(o), o->card);
			return;
		}
}

/* one output row, radio style: a square mark (filled when in use), the name, a dim "not detected" when the port
 * says no. Returns 1 when clicked or chosen with Return / space. */
static __attribute__((unused)) int ao_row(fl_ui *ui, uint32_t id, fl_rect r, const char *title, const struct ao_out *o)
{
	int res = fl_widget(ui, id, r, FL_FOCUSABLE);
	fl_fill_rect(&ui->cv, r, o->active ? fl_th.select : (res & FL_HOVER) ? fl_th.raised : 0);
	if (res & FL_FOCUS)
		fl_stroke_rect(&ui->cv, r, 1, fl_th.accent);
	fl_rect m = fl_r(r.x + 12, r.y + (r.h - 14) / 2, 14, 14);
	fl_stroke_rect(&ui->cv, m, 1, o->active ? fl_th.accent : fl_th.dim);
	if (o->active)
		fl_fill_rect(&ui->cv, fl_inset(m, 4, 4), fl_th.accent);
	fl_text_in(&ui->cv, o->active ? ui->f_med : ui->f_reg, fl_r(r.x + 38, r.y, r.w - 38 - 8, r.h), FL_LEFT, 0,
	           o->active ? fl_th.strong : fl_th.text, title);
	if ((res & FL_FOCUS) && (ui->key == XKB_KEY_Return || ui->key == XKB_KEY_space)) {
		ui->key = 0;
		return 1;
	}
	return res & FL_CLICK;
}

/* host renders and tests: a fixed list instead of asking PipeWire */
static __attribute__((unused)) void ao_demo(struct audioout *a)
{
	static const struct ao_out d[] = {
		{"44:0", "speaker", "Speaker", "Ryzen HD Audio Controller", 2, 0},
		{"44:3", "headphones", "Headphones", "Ryzen HD Audio Controller", 2, 1},
	};
	memcpy(a->out, d, sizeof d);
	a->n = 2;
}
#endif
