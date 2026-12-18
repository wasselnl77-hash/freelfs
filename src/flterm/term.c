/* term.c -- the xterm-compatible emulator core (no UI), enough for flsh, vim, less, top, tmux,
 * Claude Code and opencode
 * SPDX-License-Identifier: Apache-2.0
 *
 * Handles: UTF-8 (wide and combining characters), SGR (16, 256, 24-bit, colon forms, underline
 * styles and colour), cursor movement, scroll regions, insert/delete, tabs, DECSC/DECRC, charsets,
 * the alternate screen (47, 1047, 1049), mouse modes (9, 1000, 1002, 1003, 1005, 1006, 1015), bracketed
 * paste, focus events, synchronized output (2026), DECSCUSR, the kitty keyboard stack,
 * modifyOtherKeys, DECRQM, DA1/DA2, XTVERSION, DSR, window-size reports, OSC 0/2 (title), 4/10/11/12
 * (colour queries), 7 (cwd), 8 (hyperlinks), 52 (clipboard set). Key and mouse encoding is in keys.c.
 * Not handled: sixel, graphics, double-height lines, reflow on resize.
 */
#include "flterm.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { S_GROUND, S_ESC, S_ESC_INTER, S_CSI, S_CSI_IGN, S_OSC, S_OSC_ESC, S_STR, S_STR_ESC };

#define OSC_MAX (1 << 20)

/* ---- rows ----------------------------------------------------------------------------- */

static struct row row_new(int cols)
{
	struct row r = {calloc((size_t)cols, sizeof(struct cell)), cols, 0};
	return r;
}

static void row_clear(struct row *r, uint32_t bg)
{
	for (int i = 0; i < r->cols; i++)
		r->c[i] = (struct cell){.bg = bg};
	r->wrapped = 0;
}

static struct row *screen_new(int cols, int rows)
{
	struct row *s = calloc((size_t)rows, sizeof(*s));
	for (int i = 0; i < rows; i++)
		s[i] = row_new(cols);
	return s;
}

static void screen_free(struct row *s, int rows)
{
	if (!s)
		return;
	for (int i = 0; i < rows; i++)
		free(s[i].c);
	free(s);
}

struct term *term_new(int cols, int rows)
{
	struct term *t = calloc(1, sizeof(*t));
	t->cols = cols;
	t->rows = rows;
	t->scr = screen_new(cols, rows);
	t->sb = calloc(SCROLLBACK, sizeof(struct row));
	t->tabs = calloc((size_t)cols + 1, 1);
	for (int i = 8; i < cols; i += 8)
		t->tabs[i] = 1;
	t->top = 0;
	t->bottom = rows - 1;
	t->autowrap = 1;
	t->cursor_visible = 1;
	t->out_fd = -1;
	t->cs[0] = t->cs[1] = 'B';
	t->s_cs[0] = t->s_cs[1] = 'B';
	t->def_fg = 0xd8dce0;
	t->def_bg = 0x16191c;
	t->dark = 1;
	t->link_next = 1;
	return t;
}

void term_free(struct term *t)
{
	if (!t)
		return;
	screen_free(t->scr, t->rows);
	if (t->alt)
		screen_free(t->main_scr, t->rows);
	for (int i = 0; i < SCROLLBACK; i++)
		free(t->sb[i].c);
	free(t->sb);
	free(t->tabs);
	free(t->osc);
	for (int i = 0; i < NLINKS; i++)
		free(t->links[i]);
	free(t);
}

const char *term_link(const struct term *t, int i)
{
	return i > 0 && i < NLINKS ? t->links[i] : NULL;
}

static struct row *sb_at(const struct term *t, int i) /* 0 = oldest */
{
	return &t->sb[(t->sb_head + i) % SCROLLBACK];
}

/* Cut the blank cells off the end of a line on its way into the scrollback: 10000 lines stay small. */
static void row_trim(struct row *r)
{
	int n = r->cols;
	while (n > 1) {
		const struct cell *k = &r->c[n - 1];
		if (k->cp || k->bg || (k->attr & A_UL_ANY) || k->link)
			break;
		n--;
	}
	if (n < r->cols) {
		struct cell *c = realloc(r->c, (size_t)n * sizeof(struct cell));
		if (c)
			r->c = c;
		r->cols = n;
	}
}

static void sb_push(struct term *t, struct row r)
{
	row_trim(&r);
	if (t->sb_len == SCROLLBACK) {
		free(t->sb[t->sb_head].c);
		t->sb[t->sb_head] = r;
		t->sb_head = (t->sb_head + 1) % SCROLLBACK;
	} else {
		t->sb[(t->sb_head + t->sb_len) % SCROLLBACK] = r;
		t->sb_len++;
	}
	t->scrolled++;
}

const struct row *term_view_row(const struct term *t, int off, int v)
{
	if (off > t->sb_len)
		off = t->sb_len;
	if (v < off)
		return sb_at(t, t->sb_len - off + v);
	return &t->scr[v - off];
}

const struct row *term_abs_row(const struct term *t, int y)
{
	if (y < 0)
		return NULL;
	if (y < t->sb_len)
		return sb_at(t, y);
	if (y - t->sb_len < t->rows)
		return &t->scr[y - t->sb_len];
	return NULL;
}

/* ---- resize ---------------------------------------------------------------------------- */

static void resize_rows(struct row *s, int rows, int cols)
{
	for (int i = 0; i < rows; i++) {
		if (s[i].cols == cols)
			continue;
		struct cell *n = calloc((size_t)cols, sizeof(struct cell));
		int keep = s[i].cols < cols ? s[i].cols : cols;
		if (s[i].c)
			memcpy(n, s[i].c, (size_t)keep * sizeof(struct cell));
		free(s[i].c);
		s[i].c = n;
		s[i].cols = cols;
	}
}

/* Give screen s (old rows) a new height. Shrinking drops blank-ish lines under the
 * cursor first, then pushes the top ones into the scrollback; growing pulls
 * lines back out of it. *cy follows the cursor's row. */
static struct row *fit_rows(struct term *t, struct row *s, int old, int rows, int *cy, int hist)
{
	if (rows == old)
		return s;
	struct row *n = calloc((size_t)rows, sizeof(*n));
	if (rows < old) {
		int drop = old - rows, below = old - 1 - *cy;
		int from_bottom = drop < below ? drop : below, from_top = drop - from_bottom;
		for (int i = 0; i < old; i++) {
			if (i < from_top) {
				if (hist)
					sb_push(t, s[i]);
				else
					free(s[i].c);
			} else if (i - from_top < rows) {
				n[i - from_top] = s[i];
			} else {
				free(s[i].c);
			}
		}
		*cy -= from_top;
	} else {
		int pull = 0;
		if (hist) {
			pull = rows - old < t->sb_len ? rows - old : t->sb_len;
			for (int i = 0; i < pull; i++) {
				struct row *src = sb_at(t, t->sb_len - 1 - i);
				n[pull - 1 - i] = *src;
				src->c = NULL;
			}
			t->sb_len -= pull;
			*cy += pull;
		}
		for (int i = 0; i < old; i++)
			n[pull + i] = s[i];
		for (int i = pull + old; i < rows; i++)
			n[i] = row_new(t->cols);
	}
	free(s);
	return n;
}

void term_resize(struct term *t, int cols, int rows)
{
	if (cols < 2)
		cols = 2;
	if (rows < 1)
		rows = 1;
	if (cols == t->cols && rows == t->rows)
		return;
	int old = t->rows, dummy = 0;
	if (t->alt) {
		t->main_scr = fit_rows(t, t->main_scr, old, rows, &dummy, 1);
		t->scr = fit_rows(t, t->scr, old, rows, &t->cy, 0);
		resize_rows(t->main_scr, rows, cols);
	} else {
		t->scr = fit_rows(t, t->scr, old, rows, &t->cy, 1);
	}
	resize_rows(t->scr, rows, cols);
	t->cols = cols;
	t->rows = rows;
	free(t->tabs);
	t->tabs = calloc((size_t)cols + 1, 1);
	for (int i = 8; i < cols; i += 8)
		t->tabs[i] = 1;
	t->top = 0;
	t->bottom = rows - 1;
	if (t->cx >= cols)
		t->cx = cols - 1;
	if (t->cy >= rows)
		t->cy = rows - 1;
	if (t->cy < 0)
		t->cy = 0;
	t->wrap_pending = 0;
}

/* ---- scrolling ---------------------------------------------------------------------------- */

static void scroll_up(struct term *t, int n)
{
	int h = t->bottom - t->top + 1;
	if (n > h)
		n = h;
	for (int k = 0; k < n; k++) {
		struct row gone = t->scr[t->top];
		memmove(&t->scr[t->top], &t->scr[t->top + 1], (size_t)(t->bottom - t->top) * sizeof(struct row));
		if (t->top == 0 && !t->alt) {
			sb_push(t, gone);
			t->scr[t->bottom] = row_new(t->cols);
			if (t->bg)
				row_clear(&t->scr[t->bottom], t->bg);
		} else {
			t->scr[t->bottom] = gone;
			row_clear(&t->scr[t->bottom], t->bg);
		}
	}
}

static void scroll_down(struct term *t, int n)
{
	int h = t->bottom - t->top + 1;
	if (n > h)
		n = h;
	for (int k = 0; k < n; k++) {
		struct row gone = t->scr[t->bottom];
		memmove(&t->scr[t->top + 1], &t->scr[t->top], (size_t)(t->bottom - t->top) * sizeof(struct row));
		t->scr[t->top] = gone;
		row_clear(&t->scr[t->top], t->bg);
	}
}

static void linefeed(struct term *t)
{
	if (t->cy == t->bottom)
		scroll_up(t, 1);
	else if (t->cy < t->rows - 1)
		t->cy++;
}

/* ---- characters ----------------------------------------------------------------------------- */

struct range {
	uint32_t lo, hi;
};

/* Characters that take no cell: combining marks, format characters, variation selectors, zero-width joiner. */
static const struct range zero_w[] = {
	{0x0300, 0x036f}, {0x0483, 0x0489}, {0x0591, 0x05bd}, {0x05bf, 0x05bf}, {0x05c1, 0x05c2},
	{0x05c4, 0x05c5}, {0x05c7, 0x05c7}, {0x0610, 0x061a}, {0x064b, 0x065f}, {0x0670, 0x0670},
	{0x06d6, 0x06dc}, {0x06df, 0x06e4}, {0x06e7, 0x06e8}, {0x06ea, 0x06ed}, {0x0711, 0x0711},
	{0x0730, 0x074a}, {0x07a6, 0x07b0}, {0x0900, 0x0902}, {0x093a, 0x093a}, {0x093c, 0x093c},
	{0x0941, 0x0948}, {0x094d, 0x094d}, {0x0951, 0x0957}, {0x0962, 0x0963}, {0x0e31, 0x0e31},
	{0x0e34, 0x0e3a}, {0x0e47, 0x0e4e}, {0x1ab0, 0x1aff}, {0x1dc0, 0x1dff}, {0x200b, 0x200f},
	{0x2028, 0x202e}, {0x2060, 0x2064}, {0x20d0, 0x20f0}, {0x302a, 0x302d}, {0x3099, 0x309a},
	{0xfe00, 0xfe0f}, {0xfe20, 0xfe2f}, {0xfeff, 0xfeff}, {0x1f3fb, 0x1f3ff}, {0xe0001, 0xe007f},
	{0xe0100, 0xe01ef},
};

/* East Asian Wide and Fullwidth, plus the emoji that show as pictures. */
static const struct range wide_w[] = {
	{0x1100, 0x115f}, {0x231a, 0x231b}, {0x2329, 0x232a}, {0x23e9, 0x23ec}, {0x23f0, 0x23f0},
	{0x23f3, 0x23f3}, {0x25fd, 0x25fe}, {0x2614, 0x2615}, {0x2648, 0x2653}, {0x267f, 0x267f},
	{0x2693, 0x2693}, {0x26a1, 0x26a1}, {0x26aa, 0x26ab}, {0x26bd, 0x26be}, {0x26c4, 0x26c5},
	{0x26ce, 0x26ce}, {0x26d4, 0x26d4}, {0x26ea, 0x26ea}, {0x26f2, 0x26f3}, {0x26f5, 0x26f5},
	{0x26fa, 0x26fa}, {0x26fd, 0x26fd}, {0x2705, 0x2705}, {0x270a, 0x270b}, {0x2728, 0x2728},
	{0x274c, 0x274c}, {0x274e, 0x274e}, {0x2753, 0x2755}, {0x2757, 0x2757}, {0x2795, 0x2797},
	{0x27b0, 0x27b0}, {0x27bf, 0x27bf}, {0x2b1b, 0x2b1c}, {0x2b50, 0x2b50}, {0x2b55, 0x2b55},
	{0x2e80, 0x303e}, {0x3041, 0xa4cf}, {0xa960, 0xa97f}, {0xac00, 0xd7a3}, {0xf900, 0xfaff},
	{0xfe10, 0xfe19}, {0xfe30, 0xfe6f}, {0xff00, 0xff60}, {0xffe0, 0xffe6}, {0x16fe0, 0x16fe4},
	{0x17000, 0x18aff}, {0x1b000, 0x1b2ff}, {0x1f004, 0x1f004}, {0x1f0cf, 0x1f0cf}, {0x1f18e, 0x1f18e},
	{0x1f191, 0x1f19a}, {0x1f200, 0x1f202}, {0x1f210, 0x1f23b}, {0x1f240, 0x1f248}, {0x1f250, 0x1f251},
	{0x1f260, 0x1f265}, {0x1f300, 0x1f320}, {0x1f32d, 0x1f335}, {0x1f337, 0x1f37c}, {0x1f37e, 0x1f393},
	{0x1f3a0, 0x1f3ca}, {0x1f3cf, 0x1f3d3}, {0x1f3e0, 0x1f3f0}, {0x1f3f4, 0x1f3f4}, {0x1f3f8, 0x1f43e},
	{0x1f440, 0x1f440}, {0x1f442, 0x1f4fc}, {0x1f4ff, 0x1f53d}, {0x1f54b, 0x1f54e}, {0x1f550, 0x1f567},
	{0x1f57a, 0x1f57a}, {0x1f595, 0x1f596}, {0x1f5a4, 0x1f5a4}, {0x1f5fb, 0x1f64f}, {0x1f680, 0x1f6c5},
	{0x1f6cc, 0x1f6cc}, {0x1f6d0, 0x1f6d2}, {0x1f6d5, 0x1f6d7}, {0x1f6dc, 0x1f6df}, {0x1f6eb, 0x1f6ec},
	{0x1f6f4, 0x1f6fc}, {0x1f7e0, 0x1f7eb}, {0x1f7f0, 0x1f7f0}, {0x1f90c, 0x1f93a}, {0x1f93c, 0x1f945},
	{0x1f947, 0x1f9ff}, {0x1fa70, 0x1faff}, {0x20000, 0x2fffd}, {0x30000, 0x3fffd},
};

static int in_ranges(const struct range *r, int n, uint32_t c)
{
	int lo = 0, hi = n - 1;
	while (lo <= hi) {
		int mid = (lo + hi) / 2;
		if (c < r[mid].lo)
			hi = mid - 1;
		else if (c > r[mid].hi)
			lo = mid + 1;
		else
			return 1;
	}
	return 0;
}

int term_cwidth(uint32_t c)
{
	if (c < 0x300)
		return 1;
	if (in_ranges(zero_w, (int)(sizeof zero_w / sizeof *zero_w), c))
		return 0;
	if (in_ranges(wide_w, (int)(sizeof wide_w / sizeof *wide_w), c))
		return 2;
	return 1;
}

static const uint32_t special[32] = {
	0xa0, 0x25c6, 0x2592, 0x2409, 0x240c, 0x240d, 0x240a, 0xb0, 0xb1, 0x2424, 0x240b, 0x2518, 0x2510,
	0x250c, 0x2514, 0x253c, 0x23ba, 0x23bb, 0x2500, 0x23bc, 0x23bd, 0x251c, 0x2524, 0x2534, 0x252c,
	0x2502, 0x2264, 0x2265, 0x3c0, 0x2260, 0xa3, 0xb7,
};

/* Writing over half of a double-width character blanks the other half. */
static void fix_wide(struct row *r, int x)
{
	if (x < 0 || x >= r->cols)
		return;
	if ((r->c[x].attr & A_CONT) && x > 0)
		r->c[x - 1] = (struct cell){.bg = r->c[x - 1].bg};
	if ((r->c[x].attr & A_WIDE) && x + 1 < r->cols)
		r->c[x + 1] = (struct cell){.bg = r->c[x + 1].bg};
}

static void put_char(struct term *t, uint32_t cp)
{
	if (t->cs[t->gl] == '0' && cp >= 0x5f && cp <= 0x7e)
		cp = special[cp - 0x5f];
	int w = term_cwidth(cp);
	if (w == 0) {
		/* a combining mark joins the character before the cursor */
		if (cp >= 0x300 && cp < 0x10000 && !(cp >= 0x200b && cp <= 0x200f) && !(cp >= 0xfe00 && cp <= 0xfe0f)) {
			struct row *r = &t->scr[t->cy];
			int x = t->wrap_pending ? t->cx : t->cx - 1;
			if (x >= 0 && (r->c[x].attr & A_CONT) && x > 0)
				x--;
			if (x >= 0 && r->c[x].cp && !r->c[x].comb)
				r->c[x].comb = (uint16_t)cp;
		}
		return;
	}
	t->last_cp = cp;
	if (t->wrap_pending && t->autowrap) {
		t->scr[t->cy].wrapped = 1;
		t->cx = 0;
		linefeed(t);
		t->wrap_pending = 0;
	}
	if (w == 2 && t->cx == t->cols - 1) {
		if (t->autowrap) {
			t->scr[t->cy].c[t->cx] = (struct cell){.bg = t->bg};
			t->scr[t->cy].wrapped = 1;
			t->cx = 0;
			linefeed(t);
		} else {
			return;
		}
	}
	struct row *r = &t->scr[t->cy];
	if (t->insert)
		memmove(&r->c[t->cx + w], &r->c[t->cx], (size_t)(t->cols - t->cx - w) * sizeof(struct cell));
	fix_wide(r, t->cx);
	if (w == 2)
		fix_wide(r, t->cx + 1);
	r->c[t->cx] = (struct cell){cp, t->fg, t->bg, t->ul, (uint16_t)(t->attr | (w == 2 ? A_WIDE : 0)), 0, t->cur_link};
	if (w == 2)
		r->c[t->cx + 1] = (struct cell){0, t->fg, t->bg, 0, A_CONT, 0, t->cur_link};
	t->cx += w;
	if (t->cx >= t->cols) {
		t->cx = t->cols - 1;
		t->wrap_pending = 1;
	}
}

/* ---- escape sequences ------------------------------------------------------------------------ */

static void reply(struct term *t, const char *s)
{
	if (t->out_fd >= 0)
		(void)!write(t->out_fd, s, strlen(s));
}

static void replyf(struct term *t, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static void replyf(struct term *t, const char *fmt, ...)
{
	char buf[256];
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(buf, sizeof buf, fmt, ap);
	va_end(ap);
	reply(t, buf);
}

static void set_cursor(struct term *t, int x, int y)
{
	int top = t->origin ? t->top : 0, bot = t->origin ? t->bottom : t->rows - 1;
	if (t->origin)
		y += t->top;
	t->cx = x < 0 ? 0 : x >= t->cols ? t->cols - 1 : x;
	t->cy = y < top ? top : y > bot ? bot : y;
	t->wrap_pending = 0;
}

static void erase(struct term *t, int y, int x0, int x1) /* [x0, x1) */
{
	struct row *r = &t->scr[y];
	if (x1 > r->cols)
		x1 = r->cols;
	if (x0 < 0)
		x0 = 0;
	for (int x = x0; x < x1; x++) {
		fix_wide(r, x);
		r->c[x] = (struct cell){.bg = t->bg};
	}
	if (x0 == 0 && x1 >= r->cols)
		r->wrapped = 0;
}

static uint32_t palette16[16] = {
	0x2e343b, 0xe06c6c, 0x5fbf83, 0xd8b56a, 0x6fa8dc, 0xc58bd9, 0x56b6c2, 0xd8dce0,
	0x8a9199, 0xf08a8a, 0x7fd69d, 0xe6c88a, 0x8fbfee, 0xd6a5e6, 0x7acdd8, 0xf0f2f4,
};

static uint32_t color256(int n)
{
	if (n < 16)
		return 0xff000000u | palette16[n];
	if (n < 232) {
		static const int lv[6] = {0, 95, 135, 175, 215, 255};
		n -= 16;
		return 0xff000000u | (uint32_t)lv[n / 36] << 16 | (uint32_t)lv[n / 6 % 6] << 8 | (uint32_t)lv[n % 6];
	}
	int g = 8 + (n - 232) * 10;
	return 0xff000000u | (uint32_t)g << 16 | (uint32_t)g << 8 | (uint32_t)g;
}

static uint32_t rgb(int r, int g, int b)
{
	return 0xff000000u | (uint32_t)(r & 255) << 16 | (uint32_t)(g & 255) << 8 | (uint32_t)(b & 255);
}

static void sgr(struct term *t)
{
	if (t->nparams == 0) {
		t->params[0] = 0;
		t->nparams = 1;
	}
	for (int i = 0; i < t->nparams; i++) {
		int p = t->params[i];
		int ns = 0; /* ':' sub-parameters that follow this one */
		while (i + 1 + ns < t->nparams && t->psub[i + 1 + ns])
			ns++;
		const int *sp = &t->params[i + 1];
		if (p == 0) {
			t->fg = t->bg = t->ul = 0;
			t->attr = 0;
		} else if (p == 1) t->attr |= A_BOLD;
		else if (p == 2) t->attr |= A_DIM;
		else if (p == 3) t->attr |= A_ITALIC;
		else if (p == 4) {
			int style = ns ? sp[0] : 1;
			t->attr &= (uint16_t)~A_UL_ANY;
			if (style == 1) t->attr |= A_UNDER;
			else if (style == 2) t->attr |= A_UL_DOUBLE;
			else if (style == 3) t->attr |= A_UL_CURLY;
			else if (style == 4) t->attr |= A_UL_DOTTED;
			else if (style == 5) t->attr |= A_UL_DASHED;
		} else if (p == 21) {
			t->attr &= (uint16_t)~A_UL_ANY;
			t->attr |= A_UL_DOUBLE;
		}
		else if (p == 7) t->attr |= A_REVERSE;
		else if (p == 8) t->attr |= A_HIDDEN;
		else if (p == 9) t->attr |= A_STRIKE;
		else if (p == 53) t->attr |= A_OVERLINE;
		else if (p == 22) t->attr &= (uint16_t)~(A_BOLD | A_DIM);
		else if (p == 23) t->attr &= (uint16_t)~A_ITALIC;
		else if (p == 24) t->attr &= (uint16_t)~A_UL_ANY;
		else if (p == 27) t->attr &= (uint16_t)~A_REVERSE;
		else if (p == 28) t->attr &= (uint16_t)~A_HIDDEN;
		else if (p == 29) t->attr &= (uint16_t)~A_STRIKE;
		else if (p == 55) t->attr &= (uint16_t)~A_OVERLINE;
		else if (p >= 30 && p <= 37) t->fg = color256(p - 30);
		else if (p == 39) t->fg = 0;
		else if (p >= 40 && p <= 47) t->bg = color256(p - 40);
		else if (p == 49) t->bg = 0;
		else if (p == 59) t->ul = 0;
		else if (p >= 90 && p <= 97) t->fg = color256(p - 90 + 8);
		else if (p >= 100 && p <= 107) t->bg = color256(p - 100 + 8);
		else if (p == 38 || p == 48 || p == 58) {
			uint32_t c = 0;
			int ok = 0, used = 0;
			if (ns > 0) { /* 38:5:n  38:2:r:g:b  38:2:cs:r:g:b */
				if (sp[0] == 5 && ns >= 2) {
					c = color256(sp[1] & 255);
					ok = 1;
				} else if (sp[0] == 2 && ns >= 5) {
					c = rgb(sp[2], sp[3], sp[4]);
					ok = 1;
				} else if (sp[0] == 2 && ns == 4) {
					c = rgb(sp[1], sp[2], sp[3]);
					ok = 1;
				}
				used = ns;
			} else if (i + 2 < t->nparams && sp[0] == 5) { /* 38;5;n */
				c = color256(sp[1] & 255);
				ok = 1;
				used = 2;
			} else if (i + 4 < t->nparams && sp[0] == 2) { /* 38;2;r;g;b */
				c = rgb(sp[1], sp[2], sp[3]);
				ok = 1;
				used = 4;
			} else {
				break;
			}
			i += used;
			ns = 0;
			if (ok) {
				if (p == 38)
					t->fg = c;
				else if (p == 48)
					t->bg = c;
				else
					t->ul = c;
			}
		}
		i += ns;
	}
}

static void save_cursor(struct term *t)
{
	t->sx = t->cx;
	t->sy = t->cy;
	t->sfg = t->fg;
	t->sbg = t->bg;
	t->sul = t->ul;
	t->sattr = t->attr;
	t->s_origin = t->origin;
	t->s_cs[0] = t->cs[0];
	t->s_cs[1] = t->cs[1];
	t->s_gl = t->gl;
	t->s_wrap_pending = t->wrap_pending;
}

static void restore_cursor(struct term *t)
{
	t->cx = t->sx < t->cols ? t->sx : t->cols - 1;
	t->cy = t->sy < t->rows ? t->sy : t->rows - 1;
	t->fg = t->sfg;
	t->bg = t->sbg;
	t->ul = t->sul;
	t->attr = t->sattr;
	t->origin = t->s_origin;
	t->cs[0] = t->s_cs[0];
	t->cs[1] = t->s_cs[1];
	t->gl = t->s_gl;
	t->wrap_pending = t->s_wrap_pending;
}

static void alt_screen(struct term *t, int on, int clear_and_save)
{
	if (on == t->alt)
		return;
	t->kbd_scr[t->alt] = t->kbd_flags; /* the keyboard flags belong to the screen */
	t->kbd_flags = t->kbd_scr[on ? 1 : 0];
	if (on) {
		if (clear_and_save)
			save_cursor(t);
		t->main_scr = t->scr;
		t->scr = screen_new(t->cols, t->rows);
		t->alt = 1;
	} else {
		screen_free(t->scr, t->rows);
		t->scr = t->main_scr;
		t->main_scr = NULL;
		t->alt = 0;
		if (clear_and_save)
			restore_cursor(t);
	}
	t->top = 0;
	t->bottom = t->rows - 1;
	t->wrap_pending = 0;
}

/* 1 set, 0 reset, -1 not a mode we know (DECRQM). */
static int mode_get(const struct term *t, int priv, int p)
{
	if (!priv) {
		if (p == 4) return t->insert;
		if (p == 20) return t->lnm;
		return -1;
	}
	switch (p) {
	case 1: return t->appcursor;
	case 5: return t->reverse_screen;
	case 6: return t->origin;
	case 7: return t->autowrap;
	case 9: return t->mouse == MOUSE_X10;
	case 12: return 0;
	case 25: return t->cursor_visible;
	case 47:
	case 1047:
	case 1049: return t->alt;
	case 66: return t->appkeypad;
	case 1000: return t->mouse == MOUSE_BTN;
	case 1002: return t->mouse == MOUSE_DRAG;
	case 1003: return t->mouse == MOUSE_ANY;
	case 1004: return t->focus_events;
	case 1005: return t->mouse_utf8;
	case 1006: return t->mouse_sgr;
	case 1015: return t->mouse_urxvt;
	case 2004: return t->bracketed;
	case 2026: return t->sync;
	default: return -1;
	}
}

static void set_mode(struct term *t, int priv, int p, int on)
{
	if (priv) {
		switch (p) {
		case 1: t->appcursor = on; break;
		case 5: t->reverse_screen = on; break;
		case 6: t->origin = on; set_cursor(t, 0, 0); break;
		case 7: t->autowrap = on; break;
		case 9: t->mouse = on ? MOUSE_X10 : t->mouse == MOUSE_X10 ? MOUSE_OFF : t->mouse; break;
		case 25: t->cursor_visible = on; break;
		case 47:
		case 1047: alt_screen(t, on, 0); break;
		case 1048:
			if (on)
				save_cursor(t);
			else
				restore_cursor(t);
			break;
		case 1049: alt_screen(t, on, 1); break;
		case 66: t->appkeypad = on; break;
		case 1000:
		case 1002:
		case 1003:
			if (on)
				t->mouse = p;
			else if (t->mouse == p)
				t->mouse = MOUSE_OFF;
			break;
		case 1004: t->focus_events = on; break;
		case 1005: t->mouse_utf8 = on; break;
		case 1006: t->mouse_sgr = on; break;
		case 1015: t->mouse_urxvt = on; break;
		case 2004: t->bracketed = on; break;
		case 2026: t->sync = on; break;
		default: break;
		}
	} else if (p == 4) {
		t->insert = on;
	} else if (p == 20) {
		t->lnm = on;
	}
}

static int arg(struct term *t, int i, int def)
{
	if (i >= t->nparams || t->params[i] == 0)
		return def;
	return t->params[i];
}

static void kbd_push(struct term *t, int flags)
{
	int a = t->alt;
	if (t->kbd_depth[a] == KBD_STACK) {
		memmove(t->kbd_stack[a], t->kbd_stack[a] + 1, (KBD_STACK - 1) * sizeof(int));
		t->kbd_depth[a]--;
	}
	t->kbd_stack[a][t->kbd_depth[a]++] = t->kbd_flags;
	t->kbd_flags = flags & 31;
}

static void kbd_pop(struct term *t, int n)
{
	int a = t->alt;
	while (n-- > 0) {
		if (t->kbd_depth[a] == 0) {
			t->kbd_flags = 0;
			break;
		}
		t->kbd_flags = t->kbd_stack[a][--t->kbd_depth[a]];
	}
}

/* CSI with a private marker (? > < =) */
static void csi_priv(struct term *t, int f)
{
	int m = t->nparams ? t->params[0] : 0;
	switch (t->priv) {
	case '?':
		if (f == 'h' || f == 'l') {
			for (int i = 0; i < (t->nparams ? t->nparams : 1); i++)
				set_mode(t, 1, t->nparams ? t->params[i] : 0, f == 'h');
		} else if (f == 'n') {
			if (m == 6) {
				replyf(t, "\033[?%d;%dR", (t->origin ? t->cy - t->top : t->cy) + 1, t->cx + 1);
			} else if (m == 15) {
				reply(t, "\033[?13n"); /* no printer */
			} else if (m == 25) {
				reply(t, "\033[?21n"); /* UDKs locked */
			} else if (m == 26) {
				reply(t, "\033[?27;1n"); /* keyboard: North American */
			} else if (m == 996) {
				replyf(t, "\033[?997;%dn", t->dark ? 1 : 2);
			}
		} else if (f == 'u') {
			replyf(t, "\033[?%du", t->kbd_flags);
		} else if (f == 'J' || f == 'K') {
			/* DECSED / DECSEL: nothing is protected here, so they erase like ED / EL */
			t->priv = 0;
			if (f == 'J') {
				if (m == 0) {
					erase(t, t->cy, t->cx, t->cols);
					for (int y = t->cy + 1; y < t->rows; y++)
						erase(t, y, 0, t->cols);
				} else if (m == 2) {
					for (int y = 0; y < t->rows; y++)
						erase(t, y, 0, t->cols);
				}
			} else {
				erase(t, t->cy, m == 0 ? t->cx : 0, m == 1 ? t->cx + 1 : t->cols);
			}
		}
		break;
	case '>':
		if (f == 'c') {
			reply(t, "\033[>1;10;0c");
		} else if (f == 'q') {
			reply(t, "\033P>|flterm(0.3)\033\\");
		} else if (f == 'u') {
			kbd_push(t, t->nparams ? t->params[0] : 0);
		} else if (f == 'm') {
			if (m == 4)
				t->modify_other = t->nparams > 1 ? t->params[1] : 0;
		}
		break;
	case '<':
		if (f == 'u')
			kbd_pop(t, t->nparams && t->params[0] ? t->params[0] : 1);
		break;
	case '=':
		if (f == 'u') {
			int flags = t->nparams ? t->params[0] : 0, mode = arg(t, 1, 1);
			if (mode == 1)
				t->kbd_flags = flags & 31;
			else if (mode == 2)
				t->kbd_flags |= flags & 31;
			else if (mode == 3)
				t->kbd_flags &= ~flags & 31;
		}
		break;
	default:
		break;
	}
}

/* CSI with an intermediate byte: DECSCUSR, DECSTR, DECRQM */
static void reset_modes(struct term *t);
static void csi_inter(struct term *t, int f)
{
	if (t->inter == ' ' && f == 'q') { /* DECSCUSR */
		t->cursor_shape = t->nparams ? t->params[0] : 0;
	} else if (t->inter == '!' && f == 'p') { /* DECSTR */
		reset_modes(t);
	} else if (t->inter == '$' && f == 'p') { /* DECRQM */
		int m = t->nparams ? t->params[0] : 0;
		int v = mode_get(t, t->priv == '?', m);
		replyf(t, t->priv == '?' ? "\033[?%d;%d$y" : "\033[%d;%d$y", m, v < 0 ? 0 : v ? 1 : 2);
	}
}

static void csi(struct term *t, int f)
{
	int n = arg(t, 0, 1);
	struct row *r = &t->scr[t->cy];
	if (t->inter) {
		csi_inter(t, f);
		return;
	}
	if (t->priv) {
		csi_priv(t, f);
		return;
	}
	switch (f) {
	case 'A': {
		int min = t->cy >= t->top ? t->top : 0;
		t->cy = t->cy - n < min ? min : t->cy - n;
		t->wrap_pending = 0;
		break;
	}
	case 'B':
	case 'e': {
		int max = t->cy <= t->bottom ? t->bottom : t->rows - 1;
		t->cy = t->cy + n > max ? max : t->cy + n;
		t->wrap_pending = 0;
		break;
	}
	case 'C':
	case 'a': set_cursor(t, t->cx + n, t->origin ? t->cy - t->top : t->cy); break;
	case 'D': set_cursor(t, t->cx - n, t->origin ? t->cy - t->top : t->cy); break;
	case 'E': {
		int max = t->cy <= t->bottom ? t->bottom : t->rows - 1;
		t->cy = t->cy + n > max ? max : t->cy + n;
		t->cx = 0;
		t->wrap_pending = 0;
		break;
	}
	case 'F': {
		int min = t->cy >= t->top ? t->top : 0;
		t->cy = t->cy - n < min ? min : t->cy - n;
		t->cx = 0;
		t->wrap_pending = 0;
		break;
	}
	case 'G':
	case '`': set_cursor(t, n - 1, t->origin ? t->cy - t->top : t->cy); break;
	case 'd': set_cursor(t, t->cx, n - 1); break;
	case 'H':
	case 'f': set_cursor(t, arg(t, 1, 1) - 1, arg(t, 0, 1) - 1); break;
	case 'I':
		for (int k = 0; k < n; k++) {
			do t->cx++; while (t->cx < t->cols - 1 && !t->tabs[t->cx]);
		}
		if (t->cx >= t->cols)
			t->cx = t->cols - 1;
		t->wrap_pending = 0;
		break;
	case 'Z':
		for (int k = 0; k < n; k++) {
			do t->cx--; while (t->cx > 0 && !t->tabs[t->cx]);
		}
		if (t->cx < 0)
			t->cx = 0;
		t->wrap_pending = 0;
		break;
	case 'J': {
		int m = t->nparams ? t->params[0] : 0;
		if (m == 0) {
			erase(t, t->cy, t->cx, t->cols);
			for (int y = t->cy + 1; y < t->rows; y++)
				erase(t, y, 0, t->cols);
		} else if (m == 1) {
			for (int y = 0; y < t->cy; y++)
				erase(t, y, 0, t->cols);
			erase(t, t->cy, 0, t->cx + 1);
		} else if (m == 2) {
			for (int y = 0; y < t->rows; y++)
				erase(t, y, 0, t->cols);
		} else if (m == 3 && !t->alt) {
			for (int i = 0; i < t->sb_len; i++)
				free(sb_at(t, i)->c), sb_at(t, i)->c = NULL;
			t->sb_len = 0;
			t->sb_head = 0;
		}
		break;
	}
	case 'K': {
		int m = t->nparams ? t->params[0] : 0;
		if (m == 0)
			erase(t, t->cy, t->cx, t->cols);
		else if (m == 1)
			erase(t, t->cy, 0, t->cx + 1);
		else if (m == 2)
			erase(t, t->cy, 0, t->cols);
		break;
	}
	case 'X': erase(t, t->cy, t->cx, t->cx + n); break;
	case '@':
		if (n > t->cols - t->cx)
			n = t->cols - t->cx;
		fix_wide(r, t->cx);
		memmove(&r->c[t->cx + n], &r->c[t->cx], (size_t)(t->cols - t->cx - n) * sizeof(struct cell));
		erase(t, t->cy, t->cx, t->cx + n);
		t->wrap_pending = 0;
		break;
	case 'P':
		if (n > t->cols - t->cx)
			n = t->cols - t->cx;
		fix_wide(r, t->cx);
		memmove(&r->c[t->cx], &r->c[t->cx + n], (size_t)(t->cols - t->cx - n) * sizeof(struct cell));
		erase(t, t->cy, t->cols - n, t->cols);
		t->wrap_pending = 0;
		break;
	case 'L':
	case 'M':
		if (t->cy >= t->top && t->cy <= t->bottom) {
			int save = t->top;
			t->top = t->cy;
			if (f == 'L')
				scroll_down(t, n);
			else
				scroll_up(t, n);
			t->top = save;
			t->cx = 0;
			t->wrap_pending = 0;
		}
		break;
	case 'S': scroll_up(t, n); break;
	case 'T': scroll_down(t, n); break;
	case 'b':
		for (int k = 0; k < n && k < 1000; k++)
			put_char(t, t->last_cp ? t->last_cp : ' ');
		break;
	case 'g':
		if (t->nparams == 0 || t->params[0] == 0)
			t->tabs[t->cx] = 0;
		else if (t->params[0] == 3)
			memset(t->tabs, 0, (size_t)t->cols + 1);
		break;
	case 'h':
	case 'l':
		for (int i = 0; i < (t->nparams ? t->nparams : 1); i++)
			set_mode(t, 0, t->nparams ? t->params[i] : 0, f == 'h');
		break;
	case 'm':
		sgr(t);
		break;
	case 'n': {
		int m = t->nparams ? t->params[0] : 0;
		if (m == 5)
			reply(t, "\033[0n");
		else if (m == 6)
			replyf(t, "\033[%d;%dR", (t->origin ? t->cy - t->top : t->cy) + 1, t->cx + 1);
		break;
	}
	case 'c':
		if (!t->nparams || t->params[0] == 0)
			reply(t, "\033[?62;22c");
		break;
	case 't': {
		int m = t->nparams ? t->params[0] : 0;
		if (m == 14)
			replyf(t, "\033[4;%d;%dt", t->px_h, t->px_w);
		else if (m == 16)
			replyf(t, "\033[6;%d;%dt", t->cell_h, t->cell_w);
		else if (m == 18 || m == 19)
			replyf(t, "\033[8;%d;%dt", t->rows, t->cols);
		break;
	}
	case 'r': {
		int top = arg(t, 0, 1) - 1, bot = arg(t, 1, t->rows) - 1;
		if (bot >= t->rows)
			bot = t->rows - 1;
		if (top < bot) {
			t->top = top;
			t->bottom = bot;
		}
		set_cursor(t, 0, 0);
		break;
	}
	case 's': save_cursor(t); break;
	case 'u': restore_cursor(t); break;
	default:
		break;
	}
}

static void reset_modes(struct term *t)
{
	t->fg = t->bg = t->ul = 0;
	t->attr = 0;
	t->cur_link = 0;
	t->top = 0;
	t->bottom = t->rows - 1;
	t->autowrap = 1;
	t->origin = t->insert = t->appcursor = t->appkeypad = t->bracketed = t->lnm = 0;
	t->reverse_screen = t->mouse = t->mouse_sgr = t->mouse_urxvt = t->mouse_utf8 = t->focus_events = 0;
	t->sync = t->modify_other = t->kbd_flags = 0;
	t->kbd_depth[0] = t->kbd_depth[1] = 0;
	t->cursor_shape = 0;
	t->cs[0] = t->cs[1] = 'B';
	t->gl = 0;
	t->cursor_visible = 1;
	t->wrap_pending = 0;
}

static void reset(struct term *t)
{
	for (int y = 0; y < t->rows; y++)
		erase(t, y, 0, t->cols);
	reset_modes(t);
	t->cx = t->cy = 0;
	memset(t->tabs, 0, (size_t)t->cols + 1);
	for (int i = 8; i < t->cols; i += 8)
		t->tabs[i] = 1;
}

static void esc_final(struct term *t, int c)
{
	switch (c) {
	case '7': save_cursor(t); break;
	case '8': restore_cursor(t); break;
	case 'D': linefeed(t); break;
	case 'E':
		t->cx = 0;
		linefeed(t);
		t->wrap_pending = 0;
		break;
	case 'M':
		if (t->cy == t->top)
			scroll_down(t, 1);
		else if (t->cy > 0)
			t->cy--;
		break;
	case 'H': t->tabs[t->cx] = 1; break;
	case '=': t->appkeypad = 1; break;
	case '>': t->appkeypad = 0; break;
	case 'c': reset(t); break;
	default: break;
	}
}

/* ---- OSC ----------------------------------------------------------------------------------------- */

static int b64val(int c)
{
	if (c >= 'A' && c <= 'Z') return c - 'A';
	if (c >= 'a' && c <= 'z') return c - 'a' + 26;
	if (c >= '0' && c <= '9') return c - '0' + 52;
	if (c == '+' || c == '-') return 62;
	if (c == '/' || c == '_') return 63;
	return -1;
}

static void osc_color_reply(struct term *t, int code, uint32_t c, const char *st)
{
	replyf(t, "\033]%d;rgb:%02x%02x/%02x%02x/%02x%02x%s", code, c >> 16 & 255, c >> 16 & 255, c >> 8 & 255,
	       c >> 8 & 255, c & 255, c & 255, st);
}

static void osc_end(struct term *t, const char *st)
{
	if (!t->osc)
		return;
	t->osc[t->osc_len] = 0;
	char *s = t->osc;
	int code = atoi(s);
	char *sep = strchr(s, ';');
	char *arg_s = sep ? sep + 1 : (char *)"";
	switch (code) {
	case 0:
	case 2:
		if (sep && t->on_title)
			t->on_title(t->ud, arg_s);
		break;
	case 4: { /* 4;N;? */
		char *q = strchr(arg_s, ';');
		if (q && !strcmp(q + 1, "?")) {
			int idx = atoi(arg_s) & 255;
			uint32_t c = color256(idx) & 0xffffff;
			replyf(t, "\033]4;%d;rgb:%02x%02x/%02x%02x/%02x%02x%s", idx, c >> 16 & 255, c >> 16 & 255,
			       c >> 8 & 255, c >> 8 & 255, c & 255, c & 255, st);
		}
		break;
	}
	case 7: { /* file://host/path */
		if (!sep || !t->on_cwd)
			break;
		const char *p = arg_s;
		if (strncmp(p, "file://", 7))
			break;
		p += 7;
		p = strchr(p, '/');
		if (!p)
			break;
		char path[1024];
		size_t n = 0;
		for (; *p && n < sizeof path - 1; p++) {
			if (*p == '%' && p[1] && p[2]) {
				char h[3] = {p[1], p[2], 0};
				path[n++] = (char)strtol(h, NULL, 16);
				p += 2;
			} else {
				path[n++] = *p;
			}
		}
		path[n] = 0;
		t->on_cwd(t->ud, path);
		break;
	}
	case 8: { /* 8;params;URI */
		char *uri = sep ? strchr(arg_s, ';') : NULL;
		if (!uri)
			break;
		uri++;
		if (!*uri) {
			t->cur_link = 0;
			break;
		}
		int last = t->link_next > 1 ? t->link_next - 1 : NLINKS - 1;
		if (t->links[last] && !strcmp(t->links[last], uri)) {
			t->cur_link = (uint16_t)last;
			break;
		}
		int idx = t->link_next;
		free(t->links[idx]);
		t->links[idx] = strdup(uri);
		t->link_next = idx + 1 >= NLINKS ? 1 : idx + 1;
		t->cur_link = (uint16_t)idx;
		break;
	}
	case 10:
	case 11:
	case 12:
		if (sep && !strcmp(arg_s, "?"))
			osc_color_reply(t, code, code == 10 ? t->def_fg : code == 11 ? t->def_bg : t->def_fg, st);
		break;
	case 52: { /* 52;c;DATA */
		char *d = sep ? strchr(arg_s, ';') : NULL;
		if (!d)
			break;
		d++;
		if (!strcmp(d, "?")) { /* reading the clipboard is not offered: answer "empty" */
			replyf(t, "\033]52;%.*s;%s", (int)(d - 1 - arg_s), arg_s, st);
			break;
		}
		if (!t->on_clipboard)
			break;
		size_t len = strlen(d);
		char *out = malloc(len / 4 * 3 + 4);
		if (!out)
			break;
		size_t o = 0;
		int acc = 0, bits = 0;
		for (size_t i = 0; i < len; i++) {
			int v = b64val((unsigned char)d[i]);
			if (v < 0)
				continue;
			acc = (acc << 6 | v) & 0xffff;
			bits += 6;
			if (bits >= 8) {
				bits -= 8;
				out[o++] = (char)(acc >> bits & 255);
			}
		}
		out[o] = 0;
		t->on_clipboard(t->ud, out, o);
		free(out);
		break;
	}
	default:
		break;
	}
}

static void control(struct term *t, unsigned char c)
{
	switch (c) {
	case '\a':
		if (t->on_bell)
			t->on_bell(t->ud);
		break;
	case '\b':
		if (t->cx > 0)
			t->cx--;
		t->wrap_pending = 0;
		break;
	case '\t':
		do t->cx++; while (t->cx < t->cols - 1 && !t->tabs[t->cx]);
		if (t->cx >= t->cols)
			t->cx = t->cols - 1;
		t->wrap_pending = 0;
		break;
	case '\n':
	case '\v':
	case '\f':
		linefeed(t);
		if (t->lnm)
			t->cx = 0;
		t->wrap_pending = 0;
		break;
	case '\r':
		t->cx = 0;
		t->wrap_pending = 0;
		break;
	case 0x0e: t->gl = 1; break; /* SO */
	case 0x0f: t->gl = 0; break; /* SI */
	default: break;
	}
}

static void osc_add(struct term *t, char c)
{
	if (t->osc_len >= OSC_MAX)
		return;
	if (t->osc_len + 2 > t->osc_cap) {
		int nc = t->osc_cap ? t->osc_cap * 2 : 512;
		char *n = realloc(t->osc, (size_t)nc);
		if (!n)
			return;
		t->osc = n;
		t->osc_cap = nc;
	}
	t->osc[t->osc_len++] = c;
}

static void utf_done(struct term *t)
{
	uint32_t c = t->utf;
	if (c > 0x10ffff || (c >= 0xd800 && c < 0xe000))
		c = 0xfffd;
	put_char(t, c);
}

static void feed_byte(struct term *t, unsigned char c)
{
	if ((c == 0x18 || c == 0x1a) && t->st != S_GROUND) { /* CAN, SUB: abandon the sequence */
		t->st = S_GROUND;
		return;
	}
	switch (t->st) {
	case S_GROUND:
		if (t->utf_left) {
			if ((c & 0xc0) == 0x80) {
				t->utf = t->utf << 6 | (c & 0x3f);
				if (--t->utf_left == 0)
					utf_done(t);
				return;
			}
			t->utf_left = 0;
			put_char(t, 0xfffd);
		}
		if (c >= 0x20 && c < 0x7f) {
			put_char(t, c);
		} else if (c >= 0xc2 && c < 0xe0) {
			t->utf = c & 0x1f;
			t->utf_left = 1;
		} else if (c >= 0xe0 && c < 0xf0) {
			t->utf = c & 0x0f;
			t->utf_left = 2;
		} else if (c >= 0xf0 && c < 0xf5) {
			t->utf = c & 0x07;
			t->utf_left = 3;
		} else if (c == 0x1b) {
			t->st = S_ESC;
		} else if (c < 0x20) {
			control(t, c);
		} else if (c >= 0x80) {
			put_char(t, 0xfffd); /* a stray continuation byte, 0xc0, 0xc1, 0xf5..0xff */
		}
		return;
	case S_ESC:
		if (c == '[') {
			t->st = S_CSI;
			t->nparams = 0;
			memset(t->params, 0, sizeof t->params);
			memset(t->psub, 0, sizeof t->psub);
			t->priv = t->inter = 0;
		} else if (c == ']') {
			t->st = S_OSC;
			t->osc_len = 0;
		} else if (c == 'P' || c == '_' || c == '^' || c == 'X') {
			t->st = S_STR;
		} else if (c >= 0x20 && c <= 0x2f) {
			t->inter = (char)c;
			t->st = S_ESC_INTER;
		} else if (c == 0x1b) {
			t->st = S_ESC;
		} else if (c < 0x20) {
			control(t, c);
		} else {
			esc_final(t, c);
			t->st = S_GROUND;
		}
		return;
	case S_ESC_INTER:
		if (c >= 0x20 && c <= 0x2f)
			return;
		if (t->inter == '(')
			t->cs[0] = c == '0' ? '0' : 'B';
		else if (t->inter == ')')
			t->cs[1] = c == '0' ? '0' : 'B';
		else if (t->inter == '#' && c == '8') { /* DECALN */
			for (int y = 0; y < t->rows; y++)
				for (int x = 0; x < t->cols; x++)
					t->scr[y].c[x] = (struct cell){'E', 0, 0, 0, 0, 0, 0};
			t->top = 0;
			t->bottom = t->rows - 1;
			set_cursor(t, 0, 0);
		}
		t->st = S_GROUND;
		return;
	case S_CSI:
		if (c >= '0' && c <= '9') {
			if (t->nparams == 0)
				t->nparams = 1;
			if (t->nparams <= 32) {
				int *p = &t->params[t->nparams - 1];
				if (*p < 100000)
					*p = *p * 10 + (c - '0');
			}
		} else if (c == ';' || c == ':') {
			if (t->nparams == 0)
				t->nparams = 1;
			if (t->nparams < 32) {
				t->psub[t->nparams] = c == ':';
				t->nparams++;
			}
		} else if (c >= '<' && c <= '?') {
			t->priv = (char)c;
		} else if (c >= 0x20 && c <= 0x2f) {
			t->inter = (char)c;
		} else if (c >= 0x40 && c <= 0x7e) {
			csi(t, c);
			t->st = S_GROUND;
		} else if (c == 0x1b) {
			t->st = S_ESC;
		} else if (c < 0x20) {
			control(t, c);
		} else {
			t->st = S_CSI_IGN;
		}
		return;
	case S_CSI_IGN:
		if (c >= 0x40 && c <= 0x7e)
			t->st = S_GROUND;
		return;
	case S_OSC:
		if (c == 0x07) {
			osc_end(t, "\a");
			t->st = S_GROUND;
		} else if (c == 0x1b) {
			t->st = S_OSC_ESC;
		} else if (c >= 0x20) {
			osc_add(t, (char)c);
		}
		return;
	case S_OSC_ESC:
		osc_end(t, "\033\\");
		t->st = c == '\\' ? S_GROUND : S_ESC;
		if (c != '\\')
			feed_byte(t, c);
		return;
	case S_STR:
		if (c == 0x07)
			t->st = S_GROUND;
		else if (c == 0x1b)
			t->st = S_STR_ESC;
		return;
	case S_STR_ESC:
		t->st = c == '\\' ? S_GROUND : S_STR;
		return;
	}
}

void term_feed(struct term *t, const char *buf, size_t n)
{
	for (size_t i = 0; i < n; i++)
		feed_byte(t, (unsigned char)buf[i]);
}

/* ---- text extraction --------------------------------------------------------------------------- */

char *term_text(const struct term *t, int x0, int y0, int x1, int y1)
{
	if (y1 < y0 || (y1 == y0 && x1 < x0)) {
		int a = x0, b = y0;
		x0 = x1, y0 = y1, x1 = a, y1 = b;
	}
	size_t cap = 256, n = 0;
	char *out = malloc(cap);
	for (int y = y0; y <= y1; y++) {
		const struct row *r = term_abs_row(t, y);
		if (!r)
			break;
		int a = y == y0 ? x0 : 0, b = y == y1 ? x1 : r->cols - 1;
		if (b >= r->cols)
			b = r->cols - 1;
		int last = b;
		/* trailing blanks are not text, unless the line goes on in the next one (autowrap) */
		while (last >= a && (r->c[last].cp == 0 || r->c[last].cp == ' ') && y != y1 && !r->wrapped)
			last--;
		for (int x = a; x <= last; x++) {
			if (r->c[x].attr & A_CONT)
				continue;
			uint32_t cps[2] = {r->c[x].cp ? r->c[x].cp : ' ', r->c[x].comb};
			for (int k = 0; k < 2; k++) {
				uint32_t cp = cps[k];
				if (!cp)
					continue;
				if (n + 8 > cap) {
					cap *= 2;
					out = realloc(out, cap);
				}
				if (cp < 0x80)
					out[n++] = (char)cp;
				else if (cp < 0x800) {
					out[n++] = (char)(0xc0 | cp >> 6);
					out[n++] = (char)(0x80 | (cp & 0x3f));
				} else if (cp < 0x10000) {
					out[n++] = (char)(0xe0 | cp >> 12);
					out[n++] = (char)(0x80 | (cp >> 6 & 0x3f));
					out[n++] = (char)(0x80 | (cp & 0x3f));
				} else {
					out[n++] = (char)(0xf0 | cp >> 18);
					out[n++] = (char)(0x80 | (cp >> 12 & 0x3f));
					out[n++] = (char)(0x80 | (cp >> 6 & 0x3f));
					out[n++] = (char)(0x80 | (cp & 0x3f));
				}
			}
		}
		if (y != y1 && !r->wrapped) {
			if (n + 2 > cap)
				out = realloc(out, cap *= 2);
			out[n++] = '\n';
		}
	}
	out[n] = 0;
	return out;
}
