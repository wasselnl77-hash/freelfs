/* icons_test.c -- the icon lookup (icons.c) against a fake tree, no display.
 * SPDX-License-Identifier: Apache-2.0
 *
 * Usage: icons_test SCRATCHDIR (an empty directory). HOME and FLPANEL_ROOT point inside it, so the
 * host's own icons and .desktop files are never looked at. Build and run: make icons-test.
 */
#include <errno.h>
#include <png.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include <flui.h>

#include "../icons.h"

static int fails;

#define CHECK(cond, what)                                   \
	do {                                                \
		if (cond)                                   \
			printf("ok   %s\n", what);          \
		else {                                      \
			printf("FAIL %s\n", what);          \
			fails++;                            \
		}                                           \
	} while (0)

static char base[512];

static void mkdir_p(const char *path)
{
	char buf[600];
	snprintf(buf, sizeof buf, "%s", path);
	for (char *s = buf + 1; *s; s++)
		if (*s == '/') {
			*s = 0;
			if (mkdir(buf, 0755) && errno != EEXIST)
				exit(2);
			*s = '/';
		}
	if (mkdir(buf, 0755) && errno != EEXIST)
		exit(2);
}

/* a file under the scratch tree: the directory is made, the content written */
static void put(const char *rel, const char *text)
{
	char path[700], dir[700];
	snprintf(path, sizeof path, "%s/%s", base, rel);
	snprintf(dir, sizeof dir, "%s", path);
	char *slash = strrchr(dir, '/');
	if (slash) {
		*slash = 0;
		mkdir_p(dir);
	}
	FILE *f = fopen(path, "w");
	if (!f)
		exit(2);
	fputs(text, f);
	fclose(f);
}

/* a w x h PNG, every pixel the same: gray (RGB) when gray is set, else opaque r,g,b */
static void put_png(const char *rel, int w, int h, int gray, uint8_t r, uint8_t g, uint8_t b)
{
	char path[700], dir[700];
	snprintf(path, sizeof path, "%s/%s", base, rel);
	snprintf(dir, sizeof dir, "%s", path);
	char *slash = strrchr(dir, '/');
	if (slash) {
		*slash = 0;
		mkdir_p(dir);
	}
	FILE *f = fopen(path, "wb");
	if (!f)
		exit(2);
	png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
	png_infop info = png_create_info_struct(png);
	if (setjmp(png_jmpbuf(png)))
		exit(2);
	png_init_io(png, f);
	png_set_IHDR(png, info, w, h, 8, gray ? PNG_COLOR_TYPE_GRAY : PNG_COLOR_TYPE_RGB, PNG_INTERLACE_NONE,
		     PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
	png_write_info(png, info);
	uint8_t *row = malloc((size_t)w * 3);
	for (int x = 0; x < w; x++) {
		if (gray)
			row[x] = r;
		else {
			row[x * 3] = r;
			row[x * 3 + 1] = g;
			row[x * 3 + 2] = b;
		}
	}
	for (int y = 0; y < h; y++)
		png_write_row(png, row);
	free(row);
	png_write_end(png, NULL);
	png_destroy_write_struct(&png, &info);
	fclose(f);
}


/* a w x h PNG of colour type "type" (palette, gray+alpha, RGBA), 8 or 16 bit, optionally Adam7 interlaced, every
 * pixel the colour (r, g, b); palette: index 1 holds it (index 0 is transparent when trns is set) */
static void put_png_type(const char *rel, int w, int h, int type, int depth, int interlace, int trns, uint8_t r,
			 uint8_t g, uint8_t b)
{
	char path[700], dir[700];
	snprintf(path, sizeof path, "%s/%s", base, rel);
	snprintf(dir, sizeof dir, "%s", path);
	*strrchr(dir, '/') = 0;
	mkdir_p(dir);
	FILE *f = fopen(path, "wb");
	if (!f)
		exit(2);
	png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
	png_infop info = png_create_info_struct(png);
	if (setjmp(png_jmpbuf(png)))
		exit(2);
	png_init_io(png, f);
	png_set_IHDR(png, info, w, h, depth, type, interlace ? PNG_INTERLACE_ADAM7 : PNG_INTERLACE_NONE,
		     PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
	if (type == PNG_COLOR_TYPE_PALETTE) {
		png_color pal[2] = {{0, 0, 0}, {r, g, b}};
		png_set_PLTE(png, info, pal, 2);
		if (trns) {
			png_byte a[2] = {0, 255};
			png_set_tRNS(png, info, a, 2, NULL);
		}
	}
	png_write_info(png, info);
	int passes = interlace ? png_set_interlace_handling(png) : 1;
	size_t bpp = type == PNG_COLOR_TYPE_PALETTE ? 1 : type == PNG_COLOR_TYPE_GRAY_ALPHA ? 2 * depth / 8 : 4 * depth / 8;
	uint8_t *row = malloc((size_t)w * bpp);
	for (int x = 0; x < w; x++) {
		uint8_t *p = row + (size_t)x * bpp;
		if (type == PNG_COLOR_TYPE_PALETTE)
			*p = 1;
		else if (type == PNG_COLOR_TYPE_GRAY_ALPHA) {
			for (size_t k = 0; k < bpp; k++)
				p[k] = k < bpp / 2 ? r : 0xff;
		} else if (depth == 16) {
			uint8_t c[4] = {r, g, b, 0xff};
			for (int k = 0; k < 4; k++)
				p[2 * k] = p[2 * k + 1] = c[k];
		} else {
			p[0] = r, p[1] = g, p[2] = b, p[3] = 0xff;
		}
	}
	for (int pass = 0; pass < passes; pass++)
		for (int y = 0; y < h; y++)
			png_write_row(png, row);
	free(row);
	png_write_end(png, NULL);
	png_destroy_write_struct(&png, &info);
	fclose(f);
}

static uint32_t at(const uint32_t *px, int stride, int x, int y)
{
	return px[y * stride + x];
}

int main(int argc, char **argv)
{
	if (argc != 2) {
		fprintf(stderr, "usage: icons_test SCRATCHDIR\n");
		return 2;
	}
	snprintf(base, sizeof base, "%s", argv[1]);

	char home[600], root[600], conf[600];
	snprintf(home, sizeof home, "%s/home", base);
	snprintf(root, sizeof root, "%s/root", base);
	snprintf(conf, sizeof conf, "%s/no-such-desktop.conf", base);
	setenv("HOME", home, 1);
	unsetenv("XDG_DATA_HOME");
	unsetenv("XDG_CACHE_HOME"); /* the SVG cache goes under the fake HOME, never the real one */
	setenv("FLPANEL_ROOT", root, 1);
	setenv("FLUI_CONF", conf, 1);

	/* the user's .desktop: app_id ftest-app -> Papirus icon ftest-icon (only at 32 px) */
	put("home/.local/share/applications/ftest-app.desktop",
	    "[Desktop Entry]\nName=Test\nExec=true\nIcon=ftest-icon\n");
	put_png("home/.local/share/icons/Papirus/32x32/apps/ftest-icon.png", 32, 32, 0, 255, 0, 0);
	/* hicolor only, 48 px: found for a 16 px icon by going up */
	put("root/usr/share/applications/ftest-hc.desktop", "[Desktop Entry]\nIcon=ftest-hc\n");
	put_png("root/usr/share/icons/hicolor/48x48/apps/ftest-hc.png", 48, 48, 0, 0, 0, 255);
	/* a Flatpak export: 128 px only, for a 32 px icon going down; the Icon= has the app id */
	put("root/var/lib/flatpak/exports/share/applications/org.test.Flat.desktop",
	    "[Desktop Entry]\nIcon=org.test.Flat\n[Desktop Action new]\nIcon=other\n");
	put_png("root/var/lib/flatpak/exports/share/icons/hicolor/128x128/apps/org.test.Flat.png", 128, 128, 0,
		0, 255, 0);
	/* an absolute Icon= (a gray PNG, the gray-to-RGB path) and an entry without Icon= */
	put_png("abs/gray.png", 8, 8, 1, 128, 0, 0);
	char abs[600], line[700];
	snprintf(abs, sizeof abs, "%s/abs/gray.png", base);
	snprintf(line, sizeof line, "[Desktop Entry]\nIcon=%s\n", abs);
	put("root/usr/share/applications/ftest-abs.desktop", line);
	put("root/usr/share/applications/ftest-noicon.desktop", "[Desktop Entry]\nName=None\n");
	/* only a 256 px PNG (the size list used to stop at 64 px) */
	put("root/usr/share/applications/ftest-256.desktop", "[Desktop Entry]\nIcon=ftest-256\n");
	put_png("root/usr/share/icons/hicolor/256x256/apps/ftest-256.png", 256, 256, 0, 255, 255, 0);
	/* a Flatpak app that exports only an SVG (like org.vinegarhq.Sober): rendered with mutool */
	put("root/var/lib/flatpak/exports/share/applications/org.test.Svg.desktop", "[Desktop Entry]\nIcon=org.test.Svg\n");
	put("root/var/lib/flatpak/exports/share/icons/hicolor/scalable/apps/org.test.Svg.svg",
	    "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"64\" height=\"64\">"
	    "<rect width=\"64\" height=\"64\" fill=\"#ff00ff\"/></svg>\n");

	/* PNG flavours Flathub ships: palette (+ tRNS), gray+alpha, 16-bit RGBA, interlaced, 512 px */
	put("root/usr/share/applications/ftest-pal.desktop", "[Desktop Entry]\nIcon=ftest-pal\n");
	put_png_type("root/usr/share/icons/hicolor/64x64/apps/ftest-pal.png", 64, 64, PNG_COLOR_TYPE_PALETTE, 8, 0, 0, 255, 128, 0);
	put("root/usr/share/applications/ftest-palt.desktop", "[Desktop Entry]\nIcon=ftest-palt\n");
	put_png_type("root/usr/share/icons/hicolor/64x64/apps/ftest-palt.png", 64, 64, PNG_COLOR_TYPE_PALETTE, 8, 0, 1, 255, 128, 0);
	put("root/usr/share/applications/ftest-ga.desktop", "[Desktop Entry]\nIcon=ftest-ga\n");
	put_png_type("root/usr/share/icons/hicolor/64x64/apps/ftest-ga.png", 64, 64, PNG_COLOR_TYPE_GRAY_ALPHA, 8, 0, 0, 200, 0, 0);
	put("root/usr/share/applications/ftest-16.desktop", "[Desktop Entry]\nIcon=ftest-16\n");
	put_png_type("root/usr/share/icons/hicolor/64x64/apps/ftest-16.png", 64, 64, PNG_COLOR_TYPE_RGB_ALPHA, 16, 0, 0, 255, 128, 0);
	put("root/usr/share/applications/ftest-il.desktop", "[Desktop Entry]\nIcon=ftest-il\n");
	put_png_type("root/usr/share/icons/hicolor/64x64/apps/ftest-il.png", 64, 64, PNG_COLOR_TYPE_RGB_ALPHA, 8, 1, 0, 255, 128, 0);
	put("root/usr/share/applications/ftest-512.desktop", "[Desktop Entry]\nIcon=ftest-512\n");
	put_png_type("root/usr/share/icons/hicolor/512x512/apps/ftest-512.png", 512, 512, PNG_COLOR_TYPE_RGB_ALPHA, 8, 0, 0, 255, 128, 0);
	/* only a HiDPI directory (48x48@2 = 96 px) */
	put("root/usr/share/applications/ftest-at2.desktop", "[Desktop Entry]\nIcon=ftest-at2\n");
	put_png_type("root/usr/share/icons/hicolor/48x48@2/apps/ftest-at2.png", 96, 96, PNG_COLOR_TYPE_RGB_ALPHA, 8, 0, 0, 255, 128, 0);
	/* app_id != file name: Firefox says "firefox", Xwayland windows give the X11 class */
	put("root/var/lib/flatpak/exports/share/applications/org.mozilla.firefox.desktop",
	    "[Desktop Entry]\nName=Firefox\nIcon=org.mozilla.firefox\n");
	put_png_type("root/var/lib/flatpak/exports/share/icons/hicolor/128x128/apps/org.mozilla.firefox.png", 128, 128, PNG_COLOR_TYPE_RGB_ALPHA, 8, 0, 0, 255, 128, 0);
	put("root/var/lib/flatpak/exports/share/applications/com.spotify.Client.desktop",
	    "[Desktop Entry]\nName=Spotify\nIcon=com.spotify.Client\nStartupWMClass=spotify\n");
	put_png_type("root/var/lib/flatpak/exports/share/icons/hicolor/128x128/apps/com.spotify.Client.png", 128, 128, PNG_COLOR_TYPE_RGB_ALPHA, 8, 0, 0, 30, 215, 96);
	put("root/var/lib/flatpak/exports/share/applications/com.vscodium.codium.desktop",
	    "[Desktop Entry]\nName=VSCodium\nIcon=vscodium-icon.png\nStartupWMClass=VSCodium\n");
	put_png_type("root/var/lib/flatpak/exports/share/icons/hicolor/128x128/apps/vscodium-icon.png", 128, 128, PNG_COLOR_TYPE_RGB_ALPHA, 8, 0, 0, 40, 100, 200);
	/* a gradient fill: MuPDF paints it black, so it is flattened to the stops' average */
	put("root/var/lib/flatpak/exports/share/applications/org.test.Grad.desktop", "[Desktop Entry]\nIcon=org.test.Grad\n");
	put("root/var/lib/flatpak/exports/share/icons/hicolor/scalable/apps/org.test.Grad.svg",
	    "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"64\" height=\"64\"><style>.c{fill:url(#g2)}</style><defs>"
	    "<linearGradient id=\"g1\"><stop offset=\"0\" stop-color=\"#ff0000\"/><stop offset=\"1\" style=\"stop-color:#ff0000\"/></linearGradient>"
	    "<linearGradient\n\tid=\"g2\" xlink:href=\"#g1\"/></defs><rect width=\"64\" height=\"64\" class=\"c\"/></svg>\n");

	static uint32_t pix[64 * 64];
	memset(pix, 0, sizeof pix);
	fl_canvas cv = {.px = pix, .w = 64, .h = 64, .stride = 64, .clip = {0, 0, 64, 64}};

	CHECK(icon_draw_app(&cv, "ftest-app", 0, 0, 16) == 1, "user .desktop Icon= drawn at 16 px");
	CHECK(at(pix, 64, 8, 8) == 0xffff0000u, "Papirus 32 px scaled to 16: red at the centre");
	CHECK(at(pix, 64, 16, 0) == 0u, "nothing drawn outside the 16 px square");

	CHECK(icon_draw_app(&cv, "ftest-hc", 16, 0, 16) == 1, "hicolor 48 px found for a 16 px icon");
	CHECK(at(pix, 64, 24, 8) == 0xff0000ffu, "hicolor icon: blue at the centre");

	CHECK(icon_draw_app(&cv, "org.test.Flat", 32, 0, 32) == 1, "Flatpak export icon (128 px) at 32 px");
	CHECK(at(pix, 64, 48, 16) == 0xff00ff00u, "Flatpak icon: green at the centre");

	CHECK(icon_draw_name(&cv, abs, 0, 32, 16) == 1, "absolute Icon= path drawn");
	CHECK(at(pix, 64, 8, 40) == 0xff808080u, "gray PNG converted to RGB: grey 128 at the centre");

	CHECK(icon_draw_app(&cv, "ftest-noicon", 48, 32, 16) == 0, "a .desktop without Icon= gives 0 (glyph)");
	CHECK(icon_draw_app(&cv, "no-such-app", 48, 32, 16) == 0, "an unknown app_id gives 0 (glyph)");
	CHECK(icon_draw_app(&cv, "../ftest-app", 48, 32, 16) == 0, "an app_id with a slash is refused");
	CHECK(icon_draw_app(&cv, "ftest-app", 0, 0, 64) == 0, "sizes outside 16..48 are refused");

	CHECK(icon_draw_app(&cv, "ftest-256", 16, 32, 16) == 1, "a 256 px only icon is found for 16 px");
	CHECK(at(pix, 64, 24, 40) == 0xffffff00u, "256 px icon: yellow at the centre");


	/* colour types, sizes, HiDPI */
	static const char *const flav[] = {"ftest-pal", "ftest-palt", "ftest-16", "ftest-il", "ftest-512", "ftest-at2"};
	for (int i = 0; i < 6; i++) {
		char what[100];
		memset(pix, 0, sizeof pix);
		snprintf(what, sizeof what, "%s decodes (orange, not black)", flav[i]);
		CHECK(icon_draw_app(&cv, flav[i], 0, 0, 32) == 1 && at(pix, 64, 16, 16) == 0xffff8000u, what);
	}
	memset(pix, 0, sizeof pix);
	CHECK(icon_draw_app(&cv, "ftest-ga", 0, 0, 32) == 1 && at(pix, 64, 16, 16) == 0xffc8c8c8u, "gray+alpha PNG: grey 200, opaque");

	/* app_id -> .desktop when the names differ */
	memset(pix, 0, sizeof pix);
	CHECK(icon_draw_app(&cv, "firefox", 0, 0, 32) == 1 && at(pix, 64, 16, 16) == 0xffff8000u, "app_id firefox -> org.mozilla.firefox.desktop");
	memset(pix, 0, sizeof pix);
	CHECK(icon_draw_app(&cv, "Firefox", 0, 0, 32) == 1 && at(pix, 64, 16, 16) == 0xffff8000u, "X11 class Firefox -> org.mozilla.firefox.desktop");
	memset(pix, 0, sizeof pix);
	CHECK(icon_draw_app(&cv, "org.mozilla.firefox", 0, 0, 32) == 1 && at(pix, 64, 16, 16) == 0xffff8000u, "app_id org.mozilla.firefox (exact file)");
	memset(pix, 0, sizeof pix);
	CHECK(icon_draw_app(&cv, "Spotify", 0, 0, 32) == 1 && at(pix, 64, 16, 16) == 0xff1ed760u, "X11 class Spotify -> StartupWMClass=spotify (any case)");
	memset(pix, 0, sizeof pix);
	CHECK(icon_draw_app(&cv, "VSCodium", 0, 0, 32) == 1 && at(pix, 64, 16, 16) == 0xff2864c8u, "class VSCodium -> StartupWMClass, Icon=name.png");
	CHECK(icon_draw_app(&cv, "nothing-like-it", 0, 0, 32) == 0, "an app_id that matches no file still gives 0");

	if (getenv("FLPANEL_MUTOOL")) {
		CHECK(icon_draw_app(&cv, "org.test.Svg", 0, 48, 16) == 1, "an SVG-only Flatpak icon is rendered");
		CHECK(at(pix, 64, 8, 56) == 0xffff00ffu, "SVG icon: magenta at the centre");
		char cached[700];
		snprintf(cached, sizeof cached, "%s/.cache/flpanel/icons/org.test.Svg-v2-64.png", home);
		struct stat st;
		CHECK(stat(cached, &st) == 0 && st.st_size > 0, "the rendered SVG is cached as a PNG");
		memset(pix, 0, sizeof pix);
		CHECK(icon_draw_app(&cv, "org.test.Grad", 0, 0, 32) == 1 && at(pix, 64, 16, 16) == 0xffff0000u,
		      "a gradient-filled SVG is flat red, not black");
		put("home/.cache/flpanel/icons/org.test.Old-64.png", "x");
		put("root/var/lib/flatpak/exports/share/applications/org.test.Old.desktop", "[Desktop Entry]\nIcon=org.test.Old\n");
		put("root/var/lib/flatpak/exports/share/icons/hicolor/scalable/apps/org.test.Old.svg",
		    "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"8\" height=\"8\"><rect width=\"8\" height=\"8\" fill=\"#00ffff\"/></svg>\n");
		memset(pix, 0, sizeof pix);
		CHECK(icon_draw_app(&cv, "org.test.Old", 0, 0, 16) == 1 && at(pix, 64, 8, 8) == 0xff00ffffu, "a version 1 cache file is not reused");
		snprintf(cached, sizeof cached, "%s/.cache/flpanel/icons/org.test.Old-64.png", home);
		CHECK(stat(cached, &st) != 0, "and it is removed");
	} else
		printf("skip SVG icons (FLPANEL_MUTOOL not set)\n");

	fl_canvas dry = {.px = NULL, .w = 64, .h = 64, .stride = 64, .clip = {0, 0, 64, 64}};
	CHECK(icon_draw_app(&dry, "ftest-app", 0, 0, 16) == 0, "a dry pass (no pixels) draws nothing");

	icons_flush();
	memset(pix, 0, sizeof pix);
	CHECK(icon_draw_app(&cv, "ftest-app", 0, 0, 16) == 1, "after icons_flush the lookup runs again");
	CHECK(at(pix, 64, 8, 8) == 0xffff0000u, "and gives the same pixels");

	printf("%s (%d failed)\n", fails ? "FAILED" : "all icon tests passed", fails);
	return fails ? 1 : 0;
}
