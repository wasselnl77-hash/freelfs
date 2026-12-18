/* flterm.h -- the terminal emulator core (no UI in here)
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef FLTERM_H
#define FLTERM_H

#include <stddef.h>
#include <stdint.h>

enum {
	A_BOLD = 1, A_DIM = 2, A_ITALIC = 4, A_UNDER = 8, A_REVERSE = 16, A_STRIKE = 32,
	A_WIDE = 64,   /* first half of a double-width character */
	A_CONT = 128,  /* second half: draws nothing */
	A_HIDDEN = 256,
	A_UL_DOUBLE = 512, A_UL_CURLY = 1024, A_UL_DOTTED = 2048, A_UL_DASHED = 4096,
	A_OVERLINE = 8192
};
#define A_UL_ANY (A_UNDER | A_UL_DOUBLE | A_UL_CURLY | A_UL_DOTTED | A_UL_DASHED)

struct cell {
	uint32_t cp;
	uint32_t fg, bg; /* 0 = the default colour, else 0xff000000 | rgb */
	uint32_t ul;     /* underline colour, 0 = the foreground */
	uint16_t attr;
	uint16_t comb;   /* one combining mark drawn over cp (0 = none) */
	uint16_t link;   /* OSC 8 hyperlink: index into term_link(), 0 = none */
};

struct row {
	struct cell *c;
	int cols;
	int wrapped;     /* this row ended by autowrap: the next row continues it */
};

#define SCROLLBACK 10000
#define KBD_STACK 16
#define NLINKS 4096

enum { MOUSE_OFF = 0, MOUSE_X10 = 9, MOUSE_BTN = 1000, MOUSE_DRAG = 1002, MOUSE_ANY = 1003 };

struct term {
	int cols, rows;
	struct row *scr;       /* the visible screen: rows entries */
	struct row *main_scr;  /* parked while the alternate screen is up */
	int alt;
	struct row *sb;        /* scrollback ring */
	int sb_head, sb_len;
	int cx, cy, wrap_pending;
	uint32_t fg, bg, ul;
	uint16_t attr;
	uint16_t cur_link;
	int top, bottom;       /* scroll region, inclusive */
	/* saved cursor */
	int sx, sy;
	uint32_t sfg, sbg, sul;
	uint16_t sattr;
	int s_origin, s_wrap_pending, s_gl;
	char s_cs[2];
	int alt_sx, alt_sy;    /* the cursor saved by 1049 */
	/* modes */
	int autowrap, origin, insert, appcursor, appkeypad, bracketed, cursor_visible, lnm;
	int reverse_screen;    /* DECSCNM */
	int mouse;             /* MOUSE_* */
	int mouse_sgr, mouse_urxvt, mouse_utf8;
	int focus_events;      /* 1004 */
	int sync;              /* 2026: the owner holds back drawing */
	int cursor_shape;      /* DECSCUSR: 0/1 blinking block, 2 block, 3/4 underline, 5/6 bar */
	int modify_other;      /* xterm modifyOtherKeys level */
	int kbd_flags;         /* kitty keyboard protocol flags, the active ones */
	int kbd_stack[2][KBD_STACK], kbd_depth[2], kbd_scr[2]; /* per screen: main, alternate */
	char cs[2];            /* G0, G1: 'B' ASCII, '0' DEC line drawing */
	int gl;                /* 0: G0, 1: G1 */
	unsigned char *tabs;
	uint32_t last_cp;
	/* parser */
	int st;
	int params[32], nparams;
	unsigned char psub[32]; /* params[i] followed a ':' */
	char priv, inter;
	uint32_t utf, utf_left;
	char *osc;             /* OSC string, grown as needed (capped) */
	int osc_len, osc_cap;
	/* hyperlinks (OSC 8): strings, a ring of NLINKS */
	char *links[NLINKS];
	int link_next;
	/* facts the owner fills in, for the replies */
	int px_w, px_h, cell_w, cell_h;
	uint32_t def_fg, def_bg; /* 0xRRGGBB, for OSC 10/11 queries */
	int dark;                /* 1: the ground is dark (CSI ? 996 n) */
	/* results for the owner */
	int out_fd;            /* answers to queries go here */
	void (*on_title)(void *ud, const char *title);
	void (*on_clipboard)(void *ud, const char *text, size_t len); /* OSC 52 set (decoded) */
	void (*on_cwd)(void *ud, const char *path);                   /* OSC 7 */
	void (*on_bell)(void *ud);
	void *ud;
	int scrolled;          /* lines moved into scrollback since the owner last looked */
};

struct term *term_new(int cols, int rows);
void term_free(struct term *t);
void term_resize(struct term *t, int cols, int rows);
void term_feed(struct term *t, const char *buf, size_t n);
/* A line for drawing: v is 0 at the top of the view, off lines back in the scrollback. */
const struct row *term_view_row(const struct term *t, int off, int v);
/* The text of the cells between two points (line numbers count scrollback + screen). */
char *term_text(const struct term *t, int x0, int y0, int x1, int y1);
/* A line by absolute number (scrollback first), NULL past the end. */
const struct row *term_abs_row(const struct term *t, int y);
int term_cwidth(uint32_t cp);
/* The URI of hyperlink number i (cell.link), or NULL. */
const char *term_link(const struct term *t, int i);

/* ---- keys (keys.c) ---- */
/* Mouse report for a button event; returns the bytes written to out (0: nothing to send in this mode).
 * type: 0 press, 1 release, 2 motion, 3 wheel. button: 0 left, 1 middle, 2 right, 64 wheel up, 65 wheel down
 * (for motion: the held button, or 3 for none). mods: FL_MOD_* bits. x, y: cell, 0-based. */
int term_mouse_report(const struct term *t, int type, int button, int mods, int x, int y, char *out, size_t cap);
/* The bytes a key sends. sym: an XKB keysym; utf8: what it types; mods: FL_MOD_* (1 shift 2 ctrl 4 alt 8 super);
 * pressed: 1 press, 2 repeat, 0 release. Returns the length (0: nothing). */
int term_key_encode(const struct term *t, uint32_t sym, const char *utf8, int mods, int pressed, char *out, size_t cap);

#endif
