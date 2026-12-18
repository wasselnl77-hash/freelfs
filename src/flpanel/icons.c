/* icons.c -- app icons: app_id -> .desktop file -> Icon= -> PNG in the icon theme
 * SPDX-License-Identifier: Apache-2.0
 *
 * .desktop files are looked at in ~/.local/share/applications, Flatpak's exports
 * (~/.local/share/flatpak/exports/share, /var/lib/flatpak/exports/share) and /usr/share/applications;
 * the first file named app_id.desktop wins; without one, StartupWMClass=, the Flatpak id and the last part of the file name are tried (any case). Its Icon= is looked up in the icon theme: the theme
 * named by icon_theme= in desktop.conf (Papirus by default), then hicolor, in each icon directory
 * ($XDG_DATA_HOME/icons, the Flatpak exports, /usr/share/icons), then /usr/share/pixmaps. A theme
 * size at or above the wanted one is taken first, the nearest smaller one otherwise. An absolute
 * Icon= is used as it is.
 *
 * Only PNG is decoded (libpng, which the panel links anyway). An icon that exists only as SVG (common
 * for Flatpak apps: they export hicolor/scalable/apps/NAME.svg) is rendered once by MuPDF's mutool
 * into ~/.cache/flpanel/icons/NAME-SIZE.png and used from there; it is rendered again when the SVG is
 * newer. Without mutool such an icon falls back to the glyph. Icon themes should ship PNG.
 *
 * Memory: 48 decoded icons at most (size x size x 4 bytes, 9 KB at 48 px), 64 app_id -> Icon=
 * entries, misses cached too (a lookup is never repeated per frame). The menu calls icons_flush
 * when it reloads. FLPANEL_ROOT replaces "/" in the system directories (tests only).
 */
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <png.h>
#include <stdarg.h>
#include <setjmp.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include <flui.h>

#include "icons.h"

#define PX_SLOTS 48
#define APP_SLOTS 64
#define NAME_LEN 128
#define APP_LEN 96
#define WANT_MIN 16
#define WANT_MAX 48
#define SRC_MAX 512 /* a source PNG larger than this is skipped (memory; Flathub ships 512 px only icons) */
#define SVG_MAX (1 << 20) /* an SVG larger than this is not flattened */

static const int theme_sizes[] = {16, 20, 22, 24, 28, 32, 36, 40, 48, 64, 72, 96, 128, 192, 256, 512};
#define N_SIZES ((int)(sizeof theme_sizes / sizeof theme_sizes[0]))
static const char *const contexts[] = {"apps", "categories", "places", "mimetypes", "devices"};
static const char *const default_theme = "Papirus";

/* formats a path into buf; 0 when it did not fit */
static int path_fmt(char *buf, size_t n, const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	int k = vsnprintf(buf, n, fmt, ap);
	va_end(ap);
	return k >= 0 && (size_t)k < n;
}

#define PATH(buf, ...) path_fmt((buf), sizeof(buf), __VA_ARGS__)

struct px_slot {
	char name[NAME_LEN];
	int size;
	uint32_t *px; /* NULL: looked up, not found */
	int used;
};

struct app_slot {
	char app[APP_LEN];
	char icon[NAME_LEN]; /* "" when the app has no icon */
	int used;
};

static struct px_slot px_tab[PX_SLOTS];
static int px_next;
static struct app_slot app_tab[APP_SLOTS];
static int app_next;

/* The directories, in search order. */
struct where {
	char apps[4][512];  /* .desktop files */
	char icons[4][512]; /* icon theme base directories */
	char pixmaps[512];
};

static void where_init(struct where *w)
{
	const char *root = getenv("FLPANEL_ROOT");
	const char *home = getenv("HOME");
	const char *xdh = getenv("XDG_DATA_HOME");
	char data_home[384], flat_user[512], flat_sys[512], usr[512];
	if (!root)
		root = "";
	if (!home)
		home = "";
	if (xdh && *xdh)
		snprintf(data_home, sizeof data_home, "%s", xdh);
	else
		snprintf(data_home, sizeof data_home, "%s/.local/share", home);
	snprintf(flat_user, sizeof flat_user, "%s/.local/share/flatpak/exports/share", home);
	snprintf(flat_sys, sizeof flat_sys, "%s/var/lib/flatpak/exports/share", root);
	snprintf(usr, sizeof usr, "%s/usr/share", root);

	PATH(w->apps[0], "%s/applications", data_home);
	PATH(w->apps[1], "%s/applications", flat_user);
	PATH(w->apps[2], "%s/applications", flat_sys);
	PATH(w->apps[3], "%s/applications", usr);

	PATH(w->icons[0], "%s/icons", data_home);
	PATH(w->icons[1], "%s/icons", flat_user);
	PATH(w->icons[2], "%s/icons", flat_sys);
	PATH(w->icons[3], "%s/icons", usr);

	PATH(w->pixmaps, "%s/pixmaps", usr);
}

/* A usable app_id: a file name with no slash, no leading dot. */
static int app_ok(const char *a)
{
	if (!*a || *a == '.' || strlen(a) >= APP_LEN)
		return 0;
	for (; *a; a++)
		if (!isalnum((unsigned char)*a) && !strchr("._-", *a))
			return 0;
	return 1;
}

/* Icon= of app.desktop in the first directory that has the file. Returns 1 when that file has one. */
static int desktop_icon(const struct where *w, const char *app, char *out, size_t n)
{
	for (int i = 0; i < 4; i++) {
		char path[600];
		if (!PATH(path, "%s/%s.desktop", w->apps[i], app))
			continue;
		FILE *f = fopen(path, "r");
		if (!f)
			continue;
		char line[512];
		int in_entry = 0, found = 0;
		while (fgets(line, sizeof line, f)) {
			size_t len = strlen(line);
			while (len && (line[len - 1] == '\n' || line[len - 1] == '\r' || line[len - 1] == ' '))
				line[--len] = 0;
			if (line[0] == '[') {
				in_entry = !strcmp(line, "[Desktop Entry]");
				continue;
			}
			if (in_entry && !strncmp(line, "Icon=", 5) && line[5]) {
				size_t vl = strlen(line + 5);
				if (vl >= n)
					vl = n - 1;
				memcpy(out, line + 5, vl);
				out[vl] = 0;
				found = vl > 0;
				break;
			}
		}
		fclose(f);
		return found; /* the first file with that name decides */
	}
	return 0;
}

static int ieq(const char *a, const char *b)
{
	return !strcasecmp(a, b);
}

/* Windows do not always carry the .desktop file's name as their app_id: Firefox says "firefox" (file
 * org.mozilla.firefox.desktop), Xwayland windows give the X11 class ("Spotify", "VSCodium"). When no app.desktop
 * exists, every .desktop file is looked at; the best match wins: StartupWMClass= equal to app (any case), the
 * Flatpak id (X-Flatpak=) or file name equal to it (any case), the file name's last dot part equal to it
 * ("firefox" for org.mozilla.firefox). Returns 1 and the Icon= of the best one. */
static int desktop_match(const struct where *w, const char *app, char *out, size_t n)
{
	int best = 0;
	for (int i = 0; i < 4; i++) {
		DIR *d = opendir(w->apps[i]);
		if (!d)
			continue;
		struct dirent *e;
		while ((e = readdir(d))) {
			size_t l = strlen(e->d_name);
			if (l < 9 || strcmp(e->d_name + l - 8, ".desktop"))
				continue;
			char id[NAME_LEN], path[700];
			snprintf(id, sizeof id, "%.*s", (int)(l - 8), e->d_name);
			const char *dot = strrchr(id, '.');
			int score = ieq(id, app) ? 3 : (dot && ieq(dot + 1, app)) ? 1 : 0;
			if (!PATH(path, "%s/%s", w->apps[i], e->d_name))
				continue;
			FILE *f = fopen(path, "r");
			if (!f)
				continue;
			char line[512], icon[NAME_LEN] = "";
			int in_entry = 0;
			while (fgets(line, sizeof line, f)) {
				size_t len = strlen(line);
				while (len && (line[len - 1] == '\n' || line[len - 1] == '\r' || line[len - 1] == ' '))
					line[--len] = 0;
				if (line[0] == '[') {
					in_entry = !strcmp(line, "[Desktop Entry]");
					continue;
				}
				if (!in_entry)
					continue;
				if (!strncmp(line, "Icon=", 5))
					snprintf(icon, sizeof icon, "%.127s", line + 5);
				else if (!strncmp(line, "StartupWMClass=", 15) && ieq(line + 15, app))
					score = 4;
				else if (!strncmp(line, "X-Flatpak=", 10) && ieq(line + 10, app) && score < 3)
					score = 3;
			}
			fclose(f);
			if (score > best && icon[0]) {
				best = score;
				snprintf(out, n, "%s", icon);
			}
		}
		closedir(d);
	}
	return best > 0;
}

static const char *app_icon(const char *app)
{
	for (int i = 0; i < APP_SLOTS; i++)
		if (app_tab[i].used && !strcmp(app_tab[i].app, app))
			return app_tab[i].icon;
	struct app_slot *s = &app_tab[app_next];
	app_next = (app_next + 1) % APP_SLOTS;
	s->icon[0] = 0;
	snprintf(s->app, sizeof s->app, "%s", app);
	s->used = 1;
	if (app_ok(app)) {
		struct where w;
		where_init(&w);
		if (!desktop_icon(&w, app, s->icon, sizeof s->icon))
			desktop_match(&w, app, s->icon, sizeof s->icon);
	}
	return s->icon;
}

/* MuPDF's SVG renderer paints every gradient fill (fill="url(#id)") black. flat_color gives the
 * average of a gradient's stops (following xlink:href to the gradient that has them); svg_flatten writes a copy of
 * the SVG in which every url(#id) is that flat colour (the replacement is never longer than url(#x)). */
static int hexv(int c)
{
	return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}

/* a colour value at v ("#rgb", "#rrggbb", "rgb(r,g,b)", white, black) -> 0xRRGGBB; 0 when not understood */
static int css_color(const char *v, uint32_t *rgb)
{
	while (*v == ' ')
		v++;
	if (*v == '#') {
		int d[6], n = 0;
		while (n < 6 && hexv(v[1 + n]) >= 0) {
			d[n] = hexv(v[1 + n]);
			n++;
		}
		if (n >= 6)
			*rgb = (uint32_t)(d[0] << 20 | d[1] << 16 | d[2] << 12 | d[3] << 8 | d[4] << 4 | d[5]);
		else if (n >= 3)
			*rgb = (uint32_t)(d[0] * 17 << 16 | d[1] * 17 << 8 | d[2] * 17);
		else
			return 0;
		return 1;
	}
	if (!strncmp(v, "rgb(", 4)) {
		int r, g, b;
		if (sscanf(v + 4, "%d , %d , %d", &r, &g, &b) != 3 && sscanf(v + 4, "%d,%d,%d", &r, &g, &b) != 3)
			return 0;
		*rgb = (uint32_t)((r & 255) << 16 | (g & 255) << 8 | (b & 255));
		return 1;
	}
	if (!strncmp(v, "white", 5)) {
		*rgb = 0xffffff;
		return 1;
	}
	if (!strncmp(v, "black", 5)) {
		*rgb = 0;
		return 1;
	}
	return 0;
}

/* the value of attr (name=") or CSS property (name:) inside [tag, end) */
static const char *tag_value(const char *tag, const char *end, const char *name, char *buf, size_t n)
{
	size_t nl = strlen(name);
	for (const char *p = tag; p + nl + 1 < end; p++) {
		if (strncmp(p, name, nl) || (p > tag && (isalnum((unsigned char)p[-1]) || p[-1] == '-')))
			continue;
		const char *v = p + nl;
		if (*v == ':' || *v == '=') {
			v++;
			if (*v == '"' || *v == '\'')
				v++;
			size_t k = 0;
			while (v + k < end && v[k] != '"' && v[k] != '\'' && v[k] != ';' && v[k] != '>' && k + 1 < n)
				k++;
			memcpy(buf, v, k);
			buf[k] = 0;
			return buf;
		}
	}
	return NULL;
}

static int flat_color(const char *svg, const char *end, const char *id, int depth, uint32_t *rgb)
{
	char pat[160];
	if (depth > 4 || strlen(id) > 100)
		return 0;
	const char *at = NULL;
	for (int q = 0; q < 2 && !at; q++) {
		snprintf(pat, sizeof pat, q ? "id='%s'" : "id=\"%s\"", id);
		for (const char *h = strstr(svg, pat); h && !at; h = strstr(h + 1, pat))
			if (h > svg && isspace((unsigned char)h[-1]))
				at = h;
	}
	if (!at)
		return 0;
	const char *tag = at;
	while (tag > svg && *tag != '<')
		tag--;
	if (strncmp(tag, "<linearGradient", 15) && strncmp(tag, "<radialGradient", 15))
		return 0;
	const char *tend = memchr(tag, '>', (size_t)(end - tag));
	if (!tend)
		return 0;
	uint64_t r = 0, g = 0, b = 0;
	int n = 0;
	const char *p = tend + 1;
	if (tend[-1] != '/')
		for (;;) {
			while (p < end && isspace((unsigned char)*p))
				p++;
			if (end - p < 5 || strncmp(p, "<stop", 5))
				break;
			const char *se = memchr(p, '>', (size_t)(end - p));
			if (!se)
				break;
			char v[64];
			uint32_t c = 0;
			if (tag_value(p, se, "stop-color", v, sizeof v) && css_color(v, &c)) {
				r += c >> 16 & 255;
				g += c >> 8 & 255;
				b += c & 255;
				n++;
			} else if (!tag_value(p, se, "stop-color", v, sizeof v)) { /* the default stop colour is black */
				n++;
			}
			p = se + 1;
		}
	if (n == 0) { /* no stops here: they are inherited through href="#other" */
		char v[128];
		const char *h = tag_value(tag, tend, "xlink:href", v, sizeof v);
		if (!h)
			h = tag_value(tag, tend, "href", v, sizeof v);
		return h && h[0] == '#' && flat_color(svg, end, h + 1, depth + 1, rgb);
	}
	*rgb = (uint32_t)((r / (uint64_t)n) << 16 | (g / (uint64_t)n) << 8 | (b / (uint64_t)n));
	return 1;
}

/* MuPDF ignores <style> rules too (Illustrator exports fill:url(#..) as .st0{...} classes): the simple rules
 * ".name{props}" (also ".a,.b{props}") are copied into a style="props" attribute of every element with that class
 * (elements that have a style attribute already are left alone). Returns a new buffer (len updated), or NULL when
 * there is no such rule. */
#define CSS_RULES 64
struct css_rule {
	char name[48];
	char body[192];
};

static int css_parse(const char *s, size_t len, struct css_rule *r)
{
	const char *st = memmem(s, len, "<style", 6);
	const char *en = st ? memmem(st, len - (size_t)(st - s), "</style>", 8) : NULL;
	int n = 0;
	if (!st || !en || !(st = memchr(st, '>', (size_t)(en - st))))
		return 0;
	for (const char *p = st + 1; p < en && n < CSS_RULES;) {
		const char *ob = memchr(p, '{', (size_t)(en - p));
		const char *cb = ob ? memchr(ob, '}', (size_t)(en - ob)) : NULL;
		if (!cb)
			break;
		char body[192];
		size_t bl = (size_t)(cb - ob - 1);
		if (bl >= sizeof body)
			bl = sizeof body - 1;
		memcpy(body, ob + 1, bl);
		body[bl] = 0;
		for (const char *q = p; q < ob && n < CSS_RULES;) { /* the selector list */
			while (q < ob && (isspace((unsigned char)*q) || *q == ','))
				q++;
			const char *e = q;
			while (e < ob && *e != ',' && !isspace((unsigned char)*e))
				e++;
			if (*q == '.' && e - q > 1 && e - q < (long)sizeof r[0].name) {
				snprintf(r[n].name, sizeof r[n].name, "%.*s", (int)(e - q - 1), q + 1);
				snprintf(r[n].body, sizeof r[n].body, "%s", body);
				n++;
			}
			q = e > q ? e : q + 1;
		}
		p = cb + 1;
	}
	return n;
}

static char *svg_inline_css(const char *s, size_t *len)
{
	struct css_rule rules[CSS_RULES];
	int nr = css_parse(s, *len, rules);
	if (nr == 0)
		return NULL;
	size_t cap = *len * 2 + 4096, o = 0;
	char *out = malloc(cap);
	if (!out)
		return NULL;
	for (size_t i = 0; i < *len;) {
		if (s[i] != '<' || i + 1 >= *len || s[i + 1] == '/' || s[i + 1] == '!' || s[i + 1] == '?') {
			if (o + 2 > cap)
				break;
			out[o++] = s[i++];
			continue;
		}
		const char *te = memchr(s + i, '>', *len - i);
		if (!te)
			te = s + *len - 1;
		size_t tl = (size_t)(te - (s + i)) + 1;
		size_t nl = 1;
		while (nl < tl && !isspace((unsigned char)s[i + nl]) && s[i + nl] != '>' && s[i + nl] != '/')
			nl++;
		char style[512] = "", cls[128];
		if (tag_value(s + i, te, "class", cls, sizeof cls) && !memmem(s + i, tl, " style=", 7)) {
			for (char *t = strtok(cls, " "); t; t = strtok(NULL, " "))
				for (int k = 0; k < nr; k++)
					if (!strcmp(rules[k].name, t) && strlen(style) + strlen(rules[k].body) + 2 < sizeof style) {
						strcat(style, rules[k].body);
						strcat(style, ";");
					}
		}
		size_t add = style[0] ? strlen(style) + 9 : 0;
		if (o + tl + add + 2 > cap)
			break;
		memcpy(out + o, s + i, nl);
		o += nl;
		if (add)
			o += (size_t)sprintf(out + o, " style=\"%s\"", style);
		memcpy(out + o, s + i + nl, tl - nl);
		o += tl - nl;
		i += tl;
	}
	out[o] = 0;
	*len = o;
	return out;
}

/* Writes the fixed copy of svg to dst (CSS classes inlined, gradients flattened). Returns 1 when written, 0 when there was nothing to fix or on error
 * (the caller then renders the original). */
static int svg_flatten(const char *svg, const char *dst)
{
	FILE *f = fopen(svg, "rb");
	if (!f)
		return 0;
	char *buf = malloc(SVG_MAX + 1);
	size_t len = buf ? fread(buf, 1, SVG_MAX + 1, f) : 0;
	fclose(f);
	if (!buf || len == 0 || len > SVG_MAX || (!memmem(buf, len, "url(#", 5) && !memmem(buf, len, "<style", 6))) {
		free(buf);
		return 0;
	}
	buf[len] = 0;
	char *css = svg_inline_css(buf, &len);
	if (css) {
		free(buf);
		buf = css;
	}
	char *out = malloc(len + 1);
	if (!out) {
		free(buf);
		return 0;
	}
	size_t o = 0;
	for (size_t i = 0; i < len;) {
		if (!strncmp(buf + i, "url(#", 5)) {
			char *close = strchr(buf + i, ')');
			if (close && close - (buf + i) < 120) {
				char id[120];
				size_t il = (size_t)(close - (buf + i + 5));
				memcpy(id, buf + i + 5, il);
				id[il] = 0;
				uint32_t c;
				if (flat_color(buf, buf + len, id, 0, &c)) {
					o += (size_t)sprintf(out + o, "#%06x", c);
					i = (size_t)(close - buf) + 1;
					continue;
				}
			}
		}
		out[o++] = buf[i++];
	}
	FILE *w = fopen(dst, "wb");
	int ok = w && fwrite(out, 1, o, w) == o;
	if (w && fclose(w) != 0)
		ok = 0;
	free(buf);
	free(out);
	if (!ok)
		unlink(dst);
	return ok;
}

/* The PNG file for an Icon= value: the best size of the theme for want px. 1 when found. */
/* Renders svg to ~/.cache/flpanel/icons/NAME-SIZE.png with mutool (once; again when the SVG is newer) and puts that
 * path in out. 64 px for the panel's sizes, 128 px for larger ones: the PNG decoder scales down smoothly. The panel
 * ignores SIGCHLD, so the exit status is lost: the result is judged by the file (a PNG signature), and a renderer
 * that hangs is killed after 3 s. */
static int svg_render(const char *svg, const char *name, int want, char *out, size_t n)
{
	const char *mutool = getenv("FLPANEL_MUTOOL");
	if (!mutool || !*mutool)
		mutool = "/usr/bin/mutool";
	if (access(mutool, X_OK) != 0)
		return 0;
	const char *home = getenv("HOME"), *xc = getenv("XDG_CACHE_HOME");
	char dir[400], tmp[700], flat[720], old[700];
	if (xc && *xc) {
		if (!PATH(dir, "%s/flpanel/icons", xc))
			return 0;
	} else if (!home || !*home || !PATH(dir, "%s/.cache/flpanel/icons", home))
		return 0;
	for (char *p = dir + 1; *p; p++) /* mkdir -p */
		if (*p == '/') {
			*p = 0;
			mkdir(dir, 0755);
			*p = '/';
		}
	mkdir(dir, 0755);
	int size = want <= 64 ? 64 : 128;
	/* v2: version 1 files (rendered with gradients black) are never reused; the old one is removed */
	if (!path_fmt(out, n, "%s/%s-v2-%d.png", dir, name, size) || !PATH(tmp, "%s.%d.tmp", out, (int)getpid()) ||
	    !PATH(flat, "%s.svg", tmp))
		return 0;
	if (PATH(old, "%s/%s-%d.png", dir, name, size))
		unlink(old);
	struct stat ss, so;
	if (stat(svg, &ss) != 0)
		return 0;
	if (stat(out, &so) == 0 && so.st_size > 0 && so.st_mtime >= ss.st_mtime)
		return 1;
	char px[8];
	snprintf(px, sizeof px, "%d", size);
	if (svg_flatten(svg, flat))
		svg = flat;
	pid_t pid = fork();
	if (pid < 0) {
		unlink(flat);
		return 0;
	}
	if (pid == 0) {
		int nul = open("/dev/null", O_RDWR);
		if (nul >= 0) {
			dup2(nul, 0);
			dup2(nul, 1);
			dup2(nul, 2);
		}
		execl(mutool, "mutool", "draw", "-q", "-F", "png", "-c", "rgba", "-w", px, "-h", px, "-o", tmp, svg,
		      (char *)NULL);
		_exit(127);
	}
	for (int i = 0; i < 300; i++) { /* 3 s */
		pid_t r = waitpid(pid, NULL, WNOHANG);
		if (r == pid || (r < 0 && errno == ECHILD))
			break;
		if (i == 299) {
			kill(pid, SIGKILL);
			waitpid(pid, NULL, 0);
		}
		nanosleep(&(struct timespec){0, 10 * 1000 * 1000}, NULL);
	}
	unlink(flat);
	unsigned char sig[8] = {0};
	FILE *f = fopen(tmp, "rb");
	int ok = f && fread(sig, 1, 8, f) == 8 && !memcmp(sig, "\x89PNG\r\n\x1a\n", 8);
	if (f)
		fclose(f);
	if (ok && rename(tmp, out) == 0)
		return 1;
	unlink(tmp);
	return 0;
}

static int icon_file(const char *name, int want, char *out, size_t n)
{
	if (name[0] == '/') {
		size_t l = strlen(name);
		if (l > 4 && !strcmp(name + l - 4, ".svg")) {
			const char *base = strrchr(name, '/') + 1;
			char stem[NAME_LEN];
			snprintf(stem, sizeof stem, "%.*s", (int)(strlen(base) - 4), base);
			return access(name, R_OK) == 0 && svg_render(name, stem, want, out, n);
		}
		if (!path_fmt(out, n, "%s", name))
			return 0;
		return access(out, R_OK) == 0;
	}
	if (strchr(name, '/') || strstr(name, ".."))
		return 0;
	char stem[NAME_LEN]; /* Icon=foo.png names the theme icon foo */
	size_t nl = strlen(name);
	if (nl > 4 && (!strcmp(name + nl - 4, ".png") || !strcmp(name + nl - 4, ".svg"))) {
		snprintf(stem, sizeof stem, "%.*s", (int)(nl - 4), name);
		name = stem;
	}
	struct where w;
	where_init(&w);
	/* sizes: at or above want, ascending; then the smaller ones, largest first */
	int ord[N_SIZES], no = 0; /* every size (128 and 256 px were left out before) */
	for (int i = 0; i < N_SIZES; i++)
		if (theme_sizes[i] >= want)
			ord[no++] = theme_sizes[i];
	for (int i = N_SIZES - 1; i >= 0; i--)
		if (theme_sizes[i] < want)
			ord[no++] = theme_sizes[i];

	const char *themes[2];
	themes[0] = fl_conf_get("icon_theme", default_theme);
	themes[1] = "hicolor";
	for (int t = 0; t < 2; t++) {
		if (!themes[t][0] || strchr(themes[t], '/'))
			continue;
		for (int b = 0; b < 4; b++)
			for (int k = 0; k < no; k++)
				for (size_t c = 0; c < sizeof contexts / sizeof contexts[0]; c++) {
					char p[600];
					int s = ord[k];
					if (!PATH(p, "%s/%s/%dx%d/%s/%s.png", w.icons[b], themes[t], s, s, contexts[c], name))
						continue;
					if (access(p, R_OK) == 0) {
						snprintf(out, n, "%s", p);
						return 1;
					}
				}
	}
	/* HiDPI directories (48x48@2 holds 96 px): any PNG there is better than none */
	for (int t = 0; t < 2; t++) {
		if (!themes[t][0] || strchr(themes[t], '/'))
			continue;
		for (int b = 0; b < 4; b++)
			for (int k = 0; k < no; k++)
				for (size_t c = 0; c < sizeof contexts / sizeof contexts[0]; c++) {
					char p[600];
					int s = ord[k];
					if (!PATH(p, "%s/%s/%dx%d@2/%s/%s.png", w.icons[b], themes[t], s, s, contexts[c], name))
						continue;
					if (access(p, R_OK) == 0) {
						snprintf(out, n, "%s", p);
						return 1;
					}
				}
	}
	if (path_fmt(out, n, "%s/%s.png", w.pixmaps, name) && access(out, R_OK) == 0)
		return 1;
	/* no PNG anywhere: an SVG in the same themes (scalable/CONTEXT/NAME.svg) */
	for (int t = 0; t < 2; t++) {
		if (!themes[t][0] || strchr(themes[t], '/'))
			continue;
		for (int b = 0; b < 4; b++)
			for (size_t c = 0; c < sizeof contexts / sizeof contexts[0]; c++) {
				char p[600];
				if (PATH(p, "%s/%s/scalable/%s/%s.svg", w.icons[b], themes[t], contexts[c], name) &&
				    access(p, R_OK) == 0)
					return svg_render(p, name, want, out, n);
			}
	}
	return 0;
}

/* Decodes a PNG to want x want ARGB (straight alpha). Scaled down: the average of the source pixels each one covers
 * (area filter, alpha weighted), so a 64 px icon at 28 px is smooth; scaled up or equal: nearest. NULL on any error. */
static uint32_t *load_png(const char *path, int want)
{
	FILE *f = fopen(path, "rb");
	if (!f)
		return NULL;
	png_structp png = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
	png_infop info = png ? png_create_info_struct(png) : NULL;
	if (!info) {
		if (png)
			png_destroy_read_struct(&png, NULL, NULL);
		fclose(f);
		return NULL;
	}
	/* modified after setjmp: volatile, so the error path can free them */
	uint8_t *volatile src = NULL;
	png_bytepp volatile rows = NULL;
	uint32_t *volatile out = NULL;
	if (setjmp(png_jmpbuf(png)))
		goto done;

	png_init_io(png, f);
	png_read_info(png, info);
	png_uint_32 pw = 0, ph = 0;
	int bd = 0, ct = 0;
	png_get_IHDR(png, info, &pw, &ph, &bd, &ct, NULL, NULL, NULL);
	if (pw == 0 || ph == 0 || pw > SRC_MAX || ph > SRC_MAX)
		goto done;
	png_set_expand(png);
	png_set_interlace_handling(png);
	png_set_strip_16(png);
	if (ct == PNG_COLOR_TYPE_GRAY || ct == PNG_COLOR_TYPE_GRAY_ALPHA)
		png_set_gray_to_rgb(png);
	if (!(ct & PNG_COLOR_MASK_ALPHA) && !png_get_valid(png, info, PNG_INFO_tRNS))
		png_set_add_alpha(png, 0xff, PNG_FILLER_AFTER);
	png_read_update_info(png, info);
	if (png_get_channels(png, info) != 4)
		goto done;

	size_t rb = png_get_rowbytes(png, info);
	src = malloc(rb * ph);
	rows = malloc(sizeof(png_bytep) * ph);
	if (!src || !rows)
		goto done;
	for (png_uint_32 y = 0; y < ph; y++)
		rows[y] = src + y * rb;
	png_read_image(png, rows);

	out = malloc((size_t)want * want * sizeof *out);
	if (!out)
		goto done;
	if ((size_t)want < pw || (size_t)want < ph) {	/* down: area average */
		for (int y = 0; y < want; y++) {
			size_t sy0 = (size_t)y * ph / (size_t)want, sy1 = (size_t)(y + 1) * ph / (size_t)want;
			if (sy1 <= sy0)
				sy1 = sy0 + 1;
			for (int x = 0; x < want; x++) {
				size_t sx0 = (size_t)x * pw / (size_t)want, sx1 = (size_t)(x + 1) * pw / (size_t)want;
				if (sx1 <= sx0)
					sx1 = sx0 + 1;
				uint64_t sa = 0, sr = 0, sg = 0, sb = 0, n = 0;
				for (size_t yy = sy0; yy < sy1 && yy < ph; yy++)
					for (size_t xx = sx0; xx < sx1 && xx < pw; xx++) {
						const uint8_t *p = src + yy * rb + xx * 4;
						sa += p[3];
						sr += (uint64_t)p[0] * p[3];
						sg += (uint64_t)p[1] * p[3];
						sb += (uint64_t)p[2] * p[3];
						n++;
					}
				uint32_t a8 = n ? (uint32_t)(sa / n) : 0;
				uint32_t r8 = sa ? (uint32_t)(sr / sa) : 0, g8 = sa ? (uint32_t)(sg / sa) : 0, b8 = sa ? (uint32_t)(sb / sa) : 0;
				out[(size_t)y * want + x] = a8 << 24 | r8 << 16 | g8 << 8 | b8;
			}
		}
	} else {
		for (int y = 0; y < want; y++) {
			size_t sy = (size_t)y * ph / (size_t)want;
			for (int x = 0; x < want; x++) {
				size_t sx = (size_t)x * pw / (size_t)want;
				const uint8_t *p = src + sy * rb + sx * 4;
				out[(size_t)y * want + x] = (uint32_t)p[3] << 24 | (uint32_t)p[0] << 16 |
							    (uint32_t)p[1] << 8 | p[2];
			}
		}
	}
done:
	png_destroy_read_struct(&png, &info, NULL);
	fclose(f);
	free(src);
	free(rows);
	if (!out)
		return NULL;
	return out;
}

/* The decoded icon for an Icon= value at want px; NULL when none. Cached, misses too. */
static uint32_t *icon_pixels(const char *name, int want)
{
	if (strlen(name) >= NAME_LEN)
		return NULL;
	for (int i = 0; i < PX_SLOTS; i++)
		if (px_tab[i].used && px_tab[i].size == want && !strcmp(px_tab[i].name, name))
			return px_tab[i].px;
	char path[600];
	uint32_t *px = NULL;
	if (icon_file(name, want, path, sizeof path))
		px = load_png(path, want);
	struct px_slot *s = &px_tab[px_next];
	px_next = (px_next + 1) % PX_SLOTS;
	free(s->px);
	s->px = px;
	s->size = want;
	snprintf(s->name, sizeof s->name, "%s", name);
	s->used = 1;
	return px;
}

/* source over destination; the destination's alpha is kept where the source is see-through */
static uint32_t over(uint32_t d, uint32_t s)
{
	uint32_t a = s >> 24;
	if (a == 0)
		return d;
	if (a == 255)
		return s;
	uint32_t ia = 255 - a;
	uint32_t r = ((s >> 16 & 255) * a + (d >> 16 & 255) * ia + 127) / 255;
	uint32_t g = ((s >> 8 & 255) * a + (d >> 8 & 255) * ia + 127) / 255;
	uint32_t b = ((s & 255) * a + (d & 255) * ia + 127) / 255;
	uint32_t da = (d >> 24) * ia / 255;
	return (a + da) << 24 | r << 16 | g << 8 | b;
}

static void blit(fl_canvas *cv, const uint32_t *src, int size, int x, int y)
{
	int x0 = x > cv->clip.x ? x : cv->clip.x;
	int y0 = y > cv->clip.y ? y : cv->clip.y;
	int x1 = x + size < cv->clip.x + cv->clip.w ? x + size : cv->clip.x + cv->clip.w;
	int y1 = y + size < cv->clip.y + cv->clip.h ? y + size : cv->clip.y + cv->clip.h;
	for (int py = y0; py < y1; py++) {
		uint32_t *d = cv->px + (size_t)py * cv->stride;
		const uint32_t *s = src + (size_t)(py - y) * size;
		for (int px = x0; px < x1; px++)
			d[px] = over(d[px], s[px - x]);
	}
}

int icon_draw_name(fl_canvas *cv, const char *name, int x, int y, int size)
{
	if (!cv->px || !name || !name[0] || size < WANT_MIN || size > WANT_MAX)
		return 0;
	uint32_t *px = icon_pixels(name, size);
	if (!px)
		return 0;
	blit(cv, px, size, x, y);
	return 1;
}

int icon_draw_app(fl_canvas *cv, const char *app_id, int x, int y, int size)
{
	if (!cv->px || !app_id || size < WANT_MIN || size > WANT_MAX)
		return 0;
	return icon_draw_name(cv, app_icon(app_id), x, y, size);
}

void icons_flush(void)
{
	for (int i = 0; i < PX_SLOTS; i++) {
		free(px_tab[i].px);
		px_tab[i].px = NULL;
	}
	memset(px_tab, 0, sizeof px_tab);
	memset(app_tab, 0, sizeof app_tab);
	px_next = app_next = 0;
}
