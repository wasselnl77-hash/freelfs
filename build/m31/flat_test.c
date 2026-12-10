/* Host test of src/flui/flflat.h: every named flat icon draws filled, two-tone shapes inside its 24 px box, and an unknown name
 * gives no icon. Prints "ok NAME" / "FAIL NAME ..."; exit 1 when any failed. Built against the rootfs sysroot by host.sh. */
#include <flflat.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
	static const char *const names[] = {"general", "display", "mouse", "keyboard", "workspaces", "clock", "wifi", "bluetooth",
	                                    "printer", "snapshots", "about", "presets", "colours", "fonts", "windows", "panel",
	                                    "animations", "boot", "home", "folder", "desktop", "documents", "downloads", "music",
	                                    "pictures", "videos", "trash", "drive"};
	int bad = 0;
	const uint32_t BG = 0xff101010u;
	for (size_t i = 0; i < sizeof names / sizeof *names; i++) {
		enum { S = 24, PAD = 4, W = S + 2 * PAD };
		uint32_t px[W * W];
		for (int k = 0; k < W * W; k++)
			px[k] = BG;
		fl_canvas cv = {.px = px, .w = W, .h = W, .stride = W, .clip = {0, 0, W, W}};
		const struct fl_flat_part *p = fl_flat_named(names[i]);
		if (!p) {
			printf("FAIL %s: no such icon\n", names[i]);
			bad++;
			continue;
		}
		fl_flat_draw(&cv, p, PAD, PAD, S, 0, BG);
		int inside = 0, outside = 0, acc = 0;
		for (int y = 0; y < W; y++)
			for (int x = 0; x < W; x++) {
				uint32_t c = px[y * W + x];
				if (c == BG)
					continue;
				if (x < PAD || y < PAD || x >= PAD + S || y >= PAD + S)
					outside++;
				else
					inside++;
				if (((c >> 8) & 0xff) > ((c >> 16) & 0xff) + 30)	/* the accent is green */
					acc++;
			}
		int mono = !strcmp(names[i], "keyboard") || !strcmp(names[i], "bluetooth") || !strcmp(names[i], "about");	/* grey and white only, as in A2c */
		if (inside < 80 || outside || (!mono && acc < 6)) {
			printf("FAIL %s: %d px inside, %d outside the box, %d accent px\n", names[i], inside, outside, acc);
			bad++;
		} else {
			printf("ok %s (%d px, %d accent)\n", names[i], inside, acc);
		}
	}
	if (argc > 1) {	/* a contact sheet (PPM) of every icon at 64 px, for looking at */
		enum { CELL = 80, COLS = 7, ROWS = 4, SW = CELL * COLS, SH = CELL * ROWS };
		static uint32_t sheet[SW * SH];
		for (int k = 0; k < SW * SH; k++)
			sheet[k] = 0xff272c33u;
		fl_canvas sc = {.px = sheet, .w = SW, .h = SH, .stride = SW, .clip = {0, 0, SW, SH}};
		for (size_t i = 0; i < sizeof names / sizeof *names; i++)
			fl_flat_draw(&sc, fl_flat_named(names[i]), (int)(i % COLS) * CELL + 8, (int)(i / COLS) * CELL + 8, 64, i % 2, 0xff272c33u);
		FILE *f = fopen(argv[1], "wb");
		if (f) {
			fprintf(f, "P6\n%d %d\n255\n", SW, SH);
			for (int k = 0; k < SW * SH; k++)
				fputc((sheet[k] >> 16) & 255, f), fputc((sheet[k] >> 8) & 255, f), fputc(sheet[k] & 255, f);
			fclose(f);
		}
	}
	if (fl_flat_named("nonsense") || fl_flat_named(NULL)) {
		printf("FAIL an unknown name returned an icon\n");
		bad++;
	}
	return bad ? 1 : 0;
}
