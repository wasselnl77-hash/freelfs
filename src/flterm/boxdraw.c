/* boxdraw.c -- box drawing, block elements, braille and a few powerline shapes drawn from the cell size,
 * not from the font: a font's glyphs leave gaps between rows (the line height is bigger than the glyph) and
 * between columns, which breaks the borders of every TUI. SPDX-License-Identifier: Apache-2.0
 */
#include "boxdraw.h"

#include <stdlib.h>

/* U+2500..257F: the weight (0 none, 1 light, 2 heavy, 3 double) of the left, right, up, down arm, two bits
 * each (generated from the Unicode names); box_dash: 2, 3 or 4 dashes for the dashed lines */
static const uint8_t box_tab[128] = {
	0x05, 0x0a, 0x50, 0xa0, 0x05, 0x0a, 0x50, 0xa0, 0x05, 0x0a, 0x50, 0xa0, 0x44, 0x48, 0x84, 0x88,
	0x41, 0x42, 0x81, 0x82, 0x14, 0x18, 0x24, 0x28, 0x11, 0x12, 0x21, 0x22, 0x54, 0x58, 0x64, 0x94,
	0xa4, 0x68, 0x98, 0xa8, 0x51, 0x52, 0x61, 0x91, 0xa1, 0x62, 0x92, 0xa2, 0x45, 0x46, 0x49, 0x4a,
	0x85, 0x86, 0x89, 0x8a, 0x15, 0x16, 0x19, 0x1a, 0x25, 0x26, 0x29, 0x2a, 0x55, 0x56, 0x59, 0x5a,
	0x65, 0x95, 0xa5, 0x66, 0x69, 0x96, 0x99, 0x6a, 0x9a, 0xa6, 0xa9, 0xaa, 0x05, 0x0a, 0x50, 0xa0,
	0x0f, 0xf0, 0x4c, 0xc4, 0xcc, 0x43, 0xc1, 0xc3, 0x1c, 0x34, 0x3c, 0x13, 0x31, 0x33, 0x5c, 0xf4,
	0xfc, 0x53, 0xf1, 0xf3, 0x4f, 0xc5, 0xcf, 0x1f, 0x35, 0x3f, 0x5f, 0xf5, 0xff, 0x44, 0x41, 0x11,
	0x14, 0x00, 0x00, 0x00, 0x01, 0x10, 0x04, 0x40, 0x02, 0x20, 0x08, 0x80, 0x09, 0x90, 0x06, 0x60,
};
static const uint8_t box_dash[128] = {
	0x00, 0x00, 0x00, 0x00, 0x03, 0x03, 0x03, 0x03, 0x04, 0x04, 0x04, 0x04, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x02, 0x02, 0x02,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};

struct sp { int lo, hi; };	/* [lo, hi) */

static int lw_of(int ch) { return ch >= 28 ? ch / 14 : 1; }

/* the strips a line of weight w makes around the pixel c */
static int strips(int w, int lt, int c, struct sp s[2])
{
	if (w == 3) {
		int off = (lt + lt) / 2;
		s[0] = (struct sp){c - off - lt / 2, c - off - lt / 2 + lt};
		s[1] = (struct sp){c + off - lt / 2, c + off - lt / 2 + lt};
		return 2;
	}
	int t = w == 2 ? lt * 2 + 1 : lt;
	s[0] = (struct sp){c - t / 2, c - t / 2 + t};
	return 1;
}

static void rect(bx_fill fill, void *ud, int horiz, int a0, int a1, int b0, int b1, int alpha)
{
	if (a1 <= a0 || b1 <= b0)
		return;
	if (horiz)
		fill(ud, a0, b0, a1 - a0, b1 - b0, alpha);
	else
		fill(ud, b0, a0, b1 - b0, a1 - a0, alpha);
}

/* one arm of a box-drawing cell. horiz: the arm lies along x. high: towards the right / the bottom. */
static void arm(bx_fill fill, void *ud, int horiz, int high, int px, int py, int cw, int ch, int lt, int w,
		int wm, int wp)
{
	int A0 = horiz ? px : py, A1 = horiz ? px + cw : py + ch;
	int ca = horiz ? px + cw / 2 : py + ch / 2, cb = horiz ? py + ch / 2 : px + cw / 2;
	struct sp mine[2], pm[2], pp[2], dbl[2] = {{0, 0}, {0, 0}};
	int n = strips(w, lt, cb, mine);
	int lo = ca, hi = ca + 1, pw = 0;
	if (wm) {
		int k = strips(wm, lt, ca, pm);
		for (int i = 0; i < k; i++) {
			if (pm[i].lo < lo)
				lo = pm[i].lo;
			if (pm[i].hi > hi)
				hi = pm[i].hi;
		}
		pw = wm > pw ? wm : pw;
	}
	if (wp) {
		int k = strips(wp, lt, ca, pp);
		for (int i = 0; i < k; i++) {
			if (pp[i].lo < lo)
				lo = pp[i].lo;
			if (pp[i].hi > hi)
				hi = pp[i].hi;
		}
		pw = wp > pw ? wp : pw;
	}
	int none = !wm && !wp;
	if (pw == 3)
		strips(3, lt, ca, dbl);
	for (int i = 0; i < n; i++) {
		int side = n == 2 ? (i == 0 ? -1 : 1) : 0;
		int a0 = A0, a1 = A1;	/* the arm's range along its axis */
		if (none) {
			if (high)
				a0 = ca;
			else
				a1 = ca + 1;
		} else if (w == 3 && pw == 3) {
			int sp_ = side < 0 ? wm : wp;
			if (high)
				a0 = sp_ ? dbl[1].lo : dbl[0].lo;
			else
				a1 = sp_ ? dbl[0].hi : dbl[1].hi;
		} else if (pw == 3 && wm && wp) {
			if (high)
				a0 = dbl[1].lo;
			else
				a1 = dbl[0].hi;
		} else if (high) {
			a0 = lo;
		} else {
			a1 = hi;
		}
		rect(fill, ud, horiz, a0, a1, mine[i].lo, mine[i].hi, 255);
	}
}

static void dashed(bx_fill fill, void *ud, int horiz, int px, int py, int cw, int ch, int lt, int w, int n)
{
	int A = horiz ? cw : ch, a_org = horiz ? px : py;
	int cb = horiz ? py + ch / 2 : px + cw / 2;
	struct sp s[2];
	strips(w, lt, cb, s);
	for (int i = 0; i < n; i++) {
		int a0 = a_org + (A * (4 * i + 1)) / (4 * n), a1 = a_org + (A * (4 * i + 3)) / (4 * n);
		if (a1 <= a0)
			a1 = a0 + 1;
		rect(fill, ud, horiz, a0, a1, s[0].lo, s[0].hi, 255);
	}
}

static void diag(bx_fill fill, void *ud, int px, int py, int cw, int ch, int lt, int dir)
{
	for (int y = 0; y < ch; y++) {
		int x = cw > 1 ? (y * (cw - 1) + (ch - 1) / 2) / (ch > 1 ? ch - 1 : 1) : 0;
		if (dir == 0)
			x = cw - 1 - x;
		fill(ud, px + x - lt / 2, py + y, lt, 1, 255);
	}
}


/* the rounded corners U+256D..2570: a quarter circle of the cell's half width, anti-aliased (4 x 4 samples a pixel),
 * with the line width of the light straight lines, joining their strips exactly at the cell edges. right/down: the
 * directions of the two arms (U+256D is down and right). */
static void rounded(bx_fill fill, void *ud, int px, int py, int cw, int ch, int lt, int right, int down)
{
	int ca = px + cw / 2, cb = py + ch / 2;
	float xc = (float)(ca - lt / 2) + lt / 2.0f, yc = (float)(cb - lt / 2) + lt / 2.0f;	/* the centre lines */
	float r = (float)(cw < ch ? cw : ch) / 2.0f, h = lt / 2.0f;
	float sx = right ? 1.0f : -1.0f, sy = down ? 1.0f : -1.0f;
	float ax = xc + sx * r, ay = yc + sy * r;						/* the arc's centre */
	float in2 = (r - h) * (r - h), out2 = (r + h) * (r + h);
	for (int y = 0; y < ch; y++)
		for (int x = 0; x < cw; x++) {
			int hit = 0;
			for (int j = 0; j < 4; j++)
				for (int i = 0; i < 4; i++) {
					float u = px + x + (i + 0.5f) / 4, v = py + y + (j + 0.5f) / 4;
					float du = (u - ax) * sx, dv = (v - ay) * sy;
					int in;
					if (du >= 0 && dv >= 0)
						in = 0;
					else if (du >= 0)								/* the horizontal arm */
						in = v >= yc - h && v < yc + h;
					else if (dv >= 0)								/* the vertical arm */
						in = u >= xc - h && u < xc + h;
					else {
						float d2 = du * du + dv * dv;
						in = d2 >= in2 && d2 <= out2;
					}
					hit += in;
				}
			if (hit)
				fill(ud, px + x, py + y, 1, 1, hit * 255 / 16);
		}
}

int boxdraw(uint32_t cp, int px, int py, int cw, int ch, bx_fill fill, void *ud)
{
	int lt = lw_of(ch);
	if (cp >= 0x2500 && cp <= 0x257f) {
		if (cp >= 0x2571 && cp <= 0x2573) {
			if (cp != 0x2572)
				diag(fill, ud, px, py, cw, ch, lt, 0);
			if (cp != 0x2571)
				diag(fill, ud, px, py, cw, ch, lt, 1);
			return 1;
		}
		if (cp >= 0x256d && cp <= 0x2570) {	/* down+right, down+left, up+left, up+right */
			rounded(fill, ud, px, py, cw, ch, lt, cp == 0x256d || cp == 0x2570, cp == 0x256d || cp == 0x256e);
			return 1;
		}
		uint8_t v = box_tab[cp - 0x2500];
		int w[4] = {v & 3, v >> 2 & 3, v >> 4 & 3, v >> 6 & 3};
		if (box_dash[cp - 0x2500]) {
			if (w[0])
				dashed(fill, ud, 1, px, py, cw, ch, lt, w[0], box_dash[cp - 0x2500]);
			else
				dashed(fill, ud, 0, px, py, cw, ch, lt, w[2], box_dash[cp - 0x2500]);
			return 1;
		}
		if (w[0])
			arm(fill, ud, 1, 0, px, py, cw, ch, lt, w[0], w[2], w[3]);
		if (w[1])
			arm(fill, ud, 1, 1, px, py, cw, ch, lt, w[1], w[2], w[3]);
		if (w[2])
			arm(fill, ud, 0, 0, px, py, cw, ch, lt, w[2], w[0], w[1]);
		if (w[3])
			arm(fill, ud, 0, 1, px, py, cw, ch, lt, w[3], w[0], w[1]);
		return 1;
	}
	if (cp >= 0x2580 && cp <= 0x259f) {
		int c8 = cp - 0x2580;
		int xm = px + cw / 2, ym = py + ch / 2;
		if (c8 == 0) {					/* upper half */
			fill(ud, px, py, cw, ch / 2, 255);
		} else if (c8 >= 1 && c8 <= 8) {		/* lower n/8 */
			int h = ch * c8 / 8;
			fill(ud, px, py + ch - h, cw, h, 255);
		} else if (c8 >= 9 && c8 <= 15) {		/* left (16 - c8)/8 */
			int wd = cw * (16 - c8) / 8;
			fill(ud, px, py, wd, ch, 255);
		} else if (c8 == 16) {				/* right half */
			fill(ud, xm, py, px + cw - xm, ch, 255);
		} else if (c8 >= 17 && c8 <= 19) {		/* shades */
			fill(ud, px, py, cw, ch, c8 == 17 ? 64 : c8 == 18 ? 128 : 192);
		} else if (c8 == 20) {				/* upper 1/8 */
			fill(ud, px, py, cw, ch / 8 ? ch / 8 : 1, 255);
		} else if (c8 == 21) {				/* right 1/8 */
			int wd = cw / 8 ? cw / 8 : 1;
			fill(ud, px + cw - wd, py, wd, ch, 255);
		} else {					/* quadrants: bit 1 UL, 2 UR, 4 LL, 8 LR */
			static const uint8_t q[10] = {4, 8, 1, 1 | 4 | 8, 1 | 8, 1 | 2 | 4, 1 | 2 | 8, 2, 2 | 4, 2 | 4 | 8};
			int m = q[c8 - 22];
			if (m & 1)
				fill(ud, px, py, xm - px, ym - py, 255);
			if (m & 2)
				fill(ud, xm, py, px + cw - xm, ym - py, 255);
			if (m & 4)
				fill(ud, px, ym, xm - px, py + ch - ym, 255);
			if (m & 8)
				fill(ud, xm, ym, px + cw - xm, py + ch - ym, 255);
		}
		return 1;
	}
	if (cp >= 0x2800 && cp <= 0x28ff) {			/* braille: 2 x 4 dots */
		int b = cp - 0x2800;
		static const uint8_t col[8] = {0, 0, 0, 1, 1, 1, 0, 1}, row[8] = {0, 1, 2, 0, 1, 2, 3, 3};
		int dw = cw / 4 ? cw / 4 : 1, dh = ch / 8 ? ch / 8 : 1;
		for (int i = 0; i < 8; i++)
			if (b >> i & 1) {
				int cx = px + (col[i] ? cw * 3 / 4 : cw / 4), cy = py + (2 * row[i] + 1) * ch / 8;
				fill(ud, cx - dw / 2, cy - dh / 2, dw, dh, 255);
			}
		return 1;
	}
	if (cp >= 0xe0b0 && cp <= 0xe0b3) {			/* powerline arrows */
		int right = cp == 0xe0b0 || cp == 0xe0b1, solid = cp == 0xe0b0 || cp == 0xe0b2;
		for (int y = 0; y < ch; y++) {
			int d = abs(2 * y + 1 - ch);
			int wd = cw * (ch - d) / ch;
			if (wd < 1)
				wd = 1;
			int x0 = right ? px : px + cw - wd;
			if (solid)
				fill(ud, x0, py + y, wd, 1, 255);
			else {
				int lw = lt + 1 > wd ? wd : lt + 1;
				fill(ud, right ? px + wd - lw : px + cw - wd, py + y, lw, 1, 255);
			}
		}
		return 1;
	}
	return 0;
}
