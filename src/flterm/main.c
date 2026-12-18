/* flterm -- the FreeLFS terminal
 * SPDX-License-Identifier: Apache-2.0
 *
 * A window from libflui around the emulator in term.c, a pty and flsh (or the command after -e).
 * Tabs (Ctrl+Shift+T), search in the scrollback (Ctrl+Shift+F), zoom (Ctrl +/-/0), mouse reporting for
 * programs (Shift bypasses it for selecting), Ctrl+click opens links. Key and mouse encoding is keys.c.
 * Colours: the 16 ANSI ones are mapped to the boot-menu palette in term.c; the ground is #16191c.
 */
#include <errno.h>
#include <fcntl.h>
#include <flui.h>
#include <poll.h>
#include <pty.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <unistd.h>

#include "flterm.h"
#include "boxdraw.h"

#define PADX 14
#define PADY 12
#define FONT_PX 13.5f
#define LINE_H 1.55f
#define TABBAR_H 28
#define MAXTABS 12
#define SYNC_MS 150

#define FG_DEFAULT FL_HEX(0xd8dce0)
#define BG_DEFAULT FL_HEX(0x16191c)
#define SELECT_BG FL_HEX(0x2f4a3b)
#define FIND_BG FL_HEX(0x5c5a2a)
#define FIND_CUR FL_HEX(0x3f9b63)
#define ACCENT FL_HEX(0x3f9b63)

struct ft;

struct tab {
	struct ft *f;
	struct term *t;
	int pty;
	pid_t pid;
	int view_off;
	int sel_on, sel_drag, ax, ay, bx, by; /* absolute lines: scrollback first */
	int held;                              /* mouse button held for reporting: 0, 1, 2; 3 none */
	int last_cx, last_cy;
	char title[160];
};

struct ft {
	fl_app *app;
	fl_win *win;
	fl_font *reg, *bold, *italic, *bolditalic;
	float px;
	int cw, ch, fh;
	struct tab *tabs[MAXTABS];
	int ntabs, cur;
	int focused;
	char **cmd;
	fl_timer *sync_timer;
	fl_timer *blink_timer, *scroll_timer;
	int blink_on, blink_n;  /* the caret: visible now; half-periods since the last key or click */
	int drag_x, drag_y;     /* where the pointer is during a selection drag (for scrolling past the edge) */
	int autoscroll;
	int sb_drag; /* dragging the scrollbar */
	int cwid, chei; /* the content size the window last reported */
	/* search */
	int find_on;
	uint32_t qcp[128];
	int qn;
	char q[512];
	int m_ok, m_line, m_idx, m_len; /* the current match: absolute line, cell index, length in cells */
	int find_miss;
};

static void relayout(struct ft *f);
static struct tab *tab_new(struct ft *f, char **cmd);
static void tab_close(struct ft *f, int i);

static struct tab *cur_tab(struct ft *f) { return f->ntabs ? f->tabs[f->cur] : NULL; }

/* ---- pty --------------------------------------------------------------------------------- */

static void pty_write_fd(int fd, const char *s, size_t n)
{
	while (n && fd >= 0) {
		ssize_t w = write(fd, s, n);
		if (w < 0) {
			if (errno == EINTR)
				continue;
			if (errno == EAGAIN) {
				struct pollfd p = {fd, POLLOUT, 0};
				poll(&p, 1, 100);
				continue;
			}
			return;
		}
		s += w;
		n -= (size_t)w;
	}
}

static void tab_write(struct tab *tb, const char *s, size_t n) { pty_write_fd(tb->pty, s, n); }

static void tab_redraw(struct tab *tb)
{
	if (tb->f->ntabs && tb->f->tabs[tb->f->cur] == tb)
		fl_win_redraw(tb->f->win);
	else if (tb->f->ntabs > 1)
		fl_win_redraw(tb->f->win); /* the tab bar may show activity */
}

#define BLINK_MS 530
#define BLINK_IDLE_N 19 /* about 10 s without a key or click: the caret stays solid */

static void blink_reset(struct ft *f)
{
	f->blink_on = 1;
	f->blink_n = 0;
	if (f->blink_timer)
		fl_timer_arm(f->blink_timer, f->focused ? BLINK_MS : 0, f->focused ? BLINK_MS : 0);
}

static void blink_fire(void *ud)
{
	struct ft *f = ud;
	if (!f->focused) {
		fl_timer_arm(f->blink_timer, 0, 0);
		return;
	}
	if (++f->blink_n >= BLINK_IDLE_N) {
		f->blink_on = 1;
		fl_timer_arm(f->blink_timer, 0, 0);
	} else {
		f->blink_on = !f->blink_on;
	}
	fl_win_redraw(f->win);
}

static void sync_fire(void *ud)
{
	struct ft *f = ud;
	for (int i = 0; i < f->ntabs; i++)
		f->tabs[i]->t->sync = 0; /* a program that never ends the update does not freeze the window */
	fl_win_redraw(f->win);
}

static void pty_ready(void *ud, int fd, short rev)
{
	struct tab *tb = ud;
	struct ft *f = tb->f;
	char buf[65536];
	ssize_t n = read(fd, buf, sizeof buf);
	if (n <= 0) {
		if (n < 0 && (errno == EAGAIN || errno == EINTR))
			return;
		for (int i = 0; i < f->ntabs; i++)
			if (f->tabs[i] == tb) {
				tab_close(f, i);
				break;
			}
		return;
	}
	term_feed(tb->t, buf, (size_t)n);
	if (tb->t->scrolled) {
		if (tb->view_off > 0)
			tb->view_off += tb->t->scrolled; /* stay on what you are reading */
		if (tb->view_off > tb->t->sb_len)
			tb->view_off = tb->t->sb_len;
		tb->sel_on = tb->sel_drag = 0;
		tb->t->scrolled = 0;
		f->m_ok = 0;
	}
	if (tb->t->sync) {
		fl_timer_arm(f->sync_timer, SYNC_MS, 0); /* hold the picture until the program says the update is whole */
		return;
	}
	if (f->sync_timer)
		fl_timer_arm(f->sync_timer, 0, 0);
	tab_redraw(tb);
}

/* ---- terminal callbacks ----------------------------------------------------------------------- */

static void set_window_title(struct ft *f)
{
	struct tab *tb = cur_tab(f);
	if (tb)
		fl_win_set_title(f->win, tb->title[0] ? tb->title : "Terminal");
}

static void on_title(void *ud, const char *title)
{
	struct tab *tb = ud;
	snprintf(tb->title, sizeof tb->title, "%s", title);
	for (char *p = tb->title; *p; p++)
		if ((unsigned char)*p < 0x20)
			*p = ' ';
	if (cur_tab(tb->f) == tb)
		set_window_title(tb->f);
	if (tb->f->ntabs > 1)
		fl_win_redraw(tb->f->win);
}

static void on_clipboard(void *ud, const char *text, size_t len)
{
	struct tab *tb = ud;
	if (len)
		fl_clipboard_set(tb->f->app, text, len); /* a program may set the clipboard; reading it is never offered */
}

/* ---- spawn / tabs ---------------------------------------------------------------------------- */

static int spawn(struct tab *tb, char **cmd, const char *startdir)
{
	struct ft *f = tb->f;
	struct winsize ws = {(unsigned short)tb->t->rows, (unsigned short)tb->t->cols,
	                     (unsigned short)(tb->t->cols * f->cw), (unsigned short)(tb->t->rows * f->ch)};
	tb->pid = forkpty(&tb->pty, NULL, NULL, &ws);
	if (tb->pid < 0)
		return -1;
	if (tb->pid == 0) {
		setenv("TERM", "xterm-256color", 1);
		setenv("COLORTERM", "truecolor", 1);
		setenv("TERM_PROGRAM", "flterm", 1);
		setenv("TERM_PROGRAM_VERSION", "0.3", 1);
		unsetenv("FLUI_PPM");
		unsetenv("FLUI_PPM_DELAY");
		unsetenv("COLUMNS");
		unsetenv("LINES");
		signal(SIGCHLD, SIG_DFL);
		signal(SIGPIPE, SIG_DFL);
		if (startdir && *startdir)
			(void)!chdir(startdir);
		/* a terminal starts in the home directory when the directory it was started in cannot be used
		 * (the login chain can leave a user in root's unreadable home) */
		if (access(".", R_OK | X_OK) != 0) {
			const char *home = getenv("HOME");
			if (home && *home && chdir(home) != 0)
				(void)chdir("/");
		}
		if (cmd) {
			execvp(cmd[0], cmd);
		} else {
			const char *sh = getenv("SHELL");
			execlp("flsh", "flsh", (char *)NULL);
			if (sh && *sh)
				execl(sh, sh, (char *)NULL);
			execl("/bin/sh", "sh", (char *)NULL);
		}
		/* the window would vanish with the message (the coordinator saw `flterm -e htop` "crash"): say what
		 * went wrong and wait for Enter */
		fprintf(stderr, "flterm: cannot run %s: %s\r\n\r\nPress Enter to close this window.\r\n",
			cmd ? cmd[0] : "flsh", strerror(errno));
		for (char ch = 0; read(0, &ch, 1) == 1 && ch != '\n' && ch != '\r';)
			;
		_exit(127);
	}
	tb->t->out_fd = tb->pty;
	return 0;
}

static void grid_size(struct ft *f, int *cols, int *rows)
{
	int w = f->cwid, h = f->chei;
	if (w <= 0 || h <= 0) {
		fl_rect c = fl_win_content(f->win);
		w = c.w;
		h = c.h;
	}
	int top = f->ntabs > 1 ? TABBAR_H : 0;
	*cols = (w - 2 * PADX) / f->cw;
	*rows = (h - top - 2 * PADY) / f->ch;
	if (*cols < 10)
		*cols = 10;
	if (*rows < 3)
		*rows = 3;
}

static void apply_size(struct ft *f, struct tab *tb, int cols, int rows)
{
	term_resize(tb->t, cols, rows);
	tb->t->px_w = cols * f->cw;
	tb->t->px_h = rows * f->ch;
	tb->t->cell_w = f->cw;
	tb->t->cell_h = f->ch;
	if (tb->view_off > tb->t->sb_len)
		tb->view_off = tb->t->sb_len;
	tb->sel_on = tb->sel_drag = 0;
	if (tb->pty >= 0) {
		struct winsize ws = {(unsigned short)rows, (unsigned short)cols, (unsigned short)(cols * f->cw),
		                     (unsigned short)(rows * f->ch)};
		ioctl(tb->pty, TIOCSWINSZ, &ws);
	}
}

static void relayout(struct ft *f)
{
	int cols, rows;
	grid_size(f, &cols, &rows);
	for (int i = 0; i < f->ntabs; i++)
		apply_size(f, f->tabs[i], cols, rows);
	f->m_ok = 0;
}

static struct tab *tab_new(struct ft *f, char **cmd)
{
	if (f->ntabs >= MAXTABS)
		return NULL;
	char startdir[512] = "";
	struct tab *prev = cur_tab(f);
	if (prev && prev->pid > 0 && !cmd) {
		char p[64];
		snprintf(p, sizeof p, "/proc/%d/cwd", (int)prev->pid);
		ssize_t n = readlink(p, startdir, sizeof startdir - 1);
		startdir[n > 0 ? n : 0] = 0;
	}
	struct tab *tb = calloc(1, sizeof *tb);
	tb->f = f;
	tb->pty = -1;
	tb->held = 3;
	f->tabs[f->ntabs] = tb; /* counted below, grid_size looks at ntabs */
	int cols, rows;
	f->ntabs++;
	grid_size(f, &cols, &rows);
	tb->t = term_new(cols, rows);
	tb->t->ud = tb;
	tb->t->on_title = on_title;
	tb->t->on_clipboard = on_clipboard;
	tb->t->px_w = cols * f->cw;
	tb->t->px_h = rows * f->ch;
	tb->t->cell_w = f->cw;
	tb->t->cell_h = f->ch;
	if (spawn(tb, cmd, startdir) < 0) {
		f->ntabs--;
		term_free(tb->t);
		free(tb);
		return NULL;
	}
	fl_fd_add(f->app, tb->pty, POLLIN, pty_ready, tb);
	f->cur = f->ntabs - 1;
	relayout(f); /* the tab bar appeared: the other tabs lose a row or two */
	set_window_title(f);
	fl_win_redraw(f->win);
	return tb;
}

static void tab_close(struct ft *f, int i)
{
	struct tab *tb = f->tabs[i];
	if (tb->pty >= 0) {
		fl_fd_remove(f->app, tb->pty);
		close(tb->pty);
		tb->pty = -1;
	}
	if (tb->pid > 0) {
		kill(tb->pid, SIGHUP);
		waitpid(tb->pid, NULL, WNOHANG);
	}
	term_free(tb->t);
	free(tb);
	for (int k = i; k + 1 < f->ntabs; k++)
		f->tabs[k] = f->tabs[k + 1];
	f->ntabs--;
	if (f->cur > i || f->cur >= f->ntabs)
		f->cur = f->cur > 0 ? f->cur - 1 : 0;
	if (f->ntabs == 0) {
		fl_app_quit(f->app);
		return;
	}
	f->find_on = f->m_ok = 0;
	relayout(f);
	set_window_title(f);
	fl_win_redraw(f->win);
}

static void tab_switch(struct ft *f, int i)
{
	if (i < 0 || i >= f->ntabs)
		return;
	f->cur = i;
	f->m_ok = 0;
	set_window_title(f);
	fl_win_redraw(f->win);
}

/* ---- window events ------------------------------------------------------------------------- */

static void resized(fl_win *w, int cw, int chh, void *ud)
{
	struct ft *f = ud;
	f->cwid = cw;
	f->chei = chh;
	relayout(f);
}

static void focus_changed(fl_win *w, int focused, void *ud)
{
	struct ft *f = ud;
	f->focused = focused;
	blink_reset(f);
	struct tab *tb = cur_tab(f);
	if (tb && tb->t->focus_events)
		tab_write(tb, focused ? "\033[I" : "\033[O", 3);
	fl_win_redraw(w);
}

static void load_fonts(struct ft *f)
{
	if (f->reg) {
		fl_font_close(f->reg);
		fl_font_close(f->bold);
		fl_font_close(f->italic);
		fl_font_close(f->bolditalic);
	}
	f->reg = fl_font_mono(400, f->px);
	f->bold = fl_font_mono(600, f->px);
	f->italic = fl_font_open("IBM Plex Mono", 400, 1, f->px);
	f->bolditalic = fl_font_open("IBM Plex Mono", 600, 1, f->px);
	f->cw = fl_font_cell(f->reg);
	if (f->cw < 1)
		f->cw = 8;
	f->ch = (int)(f->px * LINE_H + 0.5f);
	f->fh = fl_font_height(f->reg);
}

static void zoom(struct ft *f, float px)
{
	if (px < 8.0f)
		px = 8.0f;
	if (px > 40.0f)
		px = 40.0f;
	if (px == f->px)
		return;
	f->px = px;
	load_fonts(f);
	relayout(f);
	fl_win_redraw(f->win);
}

static void paste(struct tab *tb)
{
	size_t n;
	char *s = fl_clipboard_get(tb->f->app, &n);
	if (!s)
		return;
	/* no escapes get through, so a paste cannot end bracketed mode early */
	char *o = malloc(n + 1);
	size_t m = 0;
	for (size_t i = 0; o && i < n; i++) {
		if (s[i] == 0x1b)
			continue;
		if (s[i] == '\n' && !tb->t->bracketed)
			o[m++] = '\r';
		else if (s[i] == '\r' && i + 1 < n && s[i + 1] == '\n' && !tb->t->bracketed)
			continue;
		else
			o[m++] = s[i];
	}
	if (o) {
		if (tb->t->bracketed)
			tab_write(tb, "\033[200~", 6);
		tab_write(tb, o, m);
		if (tb->t->bracketed)
			tab_write(tb, "\033[201~", 6);
	}
	free(o);
	free(s);
	tb->view_off = 0;
}

static void copy_selection(struct tab *tb)
{
	if (!tb->sel_on)
		return;
	char *s = term_text(tb->t, tb->ax, tb->ay, tb->bx, tb->by);
	if (s && *s)
		fl_clipboard_set(tb->f->app, s, strlen(s));
	free(s);
}

/* ---- search in the scrollback ---------------------------------------------------------------- */

static uint32_t fold(uint32_t c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }

/* The characters of a row (continuation cells left out) and the cell each one sits in. */
static int row_cps(const struct row *r, int cols, uint32_t *cps, int *xs)
{
	int n = 0;
	for (int x = 0; x < r->cols && x < cols; x++) {
		if (r->c[x].attr & A_CONT)
			continue;
		cps[n] = r->c[x].cp ? r->c[x].cp : ' ';
		xs[n++] = x;
	}
	return n;
}

static int find_in(const uint32_t *cps, int n, const uint32_t *q, int qn, int from)
{
	for (int i = from; i + qn <= n; i++) {
		int k = 0;
		while (k < qn && fold(cps[i + k]) == fold(q[k]))
			k++;
		if (k == qn)
			return i;
	}
	return -1;
}

static void find_cps(struct ft *f)
{
	f->qn = 0;
	const unsigned char *s = (const unsigned char *)f->q;
	while (*s && f->qn < 127) {
		uint32_t c = *s++;
		if (c >= 0xc0 && *s) {
			int extra = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : 1;
			c &= 0x3f >> extra;
			while (extra-- && (*s & 0xc0) == 0x80)
				c = c << 6 | (*s++ & 0x3f);
		}
		f->qcp[f->qn++] = c;
	}
}

/* dir -1: the next match above, +1: below. Wraps once. */
static void find_step(struct ft *f, int dir)
{
	struct tab *tb = cur_tab(f);
	if (!tb || f->qn == 0) {
		f->m_ok = 0;
		return;
	}
	struct term *t = tb->t;
	int total = t->sb_len + t->rows;
	int line, idx;
	if (f->m_ok) {
		line = f->m_line;
		idx = f->m_idx;
	} else {
		line = dir < 0 ? t->sb_len - tb->view_off + t->rows - 1 : t->sb_len - tb->view_off;
		idx = dir < 0 ? 1 << 20 : -1;
	}
	uint32_t cps[1024];
	int xs[1024];
	for (int step = 0; step <= total; step++) {
		const struct row *r = term_abs_row(t, line);
		if (r) {
			int n = row_cps(r, 1024, cps, xs);
			int ci = 0; /* the characters left of cell idx */
			while (ci < n && xs[ci] < idx)
				ci++;
			int hit = -1;
			if (dir < 0) {
				int start = step == 0 ? ci - 1 : n - f->qn;
				if (start > n - f->qn)
					start = n - f->qn;
				for (int i = start; i >= 0; i--) {
					if (find_in(cps, n, f->qcp, f->qn, i) == i) {
						hit = i;
						break;
					}
				}
			} else {
				int from = step == 0 ? (idx < 0 ? 0 : ci + 1) : 0;
				hit = find_in(cps, n, f->qcp, f->qn, from);
			}
			if (hit >= 0) {
				f->m_ok = 1;
				f->m_line = line;
				f->m_idx = xs[hit];
				f->m_len = xs[hit + f->qn - 1] - xs[hit] + 1;
				f->find_miss = 0;
				int in_view = line - (t->sb_len - tb->view_off);
				if (in_view < 0 || in_view >= t->rows) {
					int off = t->sb_len - (line - t->rows / 2);
					tb->view_off = off < 0 ? 0 : off > t->sb_len ? t->sb_len : off;
				}
				fl_win_redraw(f->win);
				return;
			}
		}
		line += dir;
		if (line < 0)
			line = total - 1;
		if (line >= total)
			line = 0;
	}
	f->m_ok = 0;
	f->find_miss = 1;
	fl_win_redraw(f->win);
}

static int find_key(struct ft *f, uint32_t sym, const char *utf8, int mods)
{
	if (sym == XKB_KEY_Escape) {
		f->find_on = 0;
		f->m_ok = 0;
	} else if (sym == XKB_KEY_Return || sym == XKB_KEY_KP_Enter) {
		find_step(f, (mods & FL_MOD_SHIFT) ? 1 : -1); /* Enter: toward older text, Shift+Enter: back down */
	} else if (sym == XKB_KEY_BackSpace) {
		size_t n = strlen(f->q);
		while (n > 0 && ((unsigned char)f->q[n - 1] & 0xc0) == 0x80)
			n--;
		if (n > 0)
			f->q[n - 1] = 0;
		find_cps(f);
		f->m_ok = 0;
		find_step(f, -1);
	} else if (sym == XKB_KEY_Up || sym == XKB_KEY_Page_Up) {
		find_step(f, -1);
	} else if (sym == XKB_KEY_Down || sym == XKB_KEY_Page_Down) {
		find_step(f, 1);
	} else if (utf8 && (unsigned char)utf8[0] >= 0x20 && utf8[0] != 0x7f && !(mods & (FL_MOD_CTRL | FL_MOD_ALT))) {
		size_t n = strlen(f->q), l = strlen(utf8);
		if (n + l < sizeof f->q) {
			memcpy(f->q + n, utf8, l + 1);
			find_cps(f);
			f->m_ok = 0;
			find_step(f, -1);
		}
	}
	fl_win_redraw(f->win);
	return 1;
}

/* ---- keys ------------------------------------------------------------------------------------- */

static int on_key(fl_win *w, uint32_t code, uint32_t sym, const char *utf8, int mods, int pressed, void *ud)
{
	struct ft *f = ud;
	struct tab *tb = cur_tab(f);
	if (!pressed || !tb)
		return 1;
	blink_reset(f);
	const int ctrl_shift = (mods & (FL_MOD_CTRL | FL_MOD_SHIFT)) == (FL_MOD_CTRL | FL_MOD_SHIFT);
	const int lower = sym >= 'A' && sym <= 'Z' ? (int)sym + 32 : (int)sym;

	if (ctrl_shift && lower == 'f') {
		f->find_on = !f->find_on;
		f->m_ok = 0;
		fl_win_redraw(w);
		return 1;
	}
	if (f->find_on)
		return find_key(f, sym, utf8, mods);

	if (ctrl_shift && lower == 'c') {
		copy_selection(tb);
		return 1;
	}
	/* plain Ctrl+C with text selected copies it (no interrupt); without a selection it is ^C as always */
	if ((mods & (FL_MOD_CTRL | FL_MOD_SHIFT | FL_MOD_ALT)) == FL_MOD_CTRL && lower == 'c' && tb->sel_on) {
		copy_selection(tb);
		tb->sel_on = tb->sel_drag = 0;
		fl_win_redraw(w);
		return 1;
	}
	if ((ctrl_shift && lower == 'v') || (sym == XKB_KEY_Insert && (mods & FL_MOD_SHIFT))) {
		paste(tb);
		fl_win_redraw(w);
		return 1;
	}
	if (sym == XKB_KEY_Insert && (mods & FL_MOD_CTRL)) {
		copy_selection(tb);
		return 1;
	}
	if (ctrl_shift && lower == 't') {
		tab_new(f, NULL);
		return 1;
	}
	if (ctrl_shift && lower == 'w') {
		tab_close(f, f->cur);
		return 1;
	}
	if (f->ntabs > 1 && (mods & FL_MOD_CTRL) &&
	    (sym == XKB_KEY_Page_Up || sym == XKB_KEY_Page_Down || sym == XKB_KEY_Tab || sym == XKB_KEY_ISO_Left_Tab)) {
		int back = sym == XKB_KEY_Page_Up || sym == XKB_KEY_ISO_Left_Tab || (sym == XKB_KEY_Tab && (mods & FL_MOD_SHIFT));
		tab_switch(f, (f->cur + (back ? f->ntabs - 1 : 1)) % f->ntabs);
		return 1;
	}
	if ((mods & (FL_MOD_CTRL | FL_MOD_ALT)) == FL_MOD_CTRL) {
		if (sym == XKB_KEY_plus || sym == XKB_KEY_equal || sym == XKB_KEY_KP_Add) {
			zoom(f, f->px + 1.0f);
			return 1;
		}
		if (sym == XKB_KEY_minus || sym == XKB_KEY_KP_Subtract || sym == XKB_KEY_underscore) {
			zoom(f, f->px - 1.0f);
			return 1;
		}
		if (sym == XKB_KEY_0 || sym == XKB_KEY_KP_0) {
			zoom(f, FONT_PX);
			return 1;
		}
	}
	if ((mods & FL_MOD_SHIFT) && !(mods & (FL_MOD_CTRL | FL_MOD_ALT)) &&
	    (sym == XKB_KEY_Page_Up || sym == XKB_KEY_Page_Down || sym == XKB_KEY_Home || sym == XKB_KEY_End)) {
		int page = tb->t->rows - 1;
		if (sym == XKB_KEY_Home)
			tb->view_off = tb->t->sb_len;
		else if (sym == XKB_KEY_End)
			tb->view_off = 0;
		else
			tb->view_off += sym == XKB_KEY_Page_Up ? page : -page;
		if (tb->view_off < 0)
			tb->view_off = 0;
		if (tb->view_off > tb->t->sb_len)
			tb->view_off = tb->t->sb_len;
		fl_win_redraw(w);
		return 1;
	}

	char buf[64];
	int n = term_key_encode(tb->t, sym, utf8, mods, pressed, buf, sizeof buf);
	if (n) {
		tab_write(tb, buf, (size_t)n);
		if (tb->view_off || tb->sel_on) {
			tb->view_off = 0;
			tb->sel_on = tb->sel_drag = 0;
			fl_win_redraw(w);
		}
	}
	return 1;
}

/* ---- the mouse ----------------------------------------------------------------------------------- */

static int top_off(const struct ft *f) { return f->ntabs > 1 ? TABBAR_H : 0; }

static void cell_at(struct ft *f, struct tab *tb, int mx, int my, int *col, int *row)
{
	fl_rect c = fl_win_content(f->win);
	int x = (mx - c.x - PADX) / f->cw, v = (my - c.y - top_off(f) - PADY) / f->ch;
	if (mx - c.x - PADX < 0)
		x = 0;
	if (my - c.y - top_off(f) - PADY < 0)
		v = 0;
	x = x < 0 ? 0 : x >= tb->t->cols ? tb->t->cols - 1 : x;
	v = v < 0 ? 0 : v >= tb->t->rows ? tb->t->rows - 1 : v;
	*col = x;
	*row = v;
}

static void cell_abs(struct ft *f, struct tab *tb, int mx, int my, int *col, int *abs_line)
{
	int v;
	cell_at(f, tb, mx, my, col, &v);
	*abs_line = tb->t->sb_len - tb->view_off + v;
}

/* A selection drag with the pointer above or below the text: scroll the scrollback, faster the further out. */
static void scroll_fire(void *ud)
{
	struct ft *f = ud;
	struct tab *tb = cur_tab(f);
	if (!tb || !tb->sel_drag) {
		fl_timer_arm(f->scroll_timer, 0, 0);
		f->autoscroll = 0;
		return;
	}
	fl_rect c = fl_win_content(f->win);
	int top = c.y + top_off(f), bottom = c.y + c.h;
	int dist = f->drag_y < top ? top - f->drag_y : f->drag_y > bottom ? f->drag_y - bottom : 0;
	if (!dist)
		return;
	int lines = 1 + dist / f->ch;
	if (lines > 40)
		lines = 40;
	tb->view_off += f->drag_y < top ? lines : -lines;
	if (tb->view_off < 0)
		tb->view_off = 0;
	if (tb->view_off > tb->t->sb_len)
		tb->view_off = tb->t->sb_len;
	int col, line;
	cell_abs(f, tb, f->drag_x, f->drag_y, &col, &line);
	tb->bx = col;
	tb->by = line;
	tb->sel_on = tb->bx != tb->ax || tb->by != tb->ay;
	fl_win_redraw(f->win);
}

static void autoscroll_check(struct ft *f, struct tab *tb)
{
	fl_rect c = fl_win_content(f->win);
	int out = f->drag_y < c.y + top_off(f) || f->drag_y > c.y + c.h;
	if (out && tb->sel_drag && !f->autoscroll) {
		f->autoscroll = 1;
		fl_timer_arm(f->scroll_timer, 80, 80);
	} else if ((!out || !tb->sel_drag) && f->autoscroll) {
		f->autoscroll = 0;
		fl_timer_arm(f->scroll_timer, 0, 0);
	}
}

static int is_word(uint32_t cp)
{
	return cp > ' ' && cp != '"' && cp != '\'' && cp != '(' && cp != ')' && cp != '<' && cp != '>' &&
	       cp != '|' && cp != ';' && cp != '`';
}

static int url_char(uint32_t cp)
{
	return cp > ' ' && cp != '"' && cp != '<' && cp != '>' && cp != '`' && cp != '{' && cp != '}' && cp != '|' &&
	       cp != '\\' && cp != '^' && cp < 0x7f;
}

/* The link under a cell: an OSC 8 one, else a plain http(s):// text. buf gets it; 1 when found. */
static int link_at(struct tab *tb, int col, int view_row, char *buf, size_t cap)
{
	const struct row *r = term_view_row(tb->t, tb->view_off, view_row);
	if (col >= r->cols)
		return 0;
	const char *u = term_link(tb->t, r->c[col].link);
	if (u && r->c[col].link) {
		snprintf(buf, cap, "%s", u);
		return 1;
	}
	if (!url_char(r->c[col].cp))
		return 0;
	int a = col, b = col;
	while (a > 0 && url_char(r->c[a - 1].cp))
		a--;
	while (b + 1 < r->cols && url_char(r->c[b + 1].cp))
		b++;
	char tmp[1024];
	size_t n = 0;
	for (int x = a; x <= b && n < sizeof tmp - 1; x++)
		tmp[n++] = (char)r->c[x].cp;
	tmp[n] = 0;
	const char *p = strstr(tmp, "https://");
	if (!p)
		p = strstr(tmp, "http://");
	if (!p || p - tmp > col - a)
		return 0;
	size_t l = strlen(p);
	while (l && strchr(".,;:!?)]}'", p[l - 1]))
		l--;
	if (l < 9 || (p - tmp) + (long)l <= col - a)
		return 0;
	snprintf(buf, cap, "%.*s", (int)l, p);
	return 1;
}

static void open_link(const char *url)
{
	/* only web and mail links: a link in program output must not start anything else */
	if (strncmp(url, "http://", 7) && strncmp(url, "https://", 8) && strncmp(url, "mailto:", 7))
		return;
	for (const char *p = url; *p; p++)
		if ((unsigned char)*p < 0x21)
			return;
	pid_t pid = fork();
	if (pid == 0) {
		setsid();
		int nul = open("/dev/null", O_RDWR);
		if (nul >= 0) {
			dup2(nul, 0);
			dup2(nul, 1);
			dup2(nul, 2);
		}
		signal(SIGCHLD, SIG_DFL);
		execlp("xdg-open", "xdg-open", url, (char *)NULL);
		execlp("freebws", "freebws", url, (char *)NULL);
		_exit(127);
	}
}

static void report(struct ft *f, struct tab *tb, int type, int button, int mods, int x, int y)
{
	char b[64];
	int n = term_mouse_report(tb->t, type, button, mods, x, y, b, sizeof b);
	if (n)
		tab_write(tb, b, (size_t)n);
}

static void scrollbar_set(struct ft *f, struct tab *tb, int my)
{
	fl_rect c = fl_win_content(f->win);
	int top = c.y + top_off(f), h = c.h - top_off(f);
	int frac = my - top;
	if (frac < 0)
		frac = 0;
	if (frac > h)
		frac = h;
	/* the top of the track is the oldest line */
	tb->view_off = tb->t->sb_len - (int)((long)tb->t->sb_len * frac / (h ? h : 1));
	if (tb->view_off < 0)
		tb->view_off = 0;
	if (tb->view_off > tb->t->sb_len)
		tb->view_off = tb->t->sb_len;
}

static int on_pointer(fl_win *w, int type, int x, int y, int button, void *ud)
{
	struct ft *f = ud;
	struct tab *tb = cur_tab(f);
	if (!tb)
		return 0;
	fl_rect c = fl_win_content(w);
	int mods = fl_app_mods(f->app);
	if (type == FL_PTR_DOWN)
		blink_reset(f);

	/* the tab bar */
	if (f->ntabs > 1 && type == FL_PTR_DOWN && fl_in(fl_r(c.x, c.y, c.w, TABBAR_H), x, y)) {
		int tw = (c.w - 30) / f->ntabs;
		if (tw > 220)
			tw = 220;
		if (x >= c.x + tw * f->ntabs && x < c.x + tw * f->ntabs + 30) {
			if (button == FL_BTN_L)
				tab_new(f, NULL);
			return 1;
		}
		int i = (x - c.x) / (tw ? tw : 1);
		if (i >= 0 && i < f->ntabs) {
			if (button == FL_BTN_M || (button == FL_BTN_L && x > c.x + tw * (i + 1) - 22))
				tab_close(f, i);
			else
				tab_switch(f, i);
		}
		return 1;
	}

	/* the scrollbar strip at the right edge */
	fl_rect strip = fl_r(c.x + c.w - 10, c.y + top_off(f), 10, c.h - top_off(f));
	if (type == FL_PTR_DOWN && button == FL_BTN_L && tb->t->sb_len > 0 && !tb->t->alt && fl_in(strip, x, y) &&
	    !tb->t->mouse) {
		f->sb_drag = 1;
		scrollbar_set(f, tb, y);
		fl_win_redraw(w);
		return 1;
	}
	if (f->sb_drag) {
		if (type == FL_PTR_MOVE) {
			scrollbar_set(f, tb, y);
			fl_win_redraw(w);
		} else if (type == FL_PTR_UP) {
			f->sb_drag = 0;
		}
		return 1;
	}

	int in_area = fl_in(c, x, y) && y >= c.y + top_off(f);
	int report_mouse = tb->t->mouse && !(mods & FL_MOD_SHIFT);

	if (type == FL_PTR_WHEEL) {
		if (!in_area)
			return 0;
		int steps = button < 0 ? -button : button;
		if (report_mouse) {
			int col, row;
			cell_at(f, tb, x, y, &col, &row);
			for (int i = 0; i < steps; i++)
				report(f, tb, 3, button < 0 ? 64 : 65, mods, col, row);
		} else if (tb->t->alt) {
			const char *k = tb->t->appcursor ? (button > 0 ? "\033OB" : "\033OA") : (button > 0 ? "\033[B" : "\033[A");
			for (int i = 0; i < 3 * steps; i++)
				tab_write(tb, k, 3);
		} else {
			tb->view_off -= button * 3;
			if (tb->view_off < 0)
				tb->view_off = 0;
			if (tb->view_off > tb->t->sb_len)
				tb->view_off = tb->t->sb_len;
		}
		fl_win_redraw(w);
		return 1;
	}

	if (report_mouse && (in_area || tb->held != 3)) {
		int col, row;
		cell_at(f, tb, x, y, &col, &row);
		if (type == FL_PTR_DOWN && in_area) {
			int b = button == FL_BTN_L ? 0 : button == FL_BTN_M ? 1 : button == FL_BTN_R ? 2 : -1;
			if (b < 0)
				return 0;
			tb->held = b;
			tb->last_cx = col;
			tb->last_cy = row;
			report(f, tb, 0, b, mods, col, row);
			return 1;
		}
		if (type == FL_PTR_UP && tb->held != 3) {
			report(f, tb, 1, tb->held, mods, col, row);
			tb->held = 3;
			return 1;
		}
		if (type == FL_PTR_MOVE) {
			if (col != tb->last_cx || row != tb->last_cy) {
				tb->last_cx = col;
				tb->last_cy = row;
				report(f, tb, 2, tb->held, mods, col, row);
			}
			return 1;
		}
		return in_area;
	}
	if (tb->held != 3 && type == FL_PTR_UP)
		tb->held = 3;

	if (type == FL_PTR_DOWN && in_area) {
		if (button == FL_BTN_M) {
			paste(tb);
			return 1;
		}
		if (button == FL_BTN_R) { /* right click: copy what is selected, else paste */
			if (tb->sel_on)
				copy_selection(tb);
			else
				paste(tb);
			fl_win_redraw(w);
			return 1;
		}
		if (button != FL_BTN_L)
			return 0;
		int col, line, vrow;
		cell_at(f, tb, x, y, &col, &vrow);
		cell_abs(f, tb, x, y, &col, &line);
		if (mods & FL_MOD_CTRL) { /* Ctrl+click opens a link */
			char url[1024];
			if (link_at(tb, col, vrow, url, sizeof url)) {
				open_link(url);
				return 1;
			}
		}
		int clicks = fl_win_ui(w)->clicks;
		if (clicks >= 3) { /* a whole line */
			tb->ax = 0;
			tb->bx = tb->t->cols - 1;
			tb->ay = tb->by = line;
			tb->sel_on = 1;
			tb->sel_drag = 0;
			copy_selection(tb);
		} else if (clicks == 2) { /* a word */
			const struct row *row = term_view_row(tb->t, tb->view_off, vrow);
			int a = col, b = col;
			while (a > 0 && a - 1 < row->cols && is_word(row->c[a - 1].cp))
				a--;
			while (b + 1 < row->cols && is_word(row->c[b + 1].cp))
				b++;
			tb->ax = a;
			tb->bx = b;
			tb->ay = tb->by = line;
			tb->sel_on = is_word(col < row->cols ? row->c[col].cp : 0);
			tb->sel_drag = 0;
			copy_selection(tb);
		} else {
			tb->ax = tb->bx = col;
			tb->ay = tb->by = line;
			tb->sel_on = 0;
			tb->sel_drag = 1;
		}
		fl_win_redraw(w);
		return 1;
	}
	if (type == FL_PTR_MOVE && tb->sel_drag) {
		int col, line;
		f->drag_x = x;
		f->drag_y = y;
		autoscroll_check(f, tb);
		cell_abs(f, tb, x, y, &col, &line);
		tb->bx = col;
		tb->by = line;
		tb->sel_on = tb->bx != tb->ax || tb->by != tb->ay;
		fl_win_redraw(w);
		return 1;
	}
	if (type == FL_PTR_UP && tb->sel_drag) {
		tb->sel_drag = 0;
		autoscroll_check(f, tb);
		copy_selection(tb); /* selecting copies, as middle click then pastes it */
		return 1;
	}
	return 0;
}

/* ---- drawing -------------------------------------------------------------------------------------- */

static int selected(const struct tab *tb, int line, int col)
{
	if (!tb->sel_on)
		return 0;
	int ax = tb->ax, ay = tb->ay, bx = tb->bx, by = tb->by;
	if (by < ay || (by == ay && bx < ax)) {
		int tx = ax, ty = ay;
		ax = bx, ay = by, bx = tx, by = ty;
	}
	if (line < ay || line > by)
		return 0;
	if (line == ay && col < ax)
		return 0;
	if (line == by && col > bx)
		return 0;
	return 1;
}

static void underline(fl_canvas *cv, int px, int y, int w, int style, fl_color c)
{
	if (style & A_UL_CURLY) {
		static const int ph[4] = {0, -1, 0, 1};
		for (int i = 0; i < w; i++)
			fl_fill_rect(cv, fl_r(px + i, y + ph[(i / 1) & 3], 1, 1), c);
	} else if (style & A_UL_DOUBLE) {
		fl_fill_rect(cv, fl_r(px, y - 2, w, 1), c);
		fl_fill_rect(cv, fl_r(px, y, w, 1), c);
	} else if (style & A_UL_DOTTED) {
		for (int i = 0; i < w; i += 2)
			fl_fill_rect(cv, fl_r(px + i, y, 1, 1), c);
	} else if (style & A_UL_DASHED) {
		for (int i = 0; i < w; i += 5)
			fl_fill_rect(cv, fl_r(px + i, y, 3 < w - i ? 3 : w - i, 1), c);
	} else {
		fl_fill_rect(cv, fl_r(px, y, w, 1), c);
	}
}

static void draw_tabbar(struct ft *f, fl_ui *ui, fl_rect c)
{
	fl_canvas *cv = &ui->cv;
	fl_fill_rect(cv, fl_r(c.x, c.y, c.w, TABBAR_H), FL_HEX(0x1d2125));
	int tw = (c.w - 30) / f->ntabs;
	if (tw > 220)
		tw = 220;
	for (int i = 0; i < f->ntabs; i++) {
		fl_rect r = fl_r(c.x + i * tw, c.y, tw, TABBAR_H);
		int on = i == f->cur;
		fl_fill_rect(cv, r, on ? BG_DEFAULT : FL_HEX(0x272c33));
		fl_fill_rect(cv, fl_r(r.x + tw - 1, r.y, 1, TABBAR_H), FL_HEX(0x3a4048));
		if (on)
			fl_fill_rect(cv, fl_r(r.x, r.y, tw - 1, 2), ACCENT);
		char fit[200];
		const char *name = f->tabs[i]->title[0] ? f->tabs[i]->title : "Terminal";
		fl_text_fit(ui->f_reg, name, tw - 40, fit, sizeof fit);
		fl_text_in(cv, ui->f_reg, fl_r(r.x, r.y + 1, tw - 24, TABBAR_H - 1), FL_LEFT, 10,
		           on ? FG_DEFAULT : FL_HEX(0x8a9199), fit);
		fl_text_in(cv, ui->f_reg, fl_r(r.x + tw - 22, r.y + 1, 18, TABBAR_H - 1), FL_CENTER, 0,
		           FL_HEX(0x8a9199), "\xc3\x97");
	}
	fl_text_in(cv, ui->f_reg, fl_r(c.x + tw * f->ntabs, c.y, 30, TABBAR_H), FL_CENTER, 0, FL_HEX(0x8a9199), "+");
}

/* boxdraw.c paints through this: alpha 255 is the foreground, less is mixed into the background */
struct bxctx { fl_canvas *cv; fl_color fg, bg; };

static void bx_fill_cb(void *ud, int x, int y, int w, int h, int alpha)
{
	struct bxctx *b = ud;
	fl_fill_rect(b->cv, fl_r(x, y, w, h), alpha >= 255 ? b->fg : fl_mix(b->bg, b->fg, alpha));
}

static int special_glyph(fl_canvas *cv, int px, int y, int cw, int ch, uint32_t cp, fl_color fg, fl_color bg)
{
	struct bxctx b = {cv, fg, bg};
	return boxdraw(cp, px, y, cw, ch, bx_fill_cb, &b);
}

static void draw(fl_ui *ui, void *ud)
{
	struct ft *f = ud;
	struct tab *tb = cur_tab(f);
	if (!tb)
		return;
	struct term *t = tb->t;
	fl_canvas *cv = &ui->cv;
	fl_rect c = fl_win_content(f->win);
	const fl_color dfg = t->reverse_screen ? BG_DEFAULT : FG_DEFAULT, dbg = t->reverse_screen ? FG_DEFAULT : BG_DEFAULT;
	fl_fill_rect(cv, c, dbg);
	if (f->ntabs > 1)
		draw_tabbar(f, ui, c);
	if (ui->mouse_in && fl_in(c, ui->mx, ui->my))
		ui->cursor = FL_CURSOR_IBEAM;
	int ox = c.x + PADX, oy = c.y + top_off(f) + PADY;
	int ty_off = (f->ch - f->fh) / 2;
	fl_rect saved_clip = cv->clip;
	fl_clip(cv, fl_r(c.x, c.y + top_off(f), c.w, c.h - top_off(f)));

	uint32_t qcps[1024];
	int qxs[1024];
	uint8_t hl[1024];

	for (int v = 0; v < t->rows; v++) {
		const struct row *r = term_view_row(t, tb->view_off, v);
		int y = oy + v * f->ch;
		int line = t->sb_len - tb->view_off + v;
		int cols = r->cols < t->cols ? r->cols : t->cols;
		int ncols = cols < 1024 ? cols : 1024;
		/* search matches on this line: 1 = a match, 2 = the current one */
		int any_hl = 0;
		if (f->find_on && f->qn) {
			memset(hl, 0, (size_t)ncols);
			int n = row_cps(r, ncols, qcps, qxs);
			for (int i = find_in(qcps, n, f->qcp, f->qn, 0); i >= 0; i = find_in(qcps, n, f->qcp, f->qn, i + 1)) {
				int xa = qxs[i], xb = qxs[i + f->qn - 1];
				int cur = f->m_ok && f->m_line == line && f->m_idx == xa;
				for (int x = xa; x <= xb + ((r->c[xb].attr & A_WIDE) ? 1 : 0) && x < ncols; x++)
					hl[x] = cur ? 2 : 1;
				any_hl = 1;
			}
		}
		/* backgrounds, in runs */
#define CELL_BG(k, x, out)                                                                                          \
	do {                                                                                                         \
		fl_color bg_ = (k)->bg ? (k)->bg : dbg, fg_ = (k)->fg ? (k)->fg : dfg;                               \
		if ((k)->attr & A_REVERSE)                                                                           \
			bg_ = fg_;                                                                                   \
		if (selected(tb, line, x))                                                                           \
			bg_ = SELECT_BG;                                                                             \
		if (any_hl && (x) < ncols && hl[x])                                                                  \
			bg_ = hl[x] == 2 ? FIND_CUR : FIND_BG;                                                       \
		(out) = bg_;                                                                                         \
	} while (0)
		for (int x = 0; x < cols;) {
			fl_color bg;
			CELL_BG(&r->c[x], x, bg);
			int run = x + 1;
			while (run < cols) {
				fl_color b2;
				CELL_BG(&r->c[run], run, b2);
				if (b2 != bg)
					break;
				run++;
			}
			if (bg != dbg)
				fl_fill_rect(cv, fl_r(ox + x * f->cw, y, (run - x) * f->cw, f->ch), bg);
			x = run;
		}
		/* glyphs */
		for (int x = 0; x < cols; x++) {
			const struct cell *k = &r->c[x];
			if (k->attr & A_CONT)
				continue;
			fl_color fg = k->fg ? k->fg : dfg, bg = k->bg ? k->bg : dbg;
			if (k->attr & A_REVERSE) {
				fl_color tmp = fg;
				fg = k->bg ? k->bg : dbg;
				bg = tmp;
			}
			if (selected(tb, line, x) && !(k->attr & A_REVERSE))
				bg = SELECT_BG;
			if (k->attr & A_DIM)
				fg = fl_mix(fg, bg, 110);
			int px = ox + x * f->cw;
			int cw2 = f->cw * (k->attr & A_WIDE ? 2 : 1);
			if (k->cp > ' ' && !(k->attr & A_HIDDEN) && special_glyph(cv, px, y, cw2, f->ch, k->cp, fg, bg)) {
				/* drawn from the cell size */
			} else if (k->cp > ' ' && !(k->attr & A_HIDDEN)) {
				fl_font *font = (k->attr & A_BOLD) ? ((k->attr & A_ITALIC) ? f->bolditalic : f->bold)
				                                    : (k->attr & A_ITALIC) ? f->italic : f->reg;
				if (!font)
					font = f->reg;
				fl_glyph(cv, font, px, y + ty_off, fg, k->cp);
				if (k->comb)
					fl_glyph(cv, font, px, y + ty_off, fg, k->comb);
			}
			if (k->attr & A_UL_ANY)
				underline(cv, px, y + f->ch - 4, cw2, k->attr, k->ul ? k->ul : fg);
			if (k->attr & A_STRIKE)
				fl_fill_rect(cv, fl_r(px, y + f->ch / 2, cw2, 1), fg);
			if (k->attr & A_OVERLINE)
				fl_fill_rect(cv, fl_r(px, y + 1, cw2, 1), fg);
		}
	}

	if (tb->view_off == 0 && t->cursor_visible && t->cy < t->rows) {
		int x = ox + t->cx * f->cw, y = oy + t->cy * f->ch;
		const struct cell *k = &t->scr[t->cy].c[t->cx < t->scr[t->cy].cols ? t->cx : 0];
		int w = f->cw * (k->attr & A_WIDE ? 2 : 1);
		int steady = t->cursor_shape == 2 || t->cursor_shape == 4 || t->cursor_shape == 6;
		if (f->focused || fl_app_ppm(f->app)) {
			int shape = t->cursor_shape;
			if (!f->blink_on && !steady) {
				/* the caret is in its off half-period */
			} else if (shape == 3 || shape == 4) {
				fl_fill_rect(cv, fl_r(x, y + f->ch - 3, w, 2), dfg);
			} else if (shape == 5 || shape == 6) {
				fl_fill_rect(cv, fl_r(x, y, 2, f->ch), dfg);
			} else {
				fl_fill_rect(cv, fl_r(x, y, w, f->ch), dfg);
				if (k->cp > ' ' && special_glyph(cv, x, y, w, f->ch, k->cp, dbg, dfg)) {
				} else if (k->cp > ' ')
					fl_glyph(cv, (k->attr & A_BOLD) ? f->bold : f->reg, x, y + ty_off, dbg, k->cp);
			}
		} else {
			fl_stroke_rect(cv, fl_r(x, y, w, f->ch), 1, dfg);
		}
	}

	if (t->sb_len > 0 && !t->alt) { /* where you are in the history */
		int h = c.h - top_off(f);
		int total = t->sb_len + t->rows;
		int bh = h * t->rows / total;
		if (bh < 20)
			bh = 20;
		int by = c.y + top_off(f) + (h - bh) * (t->sb_len - tb->view_off) / (t->sb_len ? t->sb_len : 1);
		int lit = tb->view_off > 0 || f->sb_drag;
		fl_fill_rect(cv, fl_r(c.x + c.w - (lit ? 6 : 4), by, lit ? 4 : 2, bh), lit ? FL_HEX(0x5a626c) : FL_HEX(0x2b3036));
	}

	if (f->find_on) {
		int bh = f->ch + 10;
		fl_rect bar = fl_r(c.x, c.y + c.h - bh, c.w, bh);
		fl_fill_rect(cv, bar, FL_HEX(0x272c33));
		fl_fill_rect(cv, fl_r(bar.x, bar.y, bar.w, 1), FL_HEX(0x3a4048));
		char line[600];
		snprintf(line, sizeof line, "Find: %s", f->q);
		int tw = fl_text_width(f->reg, line, -1);
		fl_text(cv, f->reg, c.x + PADX, bar.y + 5 + ty_off, FG_DEFAULT, line, -1);
		fl_fill_rect(cv, fl_r(c.x + PADX + tw + 1, bar.y + 5, 2, f->ch), ACCENT);
		const char *hint = f->qn == 0 ? "Enter: older   Shift+Enter: newer   Esc: close"
		                              : f->find_miss ? "no match" : "Enter: older   Shift+Enter: newer   Esc: close";
		int hw = fl_text_width(ui->f_reg, hint, -1);
		fl_text(cv, ui->f_reg, c.x + c.w - hw - PADX, bar.y + 5 + (f->ch - fl_font_height(ui->f_reg)) / 2,
		        f->find_miss ? FL_HEX(0xe06c6c) : FL_HEX(0x8a9199), hint, -1);
	}
	cv->clip = saved_clip;
}

static void closed(fl_win *w, void *ud)
{
	struct ft *f = ud;
	for (int i = 0; i < f->ntabs; i++)
		if (f->tabs[i]->pid > 0)
			kill(f->tabs[i]->pid, SIGHUP);
	fl_app_quit(f->app);
}

/* ---- main ----------------------------------------------------------------------------------------- */

int main(int argc, char **argv)
{
	char **cmd = NULL;
	for (int i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "-e") && i + 1 < argc) {
			cmd = &argv[i + 1];
			break;
		}
		fprintf(stderr, "usage: flterm [-e COMMAND [ARGS...]]\n");
		return !strcmp(argv[i], "-h") || !strcmp(argv[i], "--help") ? 0 : 2;
	}
	signal(SIGPIPE, SIG_IGN);
	signal(SIGCHLD, SIG_IGN); /* no zombies from closed tabs or the link launcher (shells get SIG_DFL back) */
	struct ft f = {0};
	f.app = fl_app_new(NULL, NULL);
	if (!f.app) {
		fprintf(stderr, "flterm: cannot connect to a Wayland compositor\n");
		return 1;
	}
	f.px = FONT_PX;
	load_fonts(&f);
	if (!f.reg || !f.bold || !f.italic) {
		fprintf(stderr, "flterm: no monospace font (is ibm-plex installed?)\n");
		return 1;
	}
	f.cmd = cmd;
	f.sync_timer = fl_timer_new(f.app, sync_fire, &f);
	f.blink_timer = fl_timer_new(f.app, blink_fire, &f);
	f.scroll_timer = fl_timer_new(f.app, scroll_fire, &f);
	f.blink_on = 1;

	int w = 2 + 2 * PADX + 80 * f.cw, h = 37 + 2 * PADY + 24 * f.ch;
	fl_win_opts o = {
		.title = "Terminal", .app_id = "flterm", .w = w, .h = h, .min_w = 200, .min_h = 120,
		.decorated = 1, .resizable = 1, .draw = draw, .close = closed, .key = on_key,
		.pointer = on_pointer, .resized = resized, .focus = focus_changed, .ud = &f,
	};
	f.win = fl_win_new(f.app, &o);
	if (!f.win)
		return 1;
	if (!tab_new(&f, cmd)) {
		fprintf(stderr, "flterm: cannot open a pty: %s\n", strerror(errno));
		return 1;
	}
	fl_app_watch_conf(f.app, NULL, NULL);
	fl_app_run(f.app);
	for (int i = 0; i < f.ntabs; i++) {
		if (f.tabs[i]->pid > 0) {
			kill(f.tabs[i]->pid, SIGHUP);
			waitpid(f.tabs[i]->pid, NULL, WNOHANG);
		}
		term_free(f.tabs[i]->t);
		free(f.tabs[i]);
	}
	fl_app_free(f.app);
	return 0;
}
