/* flwelcome -- the welcome window shown at login
 * SPDX-License-Identifier: Apache-2.0
 *
 * The mascot (Captain Captain), "Thanks for trying FreeLFS!", the version from /etc/os-release, how much
 * memory the system uses right now (live), a grid of buttons (Getting started, Settings, Store, Manual,
 * Report a bug, Website, Source code), a switch "Show this at every login" and Close. The switch is kept
 * in $XDG_CONFIG_HOME/flwelcome/hide (fallback $HOME/.config/flwelcome/hide): the file exists while the
 * window must stay hidden.
 *
 * flwelcome --autostart exits 0 at once when that file exists; otherwise it opens. Plain flwelcome always
 * opens. FLUI_PPM=out.ppm renders the window without a compositor. FLWELCOME_IMAGE names another picture.
 */
#include <errno.h>
#include <flui.h>
#include <png.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#define IMAGE_PATH "/usr/share/flwelcome/captain.png"
#define WEBSITE "https://wasselnl77-hash.github.io/freelfs"
#define SOURCE "https://github.com/wasselnl77-hash/freelfs"
#define ISSUES "https://github.com/wasselnl77-hash/freelfs/issues"
#define TOUR "/usr/share/doc/flwelcome/tour.txt"
#define MANUAL "/usr/share/doc/freelfs/manual/README.md"

enum { ID_TOUR = 100, ID_SETTINGS, ID_STORE, ID_MANUAL, ID_BUG, ID_SITE, ID_SOURCE, ID_SHOW, ID_CLOSE };

#define W_WIN 700
#define H_WIN 452
#define PAD 28
#define IMG_H 230 /* height of the mascot on screen */

struct image {
	uint32_t *px; /* straight alpha, 0xAARRGGBB */
	int w, h;
};

struct welcome {
	fl_app *app;
	fl_win *win;
	fl_font *title, *body, *small, *label;
	long used_mb;
	char version[160];
	int show;     /* 1: the window appears at every login */
	int finished; /* close already handled */
	struct image img;
};

/* ---- the hide file ------------------------------------------------------- */

/* The flwelcome config folder into buf; 0, or -1 when there is no HOME. */
static int config_dir(char *buf, size_t n)
{
	const char *xdg = getenv("XDG_CONFIG_HOME");
	int r;
	if (xdg && *xdg)
		r = snprintf(buf, n, "%s/flwelcome", xdg);
	else {
		const char *home = getenv("HOME");
		if (!home || !*home)
			return -1;
		r = snprintf(buf, n, "%s/.config/flwelcome", home);
	}
	return r < 0 || (size_t)r >= n ? -1 : 0;
}

static int hide_path(char *buf, size_t n)
{
	char dir[512];
	if (config_dir(dir, sizeof dir) < 0)
		return -1;
	int r = snprintf(buf, n, "%s/hide", dir);
	return r < 0 || (size_t)r >= n ? -1 : 0;
}

static int hidden(void)
{
	char p[600];
	return hide_path(p, sizeof p) == 0 && access(p, F_OK) == 0;
}

/* Make every folder of dir (mkdir -p) and create or remove the hide file. */
static int set_hidden(int hide)
{
	char dir[512], p[600];
	if (config_dir(dir, sizeof dir) < 0 || hide_path(p, sizeof p) < 0)
		return -1;
	if (hide) {
		for (char *q = dir + 1; *q; q++) {
			if (*q != '/')
				continue;
			*q = 0;
			if (mkdir(dir, 0755) < 0 && errno != EEXIST)
				return -1;
			*q = '/';
		}
		if (mkdir(dir, 0755) < 0 && errno != EEXIST)
			return -1;
		FILE *f = fopen(p, "w");
		if (!f)
			return -1;
		return fclose(f) == 0 ? 0 : -1;
	}
	if (unlink(p) < 0 && errno != ENOENT)
		return -1;
	return 0;
}

/* ---- facts --------------------------------------------------------------- */

static long read_used_mb(void)
{
	FILE *f = fopen("/proc/meminfo", "r");
	if (!f)
		return 0;
	long total = 0, avail = 0;
	char line[256];
	while (fgets(line, sizeof line, f)) {
		if (!strncmp(line, "MemTotal:", 9))
			total = atol(line + 9);
		else if (!strncmp(line, "MemAvailable:", 13))
			avail = atol(line + 13);
	}
	fclose(f);
	if (total <= avail)
		return 0;
	return (total - avail) / 1024;
}

/* PRETTY_NAME (and BUILD_ID when the file has one) from /etc/os-release. */
static void read_version(char *out, size_t n)
{
	snprintf(out, n, "FreeLFS");
	FILE *f = fopen("/etc/os-release", "r");
	if (!f)
		return;
	char line[256], pretty[128] = "", build[64] = "";
	while (fgets(line, sizeof line, f)) {
		char *nl = strchr(line, '\n');
		if (nl)
			*nl = 0;
		char *key = line, *val = strchr(line, '=');
		if (!val)
			continue;
		*val++ = 0;
		size_t l = strlen(val);
		if (l >= 2 && (val[0] == '"' || val[0] == '\'') && val[l - 1] == val[0]) {
			val[l - 1] = 0;
			val++;
		}
		if (!strcmp(key, "PRETTY_NAME"))
			snprintf(pretty, sizeof pretty, "%s", val);
		else if (!strcmp(key, "BUILD_ID"))
			snprintf(build, sizeof build, "%s", val);
	}
	fclose(f);
	if (pretty[0]) {
		if (build[0])
			snprintf(out, n, _("%s, build %s"), pretty, build);
		else
			snprintf(out, n, "%s", pretty);
	}
}

static void tick(void *ud)
{
	struct welcome *s = ud;
	long u = read_used_mb();
	if (u != s->used_mb) {
		s->used_mb = u;
		fl_win_redraw(s->win);
	}
}

/* ---- the picture --------------------------------------------------------- */

/* Read a PNG and scale it to height h (box filter, premultiplied, so soft edges stay clean). */
static int image_load(struct image *im, const char *path, int h)
{
	png_image png;
	memset(&png, 0, sizeof png);
	png.version = PNG_IMAGE_VERSION;
	if (!png_image_begin_read_from_file(&png, path))
		return -1;
	png.format = PNG_FORMAT_RGBA;
	size_t sz = PNG_IMAGE_SIZE(png);
	uint8_t *src = malloc(sz);
	if (!src || !png_image_finish_read(&png, NULL, src, 0, NULL)) {
		free(src);
		png_image_free(&png);
		return -1;
	}
	int sw = (int)png.width, sh = (int)png.height;
	int dh = h, dw = (int)((long)sw * h / sh);
	if (dw < 1 || dh < 1) {
		free(src);
		return -1;
	}
	im->px = malloc((size_t)dw * dh * sizeof *im->px);
	if (!im->px) {
		free(src);
		return -1;
	}
	im->w = dw;
	im->h = dh;
	for (int y = 0; y < dh; y++) {
		int y0 = (int)((long)y * sh / dh), y1 = (int)((long)(y + 1) * sh / dh);
		if (y1 <= y0)
			y1 = y0 + 1;
		for (int x = 0; x < dw; x++) {
			int x0 = (int)((long)x * sw / dw), x1 = (int)((long)(x + 1) * sw / dw);
			if (x1 <= x0)
				x1 = x0 + 1;
			unsigned long ar = 0, ag = 0, ab = 0, aa = 0, n = 0;
			for (int yy = y0; yy < y1 && yy < sh; yy++)
				for (int xx = x0; xx < x1 && xx < sw; xx++) {
					const uint8_t *p = src + ((size_t)yy * sw + xx) * 4;
					ar += (unsigned long)p[0] * p[3];
					ag += (unsigned long)p[1] * p[3];
					ab += (unsigned long)p[2] * p[3];
					aa += p[3];
					n++;
				}
			uint32_t a = n ? (uint32_t)(aa / n) : 0;
			uint32_t r = aa ? (uint32_t)(ar / aa) : 0, g = aa ? (uint32_t)(ag / aa) : 0, b = aa ? (uint32_t)(ab / aa) : 0;
			im->px[(size_t)y * dw + x] = a << 24 | r << 16 | g << 8 | b;
		}
	}
	free(src);
	png_image_free(&png);
	return 0;
}

static void image_draw(fl_canvas *cv, const struct image *im, int x0, int y0)
{
	if (!cv->px || !im->px)
		return;
	for (int y = 0; y < im->h; y++) {
		int dy = y0 + y;
		if (dy < cv->clip.y || dy >= cv->clip.y + cv->clip.h)
			continue;
		for (int x = 0; x < im->w; x++) {
			int dx = x0 + x;
			if (dx < cv->clip.x || dx >= cv->clip.x + cv->clip.w)
				continue;
			uint32_t s = im->px[(size_t)y * im->w + x];
			unsigned a = s >> 24;
			if (!a)
				continue;
			uint32_t *d = &cv->px[(size_t)dy * cv->stride + dx];
			if (a == 255) {
				*d = s | 0xff000000u;
				continue;
			}
			uint32_t o = 0xff000000u;
			for (int sh = 0; sh <= 16; sh += 8) {
				unsigned cs = s >> sh & 255, cd = *d >> sh & 255;
				o |= ((cs * a + cd * (255 - a)) / 255) << sh;
			}
			*d = o;
		}
	}
}

/* ---- actions ------------------------------------------------------------- */

static void run_detached(char *const argv[])
{
	pid_t p = fork();
	if (p == 0) {
		setsid();
		execvp(argv[0], argv);
		_exit(127);
	}
}

static void open_url(const char *url)
{
	char *argv[] = {"freebws", (char *)url, NULL};
	run_detached(argv);
}

static void finish(struct welcome *s)
{
	if (s->finished)
		return;
	s->finished = 1;
	if (set_hidden(!s->show) < 0)
		fprintf(stderr, "flwelcome: cannot write the hide file: %s\n", strerror(errno));
	fl_app_quit(s->app);
}

static void closed(fl_win *w, void *ud)
{
	(void)w;
	finish(ud);
}

/* ---- drawing ------------------------------------------------------------- */

static void draw(fl_ui *ui, void *ud)
{
	struct welcome *s = ud;
	fl_canvas *cv = &ui->cv;
	int W = cv->w, H = cv->h;

	fl_fill_rect(cv, fl_r(0, 0, W, H), fl_th.bg);
	fl_fill_rect(cv, fl_r(0, 0, W, 3), fl_th.accent);

	/* left: the mascot */
	int left_w = 230;
	if (s->img.px)
		image_draw(cv, &s->img, PAD + (left_w - PAD - s->img.w) / 2 + 6, 60);

	/* right: title, one line, version, memory */
	int x = left_w + 20, w = W - x - PAD;
	int y = 36;
	fl_text(cv, s->title, x, y, fl_th.strong, _("Thanks for trying FreeLFS!"), -1);
	y += fl_font_height(s->title) + 8;
	fl_text(cv, s->body, x, y, fl_th.text, _("An independent Linux distribution, built from scratch."), -1);
	y += fl_font_height(s->body) + 10;
	fl_text(cv, s->small, x, y, fl_th.dim, s->version, -1);
	y += fl_font_height(s->small) + 4;
	char live[96];
	snprintf(live, sizeof live, _("FreeLFS is using %ld MB of RAM"), s->used_mb);
	fl_text(cv, s->small, x, y, fl_th.accent, live, -1);
	y += fl_font_height(s->small) + 22;

	/* the grid: two columns */
	static const struct {
		int id;
		const char *label;
	} items[] = {
		{ID_TOUR, N_("Getting started")}, {ID_SETTINGS, N_("Settings")}, {ID_STORE, N_("Software Store")}, {ID_MANUAL, N_("Manual and help")},
		{ID_BUG, N_("Report a bug")},     {ID_SITE, N_("Website")},     {ID_SOURCE, N_("Source code")},
	};
	const int gap = 10, BH = 38;
	int bw = (w - gap) / 2;
	int clicked = 0;
	for (int i = 0; i < 7; i++) {
		fl_rect r = fl_r(x + (i % 2) * (bw + gap), y + (i / 2) * (BH + gap), bw, BH);
		if (fl_button(ui, (uint32_t)items[i].id, r, fl_tr(items[i].label), FL_BTN_OUTLINE))
			clicked = items[i].id;
	}
	switch (clicked) {
	case ID_TOUR: {
		char *argv[] = {"fledit", TOUR, NULL};
		run_detached(argv);
		break;
	}
	case ID_SETTINGS: {
		char *argv[] = {"flsettings", NULL};
		run_detached(argv);
		break;
	}
	case ID_STORE: {
		char *argv[] = {"flstore", NULL};
		run_detached(argv);
		break;
	}
	case ID_MANUAL:
		if (access(MANUAL, R_OK) == 0) {
			char *argv[] = {"fledit", MANUAL, NULL};
			run_detached(argv);
		} else {
			open_url(WEBSITE);
		}
		break;
	case ID_BUG: open_url(ISSUES); break;
	case ID_SITE: open_url(WEBSITE); break;
	case ID_SOURCE: open_url(SOURCE); break;
	default: break;
	}

	/* the switch and Close on one line */
	int by = H - PAD - 36;
	fl_switch(ui, ID_SHOW, fl_r(PAD, by + 7, 44, 22), &s->show);
	fl_text(cv, s->body, PAD + 56, by + (36 - fl_font_height(s->body)) / 2, fl_th.text, _("Show this at every login"), -1);
	fl_rect r_close = fl_r(W - PAD - 120, by, 120, 36);
	if (fl_button(ui, ID_CLOSE, r_close, _("Close"), FL_BTN_ACCENT))
		finish(s);
}

/* ---- main ---------------------------------------------------------------- */

int main(int argc, char **argv)
{
	int autostart = 0;
	if (argc == 2 && !strcmp(argv[1], "--autostart"))
		autostart = 1;
	else if (argc > 1) {
		fprintf(stderr, "usage: flwelcome [--autostart]\nShows the welcome window; --autostart does "
		                "nothing when the user chose to hide it\n");
		return strcmp(argv[1], "-h") && strcmp(argv[1], "--help") ? 2 : 0;
	}
	if (autostart && hidden())
		return 0;

	/* the tour and the other programs are not waited for: no zombies */
	signal(SIGCHLD, SIG_IGN);

	struct welcome s = {0};
	s.show = !hidden();
	s.used_mb = read_used_mb();
	read_version(s.version, sizeof s.version);

	s.app = fl_app_new(NULL, NULL);
	if (!s.app) {
		fprintf(stderr, "flwelcome: cannot connect to a Wayland compositor\n");
		return 1;
	}
	s.title = fl_font_ui(600, 24);
	s.body = fl_font_ui(400, 14);
	s.small = fl_font_ui(400, 12.5f);
	const char *img = getenv("FLWELCOME_IMAGE");
	if (image_load(&s.img, img && *img ? img : IMAGE_PATH, IMG_H) < 0)
		fprintf(stderr, "flwelcome: no picture (%s)\n", img && *img ? img : IMAGE_PATH);

	fl_timer *t = fl_timer_new(s.app, tick, &s);
	fl_win_opts o = {
		.title = _("Welcome to FreeLFS"), .app_id = "flwelcome", .w = W_WIN, .h = H_WIN,
		.resizable = 0, .font_px = 14, .draw = draw, .close = closed, .ud = &s,
	};
	s.win = fl_win_new(s.app, &o);
	if (!s.win) {
		fl_app_free(s.app);
		return 1;
	}
	fl_timer_arm(t, 3000, 3000);
	fl_app_run(s.app);
	free(s.img.px);
	fl_app_free(s.app);
	return 0;
}
