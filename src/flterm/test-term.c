/* test-term.c -- feeds byte strings to the emulator and the key/mouse encoders, checks screen and replies.
 * Host-side, no window: make check. Every check can fail.
 * SPDX-License-Identifier: Apache-2.0
 */
#include "flterm.h"

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <xkbcommon/xkbcommon-keysyms.h>

static int fails, total;
static struct term *T;
static int rfd[2];
static char title[256], clip[4096], cwd[512];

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

static void on_title(void *ud, const char *s) { snprintf(title, sizeof title, "%s", s); }
static void on_clip(void *ud, const char *s, size_t n) { snprintf(clip, sizeof clip, "%.*s", (int)n, s); }
static void on_cwd(void *ud, const char *s) { snprintf(cwd, sizeof cwd, "%s", s); }

static void fresh(int cols, int rows)
{
	if (T)
		term_free(T);
	T = term_new(cols, rows);
	T->out_fd = rfd[1];
	T->on_title = on_title;
	T->on_clipboard = on_clip;
	T->on_cwd = on_cwd;
	T->px_w = cols * 8;
	T->px_h = rows * 16;
	T->cell_w = 8;
	T->cell_h = 16;
	title[0] = clip[0] = cwd[0] = 0;
	char junk[256];
	while (read(rfd[0], junk, sizeof junk) > 0)
		;
}

static void feed(const char *s) { term_feed(T, s, strlen(s)); }

/* what the terminal wrote back since the last call */
static const char *answer(void)
{
	static char buf[1024];
	ssize_t n = read(rfd[0], buf, sizeof buf - 1);
	buf[n > 0 ? n : 0] = 0;
	return buf;
}

static char *line(int y, char *buf, size_t cap)
{
	size_t n = 0;
	for (int x = 0; x < T->cols && n + 5 < cap; x++) {
		const struct cell *k = &T->scr[y].c[x];
		if (k->attr & A_CONT)
			continue;
		uint32_t cp = k->cp ? k->cp : ' ';
		if (cp < 0x80)
			buf[n++] = (char)cp;
		else
			buf[n++] = '?';
	}
	while (n && buf[n - 1] == ' ')
		n--;
	buf[n] = 0;
	return buf;
}

static int row_is(int y, const char *want)
{
	char b[512];
	return !strcmp(line(y, b, sizeof b), want);
}

static const struct cell *at(int x, int y) { return &T->scr[y].c[x]; }

static int key(uint32_t sym, const char *u, int mods, const char *want)
{
	char b[64];
	int n = term_key_encode(T, sym, u, mods, 1, b, sizeof b);
	b[n] = 0;
	if (strcmp(b, want)) {
		printf("     key %x mods %d: got ", sym, mods);
		for (int i = 0; i < n; i++)
			printf(b[i] < 32 ? "^%c" : "%c", b[i] < 32 ? b[i] + 64 : b[i]);
		printf(" want ");
		for (const char *p = want; *p; p++)
			printf(*p < 32 ? "^%c" : "%c", *p < 32 ? *p + 64 : *p);
		printf("\n");
	}
	return !strcmp(b, want);
}

static int mouse(int type, int button, int mods, int x, int y, const char *want)
{
	char b[64];
	int n = term_mouse_report(T, type, button, mods, x, y, b, sizeof b);
	b[n] = 0;
	if (strcmp(b, want)) {
		printf("     mouse: got ");
		for (int i = 0; i < n; i++)
			printf(b[i] < 32 ? "^%c" : "%c", b[i] < 32 ? b[i] + 64 : b[i]);
		printf(" want %s\n", want);
	}
	return !strcmp(b, want);
}

enum { SHIFT = 1, CTRL = 2, ALT = 4 };

int main(void)
{
	if (pipe(rfd) < 0)
		return 2;
	fcntl(rfd[0], F_SETFL, O_NONBLOCK);

	/* ---- text, wrap, cursor ---- */
	fresh(10, 4);
	feed("hello");
	CHECK("text lands on the first row", row_is(0, "hello") && T->cx == 5 && T->cy == 0);
	feed("\r\nworld!!!!!!X");
	CHECK("autowrap continues on the next row", row_is(1, "world!!!!!") && row_is(2, "!X"));
	{
		char *s = term_text(T, 0, T->sb_len + 1, 9, T->sb_len + 2);
		CHECK("copying a wrapped line does not insert a newline", !strchr(s, '\n') && strstr(s, "world!!!!!!X"));
		free(s);
	}
	fresh(10, 4);
	feed("\033[2;5Hx\033[Ay\033[3Bz");
	CHECK("CUP, CUU, CUD", at(4, 1)->cp == 'x' && at(5, 0)->cp == 'y' && at(6, 3)->cp == 'z');
	feed("\033[H\033[2J");
	CHECK("ED 2 clears everything", row_is(0, "") && row_is(1, "") && T->cx == 0 && T->cy == 0);
	feed("abcdef\033[3D\033[K");
	CHECK("EL 0 erases to the end of the line", row_is(0, "abc"));
	feed("\033[1;1Hxy\033[1K");
	CHECK("EL 1 erases up to and including the cursor", at(0, 0)->cp == 0 && at(1, 0)->cp == 0 && at(2, 0)->cp == 0);
	fresh(10, 4);
	feed("abcdef\033[1;3H\033[2@");
	CHECK("ICH inserts blanks", row_is(0, "ab  cdef"));
	feed("\033[1;3H\033[3P");
	CHECK("DCH deletes characters", row_is(0, "abdef"));
	feed("\033[1;3H\033[2X");
	CHECK("ECH erases without moving", row_is(0, "ab  f") && T->cx == 2);
	fresh(10, 4);
	feed("1\r\n2\r\n3\r\n4\033[2;1H\033[L");
	CHECK("IL inserts a line", row_is(0, "1") && row_is(1, "") && row_is(2, "2") && row_is(3, "3"));
	feed("\033[M");
	CHECK("DL deletes a line", row_is(1, "2") && row_is(2, "3") && row_is(3, ""));

	/* ---- tabs, REP, charsets, modes ---- */
	fresh(20, 3);
	feed("a\tb\033[3C\033[2bZ");
	CHECK("tab goes to column 8", at(8, 0)->cp == 'b');
	CHECK("REP repeats the last character", at(12, 0)->cp == 'b' && at(13, 0)->cp == 'b' && at(14, 0)->cp == 'Z');
	feed("\033[3g\033[1;5H\033H\r\tQ");
	CHECK("HTS sets a stop, TBC 3 cleared the others", at(4, 0)->cp == 'Q');
	fresh(20, 3);
	feed("\033(0lqk\033(B");
	CHECK("DEC line drawing", at(0, 0)->cp == 0x250c && at(1, 0)->cp == 0x2500 && at(2, 0)->cp == 0x2510);
	feed("\r\n\033)0\016q\017q");
	CHECK("SO/SI switch to G1 and back", at(0, 1)->cp == 0x2500 && at(1, 1)->cp == 'q');
	fresh(5, 3);
	feed("\033[?7lABCDEFG");
	CHECK("autowrap off keeps the line", row_is(0, "ABCDG"));
	fresh(10, 3);
	feed("abc\033[1;1H\033[4hXY");
	CHECK("insert mode pushes text right", row_is(0, "XYabc"));
	fresh(6, 3);
	feed("\033#8");
	CHECK("DECALN fills the screen with E", row_is(0, "EEEEEE") && row_is(2, "EEEEEE"));
	fresh(10, 6);
	feed("\033[2;4r\033[?6h\033[1;1Hx");
	CHECK("origin mode counts from the scroll region", at(0, 1)->cp == 'x');
	feed("\033[?6l\033[1;1H\033[A");
	CHECK("CUU above the region goes no higher than row 1", T->cy == 0);
	feed("\033[2;1H\033[A");
	CHECK("CUU on the top margin stays", T->cy == 1);
	fresh(10, 6);
	feed("\033[2;4r\033[3;1H\033[5A");
	CHECK("CUU stops at the top margin", T->cy == 1);
	feed("\033[B\033[B\033[9B");
	CHECK("CUD stops at the bottom margin", T->cy == 3);

	/* ---- scroll regions ---- */
	fresh(10, 5);
	feed("A\r\nB\r\nC\r\nD\r\nE\033[2;4r\033[4;1H\n");
	CHECK("scroll region scrolls inside", row_is(0, "A") && row_is(1, "C") && row_is(2, "D") && row_is(3, "") && row_is(4, "E"));
	CHECK("a region scroll does not fill the scrollback", T->sb_len == 0);
	feed("\033[2;1H\033M");
	CHECK("RI at the top margin scrolls down", row_is(1, "") && row_is(2, "C"));
	fresh(10, 3);
	feed("1\r\n2\r\n3\r\n4\r\n5");
	CHECK("lines scrolled off the top go to the scrollback", T->sb_len == 2 && row_is(0, "3"));
	{
		const struct row *r = term_abs_row(T, 0);
		CHECK("scrollback is readable by absolute line", r && r->c[0].cp == '1');
	}

	/* ---- scrollback depth ---- */
	fresh(20, 5);
	for (int i = 0; i < 12000; i++) {
		char b[32];
		snprintf(b, sizeof b, "line %d\r\n", i);
		feed(b);
	}
	CHECK("scrollback keeps 10000 lines", T->sb_len == 10000 && SCROLLBACK >= 10000);
	{
		char *s = term_text(T, 0, 0, 10, 0);
		CHECK("oldest kept line is right", !strncmp(s, "line 1996", 9));
		free(s);
	}

	/* ---- alternate screen ---- */
	fresh(10, 4);
	feed("main\033[2;3H\033[?1049hALT\033[?1049l");
	CHECK("1049 restores screen and cursor", row_is(0, "main") && T->cx == 2 && T->cy == 1 && !T->alt);
	feed("\033[?1049h");
	CHECK("1049 gives a clean alternate screen", T->alt && row_is(0, ""));
	for (int i = 0; i < 20; i++)
		feed("x\r\n");
	CHECK("the alternate screen has no scrollback", T->sb_len == 0);
	feed("\033[?1049l");
	fresh(10, 4);
	feed("m\033[?47hq\033[?47l");
	CHECK("47 switches screens", row_is(0, "m"));
	feed("\033[?1047hq\033[?1047l");
	CHECK("1047 switches screens", row_is(0, "m"));

	/* ---- SGR ---- */
	fresh(20, 3);
	feed("\033[1;3;31mA\033[0mB");
	CHECK("SGR bold italic red", (at(0, 0)->attr & A_BOLD) && (at(0, 0)->attr & A_ITALIC) && at(0, 0)->fg == (0xff000000u | 0xe06c6c));
	CHECK("SGR 0 resets", at(1, 0)->attr == 0 && at(1, 0)->fg == 0);
	feed("\033[38;2;10;20;30;48;2;40;50;60mC");
	CHECK("24-bit colour, semicolon form", at(2, 0)->fg == 0xff0a141eu && at(2, 0)->bg == 0xff28323cu);
	feed("\033[0m\033[38:2::70:80:90;48:2:1:2:3mD");
	CHECK("24-bit colour, colon form (with and without colour space)", at(3, 0)->fg == (0xff000000u | 70u << 16 | 80u << 8 | 90u));
	CHECK("48:2:r:g:b without colour space", at(3, 0)->bg == (0xff000000u | 1u << 16 | 2u << 8 | 3u));
	feed("\033[0m\033[38;5;196mE\033[48:5:21mF");
	CHECK("256 colours, both forms", at(4, 0)->fg == 0xffff0000u && at(5, 0)->bg == 0xff0000ffu);
	feed("\033[0m\033[4:3mG");
	CHECK("4:3 is a curly underline, not underline plus italic", (at(6, 0)->attr & A_UL_CURLY) && !(at(6, 0)->attr & A_ITALIC) && !(at(6, 0)->attr & A_UNDER));
	feed("\033[0m\033[4:2mH\033[4:4mI\033[4:5mJ\033[4mK\033[21mL\033[4:0mM");
	CHECK("underline styles double dotted dashed single",
	      (at(7, 0)->attr & A_UL_DOUBLE) && (at(8, 0)->attr & A_UL_DOTTED) && (at(9, 0)->attr & A_UL_DASHED) &&
	      (at(10, 0)->attr & A_UNDER) && (at(11, 0)->attr & A_UL_DOUBLE) && !(at(12, 0)->attr & A_UL_ANY));
	feed("\033[0m\033[4:3;58:2::255:0:0mN\033[58;5;21mO\033[59mP");
	CHECK("underline colour 58 (colon, 256, reset 59)", at(13, 0)->ul == 0xffff0000u && at(14, 0)->ul == 0xff0000ffu && at(15, 0)->ul == 0);
	feed("\r\n\033[0m\033[7;9;8mQ\033[27;29;28mR\033[2mS\033[22mT");
	CHECK("reverse, strike, hidden, dim", (at(0, 1)->attr & (A_REVERSE | A_STRIKE | A_HIDDEN)) == (A_REVERSE | A_STRIKE | A_HIDDEN) &&
	      !(at(1, 1)->attr & (A_REVERSE | A_STRIKE | A_HIDDEN)) && (at(2, 1)->attr & A_DIM) && !(at(3, 1)->attr & A_DIM));
	feed("\033[0m\033[91;102mU\033[39;49mV");
	CHECK("bright colours and default colour resets", at(4, 1)->fg == (0xff000000u | 0xf08a8a) && at(4, 1)->bg == (0xff000000u | 0x7fd69d) && at(5, 1)->fg == 0 && at(5, 1)->bg == 0);
	feed("\033[1;5;3mW");
	CHECK("an SGR with blink is accepted", at(6, 1)->attr & A_BOLD);
	feed("\033[0m\033[?1;4mX\033[>4;2m");
	CHECK("a private 'm' is not an SGR", at(7, 1)->attr == 0 && at(7, 1)->fg == 0);
	feed("\033[>4;0m");
	feed("\033[0m\033[48;2;9;9;9m\033[K");
	CHECK("erase uses the current background", at(19, 1)->bg == 0xff090909u);

	/* ---- Unicode ---- */
	fresh(10, 3);
	feed("a\xe6\xbc\xa2" "b");
	CHECK("CJK is two cells wide", (at(1, 0)->attr & A_WIDE) && (at(2, 0)->attr & A_CONT) && at(3, 0)->cp == 'b');
	feed("\r\n\xf0\x9f\x98\x80x");
	CHECK("emoji is two cells wide", (at(0, 1)->attr & A_WIDE) && at(2, 1)->cp == 'x');
	feed("\r\ne\xcc\x81x");
	CHECK("a combining mark takes no cell and sticks to its base", at(0, 2)->cp == 'e' && at(0, 2)->comb == 0x301 && at(1, 2)->cp == 'x');
	CHECK("wcwidth: ASCII 1, CJK 2, combining 0, box drawing 1",
	      term_cwidth('a') == 1 && term_cwidth(0x4e2d) == 2 && term_cwidth(0x301) == 0 && term_cwidth(0x2500) == 1 &&
	      term_cwidth(0xff21) == 2 && term_cwidth(0x1f680) == 2 && term_cwidth(0xac00) == 2 && term_cwidth(0x200d) == 0 &&
	      term_cwidth(0x2764) == 1 && term_cwidth(0x25cf) == 1);
	fresh(10, 3);
	feed("\xe6\xbc\xa2\xe6\xbc\xa2\033[1;2Hx");
	CHECK("overwriting half a wide character blanks the rest", at(0, 0)->cp == 0 && at(1, 0)->cp == 'x' && !(at(0, 0)->attr & A_WIDE));
	fresh(5, 3);
	feed("abcd\xe6\xbc\xa2");
	CHECK("a wide character that does not fit wraps", at(0, 1)->attr & A_WIDE);
	fresh(10, 3);
	feed("\xff\xfe\xc3(ok");
	CHECK("invalid UTF-8 gives U+FFFD and recovers", at(0, 0)->cp == 0xfffd && at(3, 0)->cp == '(' && at(4, 0)->cp == 'o');

	/* ---- replies ---- */
	fresh(80, 24);
	feed("\033[5n");
	CHECK("DSR 5n: ok", !strcmp(answer(), "\033[0n"));
	feed("\033[3;7H\033[6n");
	CHECK("DSR 6n: cursor position", !strcmp(answer(), "\033[3;7R"));
	feed("\033[?6n");
	CHECK("DECXCPR", !strcmp(answer(), "\033[?3;7R"));
	feed("\033[c");
	{
		const char *a = answer();
		CHECK("DA1", !strncmp(a, "\033[?62;", 6) && a[strlen(a) - 1] == 'c');
	}
	feed("\033[0c");
	CHECK("DA1 with a parameter", !strncmp(answer(), "\033[?62", 5));
	feed("\033[>c");
	CHECK("DA2", !strncmp(answer(), "\033[>", 3));
	feed("\033[>q");
	{
		const char *a = answer();
		CHECK("XTVERSION", !strncmp(a, "\033P>|flterm(", 11) && strstr(a, "\033\\"));
	}
	feed("\033[14t");
	CHECK("window size in pixels (14t)", !strcmp(answer(), "\033[4;384;640t"));
	feed("\033[16t");
	CHECK("cell size (16t)", !strcmp(answer(), "\033[6;16;8t"));
	feed("\033[18t");
	CHECK("text area size (18t)", !strcmp(answer(), "\033[8;24;80t"));
	feed("\033]11;?\033\\");
	CHECK("OSC 11 background query (ST)", !strcmp(answer(), "\033]11;rgb:1616/1919/1c1c\033\\"));
	feed("\033]10;?\007");
	CHECK("OSC 10 foreground query (BEL answered with BEL)", !strcmp(answer(), "\033]10;rgb:d8d8/dcdc/e0e0\007"));
	feed("\033]4;1;?\033\\");
	CHECK("OSC 4 palette query", !strncmp(answer(), "\033]4;1;rgb:e0e0/6c6c/6c6c", 24));
	feed("\033[?996n");
	CHECK("colour scheme report (dark)", !strcmp(answer(), "\033[?997;1n"));
	feed("\033[?2004$p");
	CHECK("DECRQM: bracketed paste is reset", !strcmp(answer(), "\033[?2004;2$y"));
	feed("\033[?2004h\033[?2004$p");
	CHECK("DECRQM: bracketed paste is set", !strcmp(answer(), "\033[?2004;1$y") && T->bracketed);
	feed("\033[?9999$p");
	CHECK("DECRQM: unknown mode is 0", !strcmp(answer(), "\033[?9999;0$y"));
	feed("\033[?2026h\033[?2026$p");
	CHECK("synchronized output is a mode", !strcmp(answer(), "\033[?2026;1$y") && T->sync);
	feed("\033[?2026l");
	CHECK("synchronized output ends", !T->sync);
	feed("\033[?u");
	CHECK("kitty keyboard query: nothing set", !strcmp(answer(), "\033[?0u"));
	feed("\033[>1u\033[?u");
	CHECK("kitty keyboard push 1", !strcmp(answer(), "\033[?1u") && T->kbd_flags == 1);
	feed("\033[>5u\033[?u");
	CHECK("kitty keyboard push 5", !strcmp(answer(), "\033[?5u"));
	feed("\033[<u\033[?u");
	CHECK("kitty keyboard pop returns to 1", !strcmp(answer(), "\033[?1u"));
	feed("\033[=8;2u\033[?u");
	CHECK("kitty keyboard set (OR)", !strcmp(answer(), "\033[?9u"));
	feed("\033[<5u\033[?u");
	CHECK("kitty keyboard pop past the end clears", !strcmp(answer(), "\033[?0u"));
	feed("\033[<9u\033[?1049h\033[>1u\033[?1049l\033[?u");
	CHECK("kitty flags are per screen", !strcmp(answer(), "\033[?0u"));

	/* ---- modes seen by the owner ---- */
	fresh(20, 5);
	feed("\033[?1000h\033[?1006h");
	CHECK("mouse 1000 + SGR 1006 set", T->mouse == MOUSE_BTN && T->mouse_sgr);
	feed("\033[?1002h");
	CHECK("1002 replaces 1000", T->mouse == MOUSE_DRAG);
	feed("\033[?1002l");
	CHECK("1002 off", T->mouse == MOUSE_OFF);
	feed("\033[?1003h\033[?1015h\033[?1004h\033[?25l\033[?1h\033=\033[?5h");
	CHECK("1003, 1015, focus 1004, cursor hide, DECCKM, keypad, DECSCNM", T->mouse == MOUSE_ANY && T->mouse_urxvt && T->focus_events &&
	      !T->cursor_visible && T->appcursor && T->appkeypad && T->reverse_screen);
	feed("\033[3 q");
	CHECK("DECSCUSR sets the cursor shape", T->cursor_shape == 3);
	feed("\033[!p");
	CHECK("DECSTR resets modes", T->mouse == MOUSE_OFF && !T->appcursor && T->cursor_visible && !T->focus_events);
	feed("\033[?1000h\033c");
	CHECK("RIS resets everything", T->mouse == MOUSE_OFF);

	/* ---- mouse reports ---- */
	fresh(80, 24);
	CHECK("mouse off: nothing", mouse(0, 0, 0, 4, 2, ""));
	feed("\033[?1000h\033[?1006h");
	CHECK("SGR press", mouse(0, 0, 0, 4, 2, "\033[<0;5;3M"));
	CHECK("SGR release", mouse(1, 0, 0, 4, 2, "\033[<0;5;3m"));
	CHECK("SGR right button", mouse(0, 2, 0, 0, 0, "\033[<2;1;1M"));
	CHECK("SGR wheel up", mouse(3, 64, 0, 9, 9, "\033[<64;10;10M"));
	CHECK("SGR wheel down", mouse(3, 65, 0, 9, 9, "\033[<65;10;10M"));
	CHECK("SGR with Ctrl+Shift", mouse(0, 0, SHIFT | CTRL, 1, 1, "\033[<20;2;2M"));
	CHECK("1000 has no motion", mouse(2, 0, 0, 1, 1, ""));
	feed("\033[?1002h");
	CHECK("1002: motion with a button held", mouse(2, 0, 0, 5, 6, "\033[<32;6;7M"));
	CHECK("1002: motion without a button is not sent", mouse(2, 3, 0, 5, 6, ""));
	feed("\033[?1003h");
	CHECK("1003: motion without a button", mouse(2, 3, 0, 5, 6, "\033[<35;6;7M"));
	feed("\033[?1006l\033[?1003l\033[?1000h");
	CHECK("legacy press", mouse(0, 0, 0, 4, 2, "\033[M %#"));
	CHECK("legacy release is button 3", mouse(1, 0, 0, 4, 2, "\033[M#%#"));
	CHECK("legacy past column 222 is dropped", mouse(0, 0, 0, 230, 2, ""));
	feed("\033[?1015h");
	CHECK("urxvt 1015", mouse(0, 0, 0, 4, 2, "\033[32;5;3M"));
	feed("\033[?1015l\033[?1005h");
	CHECK("UTF-8 1005 wide coordinates", mouse(0, 0, 0, 230, 2, "\033[M \xc4\x87#"));
	feed("\033[?1005l\033[?1000l\033[?9h");
	CHECK("X10 (9): press only, no modifiers", mouse(0, 0, SHIFT, 4, 2, "\033[M %#") && mouse(1, 0, 0, 4, 2, ""));

	/* ---- keys ---- */
	fresh(80, 24);
	CHECK("Up", key(XKB_KEY_Up, "", 0, "\033[A"));
	CHECK("Left, Right, Down", key(XKB_KEY_Left, "", 0, "\033[D") && key(XKB_KEY_Right, "", 0, "\033[C") && key(XKB_KEY_Down, "", 0, "\033[B"));
	CHECK("Ctrl+Right", key(XKB_KEY_Right, "", CTRL, "\033[1;5C"));
	CHECK("Shift+Up", key(XKB_KEY_Up, "", SHIFT, "\033[1;2A"));
	CHECK("Alt+Left", key(XKB_KEY_Left, "", ALT, "\033[1;3D"));
	CHECK("Ctrl+Shift+Home", key(XKB_KEY_Home, "", CTRL | SHIFT, "\033[1;6H"));
	CHECK("Home, End", key(XKB_KEY_Home, "", 0, "\033[H") && key(XKB_KEY_End, "", 0, "\033[F"));
	CHECK("PgUp, PgDn, Ins, Del", key(XKB_KEY_Page_Up, "", 0, "\033[5~") && key(XKB_KEY_Page_Down, "", 0, "\033[6~") &&
	      key(XKB_KEY_Insert, "", 0, "\033[2~") && key(XKB_KEY_Delete, "", 0, "\033[3~"));
	CHECK("Ctrl+PgUp", key(XKB_KEY_Page_Up, "", CTRL, "\033[5;5~"));
	CHECK("F1-F4", key(XKB_KEY_F1, "", 0, "\033OP") && key(XKB_KEY_F2, "", 0, "\033OQ") && key(XKB_KEY_F3, "", 0, "\033OR") && key(XKB_KEY_F4, "", 0, "\033OS"));
	CHECK("F5-F12", key(XKB_KEY_F5, "", 0, "\033[15~") && key(XKB_KEY_F6, "", 0, "\033[17~") && key(XKB_KEY_F7, "", 0, "\033[18~") &&
	      key(XKB_KEY_F8, "", 0, "\033[19~") && key(XKB_KEY_F9, "", 0, "\033[20~") && key(XKB_KEY_F10, "", 0, "\033[21~") &&
	      key(XKB_KEY_F11, "", 0, "\033[23~") && key(XKB_KEY_F12, "", 0, "\033[24~"));
	CHECK("modified F-keys", key(XKB_KEY_F1, "", SHIFT, "\033[1;2P") && key(XKB_KEY_F5, "", CTRL, "\033[15;5~") && key(XKB_KEY_F12, "", SHIFT | ALT, "\033[24;4~"));
	feed("\033[?1h");
	CHECK("application cursor keys", key(XKB_KEY_Up, "", 0, "\033OA") && key(XKB_KEY_Home, "", 0, "\033OH") && key(XKB_KEY_Up, "", CTRL, "\033[1;5A"));
	feed("\033[?1l");
	CHECK("Enter, Tab, Esc", key(XKB_KEY_Return, "\r", 0, "\r") && key(XKB_KEY_Tab, "\t", 0, "\t") && key(XKB_KEY_Escape, "\033", 0, "\033"));
	CHECK("Shift+Tab", key(XKB_KEY_ISO_Left_Tab, "", SHIFT, "\033[Z"));
	CHECK("Backspace is DEL", key(XKB_KEY_BackSpace, "\177", 0, "\177"));
	CHECK("Ctrl+Backspace, Alt+Backspace", key(XKB_KEY_BackSpace, "", CTRL, "\010") && key(XKB_KEY_BackSpace, "", ALT, "\033\177"));
	CHECK("Alt+x is ESC x", key('x', "x", ALT, "\033x"));
	CHECK("Alt+Enter", key(XKB_KEY_Return, "\r", ALT, "\033\r"));
	CHECK("Ctrl+a, Ctrl+C, Ctrl+Z", key('a', "\001", CTRL, "\001") && key('C', "\003", CTRL | SHIFT, "\003") && key('z', "", CTRL, "\032"));
	{
		char b[64];
		int n = term_key_encode(T, ' ', " ", CTRL, 1, b, sizeof b);
		CHECK("Ctrl+Space is NUL", n == 1 && b[0] == 0);
	}
	CHECK("Ctrl+[ and Ctrl+]", key('[', "[", CTRL, "\033") && key(']', "]", CTRL, "\035"));
	CHECK("Ctrl+Alt+b", key('b', "", CTRL | ALT, "\033\002"));
	CHECK("plain text and UTF-8", key('a', "a", 0, "a") && key(0xe4, "\xc3\xa4", 0, "\xc3\xa4") && key('A', "A", SHIFT, "A"));
	CHECK("AltGr symbols arrive (tilde)", key('~', "~", 0, "~"));
	CHECK("release sends nothing", term_key_encode(T, 'a', "a", 0, 0, (char[64]){0}, 64) == 0);
	CHECK("modifier keys alone send nothing", term_key_encode(T, XKB_KEY_Shift_L, "", 0, 1, (char[64]){0}, 64) == 0 && term_key_encode(T, XKB_KEY_Control_L, "", 0, 1, (char[64]){0}, 64) == 0);
	CHECK("Shift+Enter is a plain CR without the kitty protocol", key(XKB_KEY_Return, "\r", SHIFT, "\r"));
	feed("\033=");
	CHECK("application keypad", key(XKB_KEY_KP_5, "5", 0, "\033Ou") && key(XKB_KEY_KP_Enter, "\r", 0, "\033OM") && key(XKB_KEY_KP_Add, "+", 0, "\033Ok"));
	feed("\033>");
	CHECK("numeric keypad", key(XKB_KEY_KP_5, "5", 0, "5") && key(XKB_KEY_KP_Enter, "\r", 0, "\r") && key(XKB_KEY_KP_Left, "", 0, "\033[D"));

	feed("\033[>1u");
	CHECK("kitty: Shift+Enter is CSI 13;2u", key(XKB_KEY_Return, "\r", SHIFT, "\033[13;2u"));
	CHECK("kitty: Ctrl+Enter is CSI 13;5u", key(XKB_KEY_Return, "\r", CTRL, "\033[13;5u"));
	CHECK("kitty: Alt+Enter is CSI 13;3u", key(XKB_KEY_Return, "\r", ALT, "\033[13;3u"));
	CHECK("kitty: plain Enter stays CR", key(XKB_KEY_Return, "\r", 0, "\r"));
	CHECK("kitty: Esc is CSI 27u", key(XKB_KEY_Escape, "\033", 0, "\033[27u"));
	CHECK("kitty: Ctrl+C is CSI 99;5u", key('c', "\003", CTRL, "\033[99;5u"));
	CHECK("kitty: Ctrl+Shift+C is CSI 99;6u", key('C', "\003", CTRL | SHIFT, "\033[99;6u"));
	CHECK("kitty: Alt+x is CSI 120;3u", key('x', "x", ALT, "\033[120;3u"));
	CHECK("kitty: Ctrl+i is not Tab", key('i', "\t", CTRL, "\033[105;5u"));
	CHECK("kitty: plain and shifted text stay text", key('a', "a", 0, "a") && key('A', "A", SHIFT, "A") && key(0xe4, "\xc3\xa4", 0, "\xc3\xa4"));
	CHECK("kitty: Tab and Shift+Tab", key(XKB_KEY_Tab, "\t", 0, "\t") && key(XKB_KEY_ISO_Left_Tab, "", SHIFT, "\033[9;2u"));
	CHECK("kitty: Backspace plain / Ctrl", key(XKB_KEY_BackSpace, "\177", 0, "\177") && key(XKB_KEY_BackSpace, "", CTRL, "\033[127;5u"));
	CHECK("kitty: arrows stay legacy", key(XKB_KEY_Up, "", 0, "\033[A") && key(XKB_KEY_Up, "", CTRL, "\033[1;5A"));
	feed("\033[<u");
	CHECK("kitty off again: Shift+Enter plain", key(XKB_KEY_Return, "\r", SHIFT, "\r"));
	feed("\033[>4;2m");
	CHECK("modifyOtherKeys 2: Ctrl+C is CSI 27;5;99~", key('c', "\003", CTRL, "\033[27;5;99~"));
	CHECK("modifyOtherKeys 2: Shift+Enter is CSI 27;2;13~", key(XKB_KEY_Return, "\r", SHIFT, "\033[27;2;13~"));
	CHECK("modifyOtherKeys 2: plain letters unchanged", key('c', "c", 0, "c"));
	feed("\033[>4;0m");
	CHECK("modifyOtherKeys off again", key('c', "\003", CTRL, "\003"));

	/* ---- OSC ---- */
	fresh(30, 5);
	feed("\033]0;my title\007");
	CHECK("OSC 0 title (BEL)", !strcmp(title, "my title"));
	feed("\033]2;other\033\\");
	CHECK("OSC 2 title (ST)", !strcmp(title, "other"));
	feed("\033]8;;https://example.com/a?b=c\033\\link\033]8;;\033\\ plain");
	CHECK("OSC 8 hyperlink on the cells", at(0, 0)->link && !strcmp(term_link(T, at(0, 0)->link), "https://example.com/a?b=c") &&
	      at(3, 0)->link == at(0, 0)->link && at(4, 0)->link == 0 && at(6, 0)->link == 0);
	feed("\r\n\033]8;id=7;https://a.example\007A\033]8;;\007\033]8;;https://b.example\007B\033]8;;\007");
	CHECK("two links, two entries", at(0, 1)->link && at(1, 1)->link && at(0, 1)->link != at(1, 1)->link && !strcmp(term_link(T, at(1, 1)->link), "https://b.example"));
	feed("\033]52;c;aGVsbG8gd29ybGQ=\007");
	CHECK("OSC 52 sets the clipboard (base64 decoded)", !strcmp(clip, "hello world"));
	feed("\033]52;c;?\007");
	CHECK("OSC 52 read is refused (empty answer)", !strncmp(answer(), "\033]52;c;", 7));
	feed("\033]7;file://host/home/tester/my%20dir\007");
	CHECK("OSC 7 working directory", !strcmp(cwd, "/home/tester/my dir"));
	feed("\033]133;A\007\033]9;4;1;50\007");
	CHECK("unknown OSC is ignored", T->st == 0);
	feed("\033[3;1H\033P+q544e\033\\ok");
	CHECK("DCS is swallowed up to ST", at(0, 2)->cp == 'o');
	feed("\033_Gi=31,s=1,v=1,a=q,t=d,f=24;AAAA\033\\z");
	CHECK("APC (kitty graphics) is swallowed", at(2, 2)->cp == 'z');
	feed("\033[5;1H\033[7;3\x18" "Z");
	CHECK("CAN aborts a sequence", at(0, 4)->cp == 'Z');

	/* ---- resize ---- */
	fresh(10, 5);
	feed("1\r\n2\r\n3\r\n4\r\n5\033[5;1H");
	term_resize(T, 10, 3);
	CHECK("shrinking pushes the top into the scrollback", T->sb_len == 2 && row_is(0, "3") && T->cy == 2);
	term_resize(T, 14, 6);
	CHECK("growing pulls lines back", T->sb_len == 0 && row_is(0, "1") && T->cols == 14);
	term_resize(T, 5, 6);
	CHECK("narrower keeps rows usable", T->cols == 5 && T->cx < 5);
	feed("\033[?1049h\033[1;1Hx");
	term_resize(T, 8, 4);
	feed("\033[?1049l");
	CHECK("resize while on the alternate screen is safe", T->rows == 4 && !T->alt);

	/* ---- fuzz: no crash on junk ---- */
	fresh(80, 24);
	{
		unsigned s = 12345;
		char buf[4096];
		for (int round = 0; round < 600; round++) {
			for (size_t i = 0; i < sizeof buf; i++) {
				s = s * 1103515245u + 12345u;
				unsigned v = (s >> 16) & 255;
				/* bias towards escape sequence material */
				if ((v & 7) == 0) v = 0x1b;
				else if ((v & 7) == 1) v = "[];:?>=<$!\" 0123456789"[v % 22];
				else if ((v & 7) == 2) v = "mHJKrhlnLMPS@XqtuABCD]\\"[v % 23];
				buf[i] = (char)v;
			}
			term_feed(T, buf, sizeof buf);
			if (round % 50 == 0)
				term_resize(T, 20 + round % 70, 5 + round % 30);
		}
		CHECK("2.4 MB of junk does not crash", T->cx >= 0 && T->cx < T->cols && T->cy >= 0 && T->cy < T->rows);
	}

	term_free(T);
	printf("%d checks, %d failed\n", total, fails);
	return fails ? 1 : 0;
}
