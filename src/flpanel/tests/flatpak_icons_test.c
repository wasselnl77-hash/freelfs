/* flatpak_icons_test.c -- every real Flatpak icon on this host must decode to something visible.
 * SPDX-License-Identifier: Apache-2.0
 *
 * Usage: flatpak_icons_test SCRATCHDIR. HOME stays the real one (the Flatpak exports are read, never
 * written); the SVG cache goes under SCRATCHDIR. Skips when there are no Flatpak exports.
 */
#include <dirent.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include <flui.h>

#include "../icons.h"

static int fails, checked;

/* visible: some pixel with alpha and a colour channel above near-black; and not one flat colour only
 * when that colour is black */
static int visible(const uint32_t *px, int stride, int size)
{
	int lit = 0;
	for (int y = 0; y < size; y++)
		for (int x = 0; x < size; x++) {
			uint32_t v = px[y * stride + x];
			uint32_t a = v >> 24, r = v >> 16 & 255, g = v >> 8 & 255, b = v & 255;
			if (a > 32 && (r > 24 || g > 24 || b > 24))
				lit++;
		}
	return lit * 40 >= size * size; /* at least 2.5 % of the square is lit */
}

static void draw_check(const char *name, const char *what, int size)
{
	static uint32_t pix[48 * 48];
	memset(pix, 0, sizeof pix);
	fl_canvas cv = {.px = pix, .w = 48, .h = 48, .stride = 48, .clip = {0, 0, size, size}};
	int got = icon_draw_name(&cv, name, 0, 0, size);
	int ok = got && visible(pix, 48, size);
	/* nothing may be drawn outside the wanted square */
	for (int y = 0; y < 48 && ok; y++)
		for (int x = 0; x < 48; x++)
			if ((x >= size || y >= size) && pix[y * 48 + x])
				ok = 0;
	checked++;
	if (!ok) {
		printf("FAIL %s at %d px (%s)\n", what, size, got ? "black or empty" : "not found");
		fails++;
	}
	icons_flush();
}

static void each_icon(const char *dir, const char *ext)
{
	DIR *d = opendir(dir);
	if (!d)
		return;
	struct dirent *e;
	while ((e = readdir(d))) {
		size_t l = strlen(e->d_name), x = strlen(ext);
		if (l <= x || strcmp(e->d_name + l - x, ext))
			continue;
		if (l > 13 && !strcmp(e->d_name + l - 13, "-symbolic.svg"))
			continue;
		char path[700];
		snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
		for (int s = 16; s <= 48; s += 16)
			draw_check(path, path, s);
		draw_check(path, path, 28);
	}
	closedir(d);
}

int main(int argc, char **argv)
{
	if (argc != 2) {
		fprintf(stderr, "usage: flatpak_icons_test SCRATCHDIR\n");
		return 2;
	}
	const char *home = getenv("HOME");
	char share[600], cache[600], conf[600], path[700];
	snprintf(share, sizeof share, "%s/.local/share/flatpak/exports/share", home ? home : "");
	snprintf(cache, sizeof cache, "%s/cache", argv[1]);
	snprintf(conf, sizeof conf, "%s/no-such-desktop.conf", argv[1]);
	mkdir(argv[1], 0755);
	setenv("XDG_CACHE_HOME", cache, 1);
	setenv("FLUI_CONF", conf, 1);
	unsetenv("XDG_DATA_HOME");
	unsetenv("FLPANEL_ROOT");

	snprintf(path, sizeof path, "%s/icons/hicolor", share);
	struct stat st;
	if (stat(path, &st)) {
		printf("skip: no Flatpak exports in %s\n", share);
		return 0;
	}
	DIR *d = opendir(path);
	struct dirent *e;
	while (d && (e = readdir(d))) {
		char sub[900];
		if (e->d_name[0] == '.')
			continue;
		snprintf(sub, sizeof sub, "%s/icons/hicolor/%s/apps", share, e->d_name);
		each_icon(sub, ".png");
		each_icon(sub, ".svg");
	}
	if (d)
		closedir(d);

	/* every exported .desktop: its app id (the file name, as the panel gets it) must give a visible icon */
	snprintf(path, sizeof path, "%s/applications", share);
	d = opendir(path);
	while (d && (e = readdir(d))) {
		size_t l = strlen(e->d_name);
		if (l < 9 || strcmp(e->d_name + l - 8, ".desktop"))
			continue;
		char id[200], f[900], line[512], icon[200] = "";
		snprintf(id, sizeof id, "%.*s", (int)(l - 8), e->d_name);
		snprintf(f, sizeof f, "%s/%s", path, e->d_name);
		FILE *fp = fopen(f, "r");
		while (fp && fgets(line, sizeof line, fp))
			if (!strncmp(line, "Icon=", 5)) {
				snprintf(icon, sizeof icon, "%s", line + 5);
				icon[strcspn(icon, "\r\n")] = 0;
				break;
			}
		if (fp)
			fclose(fp);
		if (!icon[0] || icon[0] == '/')
			continue;
		static uint32_t pix[48 * 48];
		for (int s = 28; s <= 48; s += 20) {
			memset(pix, 0, sizeof pix);
			fl_canvas cv = {.px = pix, .w = 48, .h = 48, .stride = 48, .clip = {0, 0, 48, 48}};
			int got = icon_draw_app(&cv, id, 0, 0, s);
			checked++;
			if (!got || !visible(pix, 48, s)) {
				printf("FAIL app %s (Icon=%s) at %d px (%s)\n", id, icon, s, got ? "black or empty" : "not found");
				fails++;
			}
			icons_flush();
		}
	}
	if (d)
		closedir(d);
	printf("%s (%d checks, %d failed)\n", fails ? "FAILED" : "all Flatpak icon tests passed", checked, fails);
	return fails ? 1 : 0;
}
