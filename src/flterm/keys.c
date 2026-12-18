/* keys.c -- what a key press and a mouse event send to the program (no UI, no flui)
 * SPDX-License-Identifier: Apache-2.0
 *
 * Keys: xterm sequences (arrows, Home/End, PageUp/Down, F1-F20 with modifiers as CSI 1;5A, Alt as an ESC
 * prefix, Ctrl+key as control codes, Backspace = DEL), application cursor and keypad modes, the kitty keyboard
 * protocol (flag 1, "disambiguate": Shift+Enter is CSI 13;2u, Ctrl+C is CSI 99;5u) and xterm modifyOtherKeys 2.
 * Mouse: X10, normal, button-motion and any-motion tracking; legacy, UTF-8 (1005), urxvt (1015) and SGR (1006)
 * encodings.
 */
#include "flterm.h"

#include <stdio.h>
#include <string.h>
#include <xkbcommon/xkbcommon-keysyms.h>

enum { M_SHIFT = 1, M_CTRL = 2, M_ALT = 4, M_SUPER = 8 }; /* FL_MOD_* */

static int mod_param(int mods)
{
	return 1 + (mods & M_SHIFT ? 1 : 0) + (mods & M_ALT ? 2 : 0) + (mods & M_CTRL ? 4 : 0) + (mods & M_SUPER ? 8 : 0);
}

static int is_modifier(uint32_t sym)
{
	return sym == XKB_KEY_Shift_L || sym == XKB_KEY_Shift_R || sym == XKB_KEY_Control_L ||
	       sym == XKB_KEY_Control_R || sym == XKB_KEY_Alt_L || sym == XKB_KEY_Alt_R || sym == XKB_KEY_Super_L ||
	       sym == XKB_KEY_Super_R || sym == XKB_KEY_Caps_Lock || sym == XKB_KEY_ISO_Level3_Shift ||
	       sym == XKB_KEY_Num_Lock || sym == XKB_KEY_Meta_L || sym == XKB_KEY_Meta_R || sym == XKB_KEY_Hyper_L ||
	       sym == XKB_KEY_Hyper_R || sym == XKB_KEY_Scroll_Lock || sym == XKB_KEY_ISO_Level5_Shift ||
	       sym == XKB_KEY_Mode_switch;
}

/* The unshifted code point of a key, 0 if it is not a character key. */
static uint32_t base_cp(uint32_t sym, const char *utf8)
{
	if (sym >= 'A' && sym <= 'Z')
		return sym + 32;
	if (sym >= 0x20 && sym <= 0x7e)
		return sym;
	if (sym >= 0xa0 && sym <= 0xff)
		return sym;
	if (sym >= 0x01000100 && sym <= 0x0110ffff)
		return sym - 0x01000000;
	/* decode one code point from what the key types */
	const unsigned char *u = (const unsigned char *)utf8;
	if (!u || !u[0])
		return 0;
	if (u[0] < 0x80)
		return u[0];
	if ((u[0] & 0xe0) == 0xc0 && (u[1] & 0xc0) == 0x80)
		return (uint32_t)(u[0] & 0x1f) << 6 | (u[1] & 0x3f);
	if ((u[0] & 0xf0) == 0xe0 && (u[1] & 0xc0) == 0x80 && (u[2] & 0xc0) == 0x80)
		return (uint32_t)(u[0] & 0x0f) << 12 | (uint32_t)(u[1] & 0x3f) << 6 | (u[2] & 0x3f);
	return 0;
}

/* Ctrl+key as a control code; -1 when there is none. */
static int ctrl_code(uint32_t sym)
{
	if (sym >= 'a' && sym <= 'z')
		return sym & 0x1f;
	if (sym >= 'A' && sym <= 'Z')
		return sym & 0x1f;
	switch (sym) {
	case ' ': case '@': case '2': return 0;
	case '[': case '3': return 0x1b;
	case '\\': case '4': return 0x1c;
	case ']': case '5': return 0x1d;
	case '^': case '6': return 0x1e;
	case '_': case '/': case '7': return 0x1f;
	case '?': case '8': return 0x7f;
	default: return -1;
	}
}

static int put_utf8(char *out, uint32_t cp)
{
	if (cp < 0x80) {
		out[0] = (char)cp;
		return 1;
	}
	if (cp < 0x800) {
		out[0] = (char)(0xc0 | cp >> 6);
		out[1] = (char)(0x80 | (cp & 0x3f));
		return 2;
	}
	if (cp < 0x10000) {
		out[0] = (char)(0xe0 | cp >> 12);
		out[1] = (char)(0x80 | (cp >> 6 & 0x3f));
		out[2] = (char)(0x80 | (cp & 0x3f));
		return 3;
	}
	out[0] = (char)(0xf0 | cp >> 18);
	out[1] = (char)(0x80 | (cp >> 12 & 0x3f));
	out[2] = (char)(0x80 | (cp >> 6 & 0x3f));
	out[3] = (char)(0x80 | (cp & 0x3f));
	return 4;
}

int term_key_encode(const struct term *t, uint32_t sym, const char *utf8, int mods, int pressed, char *out, size_t cap)
{
	if (!pressed || cap < 32 || is_modifier(sym))
		return 0;
	if (!utf8)
		utf8 = "";
	const int mp = mod_param(mods);
	const int kitty = t->kbd_flags & 1;
	const int mok = !kitty && t->modify_other >= 2;
	const int shift = mods & M_SHIFT, ctrl = mods & M_CTRL, alt = mods & M_ALT, super = mods & M_SUPER;
	int n = 0;

	/* keypad keys: application keypad mode sends SS3 letters; numlock off gives the navigation keys */
	if (t->appkeypad && !(mods & ~M_SHIFT)) {
		const char *k = NULL;
		switch (sym) {
		case XKB_KEY_KP_0: k = "p"; break;
		case XKB_KEY_KP_1: k = "q"; break;
		case XKB_KEY_KP_2: k = "r"; break;
		case XKB_KEY_KP_3: k = "s"; break;
		case XKB_KEY_KP_4: k = "t"; break;
		case XKB_KEY_KP_5: k = "u"; break;
		case XKB_KEY_KP_6: k = "v"; break;
		case XKB_KEY_KP_7: k = "w"; break;
		case XKB_KEY_KP_8: k = "x"; break;
		case XKB_KEY_KP_9: k = "y"; break;
		case XKB_KEY_KP_Decimal: k = "n"; break;
		case XKB_KEY_KP_Add: k = "k"; break;
		case XKB_KEY_KP_Subtract: k = "m"; break;
		case XKB_KEY_KP_Multiply: k = "j"; break;
		case XKB_KEY_KP_Divide: k = "o"; break;
		case XKB_KEY_KP_Equal: k = "X"; break;
		case XKB_KEY_KP_Separator: k = "l"; break;
		case XKB_KEY_KP_Enter: k = "M"; break;
		default: break;
		}
		if (k)
			return snprintf(out, cap, "\033O%s", k);
	}

	/* navigation and function keys */
	char final = 0;
	int tilde = 0;
	switch (sym) {
	case XKB_KEY_Up: case XKB_KEY_KP_Up: final = 'A'; break;
	case XKB_KEY_Down: case XKB_KEY_KP_Down: final = 'B'; break;
	case XKB_KEY_Right: case XKB_KEY_KP_Right: final = 'C'; break;
	case XKB_KEY_Left: case XKB_KEY_KP_Left: final = 'D'; break;
	case XKB_KEY_Home: case XKB_KEY_KP_Home: final = 'H'; break;
	case XKB_KEY_End: case XKB_KEY_KP_End: final = 'F'; break;
	case XKB_KEY_KP_Begin: final = 'E'; break;
	case XKB_KEY_Insert: case XKB_KEY_KP_Insert: tilde = 2; break;
	case XKB_KEY_Delete: case XKB_KEY_KP_Delete: tilde = 3; break;
	case XKB_KEY_Page_Up: case XKB_KEY_KP_Page_Up: tilde = 5; break;
	case XKB_KEY_Page_Down: case XKB_KEY_KP_Page_Down: tilde = 6; break;
	case XKB_KEY_F1: case XKB_KEY_KP_F1: final = 'P'; break;
	case XKB_KEY_F2: case XKB_KEY_KP_F2: final = 'Q'; break;
	case XKB_KEY_F3: case XKB_KEY_KP_F3: final = 'R'; break;
	case XKB_KEY_F4: case XKB_KEY_KP_F4: final = 'S'; break;
	case XKB_KEY_F5: tilde = 15; break;
	case XKB_KEY_F6: tilde = 17; break;
	case XKB_KEY_F7: tilde = 18; break;
	case XKB_KEY_F8: tilde = 19; break;
	case XKB_KEY_F9: tilde = 20; break;
	case XKB_KEY_F10: tilde = 21; break;
	case XKB_KEY_F11: tilde = 23; break;
	case XKB_KEY_F12: tilde = 24; break;
	case XKB_KEY_F13: tilde = 25; break;
	case XKB_KEY_F14: tilde = 26; break;
	case XKB_KEY_F15: tilde = 28; break;
	case XKB_KEY_F16: tilde = 29; break;
	case XKB_KEY_F17: tilde = 31; break;
	case XKB_KEY_F18: tilde = 32; break;
	case XKB_KEY_F19: tilde = 33; break;
	case XKB_KEY_F20: tilde = 34; break;
	default: break;
	}
	if (final) {
		int ss3 = (sym >= XKB_KEY_F1 && sym <= XKB_KEY_F4) || sym == XKB_KEY_KP_F1 || sym == XKB_KEY_KP_F2 ||
		          sym == XKB_KEY_KP_F3 || sym == XKB_KEY_KP_F4 || t->appcursor;
		if (mp > 1)
			return snprintf(out, cap, "\033[1;%d%c", mp, final);
		return snprintf(out, cap, ss3 ? "\033O%c" : "\033[%c", final);
	}
	if (tilde) {
		if (mp > 1)
			return snprintf(out, cap, "\033[%d;%d~", tilde, mp);
		return snprintf(out, cap, "\033[%d~", tilde);
	}

	/* the keys that have a legacy code and a kitty / modifyOtherKeys form */
	uint32_t special = 0;
	if (sym == XKB_KEY_Return || sym == XKB_KEY_KP_Enter) special = 13;
	else if (sym == XKB_KEY_Tab) special = 9;
	else if (sym == XKB_KEY_ISO_Left_Tab) special = 9;
	else if (sym == XKB_KEY_BackSpace) special = 127;
	else if (sym == XKB_KEY_Escape) special = 27;
	int eff = mods;
	if (sym == XKB_KEY_ISO_Left_Tab)
		eff |= M_SHIFT; /* the layout already folded Shift into the keysym */
	if (special) {
		int ep = mod_param(eff);
		if (kitty && (special == 27 || ep > 1)) {
			if (ep > 1)
				return snprintf(out, cap, "\033[%u;%du", special, ep);
			return snprintf(out, cap, "\033[%uu", special);
		}
		if (mok && ep > 1)
			return snprintf(out, cap, "\033[27;%d;%u~", ep, special);
		if (sym == XKB_KEY_ISO_Left_Tab) {
			if (alt)
				return snprintf(out, cap, "\033\033[Z");
			return snprintf(out, cap, "\033[Z");
		}
		if (alt)
			out[n++] = 0x1b;
		if (special == 13)
			out[n++] = '\r';
		else if (special == 9)
			out[n++] = '\t';
		else if (special == 27)
			out[n++] = 0x1b;
		else
			out[n++] = ctrl ? 0x08 : 0x7f;
		return n;
	}

	/* character keys */
	uint32_t cp = base_cp(sym, utf8);
	if (cp) {
		int plain = !(mods & (M_CTRL | M_ALT | M_SUPER)); /* no modifier but maybe Shift */
		if (kitty && !plain)
			return snprintf(out, cap, "\033[%u;%du", cp, mp);
		if (mok && (ctrl || alt) && !super)
			return snprintf(out, cap, "\033[27;%d;%u~", mp, cp);
		if (ctrl) {
			int cc = ctrl_code(sym);
			if (cc >= 0) {
				if (alt)
					out[n++] = 0x1b;
				out[n++] = (char)cc;
				return n;
			}
		}
		if (alt)
			out[n++] = 0x1b;
		if (utf8[0]) {
			size_t l = strlen(utf8);
			if (l > cap - 4)
				l = cap - 4;
			memcpy(out + n, utf8, l);
			return n + (int)l;
		}
		return n + put_utf8(out + n, cp);
	}
	/* anything else that types something (dead keys composed, AltGr symbols) */
	if (utf8[0]) {
		size_t l = strlen(utf8);
		if (l > cap - 4)
			l = cap - 4;
		if (alt)
			out[n++] = 0x1b;
		memcpy(out + n, utf8, l);
		return n + (int)l;
	}
	(void)shift;
	return 0;
}

int term_mouse_report(const struct term *t, int type, int button, int mods, int x, int y, char *out, size_t cap)
{
	if (t->mouse == MOUSE_OFF || cap < 32)
		return 0;
	if (t->mouse == MOUSE_X10 && type != 0)
		return 0; /* presses only (the wheel counts as one) */
	if (type == 2 && !(t->mouse == MOUSE_ANY || (t->mouse == MOUSE_DRAG && button != 3)))
		return 0;
	int cb;
	if (button >= 64)
		cb = button; /* wheel */
	else if (type == 1 && !t->mouse_sgr)
		cb = 3;
	else
		cb = button;
	if (t->mouse != MOUSE_X10) {
		if (mods & M_SHIFT) cb |= 4;
		if (mods & M_ALT) cb |= 8;
		if (mods & M_CTRL) cb |= 16;
	}
	if (type == 2)
		cb |= 32;
	if (t->mouse_sgr)
		return snprintf(out, cap, "\033[<%d;%d;%d%c", cb, x + 1, y + 1, type == 1 ? 'm' : 'M');
	if (t->mouse_urxvt)
		return snprintf(out, cap, "\033[%d;%d;%dM", cb + 32, x + 1, y + 1);
	int n = 0;
	out[n++] = 0x1b;
	out[n++] = '[';
	out[n++] = 'M';
	out[n++] = (char)(32 + cb);
	if (t->mouse_utf8) {
		if (x + 33 > 2047 || y + 33 > 2047)
			return 0;
		n += put_utf8(out + n, (uint32_t)(x + 33));
		n += put_utf8(out + n, (uint32_t)(y + 33));
		return n;
	}
	if (x + 33 > 255 || y + 33 > 255)
		return 0;
	out[n++] = (char)(x + 33);
	out[n++] = (char)(y + 33);
	return n;
}
