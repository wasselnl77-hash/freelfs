/* test-box.c -- boxdraw.c into a pixel buffer: borders must be continuous across cells (a font's box glyphs
 * are not), blocks must fill the whole cell. Host-side, no window: make check. Every check can fail.
 * SPDX-License-Identifier: Apache-2.0
 */
#include "boxdraw.h"

#include <stdio.h>
#include <string.h>

#define CW 9
#define CH 21
static unsigned char px_[CH + 8][CW + 8];	/* the cell is at (4, 4): a 4 pixel margin catches strays */
static int fails, total;

static void fill(void *ud, int x, int y, int w, int h, int alpha)
{
	for (int j = 0; j < h; j++)
		for (int i = 0; i < w; i++)
			if (x + i >= 0 && x + i < CW + 8 && y + j >= 0 && y + j < CH + 8)
				px_[y + j][x + i] = (unsigned char)(alpha > 255 ? 255 : alpha);
}

static int draw(uint32_t cp)
{
	memset(px_, 0, sizeof px_);
	return boxdraw(cp, 4, 4, CW, CH, fill, NULL);
}

static int P(int x, int y) { return px_[y + 4][x + 4]; }	/* x, y inside the cell */
static int outside(void)				/* anything painted in the margin? */
{
	for (int y = 0; y < CH + 8; y++)
		for (int x = 0; x < CW + 8; x++)
			if (px_[y][x] && (x < 4 || x >= 4 + CW || y < 4 || y >= 4 + CH))
				return 1;
	return 0;
}
static int count(void)
{
	int n = 0;
	for (int y = 0; y < CH + 8; y++)
		for (int x = 0; x < CW + 8; x++)
			n += px_[y][x] != 0;
	return n;
}

#define CHECK(name, cond)                                                                                         \
	do {                                                                                                      \
		total++;                                                                                          \
		if (cond) {                                                                                       \
			printf("ok   %s\n", name);                                                                \
		} else {                                                                                          \
			printf("FAIL %s\n", name);                                                                \
			fails++;                                                                                  \
		}                                                                                                 \
	} while (0)

int main(void)
{
	int cx = CW / 2, cy = CH / 2;
	int all;

	CHECK("a letter is not ours", draw('A') == 0 && count() == 0);
	CHECK("an ordinary box char is ours", draw(0x2502) == 1);

	draw(0x2502); /* vertical line: no gap from the top row to the bottom row, so stacked cells join */
	all = 1;
	for (int y = 0; y < CH; y++)
		all &= P(cx, y) == 255;
	CHECK("light vertical runs from the top edge to the bottom edge", all);
	CHECK("light vertical is one pixel wide", P(cx - 1, cy) == 0 && P(cx + 1, cy) == 0);

	draw(0x2500);
	all = 1;
	for (int x = 0; x < CW; x++)
		all &= P(x, cy) == 255;
	CHECK("light horizontal runs from the left edge to the right edge", all);
	CHECK("light horizontal is one pixel tall", P(cx, cy - 1) == 0 && P(cx, cy + 1) == 0);

	draw(0x250c); /* down and right */
	CHECK("corner: the centre pixel is set", P(cx, cy) == 255);
	CHECK("corner: the arm runs to the right edge", P(CW - 1, cy) == 255);
	CHECK("corner: the arm runs to the bottom edge", P(cx, CH - 1) == 255);
	CHECK("corner: nothing to the left or above", P(cx - 1, cy) == 0 && P(cx, cy - 1) == 0 && P(0, cy) == 0);

	draw(0x253c);
	CHECK("cross: all four arms reach the edges", P(0, cy) && P(CW - 1, cy) && P(cx, 0) && P(cx, CH - 1));

	draw(0x2523); /* heavy vertical and right */
	CHECK("heavy is thicker than light", P(cx - 1, cy + 3) == 255 && P(cx + 1, cy + 3) == 255);

	draw(0x2554); /* double down and right */
	CHECK("double corner: outer corner pixel", P(cx - 1, cy - 1) == 255);
	CHECK("double corner: the gap between the lines stays open", P(cx, cy) == 0 && P(cx, cy + 1) == 0);
	CHECK("double corner: both lines reach the edges", P(CW - 1, cy - 1) && P(CW - 1, cy + 1) && P(cx - 1, CH - 1) &&
	      P(cx + 1, CH - 1));
	CHECK("double corner: inner corner at (cx+1, cy+1)", P(cx + 1, cy + 1) == 255);

	draw(0x2550);
	CHECK("double horizontal: two lines with a gap", P(0, cy - 1) && P(0, cy + 1) && P(0, cy) == 0);

	draw(0x256c); /* double cross */
	CHECK("double cross: arms reach the edges", P(0, cy - 1) && P(CW - 1, cy + 1) && P(cx - 1, 0) && P(cx + 1, CH - 1));
	CHECK("double cross: the centre square stays open", P(cx, cy) == 0);

	draw(0x2504); /* dashed */
	{
		int n = 0;
		for (int x = 0; x < CW; x++)
			n += P(x, cy) == 255;
		CHECK("dashed horizontal has gaps and dashes", n > 0 && n < CW);
	}

	draw(0x2571);
	CHECK("diagonal: both corners touched", P(CW - 1, 0) == 255 && P(0, CH - 1) == 255);

	draw(0x2588);
	all = 1;
	for (int y = 0; y < CH; y++)
		for (int x = 0; x < CW; x++)
			all &= P(x, y) == 255;
	CHECK("full block fills every pixel of the cell", all && !outside());

	draw(0x2580);
	CHECK("upper half block", P(0, 0) == 255 && P(CW - 1, CH / 2 - 1) == 255 && P(0, CH / 2) == 0);
	draw(0x2584);
	CHECK("lower half block", P(0, CH - 1) == 255 && P(0, CH - CH / 2) == 255 && P(0, CH - CH / 2 - 1) == 0);
	draw(0x258c);
	CHECK("left half block", P(0, 0) == 255 && P(CW / 2 - 1, CH - 1) == 255 && P(CW - 1, 0) == 0);
	draw(0x2581);
	CHECK("lower one eighth", P(0, CH - 1) == 255 && P(0, CH - CH / 8) == 255 && P(0, CH - CH / 8 - 1) == 0);
	draw(0x2592);
	CHECK("medium shade is half-mixed", P(0, 0) == 128 && P(CW - 1, CH - 1) == 128);
	draw(0x2599); /* quadrants: UL, LL, LR */
	CHECK("quadrant block: three quarters", P(0, 0) && P(0, CH - 1) && P(CW - 1, CH - 1) && P(CW - 1, 0) == 0);

	draw(0x28ff);
	CHECK("braille with all dots paints 8 dots", count() >= 8 && !outside());
	draw(0x2801);
	{
		int c1 = count();
		draw(0x2803);
		CHECK("braille dots add up", c1 > 0 && count() == 2 * c1);
	}
	draw(0x2800);
	CHECK("empty braille paints nothing but is ours", boxdraw(0x2800, 4, 4, CW, CH, fill, NULL) == 1 && count() == 0);

	draw(0xe0b0);
	CHECK("powerline arrow is full width in the middle row", P(0, cy) && P(CW - 1, cy) && P(CW - 1, 0) == 0);

	/* rounded corners: arcs, not squares; the arms join the neighbours' lines at the cell edges */
	{
		int ok = 1, k;
		static const uint32_t rc[4] = {0x256d, 0x256e, 0x256f, 0x2570};	/* down+right, down+left, up+left, up+right */
		for (k = 0; k < 4; k++) {
			int right = k == 0 || k == 3, down = k == 0 || k == 1;
			draw(rc[k]);
			int ex = right ? CW - 1 : 0, ey = down ? CH - 1 : 0;
			
			ok &= P(ex, cy) == 255 && P(cx, ey) == 255;		/* both arms reach the edge, full strength */
			ok &= P(cx, cy) < 255;					/* the sharp corner is cut off */
			ok &= !outside();
			/* a pixel between full and empty: anti-aliased */
			int part = 0;
			for (int y = 0; y < CH; y++)
				for (int x = 0; x < CW; x++)
					part += P(x, y) > 0 && P(x, y) < 255;
			ok &= part >= 3;
			/* the arm pixels beside the lines stay empty at the edge */
			ok &= P(ex, cy + (down ? 1 : -1)) == 0 && P(cx + (right ? 1 : -1), ey) == 0;
		}
		CHECK("rounded corners U+256D..2570: arms reach the edges, the corner is an anti-aliased arc", ok);
	}
	draw(0x256d);
	{
		int tot = 0;
		for (int y = 0; y < CH; y++)
			for (int x = 0; x < CW; x++)
				tot += P(x, y);
		draw(0x250c);
		int sq = 0;
		for (int y = 0; y < CH; y++)
			for (int x = 0; x < CW; x++)
				sq += P(x, y);
		CHECK("a rounded corner has a similar weight to the square one (same stroke)", tot > sq * 8 / 10 && tot < sq * 12 / 10);
	}
	draw(0x256d);
	CHECK("rounded corner is not the square one", P(cx, cy) != 255);

	draw(0x2500);
	CHECK("nothing leaks out of the cell", !outside());
	draw(0x2554);
	CHECK("a double corner stays inside the cell", !outside());

	/* every character of the box range stays in its cell and paints something */
	{
		int bad = 0;
		for (uint32_t cp = 0x2500; cp <= 0x259f; cp++) {
			draw(cp);
			if (count() == 0 || outside())
				bad++;
		}
		CHECK("all of U+2500..259F paint, inside the cell", bad == 0);
	}

	printf("%d checks, %d failed\n", total, fails);
	return fails != 0;
}
