/* sound.c -- the Sound page: the output list and the volume slider
 * SPDX-License-Identifier: Apache-2.0
 *
 * Outputs: audioout.h (`flaudio list` / `flaudio set`, see src/flaudio). Some laptops never report a plugged
 * headphone jack, so the page lists every output of the sound card, also ones that say "nothing connected",
 * and a click switches by hand. Volume: `wpctl get-volume / set-volume @DEFAULT_AUDIO_SINK@`, one child at a time
 * (a drag becomes a few calls, the last wanted value is sent when the previous one is done).
 * With FLSETTINGS_DEMO_SOUND=1 (host renders) the list is fixed and nothing is run.
 */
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

#include "audioout.h"
#include "pages.h"
#include "sound.h"

enum { ID_VOL = 700, ID_OUT = 710 /* .. 710 + AO_MAX */ };
#define ROW 56
#define OUT_ROW 40

struct sound {
	fl_app *app;
	fl_font *head, *small;
	fl_win *win;
	int demo, visible;
	struct audioout ao;
	int pct, muted, known;	/* the volume as wpctl said, or the slider's */
	int want;		/* -1, or a percentage not yet sent */
	int fd, job;		/* the wpctl child: its pipe; 0 none, 1 get, 2 set */
	pid_t pid;
	char buf[96];
	size_t len;
};

static void vol_pump(struct sound *s);

static void vol_end(struct sound *s)
{
	if (s->fd >= 0) {
		fl_fd_remove(s->app, s->fd);
		close(s->fd);
		s->fd = -1;
	}
	if (s->pid > 0) {
		kill(s->pid, SIGKILL);
		waitpid(s->pid, NULL, 0);
		s->pid = 0;
	}
	s->job = 0;
}

static void vol_ready(void *ud, int fd, short rev)
{
	struct sound *s = ud;
	for (;;) {
		char tmp[64];
		ssize_t r = read(fd, tmp, sizeof tmp);
		if (r > 0) {
			size_t room = sizeof s->buf - 1 - s->len, k = (size_t)r < room ? (size_t)r : room;
			memcpy(s->buf + s->len, tmp, k);
			s->len += k;
			continue;
		}
		if (r < 0 && (errno == EAGAIN || errno == EINTR))
			return;
		break;
	}
	int job = s->job;
	s->buf[s->len] = 0;
	vol_end(s);
	if (job == 1 && s->want < 0) {
		/* "Volume: 0.45" or "Volume: 0.45 [MUTED]" */
		double v;
		if (sscanf(s->buf, "Volume: %lf", &v) == 1) {
			s->pct = (int)(v * 100 + 0.5);
			s->muted = strstr(s->buf, "MUTED") != NULL;
			s->known = 1;
			if (s->win)
				fl_win_redraw(s->win);
		}
	}
	vol_pump(s);
}

static void vol_spawn(struct sound *s, int job, const char *a1, const char *a2)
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
		const char *const argv[] = {"wpctl", a1, "@DEFAULT_AUDIO_SINK@", a2, NULL};
		execvp("wpctl", (char *const *)argv);
		_exit(127);
	}
	close(fds[1]);
	fcntl(fds[0], F_SETFL, O_NONBLOCK);
	s->fd = fds[0];
	s->pid = pid;
	s->job = job;
	s->len = 0;
	fl_fd_add(s->app, s->fd, POLLIN, vol_ready, s);
}

static void vol_pump(struct sound *s)
{
	if (s->fd >= 0 || s->demo)
		return;
	if (s->want >= 0) {
		char arg[16];
		snprintf(arg, sizeof arg, "%d%%", s->want);
		s->want = -1;
		vol_spawn(s, 2, "set-volume", arg);
	}
}

static void vol_query(struct sound *s)
{
	if (s->demo || s->fd >= 0)
		return;
	vol_spawn(s, 1, "get-volume", NULL);
}

static void outs_changed(void *ud)
{
	struct sound *s = ud;
	if (s->win)
		fl_win_redraw(s->win);
}

struct sound *snd_new(fl_app *app, fl_font *head, fl_font *small, int demo)
{
	struct sound *s = calloc(1, sizeof *s);
	if (!s)
		return NULL;
	s->app = app;
	s->head = head;
	s->small = small;
	s->demo = demo;
	s->fd = -1;
	s->want = -1;
	ao_init(&s->ao, app, outs_changed, s);
	if (demo) {
		ao_demo(&s->ao);
		s->pct = 62;
		s->known = 1;
	}
	return s;
}

void snd_free(struct sound *s)
{
	if (!s)
		return;
	vol_end(s);
	ao_free(&s->ao);
	free(s);
}

void snd_set_win(struct sound *s, fl_win *win)
{
	if (s)
		s->win = win;
}

void snd_show(struct sound *s, int visible)
{
	if (!s)
		return;
	s->visible = visible;
	if (visible && !s->demo) {
		ao_refresh(&s->ao);
		vol_query(s);
	}
}

int snd_draw(struct sound *s, fl_ui *ui, fl_rect c)
{
	int x = c.x + 28, w = c.w - 56, y = c.y + 24;

	pg_section(ui, s->head, x, y, w, _("Output"));
	y += 28;
	if (s->ao.n == 0) {
		fl_text_in(&ui->cv, ui->f_reg, fl_r(x, y, w, 32), FL_LEFT, 0, fl_th.dim, _("No sound output found."));
		y += 32 + 12;
	} else {
		for (int i = 0; i < s->ao.n; i++) {
			char t[120];
			ao_title(&s->ao, i, t, sizeof t);
			if (ao_row(ui, ID_OUT + (uint32_t)i, fl_r(x, y, w, OUT_ROW), t, &s->ao.out[i]) && !s->ao.out[i].active) {
				ao_select(&s->ao, i);
				s->known = 0;
				vol_query(s); /* the new output has its own volume */
			}
			y += OUT_ROW;
		}
		pg_row_text(ui, s->small, x, y + 4, w, _("Choose where the sound goes."),
		            _("If a plugged-in headphone is not noticed, pick it here."));
		y += ROW + 4;
	}

	y += 12;
	pg_section(ui, s->head, x, y, w, _("Volume"));
	y += 28;
	if (!s->known) {
		fl_text_in(&ui->cv, ui->f_reg, fl_r(x, y, w, 40), FL_LEFT, 0, fl_th.dim, _("No sound"));
	} else {
		char txt[16];
		if (s->muted)
			snprintf(txt, sizeof txt, "%s", _("Muted"));
		else
			snprintf(txt, sizeof txt, "%d%%", s->pct);
		int tw = fl_text_width(ui->f_med, txt, -1);
		int v = s->pct;
		if (pg_slider(ui, ID_VOL, fl_r(x, y, w - tw - 20, 40), &v, 0, 100, 5)) {
			s->pct = v;
			s->want = v;
			vol_pump(s);
		}
		fl_text_in(&ui->cv, ui->f_med, fl_r(x + w - tw, y, tw, 40), FL_LEFT, 0, s->muted ? fl_th.dim : fl_th.text, txt);
	}
	y += 40 + 24;
	return y - c.y;
}
