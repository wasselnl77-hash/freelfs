/* preview.c -- the taskbar hover popup
 *
 * Resting the pointer on a window's entry in the panel shows a flat popup above it (fl_shell set_preview, a
 * surface of its own: it takes the pointer but never the keyboard focus): one row per window of that program
 * (a live picture from thumb.c, the title, a small x that closes that window), and under the rows a media strip
 * (previous, play/pause, next, the track) when the program is on D-Bus as org.mpris.MediaPlayer2.*.
 * A click on a row raises that window. The pictures and the player state are read when it opens and once a
 * second while it is shown; it goes 200 ms after the pointer leaves the entry and the popup.
 * MPRIS: a private session bus connection, blocking calls with a 150 ms timeout; no bus, no media strip.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <dbus/dbus.h>
#include <flui.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <xkbcommon/xkbcommon-keysyms.h>

#include "flpanel.h"
#include "icons.h"

#define MAX_ROWS 5	/* cards side by side, as many as fit the screen */
#define PAD 6		/* around the cards and between them */
#define CARD_IN 184	/* the picture's largest width; a card is 200 wide with its 8 px padding */
#define THUMB_MAXH 112
#define TITLE_H 22
#define MEDIA_H 34
#define SHOW_MS 400
#define TICK_MS 150
#define GONE_TICKS 2	/* 300 ms after the pointer left the entry and the card */

enum { PV_WINS, PV_APP };
enum { ID_ROW = 1, ID_CLOSE = 10, ID_PREV = 20 };

struct row {
	uint32_t id;
	char title[128];
	uint32_t *px;
	int w, h;
};

struct media {
	int present;
	char bus[96], status[16], title[128], artist[96];
};

static struct {
	struct panel *p;
	fl_win *w;
	fl_timer *tm;
	uint32_t hov;		/* the window under the pointer now, 0: none */
	uint32_t cur;		/* the window the popup was opened for */
	char app[64];
	int cx, shown, show_wait, ticks, gone, demo;
	int suppress;		/* a right-click menu was opened on this entry: no popup until the pointer has left it */
	int mode;		/* PV_WINS: the windows of a program; PV_APP: name and description of a pinned program that is not running */
	int hov_app, app_idx;	/* the pinned program under the pointer (index into apps), -1 none; the one the tooltip is for */
	char tip_name[64], tip_line[6][120];
	int tip_n, tip_w;
	fl_font *f_name;
	struct row rows[MAX_ROWS];
	int nrows, more;	/* more: windows of the program that did not fit (the "+N" card) */
	struct media med;
	DBusConnection *bus;
	long bus_try;
} V;

/* ---- MPRIS ------------------------------------------------------------------------------------------ */

static DBusConnection *bus_get(void)
{
	if (V.bus)
		return V.bus;
	long now = (long)time(NULL);
	if (now - V.bus_try < 10)
		return NULL;
	V.bus_try = now;
	DBusError e;
	dbus_error_init(&e);
	V.bus = dbus_bus_get_private(DBUS_BUS_SESSION, &e);
	if (!V.bus) {
		dbus_error_free(&e);
		return NULL;
	}
	dbus_connection_set_exit_on_disconnect(V.bus, FALSE);
	return V.bus;
}

static DBusMessage *call(DBusConnection *c, DBusMessage *m)
{
	if (!m)
		return NULL;
	DBusError e;
	dbus_error_init(&e);
	DBusMessage *r = dbus_connection_send_with_reply_and_block(c, m, 150, &e);
	dbus_message_unref(m);
	if (!r)
		dbus_error_free(&e);
	return r;
}

/* Properties.Get(bus, iface, prop) -> the reply; the variant iterator is positioned in *v */
static DBusMessage *prop_get(DBusConnection *c, const char *bus, const char *iface, const char *prop, DBusMessageIter *v)
{
	DBusMessage *m = dbus_message_new_method_call(bus, "/org/mpris/MediaPlayer2", "org.freedesktop.DBus.Properties", "Get");
	if (!m)
		return NULL;
	dbus_message_append_args(m, DBUS_TYPE_STRING, &iface, DBUS_TYPE_STRING, &prop, DBUS_TYPE_INVALID);
	DBusMessage *r = call(c, m);
	if (!r)
		return NULL;
	DBusMessageIter it;
	if (!dbus_message_iter_init(r, &it) || dbus_message_iter_get_arg_type(&it) != DBUS_TYPE_VARIANT) {
		dbus_message_unref(r);
		return NULL;
	}
	dbus_message_iter_recurse(&it, v);
	return r;
}

static void lower(char *d, const char *s, size_t n)
{
	size_t i = 0;
	for (; s[i] && i + 1 < n; i++)
		d[i] = (char)((s[i] >= 'A' && s[i] <= 'Z') ? s[i] + 32 : s[i]);
	d[i] = 0;
}

/* does this MPRIS bus name belong to the program app_id? DesktopEntry first, then the name's tail */
static int bus_matches(DBusConnection *c, const char *bus, const char *app)
{
	char a[64];
	lower(a, app, sizeof a);
	DBusMessageIter v;
	DBusMessage *r = prop_get(c, bus, "org.mpris.MediaPlayer2", "DesktopEntry", &v);
	if (r) {
		const char *de = "";
		if (dbus_message_iter_get_arg_type(&v) == DBUS_TYPE_STRING)
			dbus_message_iter_get_basic(&v, &de);
		char d[128];
		lower(d, de, sizeof d);
		char *dot = strrchr(d, '.');
		int hit = d[0] && (!strcmp(d, a) || (dot && !strcmp(dot + 1, a)));
		dbus_message_unref(r);
		if (hit)
			return 1;
	}
	const char *tail = bus + strlen("org.mpris.MediaPlayer2.");
	char t[96];
	lower(t, tail, sizeof t);
	size_t n = strlen(a);
	return n && !strncmp(t, a, n) && (t[n] == 0 || t[n] == '.' || t[n] == '-');
}

static void media_read(const char *app)
{
	struct media *m = &V.med;
	DBusConnection *c = bus_get();
	if (!c) {
		m->present = 0;
		return;
	}
	if (m->present) {	/* the same player: only its state */
		char keep[96];
		snprintf(keep, sizeof keep, "%s", m->bus);
		memset(m, 0, sizeof *m);
		snprintf(m->bus, sizeof m->bus, "%s", keep);
		m->present = 1;
	} else {
		memset(m, 0, sizeof *m);
		DBusMessage *q = dbus_message_new_method_call("org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus", "ListNames");
		DBusMessage *r = call(c, q);
		if (!r)
			return;
		DBusMessageIter it, arr;
		if (dbus_message_iter_init(r, &it) && dbus_message_iter_get_arg_type(&it) == DBUS_TYPE_ARRAY) {
			dbus_message_iter_recurse(&it, &arr);
			while (dbus_message_iter_get_arg_type(&arr) == DBUS_TYPE_STRING) {
				const char *nm;
				dbus_message_iter_get_basic(&arr, &nm);
				if (!strncmp(nm, "org.mpris.MediaPlayer2.", 23) && bus_matches(c, nm, app)) {
					snprintf(m->bus, sizeof m->bus, "%s", nm);
					m->present = 1;
					break;
				}
				dbus_message_iter_next(&arr);
			}
		}
		dbus_message_unref(r);
		if (!m->present)
			return;
	}
	DBusMessageIter v;
	DBusMessage *r = prop_get(c, m->bus, "org.mpris.MediaPlayer2.Player", "PlaybackStatus", &v);
	if (!r) {	/* the player went */
		m->present = 0;
		return;
	}
	const char *st = "";
	if (dbus_message_iter_get_arg_type(&v) == DBUS_TYPE_STRING)
		dbus_message_iter_get_basic(&v, &st);
	snprintf(m->status, sizeof m->status, "%s", st);
	dbus_message_unref(r);
	r = prop_get(c, m->bus, "org.mpris.MediaPlayer2.Player", "Metadata", &v);
	if (!r)
		return;
	if (dbus_message_iter_get_arg_type(&v) == DBUS_TYPE_ARRAY) {
		DBusMessageIter d;
		dbus_message_iter_recurse(&v, &d);
		while (dbus_message_iter_get_arg_type(&d) == DBUS_TYPE_DICT_ENTRY) {
			DBusMessageIter e, val;
			dbus_message_iter_recurse(&d, &e);
			const char *key = "";
			dbus_message_iter_get_basic(&e, &key);
			dbus_message_iter_next(&e);
			dbus_message_iter_recurse(&e, &val);
			if (!strcmp(key, "xesam:title") && dbus_message_iter_get_arg_type(&val) == DBUS_TYPE_STRING) {
				const char *s;
				dbus_message_iter_get_basic(&val, &s);
				snprintf(m->title, sizeof m->title, "%s", s);
			} else if (!strcmp(key, "xesam:artist")) {
				if (dbus_message_iter_get_arg_type(&val) == DBUS_TYPE_ARRAY) {
					DBusMessageIter ar;
					dbus_message_iter_recurse(&val, &ar);
					if (dbus_message_iter_get_arg_type(&ar) == DBUS_TYPE_STRING) {
						const char *s;
						dbus_message_iter_get_basic(&ar, &s);
						snprintf(m->artist, sizeof m->artist, "%s", s);
					}
				} else if (dbus_message_iter_get_arg_type(&val) == DBUS_TYPE_STRING) {
					const char *s;
					dbus_message_iter_get_basic(&val, &s);
					snprintf(m->artist, sizeof m->artist, "%s", s);
				}
			}
			dbus_message_iter_next(&d);
		}
	}
	dbus_message_unref(r);
}

/* is any MPRIS player on the session bus Playing? (idle sleep waits for it; battery.c writes the answer for flcomp) */
int preview_media_playing(void)
{
	DBusConnection *c = V.demo ? NULL : bus_get();
	if (!c)
		return 0;
	DBusMessage *q = dbus_message_new_method_call("org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus", "ListNames");
	DBusMessage *r = call(c, q);
	if (!r)
		return 0;
	int playing = 0;
	DBusMessageIter it, arr;
	if (dbus_message_iter_init(r, &it) && dbus_message_iter_get_arg_type(&it) == DBUS_TYPE_ARRAY) {
		dbus_message_iter_recurse(&it, &arr);
		while (!playing && dbus_message_iter_get_arg_type(&arr) == DBUS_TYPE_STRING) {
			const char *nm;
			dbus_message_iter_get_basic(&arr, &nm);
			if (!strncmp(nm, "org.mpris.MediaPlayer2.", 23)) {
				DBusMessageIter v;
				DBusMessage *pr = prop_get(c, nm, "org.mpris.MediaPlayer2.Player", "PlaybackStatus", &v);
				if (pr) {
					const char *st = "";
					if (dbus_message_iter_get_arg_type(&v) == DBUS_TYPE_STRING)
						dbus_message_iter_get_basic(&v, &st);
					playing = !strcmp(st, "Playing");
					dbus_message_unref(pr);
				}
			}
			dbus_message_iter_next(&arr);
		}
	}
	dbus_message_unref(r);
	return playing;
}

static void media_cmd(const char *method)
{
	DBusConnection *c = V.bus;
	if (V.demo || !c || !V.med.present)
		return;
	DBusMessage *m = dbus_message_new_method_call(V.med.bus, "/org/mpris/MediaPlayer2", "org.mpris.MediaPlayer2.Player", method);
	if (!m)
		return;
	dbus_connection_send(c, m, NULL);
	dbus_message_unref(m);
	dbus_connection_flush(c);
}

/* ---- the rows ------------------------------------------------------------------------------------------ */

static void rows_free(void)
{
	for (int i = 0; i < V.nrows; i++)
		free(V.rows[i].px);
	memset(V.rows, 0, sizeof V.rows);
	V.nrows = 0;
}

/* the windows of V.app, now; keeps the pictures of the rows that stay */
static void rows_build(void)
{
	struct panel *p = V.p;
	struct row old[MAX_ROWS];
	int nold = V.nrows;
	memcpy(old, V.rows, sizeof old);
	memset(V.rows, 0, sizeof V.rows);
	V.nrows = 0;
	int room = p->out_w - 4 * PAD - 56, used = 0, total = 0;
	for (int i = 0; i < p->nwins; i++)
		total += !strcmp(p->wins[i].app_id, V.app);
	for (int i = 0; i < p->nwins && V.nrows < MAX_ROWS; i++) {
		struct win *w = &p->wins[i];
		if (strcmp(w->app_id, V.app))
			continue;
		if (used + 200 + PAD > room && V.nrows)
			break;
		used += 200 + PAD;
		struct row *r = &V.rows[V.nrows++];
		r->id = w->id;
		snprintf(r->title, sizeof r->title, "%s", w->title[0] ? w->title : w->app_id);
		for (int k = 0; k < nold; k++)
			if (old[k].id == w->id) {
				r->px = old[k].px;
				r->w = old[k].w;
				r->h = old[k].h;
				old[k].px = NULL;
			}
	}
	for (int k = 0; k < nold; k++)
		free(old[k].px);
	V.more = total > V.nrows ? total - V.nrows : 0;
}

static void pictures_read(void)
{
	if (V.demo)
		return;
	for (int i = 0; i < V.nrows; i++) {
		uint32_t *px;
		int w, h;
		if (thumb_capture(V.rows[i].id, CARD_IN, THUMB_MAXH, &px, &w, &h) == 0) {
			free(V.rows[i].px);
			V.rows[i].px = px;
			V.rows[i].w = w;
			V.rows[i].h = h;
		} else {	/* minimised or gone: drop the old picture, the icon shows */
			free(V.rows[i].px);
			V.rows[i].px = NULL;
		}
	}
}

/* a card is as wide as its picture (at least 150) plus 8 px each side; its height is the title row, the picture, the media row */
static void card_size(const struct row *r, int *w, int *h)
{
	int tw = r->px ? r->w : CARD_IN, th = r->px ? r->h : 104;
	*w = tw + 16 < 150 ? 150 : tw + 16;
	*h = 8 + TITLE_H + 4 + th + 8 + (V.med.present ? MEDIA_H : 0);
}

static void popup_size(int *w, int *h)
{
	if (V.mode == PV_APP) {
		*w = V.tip_w + 2 * PAD + 20;
		*h = 2 * PAD + 10 + 20 + (V.tip_n ? 4 + 17 * V.tip_n : 0) + 10;
		return;
	}
	int tw = PAD, th = 0;
	for (int i = 0; i < V.nrows; i++) {
		int cw, ch;
		card_size(&V.rows[i], &cw, &ch);
		tw += cw + PAD;
		if (ch > th)
			th = ch;
	}
	if (V.more)
		tw += 56 + PAD;
	*w = tw;
	*h = th + 2 * PAD;
}

static void layout_and_show(void)
{
	struct panel *p = V.p;
	if (!V.w)
		return;
	int pw, h;
	popup_size(&pw, &h);
	fl_win_resize(V.w, pw, h);
	if (p->shell && p->shell_ver >= 10)
		fl_shell_set_preview(p->shell, fl_win_surface(V.w), V.cx);
	if (!V.shown) {
		V.shown = 1;
		fl_win_map(V.w);
		fl_win_redraw(p->pw);	/* the plain tooltip goes */
	}
	fl_win_redraw(V.w);
}

static void hide(void)
{
	if (!V.shown)
		return;
	V.shown = 0;
	V.cur = 0;
	V.mode = PV_WINS;
	fl_timer_arm(V.tm, 0, 0);
	if (V.w)
		panel_hide(V.w);
	rows_free();
	if (V.p && V.p->pw)
		fl_win_redraw(V.p->pw);
}

void preview_close(struct panel *p)
{
	(void)p;
	V.suppress = 1;	/* a click or a menu: it stays away until the pointer has left the entry */
	V.show_wait = 0;
	V.hov = 0;
	V.hov_app = -1;
	if (V.tm && !V.shown)
		fl_timer_arm(V.tm, 0, 0);
	hide();
}

static void open_for(uint32_t id)
{
	struct panel *p = V.p;
	struct win *hw = NULL;
	for (int i = 0; i < p->nwins; i++)
		if (p->wins[i].id == id)
			hw = &p->wins[i];
	if (!hw)
		return;
	V.mode = PV_WINS;
	if (strcmp(V.app, hw->app_id)) {
		rows_free();
		V.med.present = 0;
	}
	snprintf(V.app, sizeof V.app, "%s", hw->app_id);
	V.cur = id;
	rows_build();
	pictures_read();
	if (!V.demo)
		media_read(V.app);
	layout_and_show();
	fl_timer_arm(V.tm, TICK_MS, TICK_MS);
	V.ticks = 0;
	V.gone = 0;
}

/* the program's name and what it does, wrapped to about 260 px */
static void open_app(int idx)
{
	struct panel *p = V.p;
	if (idx < 0 || idx >= p->napps)
		return;
	const struct entry *e = &p->apps[idx];
	rows_free();
	V.med.present = 0;
	V.mode = PV_APP;
	V.app_idx = idx;
	V.cur = 0;
	snprintf(V.tip_name, sizeof V.tip_name, "%s", e->name);
	V.tip_n = 0;
	V.tip_w = fl_text_width(V.f_name, V.tip_name, -1);
	char buf[96];
	snprintf(buf, sizeof buf, "%s", e->what);
	char line[120] = "";
	for (char *save = NULL, *t = strtok_r(buf, " ", &save); t && V.tip_n < 6; t = strtok_r(NULL, " ", &save)) {
		char trial[240];
		snprintf(trial, sizeof trial, "%s%s%s", line, line[0] ? " " : "", t);
		if (line[0] && fl_text_width(p->f_what, trial, -1) > 260) {
			snprintf(V.tip_line[V.tip_n++], sizeof V.tip_line[0], "%s", line);
			snprintf(line, sizeof line, "%s", t);
		} else {
			snprintf(line, sizeof line, "%s", trial);
		}
	}
	if (line[0] && V.tip_n < 6)
		snprintf(V.tip_line[V.tip_n++], sizeof V.tip_line[0], "%s", line);
	for (int i = 0; i < V.tip_n; i++) {
		int w = fl_text_width(p->f_what, V.tip_line[i], -1);
		if (w > V.tip_w)
			V.tip_w = w;
	}
	if (V.tip_w < 100)
		V.tip_w = 100;
	layout_and_show();
	fl_timer_arm(V.tm, TICK_MS, TICK_MS);
	V.ticks = 0;
	V.gone = 0;
}

static void tick(void *ud)
{
	struct panel *p = V.p;
	int in = V.w && fl_win_ui(V.w)->mouse_in;
	if (!V.shown) {
		if (ctx_is_open()) {
			V.show_wait = 0;
			V.suppress = 1;
		}
		else if (V.show_wait && V.hov)
			open_for(V.hov);
		else if (V.show_wait && V.hov_app >= 0)
			open_app(V.hov_app);
		V.show_wait = 0;
		if (!V.shown)
			fl_timer_arm(V.tm, 0, 0);
		return;
	}
	if (!V.hov && V.hov_app < 0 && !in) {	/* the pointer left both: after 300 ms */
		if (++V.gone >= GONE_TICKS)
			hide();
		return;
	}
	V.gone = 0;
	if (p->locked || p->menu_open || ctx_is_open()) {
		V.suppress = 1;
		hide();
		return;
	}
	if (V.mode == PV_WINS && ++V.ticks * TICK_MS >= 1000) {	/* once a second: new pictures, the player */
		V.ticks = 0;
		rows_build();
		if (!V.nrows) {
			hide();
			return;
		}
		pictures_read();
		media_read(V.app);
		layout_and_show();
	}
}

void preview_hover_app(struct panel *p, int idx, int cx)
{
	if (!V.tm || p->demo || p->shell_ver < 10)
		return;
	V.hov_app = idx;
	if (idx < 0 && !V.hov)
		V.suppress = 0;
	if (idx < 0 || V.hov || V.suppress)
		return;
	V.cx = cx;
	if (V.shown) {
		if (V.mode != PV_APP || V.app_idx != idx)
			open_app(idx);
		return;
	}
	if (!V.show_wait) {
		V.show_wait = 1;
		fl_timer_arm(V.tm, SHOW_MS, TICK_MS);
	}
}

void preview_hover(struct panel *p, uint32_t id, int cx)
{
	if (!V.tm || p->demo)
		return;
	if (p->shell_ver < 10)
		return;
	V.hov = id;
	if (!id) {
		if (V.hov_app < 0)
			V.suppress = 0;
		return;	/* the tick timer sees that nobody is there and hides it */
	}
	if (V.suppress)
		return;
	V.cx = cx;
	if (V.shown) {
		struct win *hw = NULL;
		for (int i = 0; i < p->nwins; i++)
			if (p->wins[i].id == id)
				hw = &p->wins[i];
		if (hw && (V.mode != PV_WINS || strcmp(hw->app_id, V.app))) {	/* another program's entry: switch at once */
			open_for(id);
		} else if (hw && V.cx != cx) {
			layout_and_show();
		}
		return;
	}
	if (!V.show_wait) {
		V.show_wait = 1;
		fl_timer_arm(V.tm, SHOW_MS, TICK_MS);
	}
}

/* ---- drawing -------------------------------------------------------------------------------------------- */

static void draw_x(fl_canvas *cv, fl_rect r, fl_color c)
{
	fl_icon_draw(cv, FL_ICON_CLOSE, r.x + (r.w - 12) / 2, r.y + (r.h - 12) / 2, 12, c);
}

static void draw_tri(fl_canvas *cv, int x, int y, int s, int right, fl_color c)
{
	fl_path *pth = fl_path_new();
	if (!pth)
		return;
	if (right) {
		fl_path_move(pth, (float)x, (float)y);
		fl_path_line(pth, (float)x, (float)(y + s));
		fl_path_line(pth, (float)(x + s * 0.9f), (float)y + s / 2.0f);
	} else {
		fl_path_move(pth, (float)(x + s), (float)y);
		fl_path_line(pth, (float)(x + s), (float)(y + s));
		fl_path_line(pth, (float)(x + s * 0.1f), (float)y + s / 2.0f);
	}
	fl_path_close(pth);
	fl_path_fill(cv, pth, c);
	fl_path_free(pth);
}

static void pv_draw(fl_ui *ui, void *ud)
{
	struct panel *p = V.p;
	fl_canvas *cv = &ui->cv;
	int W, H;
	popup_size(&W, &H);
	fl_fill_rect(cv, fl_r(0, 0, W, H), fl_th.panel);
	fl_stroke_rect(cv, fl_r(0, 0, W, H), 1, fl_th.line);
	if (V.mode == PV_APP) {	/* a pinned program that is not running: its name, and what it does */
		fl_rect card = fl_r(PAD, PAD, W - 2 * PAD, H - 2 * PAD);
		fl_fill_rect(cv, card, fl_th.raised);
		fl_stroke_rect(cv, card, 1, fl_th.line);
		fl_text_in(cv, V.f_name, fl_r(card.x + 10, card.y + 10, card.w - 20, 20), FL_LEFT, 0, fl_th.text, V.tip_name);
		for (int i = 0; i < V.tip_n; i++)
			fl_text_in(cv, p->f_what, fl_r(card.x + 10, card.y + 10 + 20 + 4 + 17 * i, card.w - 20, 17), FL_LEFT, 0, fl_th.dim,
				   V.tip_line[i]);
		return;
	}
	int x = PAD;
	for (int i = 0; i < V.nrows; i++) {
		struct row *r = &V.rows[i];
		int cw, ch;
		card_size(r, &cw, &ch);
		fl_rect card = fl_r(x, PAD, cw, ch);
		struct win *w = NULL;
		for (int k = 0; k < p->nwins; k++)
			if (p->wins[k].id == r->id)
				w = &p->wins[k];
		int focused = w && w->focused && !w->minimized;
		int tw = r->px ? r->w : CARD_IN, th = r->px ? r->h : 104;
		fl_rect xr = fl_r(card.x + cw - 8 - 20, card.y + 7, 20, 20);
		fl_rect tb = fl_r(card.x + (cw - tw) / 2, card.y + 8 + TITLE_H + 4, tw, th);
		/* the x and the media buttons first: a widget met first takes the press, and the card is behind them */
		int xres = fl_widget(ui, ID_CLOSE + (uint32_t)i, xr, 0);
		int bres[3] = { 0, 0, 0 };
		fl_rect mb[3];
		if (V.med.present)
			for (int k = 0; k < 3; k++) {
				mb[k] = fl_r(card.x + (cw - 3 * 34) / 2 + k * 34, tb.y + th + 8 + 2, 34, 26);
				bres[k] = fl_widget(ui, ID_PREV + (uint32_t)(i * 3 + k), mb[k], FL_FOCUSABLE);
			}
		int res = fl_widget(ui, ID_ROW + (uint32_t)i, card, FL_FOCUSABLE);
		fl_fill_rect(cv, card, (res & (FL_HOVER | FL_DOWN)) ? fl_mix(fl_th.raised, fl_th.text, 14) : fl_th.raised);
		fl_stroke_rect(cv, card, 1, (res & FL_FOCUS) ? fl_th.accent : fl_th.line);
		if (focused)
			fl_fill_rect(cv, fl_r(card.x, card.y, cw, 2), fl_th.accent);
		/* title row: the program's icon, the title, the x */
		if (!icon_draw_app(cv, w ? w->app_id : V.app, card.x + 8, card.y + 7, 20))
			fl_icon_draw(cv, fl_icon_for_app(V.app), card.x + 8, card.y + 7, 20, fl_th.dim);
		char fit[200];
		int room = cw - 8 - 20 - 6 - 28;
		fl_text_fit(ui->f_med, r->title, room, fit, sizeof fit);
		fl_text_in(cv, ui->f_med, fl_r(card.x + 8 + 20 + 6, card.y + 6, room, TITLE_H), FL_LEFT, 0, focused ? fl_th.text : fl_th.dim, fit);
		if (xres & (FL_HOVER | FL_DOWN))
			fl_fill_rect(cv, xr, fl_th.err);
		draw_x(cv, xr, (xres & FL_HOVER) ? 0xffffffffu : fl_th.dim);
		/* the picture, no bars around it: the card is as wide as the picture */
		if (r->px) {
			for (int y = 0; y < r->h; y++)
				memcpy(cv->px + (size_t)(tb.y + y) * cv->stride + tb.x, r->px + (size_t)y * r->w, (size_t)r->w * 4);
		} else {
			fl_fill_rect(cv, tb, fl_th.bg);
			if (!icon_draw_app(cv, w ? w->app_id : V.app, tb.x + (tw - 32) / 2, tb.y + (th - 32) / 2, 32))
				fl_icon_draw(cv, fl_icon_for_app(V.app), tb.x + (tw - 32) / 2, tb.y + (th - 32) / 2, 32, fl_th.dim);
			if (w && w->minimized)
				fl_text_in(cv, ui->f_reg, fl_r(tb.x, tb.y + th - 24, tw, 20), FL_CENTER, 0, fl_th.dim, _("Minimized"));
		}
		fl_stroke_rect(cv, tb, 1, fl_th.line);
		/* media buttons: previous, play / pause, next (only when the program is a media player) */
		int playing = !strcmp(V.med.status, "Playing");
		if (V.med.present) {
			static const char *const cmd[3] = { "Previous", "PlayPause", "Next" };
			static const int kind[3] = { 0, 1, 2 };
			for (int k = 0; k < 3; k++) {
				fl_rect b = mb[k];
				if (bres[k] & (FL_HOVER | FL_DOWN))
					fl_fill_rect(cv, b, fl_th.panel);
				if (bres[k] & FL_FOCUS)
					fl_stroke_rect(cv, b, 1, fl_th.accent);
				fl_color c = (bres[k] & FL_HOVER) ? fl_th.text : fl_th.dim;
				int cx = b.x + b.w / 2, cy = b.y + b.h / 2;
				if (kind[k] == 1) {
					if (playing) {
						fl_fill_rect(cv, fl_r(cx - 5, cy - 6, 3, 12), c);
						fl_fill_rect(cv, fl_r(cx + 2, cy - 6, 3, 12), c);
					} else
						draw_tri(cv, cx - 4, cy - 7, 14, 1, c);
				} else if (kind[k] == 2) {
					draw_tri(cv, cx - 6, cy - 5, 10, 1, c);
					fl_fill_rect(cv, fl_r(cx + 5, cy - 5, 2, 10), c);
				} else {
					draw_tri(cv, cx - 4, cy - 5, 10, 0, c);
					fl_fill_rect(cv, fl_r(cx - 7, cy - 5, 2, 10), c);
				}
				if (bres[k] & FL_CLICK) {
					media_cmd(cmd[k]);
					if (k == 1) {
						snprintf(V.med.status, sizeof V.med.status, "%s", playing ? "Paused" : "Playing");
					}
				}
			}
		}
		if (xres & FL_CLICK) {
			if (p->shell)
				fl_shell_close(p->shell, r->id);
		} else if ((res & FL_CLICK) && !(bres[0] | bres[1] | bres[2])) {
			if (p->shell)
				fl_shell_activate(p->shell, r->id);
			hide();
			return;
		}
		x += cw + PAD;
	}
	if (V.more) {	/* "+N": the windows that did not fit; a click shows them all (the workspace overview) */
		int cw, ch, th = 0;
		for (int i = 0; i < V.nrows; i++) {
			card_size(&V.rows[i], &cw, &ch);
			if (ch > th)
				th = ch;
		}
		fl_rect mr = fl_r(x, PAD, 56, th);
		int res = fl_widget(ui, ID_ROW + 9, mr, FL_FOCUSABLE);
		fl_fill_rect(cv, mr, (res & (FL_HOVER | FL_DOWN)) ? fl_mix(fl_th.raised, fl_th.text, 14) : fl_th.raised);
		fl_stroke_rect(cv, mr, 1, (res & FL_FOCUS) ? fl_th.accent : fl_th.line);
		char more[16];
		snprintf(more, sizeof more, "+%d", V.more);
		fl_text_in(cv, ui->f_semi, mr, FL_CENTER, 0, fl_th.text, more);
		if (res & FL_CLICK) {
			if (p->shell && p->shell_ver >= 5)
				fl_shell_toggle_overview(p->shell);
			hide();
			return;
		}
	}
	if (ui->key == XKB_KEY_Escape) {
		ui->key = 0;
		hide();
	}
}

void preview_init(struct panel *p)
{
	V.p = p;
	fl_win_opts o = { .title = "previews", .app_id = "flpanel-preview", .w = 220, .h = 140, .raw = 1, .draw = pv_draw, .ud = NULL };
	V.w = fl_win_new(p->app, &o);
	V.tm = fl_timer_new(p->app, tick, NULL);
	V.f_name = fl_font_ui(500, 13);
	V.hov_app = -1;
}

/* a synthetic picture for the screenshots: a window with a title bar and some lines */
static uint32_t *demo_pic(int w, int h, uint32_t tint)
{
	uint32_t *px = malloc((size_t)w * h * 4);
	if (!px)
		return NULL;
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++)
			px[(size_t)y * w + x] = y < 10 ? 0xff343a43u : (y % 14 < 3 && x > 8 && x < w - 20 - (y * 7) % 60) ? tint : 0xff272c33u;
	return px;
}

void preview_demo(struct panel *p, int nwin, int media, int cx)
{
	V.p = p;
	V.demo = 1;
	snprintf(V.app, sizeof V.app, "%s", media ? "flmusic" : "flterm");
	V.cx = cx;
	static const char *const t[] = { "Music - Nightcall", "Music - Library", "Music - Playlists", "Music - Settings" };
	static const char *const tt[] = { "Terminal", "tester@freelfs: ~/src", "Terminal - htop" };
	for (int i = 0; i < nwin && i < MAX_ROWS; i++) {
		struct row *r = &V.rows[V.nrows++];
		r->id = (uint32_t)(i + 1);
		snprintf(r->title, sizeof r->title, "%s", media ? t[i % 4] : tt[i % 3]);
		r->w = CARD_IN;
		r->h = i == 1 ? 96 : 115 > THUMB_MAXH ? THUMB_MAXH : 115;
		r->px = demo_pic(r->w, r->h, i ? 0xff3f9b63u : 0xff8a9199u);
	}
	if (media) {
		V.med.present = 1;
		snprintf(V.med.status, sizeof V.med.status, "Playing");
		snprintf(V.med.title, sizeof V.med.title, "Nightcall");
		snprintf(V.med.artist, sizeof V.med.artist, "Kavinsky");
	}
	V.shown = 1;
	if (V.w) {
		int pw, ph;
		popup_size(&pw, &ph);
		fl_win_resize(V.w, pw, ph);
		fl_win_map(V.w);
	}
}

int preview_shown(void)
{
	return V.shown;
}
