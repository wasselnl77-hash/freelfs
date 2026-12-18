/* flflat.h -- the flat two-tone sidebar icons of Settings, Themes and Files (header only)
 *
 * Each icon is a list of parts on a 24 x 24 grid: a tone, then SVG path data. Tone 0 is grey (the text colour when the
 * entry is active, else dim), 1 the accent, 2 the strong text colour, 3 the background of the sidebar (BG, for cut-outs).
 * They are drawn like the app icons of docs/brand/icons: filled shapes, sharp corners, no outlines.
 *
 *     fl_flat_draw(&ui->cv, fl_flat_named("home"), x, y, 20, active, fl_th.bg);
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef FLFLAT_H
#define FLFLAT_H

#include <flui.h>
#include <string.h>

struct fl_flat_part {
	int tone;
	const char *d; /* NULL ends the list */
};

#define FLAT(name, ...) static const struct fl_flat_part flat_##name[] = {__VA_ARGS__, {-1, NULL}}
#define CIRCLE24 "M2 12a10 10 0 1 0 20 0a10 10 0 1 0 -20 0z"

/* Settings */
FLAT(general, {0, "M2 5h20v3H2zM2 10.5h20v3H2zM2 16h20v3H2z"}, {1, "M14 3h5v7h-5zM5 8.5h5v7H5zM12 14h5v7h-5z"});
FLAT(display, {0, "M2 4h20v14H2zM8 19.5h8V22H8z"}, {1, "M4.5 6.5h15v9h-15z"});
FLAT(mouse, {0, "M12 2C8 2 5.5 4.6 5.5 8.5v7C5.5 19.2 8.3 22 12 22s6.5-2.8 6.5-6.5v-7C18.5 4.6 16 2 12 2z"},
     {1, "M5.5 8.5C5.5 4.6 8 2 11.2 2v8.5H5.5z"});
FLAT(keyboard, {0, "M2 5.5h20v13H2z"},
     {3, "M4.5 8h3v2.5h-3zM9 8h3v2.5H9zM13.5 8h3v2.5h-3zM18 8h1.8v2.5H18zM4.5 12h3v2.5h-3zM9 12h3v2.5H9zM13.5 12h3v2.5h-3zM18 12h1.8v2.5H18zM6.5 16h11v1.5h-11z"});
FLAT(workspaces, {0, "M2.5 2.5h9v9h-9zM2.5 12.5h9v9h-9zM12.5 12.5h9v9h-9z"}, {1, "M12.5 2.5h9v9h-9z"});
FLAT(clock, {1, CIRCLE24}, {3, "M11 5.5h2v6.6l4 2.4-1 1.7-5-3z"});
FLAT(wifi, {0, "M12 21.5L1.2 8.2a15.2 15.2 0 0 1 21.6 0z"}, {1, "M12 21.5L6.4 14.6a8 8 0 0 1 11.2 0z"});
FLAT(bluetooth, {0, "M1.5 12a10.5 10.5 0 1 0 21 0a10.5 10.5 0 1 0 -21 0z"},
     {2, "M11 5.5v5L8.2 7.7 7 8.9l3.6 3.6L7 16.1l1.2 1.2 2.8-2.8v5L16 14.3l-2.9-1.8L16 10.7zM13 9l1 .8-1 .8zM13 14.4l1 .8-1 .8z"});
FLAT(printer, {0, "M2.5 9h19v9h-19z"}, {2, "M6.5 3h11v6h-11zM6.5 14h11v7h-11z"}, {1, "M17.5 11h2v2h-2z"});
FLAT(snapshots, {0, "M2 12.5l10 5 10-5v3l-10 5-10-5z"}, {1, "M12 3l10 5-10 5L2 8z"});
FLAT(power, {0, "M2 7h17v10H2z"}, {1, "M4.5 9.5h8v5h-8z"}, {0, "M20 10h2.5v4H20z"});
FLAT(about, {0, CIRCLE24}, {2, "M10.8 10.5h2.4V18h-2.4zM10.4 5.8a1.6 1.6 0 1 0 3.2 0a1.6 1.6 0 1 0 -3.2 0z"});

/* Themes */
FLAT(presets, {0, "M2 3h20v5H2zM2 16h20v5H2z"}, {1, "M2 9.5h20v5H2z"});
FLAT(colours, {0, CIRCLE24}, {1, "M12 2a10 10 0 0 1 0 20z"});
FLAT(fonts, {0, "M3 21L10.5 3h3L21 21h-3.2L12 6.5 6.2 21z"}, {1, "M7.2 14.5h9.6V17H7.2z"});
FLAT(windows, {0, "M2 4h20v16H2z"}, {1, "M2 4h20v4H2z"}, {3, "M4 10h16v8H4z"});
FLAT(panel, {0, "M2 3h20v18H2z"}, {1, "M2 16h20v5H2z"});
FLAT(animations, {0, CIRCLE24}, {1, "M9.5 6.5v11l9-5.5z"});
FLAT(boot, {0, "M2 4h20v14H2zM8 19.5h8V22H8z"}, {3, "M4.5 6.5h15v9h-15z"}, {1, "M9.5 8.5h5v5h-5z"});

/* Files */
FLAT(home, {0, "M4.5 11L12 4l7.5 7v10h-15z"}, {1, "M10 14h4v7h-4z"}, {0, "M2 11.5l10-9 10 9-1.4 1.5L12 5.4 3.4 13z"});
FLAT(folder, {0, "M2 5h7l2 2.5h11V20H2z"}, {1, "M2 10h20v10H2z"});
FLAT(documents, {0, "M5 2h10l5 5v15H5z"}, {1, "M15 2l5 5h-5z"}, {3, "M8 11h9v1.5H8zM8 14.5h9V16H8zM8 18h6v1.5H8z"});
FLAT(downloads, {0, "M3 17h18v4H3z"}, {1, "M10.5 3h3v8H17l-5 5.5L7 11h3.5z"});
FLAT(music, {0, "M9 3l11-2v4L9 7z"}, {1, "M9 6h2.5v12.5H9zM17.5 4h2.5v11.5h-2.5zM3.5 18.5a4 3.2 0 1 0 8 0a4 3.2 0 1 0 -8 0zM12 16a4 3.2 0 1 0 8 0a4 3.2 0 1 0 -8 0z"});
FLAT(pictures, {0, "M2 4h20v16H2z"}, {1, "M2 20v-3l6-7 5 6 3-3.5 6 7.5V20z"}, {2, "M14.5 8.5a2 2 0 1 0 4 0a2 2 0 1 0 -4 0z"});
FLAT(videos, {0, "M2 5h20v14H2z"}, {1, "M10 8.5v7l6-3.5z"});
FLAT(trash, {0, "M5 8h14l-1.2 13H6.2z"}, {1, "M3 5h18v2.5H3zM9 2h6v3H9z"});
FLAT(drive, {0, "M2 9l3-5h14l3 5v10H2z"}, {2, "M5 12.5h8V14H5z"}, {1, "M17 12.5h2.5V15H17z"});

#undef FLAT
#undef CIRCLE24

/* the icon of that name, or NULL */
static inline const struct fl_flat_part *fl_flat_named(const char *n)
{
	static const struct { const char *name; const struct fl_flat_part *parts; } t[] = {
		{"general", flat_general}, {"display", flat_display}, {"mouse", flat_mouse}, {"keyboard", flat_keyboard},
		{"workspaces", flat_workspaces}, {"clock", flat_clock}, {"wifi", flat_wifi}, {"bluetooth", flat_bluetooth},
		{"printer", flat_printer}, {"power", flat_power}, {"snapshots", flat_snapshots}, {"about", flat_about}, {"presets", flat_presets},
		{"colours", flat_colours}, {"fonts", flat_fonts}, {"windows", flat_windows}, {"panel", flat_panel},
		{"animations", flat_animations}, {"boot", flat_boot}, {"home", flat_home}, {"folder", flat_folder},
		{"desktop", flat_display}, {"documents", flat_documents}, {"downloads", flat_downloads},
		{"music", flat_music}, {"pictures", flat_pictures}, {"videos", flat_videos}, {"trash", flat_trash},
		{"drive", flat_drive},
	};
	for (size_t i = 0; n && i < sizeof t / sizeof t[0]; i++)
		if (!strcmp(n, t[i].name))
			return t[i].parts;
	return NULL;
}

/* draw it at x, y, SIZE px square; on: the grey parts use the text colour, else the dim one; bg: tone 3 */
static inline void fl_flat_draw(fl_canvas *cv, const struct fl_flat_part *p, int x, int y, int size, int on, fl_color bg)
{
	for (; p && p->d; p++) {
		fl_color c = p->tone == 1 ? fl_th.accent : p->tone == 2 ? fl_th.strong : p->tone == 3 ? bg : on ? fl_th.text : fl_th.dim;
		fl_path *pa = fl_path_new();
		if (!pa)
			return;
		float sc = (float)size / 24;
		fl_path_svg(pa, p->d, sc, sc, (float)x, (float)y);
		fl_path_fill(cv, pa, c);
		fl_path_free(pa);
	}
}

#endif
