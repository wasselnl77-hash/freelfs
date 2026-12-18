/* flsettings -- theme, panel labels, keyboard, Wi-Fi
 * SPDX-License-Identifier: Apache-2.0
 *
 * Pages behind a sidebar: General (below), Display (display.c: screens, night light, brightness,
 *   wallpaper), Power (pages.c: lid, power button, battery, idle sleep), Mouse & touchpad and
 * Keyboard (pages.c), Workspaces (workspaces.c), Date & time (datetime.c), Wi-Fi (wifi.c), Bluetooth
 * (bluetooth.c), Printers (printers.c), Snapshots, About (about.c, with
 * "Save a report"). `flsettings --page wifi` opens on the
 * Wi-Fi page; when Settings is already running, the new process tells the old
 * one over $XDG_RUNTIME_DIR/flsettings.sock and exits.
 *
 * Everything lands in ~/.config/freelfs/desktop.conf (theme=, panel_labels=,
 * keyboard=, the pointer and keyboard keys, ...), which the panel, terminal,
 * flcomp and this program re-read when it changes. The keyboard layout is also
 * switched live through fl_shell, and written to /etc/keyboard.conf when that
 * is writable.
 */
#include <errno.h>
#include <flui.h>
#include <flflat.h>
#include <signal.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>
#include <wayland-client.h>

#include "fl-shell-client-protocol.h"
#include "about.h"
#include "bluetooth.h"
#include "display.h"
#include "printers.h"
#include "datetime.h"
#include "snapshots.h"
#include "pages.h"
#include "sound.h"
#include "wallpaper.h"
#include "wifi.h"
#include "workspaces.h"

enum { ID_DARK = 1, ID_LIGHT, ID_LABELS, ID_SOUNDS, ID_SOUND_TEST, ID_THEMES, ID_PAGE_GENERAL, ID_PAGE_WIFI, ID_PAGE_DISPLAY, ID_PAGE_INPUT,
       ID_PAGE_KEYBOARD, ID_PAGE_DATETIME, ID_PAGE_SNAPSHOTS, ID_PAGE_ABOUT, ID_PAGE_WORKSPACES, ID_SCROLL, ID_PAGE_BLUETOOTH = 17, ID_PAGE_PRINTERS, ID_PAGE_POWER, ID_PAGE_SOUND, ID_KBD = 20, ID_ACCENT = 60 /* .. 65 */, ID_LANG = 79 /* the button */, ID_LANGS = 80 /* .. 91: the languages */ };
enum { PAGE_GENERAL, PAGE_DISPLAY, PAGE_INPUT, PAGE_KEYBOARD, PAGE_WIFI, PAGE_DATETIME, PAGE_SNAPSHOTS, PAGE_ABOUT,
       PAGE_WORKSPACES, PAGE_BLUETOOTH, PAGE_PRINTERS, PAGE_POWER, PAGE_SOUND };
#define SIDEBAR 168

struct settings {
	fl_app *app;
	struct fl_shell *shell;
	uint32_t shell_ver;
	fl_font *head, *small;
	int page;
	struct pages *pg;
	int lang_open;	/* the list of languages is unfolded */
	int scroll, content_h;	/* the pages of pages.c scroll when they do not fit */
	fl_win *win;
	struct wifi *wifi;
	struct datetime *dt;
	struct snapshots *snap;
	struct about *about;
	struct workspaces *ws;
	struct display *disp;
	struct bluetooth *bt;
	struct printers *pr;
	struct sound *snd;
	int sock;
};

static void set_page(struct settings *s, int page)
{
	if (page == s->page)
		return;
	s->page = page;
	s->scroll = 0;
	s->content_h = 0;
	wifi_show(s->wifi, page == PAGE_WIFI);
	dt_show(s->dt, page == PAGE_DATETIME);
	snap_show(s->snap, page == PAGE_SNAPSHOTS);
	disp_show(s->disp, page == PAGE_DISPLAY);
	bt_show(s->bt, page == PAGE_BLUETOOTH);
	pr_show(s->pr, page == PAGE_PRINTERS);
	snd_show(s->snd, page == PAGE_SOUND);
	if (page == PAGE_ABOUT)
		about_show(s->about);
	pages_show(s->pg, page >= PAGE_DISPLAY && page <= PAGE_KEYBOARD ? page - PAGE_DISPLAY : -1);
	if (s->win)
		fl_win_redraw(s->win);
}

/* desktop.conf changed (the language may have): the window title follows */
static void conf_changed(void *ud)
{
	struct settings *s = ud;
	if (s->win)
		fl_win_set_title(s->win, _("Settings"));
}

static void on_global(void *ud, struct wl_registry *reg, uint32_t name, const char *iface, uint32_t ver)
{
	struct settings *s = ud;
	if (!strcmp(iface, "fl_shell")) {
		uint32_t v = ver < 3 ? ver : 3;
		s->shell = wl_registry_bind(reg, name, &fl_shell_interface, v);
		s->shell_ver = v;
		pages_set_shell(s->pg, s->shell, v);
	}
}

static void section(fl_ui *ui, struct settings *s, int x, int y, int w, const char *name)
{
	pg_section(ui, s->head, x, y, w, name);
}

static void row_text(fl_ui *ui, struct settings *s, int x, int y, int w, const char *title, const char *what)
{
	pg_row_text(ui, s->small, x, y, w, title, what);
}

static int choice(fl_ui *ui, uint32_t id, fl_rect r, const char *label, int on)
{
	return pg_choice(ui, id, r, label, on);
}

/* the accent swatches: flat squares, the chosen one framed */
static void draw_accents(fl_ui *ui, struct settings *s, int x, int y, int w)
{
	const char *cur = fl_conf_get("accent", "green");
	int sel = fl_accent_find(cur), sz = 28, gap = 10;
	char sub[96];
	snprintf(sub, sizeof sub, _("Buttons, selections and highlights: %s"),
	         sel >= 0 ? fl_tr(fl_accents[sel].name) : _("custom"));
	row_text(ui, s, x, y, w - (FL_ACCENT_COUNT * (sz + gap) + 20), _("Accent color"), sub);
	for (int i = 0; i < FL_ACCENT_COUNT; i++) {
		fl_rect r = fl_r(x + w - (FL_ACCENT_COUNT - i) * (sz + gap) + gap, y + (56 - sz) / 2, sz, sz);
		int res = fl_widget(ui, ID_ACCENT + (uint32_t)i, r, FL_FOCUSABLE | FL_NO_FOCUS_RING);
		fl_color c = fl_th.dark ? fl_accents[i].dark : fl_accents[i].light;
		fl_fill_rect(&ui->cv, r, c);
		if (i == sel)
			fl_stroke_rect(&ui->cv, fl_inset(r, -4, -4), 2, fl_th.strong);
		else if (res & (FL_HOVER | FL_FOCUS))
			fl_stroke_rect(&ui->cv, fl_inset(r, -3, -3), 1, (res & FL_FOCUS) ? fl_th.strong : fl_th.dim);
		int pick = res & FL_CLICK;
		if ((res & FL_FOCUS) && (ui->key == XKB_KEY_Return || ui->key == XKB_KEY_space)) {
			ui->key = 0;
			pick = 1;
		}
		if (pick && i != sel)
			fl_conf_set("accent", fl_accents[i].id);
	}
}

/* Fire and forget: the program runs as a grandchild, so the window never has to reap it. SIGCHLD keeps its
 * default, which the waitpid calls of the pages (datetime, snapshots, about) need. The middle process exits
 * at once and is reaped here; the grandchild is adopted by init. */
static void spawn_detached(const char *prog, const char *a1, const char *a2)
{
	pid_t p = fork();
	if (p == 0) {
		if (fork() == 0) {
			setsid();
			execlp(prog, prog, a1, a2, (char *)NULL);
			_exit(127);
		}
		_exit(0);
	}
	if (p > 0)
		waitpid(p, NULL, 0);
}

/* run `flsound NAME` (does nothing when sounds are off or it is not installed) */
static void play_test(void)
{
	spawn_detached("flsound", "--force", "notification");
}

/* run a program of the desktop without waiting for it (Themes, the GTK hints) */
static void spawn(const char *prog, const char *a1, const char *a2)
{
	spawn_detached(prog, a1, a2);
}

/* The desktop languages: the same twelve as the installer. The code is what language= in desktop.conf holds
 * (src/flui/i18n.c); the names are written in the language itself, so a person can always find theirs. */
static const struct { const char *code, *name; } LANGS[] = {
	{"en_US", "English (US)"}, {"en_GB", "English (UK)"}, {"de", "Deutsch"}, {"fr", "Fran\xc3\xa7" "ais"},
	{"es", "Espa\xc3\xb1ol"}, {"it", "Italiano"}, {"pt_BR", "Portugu\xc3\xaas (Brasil)"}, {"nl", "Nederlands"},
	{"pl", "Polski"}, {"cs", "\xc4\x8c" "e\xc5\xa1tina"}, {"sv", "Svenska"}, {"tr", "T\xc3\xbcrk\xc3\xa7" "e"},
};
#define NLANGS ((int)(sizeof LANGS / sizeof LANGS[0]))

static int lang_index(void)
{
	const char *cur = fl_lang();
	for (int i = 0; i < NLANGS; i++)
		if (!strcmp(cur[0] ? cur : "en_US", LANGS[i].code))
			return i;
	return 0;
}

/* the Language section: one row with the current language; it unfolds into a grid of the translated ones */
static int draw_language(fl_ui *ui, struct settings *s, int x, int y, int w)
{
	section(ui, s, x, y, w, _("Language"));
	y += 28;
	int cur = lang_index();
	row_text(ui, s, x, y, w - 250, _("Language of the desktop"), _("Menus, windows and messages"));
	if (fl_button(ui, ID_LANG, fl_r(x + w - 236, y + 12, 236, 32), LANGS[cur].name, FL_BTN_OUTLINE))
		s->lang_open = !s->lang_open;
	y += 56;
	if (s->lang_open) {
		int cols = 3, gap = 6, cw = (w - (cols - 1) * gap) / cols, k = 0;
		for (int i = 0; i < NLANGS; i++) {
			if (!fl_lang_available(LANGS[i].code) && i != cur) /* only translated languages (and the one in use) */
				continue;
			fl_rect r = fl_r(x + (k % cols) * (cw + gap), y + (k / cols) * 38, cw, 32);
			k++;
			if (choice(ui, ID_LANGS + (uint32_t)i, r, LANGS[i].name, i == cur) && i != cur) {
				fl_conf_set("language", LANGS[i].code);
				s->lang_open = 0;
			}
		}
		y += ((k + cols - 1) / cols) * 38 + 8;
		fl_text_in(&ui->cv, s->small, fl_r(x, y, w, 36), FL_LEFT, 0, fl_th.dim, _("Open programs follow at once; a new login makes sure everything does."));
		y += 40;
	} else {
		y += 4;
	}
	return y + 20;
}

static int draw_general(fl_ui *ui, struct settings *s, fl_rect c)
{
	int x = c.x + 28, w = c.w - 56, y = c.y + 24;

	y = draw_language(ui, s, x, y, w);

	section(ui, s, x, y, w, _("Appearance"));
	y += 28;
	row_text(ui, s, x, y, w - 190, _("Theme"), _("Colors of the panel, windows and menus"));
	int dark = fl_th.dark;
	fl_rect d = fl_r(x + w - 176, y + 12, 86, 32), l = fl_r(x + w - 86, y + 12, 86, 32);
	if (choice(ui, ID_DARK, d, _("Dark"), dark) && !dark) {
		fl_conf_set("theme", "dark");
		spawn("fltheme", "--hints", NULL); /* GTK settings.ini follows (Flatpak apps); a no-op without Themes */
	}
	if (choice(ui, ID_LIGHT, l, _("Light"), !dark) && dark) {
		fl_conf_set("theme", "light");
		spawn("fltheme", "--hints", NULL);
	}
	y += 56;
	draw_accents(ui, s, x, y, w);
	y += 56;
	row_text(ui, s, x, y, w - 190, _("More in Themes"), _("Fonts, window buttons, panel, animations and presets"));
	if (fl_button(ui, ID_THEMES, fl_r(x + w - 176, y + 12, 176, 32), _("Open Themes"), FL_BTN_OUTLINE))
		spawn("fltheme", NULL, NULL);
	y += 56 + 24;

	section(ui, s, x, y, w, _("Panel"));
	y += 28;
	row_text(ui, s, x, y, w - 60, _("Show names"), _("Put the window's name next to its icon in the panel"));
	int labels = fl_conf_int("panel_labels", 0);
	if (fl_switch(ui, ID_LABELS, fl_r(x + w - 40, y + 18, 40, 20), &labels))
		fl_conf_set("panel_labels", labels ? "1" : "0");
	y += 56 + 24;

	section(ui, s, x, y, w, _("Sounds"));
	y += 28;
	row_text(ui, s, x, y, w - 150, _("System sounds"), _("Quiet sounds for sign-in, alerts, volume and screenshots"));
	int snd = fl_conf_int("sounds", 1);
	if (fl_switch(ui, ID_SOUNDS, fl_r(x + w - 40, y + 18, 40, 20), &snd))
		fl_conf_set("sounds", snd ? "1" : "0");
	if (snd && fl_button(ui, ID_SOUND_TEST, fl_r(x + w - 40 - 16 - 72, y + 12, 72, 32), _("Test"), FL_BTN_OUTLINE))
		play_test();
	return y + 56 + 12 - c.y;
}

/* The pages of pages.c can be taller than the window: they scroll (wheel or bar). Widgets that
 * are scrolled out of the content area must not see the pointer, so it is hidden from them
 * while the pointer is somewhere else. */
static void draw_scrolled(fl_ui *ui, struct settings *s, fl_rect view)
{
	int sbw = s->content_h > view.h ? 10 : 0, max = s->content_h > view.h ? s->content_h - view.h : 0;
	if (ui->wheel && fl_in(view, ui->mx, ui->my) && max) {
		s->scroll += ui->wheel * 40;
		ui->wheel = 0;
	}
	if (s->scroll > max)
		s->scroll = max;
	if (s->scroll < 0)
		s->scroll = 0;
	fl_rect old_clip = ui->cv.clip;
	int mx = ui->mx, my = ui->my;
	fl_clip(&ui->cv, view);
	if (!fl_in(view, mx, my))
		ui->mx = ui->my = -10000;
	fl_rect c = fl_r(view.x, view.y - s->scroll, view.w - sbw, view.h);
	if (s->page == PAGE_GENERAL)
		s->content_h = draw_general(ui, s, c);
	else if (s->page == PAGE_DATETIME)
		s->content_h = dt_draw(s->dt, ui, c);
	else if (s->page == PAGE_SNAPSHOTS)
		s->content_h = snap_draw(s->snap, ui, c);
	else if (s->page == PAGE_ABOUT)
		s->content_h = about_draw(s->about, ui, c);
	else if (s->page == PAGE_WORKSPACES)
		s->content_h = ws_draw(s->ws, ui, c);
	else if (s->page == PAGE_DISPLAY)
		s->content_h = disp_draw(s->disp, ui, c);
	else if (s->page == PAGE_BLUETOOTH)
		s->content_h = bt_draw(s->bt, ui, c);
	else if (s->page == PAGE_PRINTERS)
		s->content_h = pr_draw(s->pr, ui, c);
	else if (s->page == PAGE_SOUND)
		s->content_h = snd_draw(s->snd, ui, c);
	else if (s->page == PAGE_POWER)
		s->content_h = pages_draw(s->pg, PG_POWER, ui, c);
	else
		s->content_h = pages_draw(s->pg, s->page - PAGE_DISPLAY, ui, c);
	ui->mx = mx;
	ui->my = my;
	if (s->content_h > view.h) {
		int off = s->scroll;
		fl_scrollbar(ui, ID_SCROLL, fl_r(view.x + view.w - 10, view.y, 10, view.h), &off, s->content_h, view.h);
		s->scroll = off;
	}
	ui->cv.clip = old_clip;
}

/* The sidebar icons: flat two-tone shapes (flflat.h, shared with Themes and Files), like the app icons of docs/brand/icons. */
static const char *side_name(int page)
{
	switch (page) {
	case PAGE_GENERAL: return "general";
	case PAGE_DISPLAY: return "display";
	case PAGE_INPUT: return "mouse";
	case PAGE_KEYBOARD: return "keyboard";
	case PAGE_WORKSPACES: return "workspaces";
	case PAGE_DATETIME: return "clock";
	case PAGE_WIFI: return "wifi";
	case PAGE_BLUETOOTH: return "bluetooth";
	case PAGE_PRINTERS: return "printer";
	case PAGE_POWER: return "power";
	case PAGE_SOUND: return "sound";
	case PAGE_SNAPSHOTS: return "snapshots";
	case PAGE_ABOUT: return "about";
	}
	return "general";
}

static void draw_side_icon(fl_ui *ui, int page, int x, int y, int size, int on)
{
	/* the Sound icon is not in flflat.h yet (that header belongs to libflui): a speaker with two sound waves */
	static const struct fl_flat_part sound[] = {
		{0, "M2 9h5l6-5v16l-6-5H2z"}, {1, "M15.4 8.4a5 5 0 0 1 0 7.2l1.7 1.7a7.4 7.4 0 0 0 0-10.6zM19 4.8a10 10 0 0 1 0 14.4l1.7 1.7a12.4 12.4 0 0 0 0-17.8z"},
		{-1, NULL}};
	fl_flat_draw(&ui->cv, page == PAGE_SOUND ? sound : fl_flat_named(side_name(page)), x, y, size, on, fl_th.bg);
}

static int sidebar_item(fl_ui *ui, uint32_t id, fl_rect r, int page, const char *label, int on)
{
	int res = fl_widget(ui, id, r, FL_FOCUSABLE);
	fl_fill_rect(&ui->cv, r, on ? fl_th.select : (res & FL_HOVER) ? fl_th.raised : 0);
	if (on)
		fl_fill_rect(&ui->cv, fl_r(r.x, r.y, 3, r.h), fl_th.accent);
	if (res & FL_FOCUS)
		fl_stroke_rect(&ui->cv, r, 1, fl_th.accent);
	draw_side_icon(ui, page, r.x + 14, r.y + (r.h - 20) / 2, 20, on);
	fl_text_in(&ui->cv, on ? ui->f_med : ui->f_reg, fl_r(r.x + 44, r.y, r.w - 44, r.h), FL_LEFT, 0,
	           on ? fl_th.strong : fl_th.text, label);
	if ((res & FL_FOCUS) && (ui->key == XKB_KEY_Return || ui->key == XKB_KEY_space)) {
		ui->key = 0;
		return 1;
	}
	return res & FL_CLICK;
}

static void draw(fl_ui *ui, void *ud)
{
	struct settings *s = ud;
	fl_rect c = fl_win_content(ui->win);
	fl_fill_rect(&ui->cv, c, fl_th.panel);
	fl_rect side = fl_cut_left(&c, SIDEBAR);
	fl_fill_rect(&ui->cv, side, fl_th.bg);
	fl_fill_rect(&ui->cv, fl_r(side.x + side.w - 1, side.y, 1, side.h), fl_th.line);
	static const struct { int page, id; const char *name; } items[] = {
		{PAGE_GENERAL, ID_PAGE_GENERAL, N_("General")},
		{PAGE_DISPLAY, ID_PAGE_DISPLAY, N_("Display")},
		{PAGE_POWER, ID_PAGE_POWER, N_("Power")},
		{PAGE_SOUND, ID_PAGE_SOUND, N_("Sound")},
		{PAGE_INPUT, ID_PAGE_INPUT, N_("Mouse & touchpad")},
		{PAGE_KEYBOARD, ID_PAGE_KEYBOARD, N_("Keyboard")},
		{PAGE_WORKSPACES, ID_PAGE_WORKSPACES, N_("Workspaces")},
		{PAGE_DATETIME, ID_PAGE_DATETIME, N_("Date & time")},
		{PAGE_WIFI, ID_PAGE_WIFI, N_("Wi-Fi")},
		{PAGE_BLUETOOTH, ID_PAGE_BLUETOOTH, N_("Bluetooth")},
		{PAGE_PRINTERS, ID_PAGE_PRINTERS, N_("Printers")},
		{PAGE_SNAPSHOTS, ID_PAGE_SNAPSHOTS, N_("Snapshots")},
		{PAGE_ABOUT, ID_PAGE_ABOUT, N_("About")},
	};
	for (int i = 0; i < (int)(sizeof items / sizeof items[0]); i++)
		if (sidebar_item(ui, (uint32_t)items[i].id, fl_r(side.x, side.y + 12 + i * 40, side.w - 1, 40), items[i].page,
		                 fl_tr(items[i].name), s->page == items[i].page))
			set_page(s, items[i].page);
	if (s->page == PAGE_WIFI) {
		wifi_draw(s->wifi, ui, c);
	} else {
		draw_scrolled(ui, s, c);
	}
}

/* ---- one Settings window: later starts hand their page over ----------------------------------- */

static int sock_path(struct sockaddr_un *a)
{
	const char *rt = getenv("XDG_RUNTIME_DIR");
	memset(a, 0, sizeof *a);
	a->sun_family = AF_UNIX;
	if (!rt || !*rt || snprintf(a->sun_path, sizeof a->sun_path, "%s/flsettings.sock", rt) >= (int)sizeof a->sun_path)
		return -1;
	return 0;
}

static int page_by_name(const char *n)
{
	return !strcmp(n, "wifi") || !strcmp(n, "network") ? PAGE_WIFI
	     : !strcmp(n, "display") || !strcmp(n, "wallpaper") ? PAGE_DISPLAY
	     : !strcmp(n, "mouse") || !strcmp(n, "input") || !strcmp(n, "touchpad") ? PAGE_INPUT
	     : !strcmp(n, "keyboard") ? PAGE_KEYBOARD
	     : !strcmp(n, "datetime") || !strcmp(n, "time") || !strcmp(n, "clock") || !strcmp(n, "timezone") ? PAGE_DATETIME
	     : !strcmp(n, "snapshots") || !strcmp(n, "snapshot") || !strcmp(n, "rollback") ? PAGE_SNAPSHOTS
	     : !strcmp(n, "workspaces") || !strcmp(n, "workspace") || !strcmp(n, "desktops") ? PAGE_WORKSPACES
	     : !strcmp(n, "about") || !strcmp(n, "report") ? PAGE_ABOUT
	     : !strcmp(n, "bluetooth") || !strcmp(n, "bt") ? PAGE_BLUETOOTH
	     : !strcmp(n, "printers") || !strcmp(n, "printer") ? PAGE_PRINTERS
	     : !strcmp(n, "power") || !strcmp(n, "battery") || !strcmp(n, "sleep") ? PAGE_POWER
	     : !strcmp(n, "sound") || !strcmp(n, "audio") || !strcmp(n, "volume") || !strcmp(n, "headphones") ? PAGE_SOUND
	     : PAGE_GENERAL;
}

/* 1: an older Settings took the page and this process should exit */
static int hand_over(int page)
{
	struct sockaddr_un a;
	if (sock_path(&a) < 0)
		return 0;
	int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
	if (fd < 0)
		return 0;
	if (connect(fd, (struct sockaddr *)&a, sizeof a) < 0) {
		close(fd);
		return 0;
	}
	static const char *const names[] = {"general", "display", "mouse", "keyboard", "wifi", "datetime", "snapshots", "about", "workspaces",
	                                    "bluetooth", "printers", "power", "sound"};
	char msg[32];
	snprintf(msg, sizeof msg, "page %s\n", names[page]);
	int ok = write(fd, msg, strlen(msg)) > 0;
	close(fd);
	return ok;
}

static void on_client(void *ud, int fd, short rev)
{
	struct settings *s = ud;
	int c = accept4(fd, NULL, NULL, SOCK_CLOEXEC);
	char buf[64] = "";
	if (c < 0)
		return;
	ssize_t n = read(c, buf, sizeof buf - 1);
	close(c);
	if (n > 5 && !strncmp(buf, "page ", 5)) {
		buf[n] = 0;
		buf[strcspn(buf, "\n")] = 0;
		set_page(s, page_by_name(buf + 5));
	}
}

static void listen_for_pages(struct settings *s)
{
	struct sockaddr_un a;
	s->sock = -1;
	if (sock_path(&a) < 0)
		return;
	unlink(a.sun_path); /* stale: hand_over found nobody behind it */
	int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
	if (fd < 0)
		return;
	if (bind(fd, (struct sockaddr *)&a, sizeof a) < 0 || listen(fd, 4) < 0) {
		close(fd);
		return;
	}
	s->sock = fd;
	fl_fd_add(s->app, fd, POLLIN, on_client, s);
}

int main(int argc, char **argv)
{
	int page = PAGE_GENERAL;
	for (int i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--page") && i + 1 < argc) {
			page = page_by_name(argv[++i]);
		} else if (!strcmp(argv[i], "--set-wallpaper") && i + 1 < argc) {
			/* PNG or JPEG in, wallpaper= out; no window (the image viewer and scripts use it) */
			char err[200];
			fl_conf_load();
			if (wp_set_from_file(argv[i + 1], err, sizeof err) < 0) {
				fprintf(stderr, "flsettings: %s\n", err);
				return 1;
			}
			return 0;
		} else {
			fprintf(stderr, "usage: flsettings [--page general|display|power|wallpaper|mouse|keyboard|workspaces|datetime|wifi|bluetooth|printers|sound|snapshots|about]\n"
			                "       flsettings --set-wallpaper FILE.png|FILE.jpg\n"
			                "Theme, panel labels, display, mouse and touchpad, keyboard, workspaces, date and time, Wi-Fi, Bluetooth, printers\n");
			return !strcmp(argv[i], "-h") || !strcmp(argv[i], "--help") ? 0 : 2;
		}
	}
	if (!getenv("FLUI_PPM") && hand_over(page))
		return 0;
	struct settings s = {0};
	s.page = page;
	s.sock = -1;
	s.pg = pages_new();
	if (!s.pg)
		return 1;
	s.app = fl_app_new(on_global, &s);
	if (!s.app) {
		fprintf(stderr, "flsettings: cannot connect to a Wayland compositor\n");
		return 1;
	}
	s.head = fl_font_ui(500, 11);
	s.small = fl_font_ui(400, 12);

	fl_win_opts o = {
		.title = _("Settings"), .app_id = "flsettings", .w = 780, .h = 640, .min_w = 660, .min_h = 570,
		.decorated = 1, .resizable = 1, .draw = draw, .ud = &s,
	};
	pages_start(s.pg, s.app, s.head, s.small);
	const char *sz = getenv("FLSETTINGS_SIZE"); /* WxH, for screenshots */
	if (sz && getenv("FLUI_PPM"))
		sscanf(sz, "%dx%d", &o.w, &o.h);
	fl_win *w = fl_win_new(s.app, &o);
	if (!w)
		return 1;
	s.win = w;
	pages_set_win(s.pg, w);
	if (s.page >= PAGE_DISPLAY && s.page <= PAGE_KEYBOARD)
		pages_show(s.pg, s.page - PAGE_DISPLAY);
	s.wifi = wifi_new(s.app, s.head, s.small);
	wifi_set_win(s.wifi, w);
	s.dt = dt_new(s.app, s.head, s.small);
	dt_set_win(s.dt, w);
	dt_show(s.dt, s.page == PAGE_DATETIME);
	s.snap = snap_new(s.app, s.head, s.small);
	snap_set_win(s.snap, w);
	snap_show(s.snap, s.page == PAGE_SNAPSHOTS);
	s.ws = ws_new(s.app, s.head, s.small);
	s.disp = disp_new(s.app, s.head, s.small, s.pg);
	if (s.disp)
		disp_set_win(s.disp, w);
	disp_show(s.disp, s.page == PAGE_DISPLAY);
	s.bt = bt_new(s.app, s.head, s.small);
	if (s.bt)
		bt_set_win(s.bt, w);
	bt_show(s.bt, s.page == PAGE_BLUETOOTH);
	s.snd = snd_new(s.app, s.head, s.small, getenv("FLSETTINGS_DEMO_SOUND") != NULL);
	snd_set_win(s.snd, w);
	snd_show(s.snd, s.page == PAGE_SOUND);
	s.pr = pr_new(s.app, s.head, s.small);
	if (s.pr)
		pr_set_win(s.pr, w);
	pr_show(s.pr, s.page == PAGE_PRINTERS);
	s.about = about_new(s.app, s.head, s.small);
	about_set_win(s.about, w);
	if (s.page == PAGE_ABOUT)
		about_show(s.about);
	wifi_show(s.wifi, s.page == PAGE_WIFI);
	if (!getenv("FLUI_PPM"))
		listen_for_pages(&s);
	fl_app_watch_conf(s.app, conf_changed, &s);
	fl_app_run(s.app);
	if (s.sock >= 0) {
		struct sockaddr_un a;
		if (sock_path(&a) == 0)
			unlink(a.sun_path);
		close(s.sock);
	}
	wifi_free(s.wifi);
	dt_free(s.dt);
	snap_free(s.snap);
	about_free(s.about);
	ws_free(s.ws);
	disp_free(s.disp);
	bt_free(s.bt);
	snd_free(s.snd);
	pr_free(s.pr);
	pages_free(s.pg);
	fl_app_free(s.app);
	return 0;
}
