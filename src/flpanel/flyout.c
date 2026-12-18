/* flyout.c -- the volume flyout: slider, percent and a mute button
 * SPDX-License-Identifier: Apache-2.0
 *
 * A small flat popup above the volume icon (fl_shell set_flyout), drawn like
 * the start menu: panel colour, accent top edge, hairlines. Everything it
 * changes goes through vol_set_pct and vol_toggle_mute in panel.c, which
 * show the new level at once and tell wpctl in the background.
 * Keys: Left/Down and Right/Up 5%, PageUp/PageDown 10%, Home/End 0/100%,
 * M mutes, Esc closes. Drag the slider or click on the bar.
 * Under the slider: where the sound goes (speakers, headphones, ...), from `flaudio list`, only when there is a
 * choice. Needed because some jacks never report a plug (docs/manual, Sound); a click runs `flaudio set`.
 * The list is read when the flyout opens (a gap of more than a second between two draws means it was shut) and
 * the window grows to fit it (fl_win_resize; the compositor keeps it above the panel).
 */
#include <flui.h>
#include <stdio.h>
#include <time.h>

#include "audioout.h"
#include "flpanel.h"

enum { ID_MUTE = 1, ID_SLIDER = 2, ID_OUT = 10 /* .. 10 + AO_MAX */ };

#define OUT_HEAD 30	/* the "Output" caption row */
#define OUT_ROW 32

static struct audioout AO;
static int ao_on;
static long last_draw_ms;
static int cur_h = FLY_H;	/* the height the window was last given */

static long mono_ms(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ts.tv_sec * 1000L + ts.tv_nsec / 1000000L;
}

/* the height of the flyout: the volume part, and the output list when there is a choice */
static int fly_h(void)
{
	return AO.n >= 2 ? FLY_H + 1 + OUT_HEAD + AO.n * OUT_ROW + 6 : FLY_H;
}

static void outs_changed(void *ud)
{
	struct panel *p = ud;
	if (!p->fw)
		return;
	if (fly_h() != cur_h) {
		cur_h = fly_h();
		fl_win_resize(p->fw, FLY_W, cur_h);
	}
	fl_win_redraw(p->fw);
}

static int key_step(uint32_t k)
{
	switch (k) {
	case XKB_KEY_Left: case XKB_KEY_Down: return -5;
	case XKB_KEY_Right: case XKB_KEY_Up: return 5;
	case XKB_KEY_Page_Down: return -10;
	case XKB_KEY_Page_Up: return 10;
	}
	return 0;
}

/* the outputs list is made on first use (an idle panel runs no flaudio); host renders call it before the first
 * draw, with the demo list, so the window has its final size */
void flyout_init(struct panel *p)
{
	if (ao_on)
		return;
	ao_on = 1;
	ao_init(&AO, p->app, outs_changed, p);
	if (p->demo) {
		ao_demo(&AO);
		outs_changed(p);
	}
}

void flyout_draw(fl_ui *ui, void *ud)
{
	struct panel *p = ud;
	fl_canvas *cv = &ui->cv;
	flyout_init(p);
	long now = mono_ms();
	if (now - last_draw_ms > 1200 && !p->demo)
		ao_refresh(&AO); /* the flyout was shut: read the outputs again */
	last_draw_ms = now;
	int H = fly_h();
	fl_fill_rect(cv, fl_r(0, 0, FLY_W, H), fl_th.panel);
	fl_fill_rect(cv, fl_r(0, 0, 1, H), fl_th.line);
	fl_fill_rect(cv, fl_r(FLY_W - 1, 0, 1, H), fl_th.line);
	fl_fill_rect(cv, fl_r(0, 0, FLY_W, 2), fl_th.accent);

	if (ui->key == XKB_KEY_Escape) {
		ui->key = 0;
		flyout_close(p);
		return;
	}
	int known = p->vol_pct >= 0;
	int pct = known ? p->vol_pct : 0;
	int dim = p->vol_muted || !known;

	/* caption and level */
	char txt[16];
	snprintf(txt, sizeof txt, "%s", !known ? _("No sound") : p->vol_muted ? _("Muted") : "");
	if (known && !p->vol_muted)
		snprintf(txt, sizeof txt, "%d%%", pct);
	fl_text(cv, p->f_cap, 12, 14, fl_th.dim, _("Volume"), -1);
	int tw = fl_text_width(ui->f_med, txt, -1);
	fl_text(cv, ui->f_med, FLY_W - 12 - tw, 11, dim ? fl_th.dim : fl_th.text, txt, -1);

	/* mute button: shows what a click does not, the state */
	fl_rect mr = fl_r(8, 36, 32, 32);
	int mres = fl_widget(ui, ID_MUTE, mr, FL_FOCUSABLE);
	if (mres & (FL_HOVER | FL_DOWN))
		fl_fill_rect(cv, mr, fl_th.raised);
	if (mres & FL_FOCUS)
		fl_stroke_rect(cv, mr, 1, fl_th.accent);
	fl_icon_draw(cv, p->vol_muted ? FL_ICON_MUTE : FL_ICON_VOLUME, mr.x + 8, mr.y + 8, 16,
	             (mres & FL_HOVER) || !dim ? fl_th.text : fl_th.dim);
	if ((mres & FL_CLICK) || ((mres & FL_FOCUS) && (ui->key == XKB_KEY_Return || ui->key == XKB_KEY_space))) {
		ui->key = 0;
		vol_toggle_mute(p);
	}

	/* slider */
	fl_rect sr = fl_r(48, 36, FLY_W - 48 - 12, 32);
	int sres = fl_widget(ui, ID_SLIDER, sr, FL_FOCUSABLE);
	int x0 = sr.x + 6, x1 = sr.x + sr.w - 6;
	if (known && (sres & FL_DOWN)) {
		int v = (ui->mx - x0) * 100 / (x1 - x0);
		vol_set_pct(p, v);
	}
	if (known && (sres & FL_FOCUS)) {
		int st = key_step(ui->key);
		if (st) {
			vol_set_pct(p, p->vol_pct + st);
			ui->key = 0;
		} else if (ui->key == XKB_KEY_Home || ui->key == XKB_KEY_End) {
			vol_set_pct(p, ui->key == XKB_KEY_Home ? 0 : 100);
			ui->key = 0;
		}
	}
	if (ui->key == XKB_KEY_m || ui->key == XKB_KEY_M) {
		ui->key = 0;
		vol_toggle_mute(p);
	}
	pct = p->vol_pct >= 0 ? p->vol_pct : 0; /* may have just changed */
	int ty = sr.y + 14, tx = x0 + pct * (x1 - x0) / 100;
	fl_fill_rect(cv, fl_r(x0, ty, x1 - x0, 4), fl_th.line);
	fl_fill_rect(cv, fl_r(x0, ty, tx - x0, 4), dim ? fl_th.dim : fl_th.accent);
	fl_rect th = fl_r(tx - 5, sr.y + 6, 10, 20);
	fl_fill_rect(cv, th, !known ? fl_th.line : (sres & FL_DOWN) ? fl_th.accent : fl_th.text);
	if (sres & FL_FOCUS)
		fl_stroke_rect(cv, fl_inset(th, -3, -3), 1, fl_th.accent);

	/* where the sound goes: only when there is more than one output */
	if (AO.n >= 2) {
		fl_fill_rect(cv, fl_r(0, FLY_H, FLY_W, 1), fl_th.line);
		fl_text(cv, p->f_cap, 12, FLY_H + 1 + 10, fl_th.dim, _("Output"), -1);
		for (int i = 0; i < AO.n; i++) {
			char t[120];
			ao_title(&AO, i, t, sizeof t);
			if (ao_row(ui, ID_OUT + (uint32_t)i, fl_r(1, FLY_H + 1 + OUT_HEAD + i * OUT_ROW, FLY_W - 2, OUT_ROW), t, &AO.out[i]) &&
			    !AO.out[i].active)
				ao_select(&AO, i);
		}
	}
}
