/* kbd.c -- keyboard layout helpers shared by flsetup and flsettings, dead keys
 * SPDX-License-Identifier: Apache-2.0
 */
#include "internal.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

const fl_kbd_layout fl_kbd_layouts[4] = {
	{"de", "de", "QWERTZ", "German", {"QWERTZUIOP\xc3\x9c+", "ASDFGHJKL\xc3\x96\xc3\x84#", "<YXCVBNM,.-"}, 6},
	{"us", "us", "QWERTY", "US", {"QWERTYUIOP[]", "ASDFGHJKL;'", "ZXCVBNM,./"}, 6},
	{"uk", "gb", "QWERTY", "UK", {"QWERTYUIOP[]", "ASDFGHJKL;'#", "\\ZXCVBNM,./"}, 6},
	{"fr", "fr", "AZERTY", "French", {"AZERTYUIOP^$", "QSDFGHJKLM\xc3\xb9*", "<WXCVBN,;:!"}, 6},
};

int fl_kbd_find(const char *id)
{
	for (int i = 0; i < 4; i++)
		if (!strcmp(fl_kbd_layouts[i].id, id))
			return i;
	return -1;
}

const char *fl_kbd_conf_path(void)
{
	const char *e = getenv("FL_KEYBOARD_CONF");
	return e && *e ? e : "/etc/keyboard.conf";
}

int fl_kbd_conf_read(void)
{
	FILE *f = fopen(fl_kbd_conf_path(), "r");
	if (!f)
		return -1;
	char line[128];
	int found = -1;
	while (fgets(line, sizeof line, f)) {
		if (strncmp(line, "LAYOUT=", 7))
			continue;
		char *v = line + 7;
		v[strcspn(v, "\r\n \t")] = 0;
		if (*v == '"')
			v++;
		v[strcspn(v, "\"")] = 0;
		found = fl_kbd_find(v);
	}
	fclose(f);
	return found;
}

int fl_kbd_conf_write(const char *id)
{
	const char *path = fl_kbd_conf_path();
	char tmp[600];
	snprintf(tmp, sizeof tmp, "%s.%d", path, (int)getpid());
	FILE *f = fopen(tmp, "w");
	if (!f)
		return -1;
	fprintf(f, "LAYOUT=%s\n", id);
	int err = fclose(f);
	if (err || rename(tmp, path) < 0) {
		int e = errno;
		unlink(tmp);
		errno = e;
		return -1;
	}
	return 0;
}

/* ---- widgets --------------------------------------------------------------------------------- */

static fl_font *name_font, *sub_font, *key_font;

static void fonts(void)
{
	if (!name_font) {
		name_font = fl_font_mono(500, 14);
		sub_font = fl_font_ui(400, 12);
		key_font = name_font;
	}
}

int fl_kbd_tiles(fl_ui *ui, uint32_t id_base, fl_rect r, int gap, int sel)
{
	fonts();
	int cw = (r.w - 3 * gap) / 4, ret = -1;
	for (int i = 0; i < 4; i++) {
		fl_rect t = {r.x + i * (cw + gap), r.y, cw, r.h};
		int res = fl_widget(ui, id_base + (uint32_t)i, t, FL_FOCUSABLE);
		int on = i == sel;
		fl_fill_rect(&ui->cv, t, on ? fl_th.select : (res & FL_HOVER) ? fl_th.raised : 0);
		fl_stroke_rect(&ui->cv, t, 1, on || (res & FL_FOCUS) ? fl_th.accent : fl_th.line);
		const fl_kbd_layout *l = &fl_kbd_layouts[i];
		int nh = fl_font_height(name_font), sh = fl_font_height(sub_font), top = t.y + (t.h - nh - sh - 2) / 2;
		fl_text(&ui->cv, name_font, t.x + 12, top, on ? fl_th.strong : fl_th.text, l->name, -1);
		fl_text(&ui->cv, sub_font, t.x + 12, top + nh + 2, on ? fl_th.text : fl_th.dim, l->where, -1);
		if ((res & FL_CLICK) || ((res & FL_FOCUS) && (ui->key == XKB_KEY_Return || ui->key == XKB_KEY_space))) {
			if (res & FL_FOCUS && !(res & FL_CLICK))
				ui->key = 0;
			ret = i;
		}
		if ((res & FL_FOCUS) && ui->key == XKB_KEY_Right && i < 3) {
			ui->key = 0;
			ui->focus = id_base + (uint32_t)i + 1;
			ret = i + 1;
		} else if ((res & FL_FOCUS) && ui->key == XKB_KEY_Left && i > 0) {
			ui->key = 0;
			ui->focus = id_base + (uint32_t)i - 1;
			ret = i - 1;
		}
	}
	return ret;
}

void fl_kbd_preview(fl_ui *ui, int x, int y, int layout)
{
	fonts();
	const fl_kbd_layout *l = &fl_kbd_layouts[layout];
	static const int indent[3] = {0, 14, 28};
	for (int row = 0; row < 3; row++) {
		const char *s = l->rows[row];
		int n = 0, kx = x + indent[row], ky = y + row * (42 + 5);
		while (*s) {
			const char *e = s + 1;
			while (((unsigned char)*e & 0xc0) == 0x80)
				e++;
			fl_rect k = {kx + n * (46 + 5), ky, 46, 42};
			int on = row == 0 && n < l->hi;
			fl_fill_rect(&ui->cv, k, on ? fl_th.accent : fl_th.raised);
			char lab[8];
			snprintf(lab, sizeof lab, "%.*s", (int)(e - s), s);
			fl_text_in(&ui->cv, key_font, k, FL_CENTER, 0, on ? fl_th.on_accent : fl_th.text, lab);
			n++;
			s = e;
		}
	}
}

/* ---- every xkb layout and variant ---------------------------------------------------------------- */

#include <ctype.h>
#include <strings.h>
#include <xkbcommon/xkbcommon.h>

struct xe {
	fl_xkb_entry e;
	char buf[260];
};
static struct xe *xlist;
static int xn, xloaded;

static int xcmp(const void *a, const void *b)
{
	const struct xe *x = a, *y = b;
	int c = strcasecmp(x->e.desc, y->e.desc);
	if (c)
		return c;
	c = strcmp(x->e.layout, y->e.layout);
	return c ? c : strcmp(x->e.variant, y->e.variant);
}

static void xadd(const char *layout, const char *variant, const char *desc)
{
	static int cap;
	if (xn == cap) {
		cap = cap ? cap * 2 : 256;
		void *n = realloc(xlist, (size_t)cap * sizeof *xlist);
		if (!n)
			return;
		xlist = n;
	}
	struct xe *x = &xlist[xn];
	/* one buffer: layout\0variant\0desc\0 */
	size_t l1 = strlen(layout), l2 = strlen(variant), l3 = strlen(desc);
	if (l1 + l2 + l3 + 3 > sizeof x->buf)
		return;
	memcpy(x->buf, layout, l1 + 1);
	memcpy(x->buf + l1 + 1, variant, l2 + 1);
	memcpy(x->buf + l1 + l2 + 2, desc, l3 + 1);
	xn++;
}

static void xfix(void) /* the pointers can only be set once the array stops moving */
{
	for (int i = 0; i < xn; i++) {
		struct xe *x = &xlist[i];
		x->e.layout = x->buf;
		x->e.variant = x->buf + strlen(x->buf) + 1;
		x->e.desc = x->e.variant + strlen(x->e.variant) + 1;
	}
}

static void xload(void)
{
	if (xloaded)
		return;
	xloaded = 1;
	const char *e = getenv("FL_XKB_LST");
	FILE *f = fopen(e && *e ? e : "/usr/share/X11/xkb/rules/evdev.lst", "r");
	int sect = 0; /* 1 layout, 2 variant */
	char line[300];
	while (f && fgets(line, sizeof line, f)) {
		line[strcspn(line, "\r\n")] = 0;
		if (line[0] == '!') {
			sect = strstr(line, "layout") ? 1 : strstr(line, "variant") ? 2 : 0;
			continue;
		}
		if (line[0] != ' ' || !sect)
			continue;
		char *p = line;
		while (*p == ' ')
			p++;
		char *name = p;
		while (*p && *p != ' ')
			p++;
		if (!*p)
			continue;
		*p++ = 0;
		while (*p == ' ')
			p++;
		if (sect == 1) {
			xadd(name, "", p);
		} else {
			char *c = strstr(p, ": ");
			if (!c)
				continue;
			*c = 0;
			xadd(p, name, c + 2);
		}
	}
	if (f)
		fclose(f);
	if (!xn) { /* no rules file: what the four-tile version knew */
		xadd("de", "", "German");
		xadd("us", "", "English (US)");
		xadd("gb", "", "English (UK)");
		xadd("fr", "", "French");
	}
	xfix();
	qsort(xlist, (size_t)xn, sizeof *xlist, xcmp);
	xfix(); /* the buffers moved with the sort */
}

int fl_xkb_count(void)
{
	xload();
	return xn;
}

const fl_xkb_entry *fl_xkb_get(int i)
{
	xload();
	return i >= 0 && i < xn ? &xlist[i].e : NULL;
}

int fl_xkb_find(const char *layout, const char *variant)
{
	xload();
	if (!strcmp(layout, "uk"))
		layout = "gb";
	if (!variant)
		variant = "";
	for (int i = 0; i < xn; i++)
		if (!strcmp(xlist[i].e.layout, layout) && !strcmp(xlist[i].e.variant, variant))
			return i;
	return -1;
}

void fl_xkb_name(int i, char *out, size_t cap)
{
	const fl_xkb_entry *e = fl_xkb_get(i);
	if (!e)
		snprintf(out, cap, "us");
	else if (e->variant[0])
		snprintf(out, cap, "%s:%s", e->layout, e->variant);
	else
		snprintf(out, cap, "%s", e->layout);
}

int fl_xkb_conf_read(void)
{
	FILE *f = fopen(fl_kbd_conf_path(), "r");
	if (!f)
		return -1;
	char line[128], lay[40] = "", var[40] = "";
	while (fgets(line, sizeof line, f)) {
		char *k = line, *eq = strchr(line, '=');
		if (!eq || line[0] == '#')
			continue;
		*eq = 0;
		char *v = eq + 1;
		v[strcspn(v, "\r\n")] = 0;
		if (*v == '"' || *v == '\'')
			v++;
		v[strcspn(v, "\"'")] = 0;
		if (!strcmp(k, "LAYOUT"))
			snprintf(lay, sizeof lay, "%s", v);
		else if (!strcmp(k, "VARIANT"))
			snprintf(var, sizeof var, "%s", v);
	}
	fclose(f);
	char *c = strchr(lay, ':'); /* "fr:azerty" in LAYOUT= is accepted by flcomp */
	if (c) {
		*c++ = 0;
		if (!var[0])
			snprintf(var, sizeof var, "%s", c);
	}
	c = strchr(lay, ',');
	if (c)
		*c = 0;
	return lay[0] ? fl_xkb_find(lay, var) : -1;
}

int fl_xkb_conf_write(const char *layout, const char *variant)
{
	const char *path = fl_kbd_conf_path();
	char tmp[600], opts[200] = "";
	FILE *o = fopen(path, "r");
	char line[256];
	while (o && fgets(line, sizeof line, o))
		if (!strncmp(line, "OPTIONS=", 8))
			snprintf(opts, sizeof opts, "%s", line);
	if (o)
		fclose(o);
	snprintf(tmp, sizeof tmp, "%s.%d", path, (int)getpid());
	FILE *f = fopen(tmp, "w");
	if (!f)
		return -1;
	fprintf(f, "LAYOUT=%s\n", layout);
	if (variant && variant[0])
		fprintf(f, "VARIANT=%s\n", variant);
	if (opts[0])
		fputs(opts, f);
	int err = fclose(f);
	if (err || rename(tmp, path) < 0) {
		int e = errno;
		unlink(tmp);
		errno = e;
		return -1;
	}
	return 0;
}

/* the preview: three rows of keys, labelled from the layout's own keymap */
static struct xkb_context *pv_ctx;
static struct xkb_keymap *pv_map;
static struct xkb_state *pv_state;
static int pv_for = -2;

static void pv_build(int i)
{
	if (pv_for == i)
		return;
	pv_for = i;
	if (pv_state)
		xkb_state_unref(pv_state);
	if (pv_map)
		xkb_keymap_unref(pv_map);
	pv_state = NULL;
	pv_map = NULL;
	if (!pv_ctx)
		pv_ctx = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
	const fl_xkb_entry *e = fl_xkb_get(i);
	if (!pv_ctx || !e)
		return;
	struct xkb_rule_names n = {.layout = e->layout, .variant = e->variant[0] ? e->variant : NULL};
	pv_map = xkb_keymap_new_from_names(pv_ctx, &n, 0);
	if (pv_map)
		pv_state = xkb_state_new(pv_map);
}

static int put_cp_ext(char *out, uint32_t cp)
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

static int pv_label(xkb_keycode_t kc, char *out, size_t cap)
{
	if (!pv_state)
		return 0;
	xkb_keysym_t sym = xkb_state_key_get_one_sym(pv_state, kc);
	if (sym == XKB_KEY_NoSymbol)
		return 0;
	static const struct { xkb_keysym_t s; const char *t; } dead[] = {
		{XKB_KEY_dead_grave, "`"}, {XKB_KEY_dead_acute, "\xc2\xb4"}, {XKB_KEY_dead_circumflex, "^"},
		{XKB_KEY_dead_tilde, "~"}, {XKB_KEY_dead_diaeresis, "\xc2\xa8"}, {XKB_KEY_dead_cedilla, "\xc2\xb8"},
		{XKB_KEY_dead_abovering, "\xc2\xb0"}, {XKB_KEY_dead_caron, "\xcb\x87"}, {XKB_KEY_dead_macron, "\xc2\xaf"},
	};
	for (size_t i = 0; i < sizeof dead / sizeof *dead; i++)
		if (sym == dead[i].s) {
			snprintf(out, cap, "%s", dead[i].t);
			return 1;
		}
	xkb_keysym_t up = xkb_keysym_to_upper(sym);
	uint32_t cp = xkb_keysym_to_utf32(up);
	if (cp < 0x21)
		return 0;
	char b[8];
	int n = put_cp_ext(b, cp);
	if (!n)
		return 0;
	snprintf(out, cap, "%.*s", n, b);
	return 1;
}

void fl_xkb_preview(fl_ui *ui, int x, int y, int i)
{
	fonts();
	pv_build(i);
	/* evdev key codes (+8 for xkb): Q..], A..'\, 102nd and Z../ */
	static const int rows[3][12] = {
		{16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27},
		{30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 43},
		{86, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 0},
	};
	static const int indent[3] = {0, 14, 28};
	for (int row = 0; row < 3; row++) {
		int n = 0;
		for (int k = 0; k < 12 && rows[row][k]; k++) {
			char lab[16];
			if (!pv_label((xkb_keycode_t)rows[row][k] + 8, lab, sizeof lab))
				continue;
			fl_rect kr = {x + indent[row] + n * (46 + 5), y + row * (42 + 5), 46, 42};
			int on = row == 0 && n < 6;
			fl_fill_rect(&ui->cv, kr, on ? fl_th.accent : fl_th.raised);
			fl_text_in(&ui->cv, key_font, kr, FL_CENTER, 0, on ? fl_th.on_accent : fl_th.text, lab);
			n++;
		}
	}
}

/* ---- the picker ------------------------------------------------------------------------------------ */

static int match_all(const char *q, const fl_xkb_entry *e, int *prefix)
{
	char hay[360];
	snprintf(hay, sizeof hay, "%s %s %s", e->desc, e->layout, e->variant);
	char tok[48];
	int any = 0;
	*prefix = 0;
	const char *p = q;
	while (*p) {
		while (*p == ' ')
			p++;
		size_t n = strcspn(p, " ");
		if (!n)
			break;
		if (n >= sizeof tok)
			n = sizeof tok - 1;
		memcpy(tok, p, n);
		tok[n] = 0;
		p += n;
		if (!strcasestr(hay, tok))
			return 0;
		if (!any && !strncasecmp(e->desc, tok, n))
			*prefix = 1;
		any = 1;
	}
	return 1;
}

static void pick_filter(fl_xkb_picker *p)
{
	int total = fl_xkb_count();
	free(p->idx);
	p->idx = malloc((size_t)(total ? total : 1) * sizeof *p->idx);
	p->n = 0;
	if (!p->idx)
		return;
	for (int pass = 0; pass < 2; pass++)
		for (int i = 0; i < total; i++) {
			int pre = 1;
			if (p->query[0] && !match_all(p->query, fl_xkb_get(i), &pre))
				continue;
			if (p->query[0] ? (pass == 0) == pre : pass == 0)
				p->idx[p->n++] = i;
		}
	snprintf(p->last, sizeof p->last, "%s", p->query);
}

void fl_xkb_picker_set(fl_xkb_picker *p, int entry)
{
	p->sel = entry;
	p->query[0] = 0;
	p->last[0] = '\1'; /* rebuild */
	p->reveal = 1;
}

struct pick_ud {
	fl_xkb_picker *p;
};

static void pick_row(fl_ui *ui, fl_rect r, int index, int hover, int selected, void *ud)
{
	fl_xkb_picker *p = ((struct pick_ud *)ud)->p;
	const fl_xkb_entry *e = fl_xkb_get(p->idx[index]);
	int chosen = p->idx[index] == p->sel;
	fonts();
	fl_fill_rect(&ui->cv, r, chosen ? fl_th.select : (hover || selected) ? fl_th.raised : 0);
	if (chosen)
		fl_fill_rect(&ui->cv, fl_r(r.x, r.y, 3, r.h), fl_th.accent);
	char code[80];
	if (e->variant[0])
		snprintf(code, sizeof code, "%s  %s", e->layout, e->variant);
	else
		snprintf(code, sizeof code, "%s", e->layout);
	int cw = fl_text_width(sub_font, code, -1);
	char fit[200];
	fl_text_fit(ui->f_reg, e->desc, r.w - cw - 40, fit, sizeof fit);
	fl_text_in(&ui->cv, ui->f_reg, fl_r(r.x + 12, r.y, r.w - cw - 28, r.h), FL_LEFT, 0, chosen ? fl_th.strong : fl_th.text, fit);
	fl_text_in(&ui->cv, sub_font, fl_r(r.x, r.y, r.w - 12, r.h), FL_RIGHT, 0, fl_th.dim, code);
}

int fl_xkb_picker_run(fl_ui *ui, uint32_t id_base, fl_rect r, fl_xkb_picker *p)
{
	int changed = 0;
	int ed = fl_textfield(ui, id_base, fl_r(r.x, r.y, r.w, 36), p->query, sizeof p->query, _("Search: type a language, country or layout"), ui->f_reg);
	if (strcmp(p->query, p->last) || !p->idx) {
		pick_filter(p);
		p->ls.sel = 0;
		p->ls.scroll = 0;
	}
	fl_rect lr = fl_r(r.x, r.y + 42, r.w, r.h - 42);
	fl_fill_rect(&ui->cv, lr, fl_th.panel);
	fl_stroke_rect(&ui->cv, lr, 1, fl_th.line);
	if (p->reveal && p->n) {
		p->reveal = 0;
		for (int i = 0; i < p->n; i++)
			if (p->idx[i] == p->sel) {
				p->ls.sel = i;
				p->ls.scroll = i * 34 - (lr.h - 2) / 2 + 17;
				if (p->ls.scroll < 0)
					p->ls.scroll = 0;
			}
	}
	if (!p->n) {
		fl_text_in(&ui->cv, ui->f_reg, lr, FL_CENTER, 0, fl_th.dim, _("No layout with that name"));
		return 0;
	}
	struct pick_ud ud = {p};
	/* the list reacts to Enter and the arrows wherever the focus is: only when the search or the list has it */
	int mine = ui->focus == id_base || ui->focus == id_base + 1, savekey = ui->key;
	if (!mine && !ed)
		ui->key = 0;
	int got = fl_list(ui, id_base + 1, fl_inset(lr, 1, 1), p->n, 34, &p->ls, pick_row, &ud);
	if (!mine && !ed)
		ui->key = savekey;
	if ((ed & FL_EDIT_ENTER) && got < 0)
		got = p->ls.sel; /* Enter in the search field takes the highlighted row */
	if (got >= 0 && got < p->n && p->idx[got] != p->sel) {
		p->sel = p->idx[got];
		changed = 1;
	}
	return changed;
}

/* ---- dead keys ---------------------------------------------------------------------------------- */

struct dead_map {
	uint32_t sym;
	uint32_t accent;
	const char *base;       /* ASCII letters */
	const uint16_t res[24]; /* the composed code points, same order */
};

static const struct dead_map dead_maps[] = {
	{XKB_KEY_dead_acute, 0xb4, "aeiouyAEIOUYcCnNsSzZ",
	 {0xe1, 0xe9, 0xed, 0xf3, 0xfa, 0xfd, 0xc1, 0xc9, 0xcd, 0xd3, 0xda, 0xdd, 0x107, 0x106, 0x144,
	  0x143, 0x15b, 0x15a, 0x17a, 0x179}},
	{XKB_KEY_dead_grave, 0x60, "aeiouAEIOU", {0xe0, 0xe8, 0xec, 0xf2, 0xf9, 0xc0, 0xc8, 0xcc, 0xd2, 0xd9}},
	{XKB_KEY_dead_circumflex, 0x5e, "aeiouAEIOU", {0xe2, 0xea, 0xee, 0xf4, 0xfb, 0xc2, 0xca, 0xce, 0xd4, 0xdb}},
	{XKB_KEY_dead_diaeresis, 0xa8, "aeiouyAEIOU", {0xe4, 0xeb, 0xef, 0xf6, 0xfc, 0xff, 0xc4, 0xcb, 0xcf, 0xd6, 0xdc}},
	{XKB_KEY_dead_tilde, 0x7e, "anoANO", {0xe3, 0xf1, 0xf5, 0xc3, 0xd1, 0xd5}},
};

static int put_cp(char *out, size_t cap, uint32_t cp)
{
	if (cp < 0x80 && cap > 1) {
		out[0] = (char)cp;
		return 1;
	}
	if (cp < 0x800 && cap > 2) {
		out[0] = (char)(0xc0 | cp >> 6);
		out[1] = (char)(0x80 | (cp & 0x3f));
		return 2;
	}
	if (cap > 3) {
		out[0] = (char)(0xe0 | cp >> 12);
		out[1] = (char)(0x80 | (cp >> 6 & 0x3f));
		out[2] = (char)(0x80 | (cp & 0x3f));
		return 3;
	}
	return 0;
}

int fl_compose_feed(fl_compose *c, uint32_t sym, const char *utf8, char *out, size_t cap)
{
	const struct dead_map *dm = NULL, *pend = NULL;
	for (size_t i = 0; i < sizeof dead_maps / sizeof *dead_maps; i++) {
		if (dead_maps[i].sym == sym)
			dm = &dead_maps[i];
		if (c->dead && dead_maps[i].sym == c->dead)
			pend = &dead_maps[i];
	}
	if (dm) { /* a dead key */
		int n = 0;
		if (pend) { /* two in a row: the accent itself */
			n = put_cp(out, cap, pend->accent);
			if (pend == dm) {
				c->dead = 0;
				return n;
			}
		}
		c->dead = sym;
		return n;
	}
	if (sym >= XKB_KEY_dead_grave && sym <= XKB_KEY_dead_greek)
		return 0; /* other dead keys: not composed, swallowed */
	if (!utf8[0])
		return 0; /* shift, arrows...: leave a pending dead key alone */
	if (pend) {
		c->dead = 0;
		if ((unsigned char)utf8[0] >= 0x20 && utf8[0] != 0x7f) {
			if (utf8[1] == 0) {
				if (utf8[0] == ' ')
					return put_cp(out, cap, pend->accent);
				const char *p = strchr(pend->base, utf8[0]);
				if (p)
					return put_cp(out, cap, pend->res[p - pend->base]);
			}
			int n = put_cp(out, cap, pend->accent);
			size_t l = strlen(utf8);
			if (n + l < cap) {
				memcpy(out + n, utf8, l);
				n += (int)l;
			}
			return n;
		}
	}
	size_t l = strlen(utf8);
	if (l >= cap)
		l = cap - 1;
	memcpy(out, utf8, l);
	return (int)l;
}
