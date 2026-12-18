/* flhw -- the Hardware app: what is in the computer, which driver each part uses, what is missing, the battery's
 * health, a report to share; and, behind a clearly marked Advanced page, kernel options and driver settings for people
 * who know what they are doing (through the helper flhw-set, with the person's password).
 *
 *   flhw [--page overview|devices|battery|advanced] [--details]
 *   flhw --report        the hardware report as text on stdout, no window (over SSH, or when the desktop does not start)
 *
 * Reads /sys and /proc itself (hw.c). Tests: FLHW_ROOT (a copied /sys tree), FLHW_SET (a stand-in helper), and the
 * usual FLUI_PPM rendering of flui.
 * SPDX-License-Identifier: Apache-2.0 */
#include <errno.h>
#include <stdarg.h>
#include <flui.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <xkbcommon/xkbcommon-keysyms.h>

#include <flflat.h>
#include "hw.h"

#define SIDEBAR 180
#define ROW 56

enum { PAGE_OVERVIEW, PAGE_DEVICES, PAGE_BATTERY, PAGE_ADVANCED, PAGE_N };

enum {
	ID_PAGE = 10,                     /* + page */
	ID_SCROLL = 30, ID_SAVE, ID_COPY, ID_RESCAN, ID_DETAILS, ID_EXTRA, ID_APPLY, ID_REVERT, ID_MOD, ID_MODOPT,
	ID_BLOCK, ID_SETOPT, ID_RESET, ID_RESET2,
	ID_PRESET = 100,                  /* + preset * 8 + choice */
	ID_UNDO = 300,                    /* + index: the current blocks and options */
	ID_MODCHIP = 400,                 /* + index: the drivers in use */
};

struct app {
	fl_app *app;
	fl_win *win;
	fl_font *title, *head, *small, *mono;
	int page, scroll, content_h;
	struct hw_info hw;
	char msg[400];
	int msg_bad;
	time_t msg_at;
	char saved[512];       /* the last report's path */
	int details;           /* the Advanced page's "Show technical details" */
	char pend[640];        /* the kernel options being edited */
	char mod[64], modopt[300];
	int confirm_reset;
};

static void say(struct app *a, int bad, const char *fmt, ...) __attribute__((format(printf, 3, 4)));
static void say(struct app *a, int bad, const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(a->msg, sizeof a->msg, fmt, ap);
	va_end(ap);
	a->msg_bad = bad;
	a->msg_at = time(NULL);
}

static void rescan(struct app *a)
{
	hw_scan(&a->hw);
	snprintf(a->pend, sizeof a->pend, "%s", a->hw.adv.extra);
}

/* ---- small widgets, in the style of Settings ---------------------------------------------------------- */

static void section(fl_ui *ui, struct app *a, int x, int y, int w, const char *name)
{
	fl_text(&ui->cv, a->head, x, y, fl_th.dim, name, -1);
	fl_fill_rect(&ui->cv, fl_r(x, y + 20, w, 1), fl_th.line);
}

/* a title and a dim line under it, on the left of a ROW high row */
static void row_text(fl_ui *ui, struct app *a, int x, int y, int maxw, const char *title, const char *what)
{
	/* a description too long for one line wraps once at a space (translations are longer); the rest is fitted */
	int cut = 0;
	if (what && *what && fl_text_width(a->small, what, -1) > maxw)
		for (int i = 1; what[i]; i++)
			if (what[i] == ' ' && fl_text_width(a->small, what, i) <= maxw) cut = i;
	int lh = fl_font_height(a->small) + 2;
	int th = fl_font_height(ui->f_med), sh = what && *what ? lh * (cut ? 2 : 1) : 0;
	int top = y + (ROW - th - sh) / 2;
	char fit[256];
	fl_text_fit(ui->f_med, title, maxw, fit, sizeof fit);
	fl_text(&ui->cv, ui->f_med, x, top, fl_th.text, fit, -1);
	if (what && *what) {
		if (cut) {
			fl_text(&ui->cv, a->small, x, top + th + 2, fl_th.dim, what, cut);
			what += cut + 1;
			top += lh;
		}
		fl_text_fit(a->small, what, maxw, fit, sizeof fit);
		fl_text(&ui->cv, a->small, x, top + th + 2, fl_th.dim, fit, -1);
	}
}

/* a value on the right of a row */
static void row_value(fl_ui *ui, int x, int y, int w, fl_color c, const char *v)
{
	char fit[256];
	fl_text_fit(ui->f_reg, v, w, fit, sizeof fit);
	fl_text_in(&ui->cv, ui->f_reg, fl_r(x, y, w, ROW), FL_RIGHT, 0, c, fit);
}

/* a button as wide as its label needs (translations are longer), at least min */
static int bw(fl_ui *ui, const char *label, int min)
{
	int w = fl_text_width(ui->f_reg, label, -1) + 36;
	return w > min ? w : min;
}

static int choice(fl_ui *ui, uint32_t id, fl_rect r, const char *label, int on)
{
	int res = fl_widget(ui, id, r, FL_FOCUSABLE);
	fl_fill_rect(&ui->cv, r, on ? fl_th.select : (res & FL_HOVER) ? fl_th.raised : 0);
	fl_stroke_rect(&ui->cv, r, 1, on || (res & FL_FOCUS) ? fl_th.accent : fl_th.line);
	char fit[96];
	fl_text_fit(on ? ui->f_med : ui->f_reg, label, r.w - 12, fit, sizeof fit);
	fl_text_in(&ui->cv, on ? ui->f_med : ui->f_reg, r, FL_CENTER, 0, on ? fl_th.strong : fl_th.text, fit);
	if ((res & FL_FOCUS) && (ui->key == XKB_KEY_Return || ui->key == XKB_KEY_space)) {
		ui->key = 0;
		return 1;
	}
	return res & FL_CLICK;
}

static fl_color amber(void)
{
	return fl_th.dark ? 0xffe0a040 : 0xffa86a00;
}

/* text broken into lines of at most w px; returns the height used */
static int paragraph(fl_ui *ui, fl_font *f, int x, int y, int w, fl_color c, const char *s)
{
	int lh = fl_font_height(f) + 3, h = 0;
	while (*s) {
		int n = 0, last_space = -1, len = (int)strlen(s);
		while (n < len && s[n] != '\n') {
			if (s[n] == ' ')
				last_space = n;
			if (fl_text_width(f, s, n + 1) > w && last_space > 0) {
				n = last_space;
				break;
			}
			n++;
		}
		fl_text(&ui->cv, f, x, y + h, c, s, n);
		h += lh;
		s += n;
		while (*s == ' ' || *s == '\n')
			s++;
	}
	return h;
}

static const char *status_word(const struct hw_dev *d, fl_color *c)
{
	switch (d->status) {
	case HS_OK:
		*c = fl_th.accent;
		return _("Working");
	case HS_NODRIVER:
		*c = amber();
		return _("No driver");
	case HS_FIRMWARE:
		*c = fl_th.err;
		return _("Firmware missing");
	}
	*c = fl_th.dim;
	return "";
}

/* ---- Overview ------------------------------------------------------------------------------------------ */

static int draw_overview(fl_ui *ui, struct app *a, fl_rect c)
{
	struct hw_info *h = &a->hw;
	int x = c.x + 28, w = c.w - 56, y = c.y + 22, vw = w * 3 / 5;
	char fit[200];
	fl_text_fit(a->title, h->model, w, fit, sizeof fit);
	fl_text(&ui->cv, a->title, x, y, fl_th.strong, fit, -1);
	y += 40;
	section(ui, a, x, y, w, _("This computer"));
	y += 28;
	char v[256];
	snprintf(v, sizeof v, fl_trn("%d core, %d threads", "%d cores, %d threads", (unsigned long)h->cores), h->cores, h->threads);
	row_text(ui, a, x, y, w - vw - 16, _("Processor"), v);
	row_value(ui, x + w - vw, y, vw, fl_th.text, h->cpu);
	y += ROW;
	row_text(ui, a, x, y, w - vw - 16, _("Memory"), _("RAM"));
	snprintf(v, sizeof v, "%.1f GB", (double)h->mem_mb / 1024);
	row_value(ui, x + w - vw, y, vw, fl_th.text, v);
	y += ROW;
	row_text(ui, a, x, y, w - vw - 16, _("Graphics"), NULL);
	row_value(ui, x + w - vw, y, vw, fl_th.text, h->gpu_summary[0] ? h->gpu_summary : _("none found"));
	y += ROW;
	for (int i = 0; i < h->ndev; i++)
		if (h->dev[i].cat == HC_STORAGE && h->dev[i].status == HS_INFO && strcmp(h->dev[i].bus, "USB")) {
			row_text(ui, a, x, y, w - vw - 16, _("Disk"), h->dev[i].bus);
			snprintf(v, sizeof v, "%s, %s", h->dev[i].name, h->dev[i].detail);
			row_value(ui, x + w - vw, y, vw, fl_th.text, v);
			y += ROW;
		}
	row_text(ui, a, x, y, w - vw - 16, _("Start"), _("How the firmware starts FreeLFS"));
	snprintf(v, sizeof v, "%s%s", h->boot,
	         h->secure_boot == 1 ? _(", Secure Boot on") : h->secure_boot == 0 ? _(", Secure Boot off") : "");
	row_value(ui, x + w - vw, y, vw, fl_th.text, v);
	y += ROW;
	row_text(ui, a, x, y, w - vw - 16, _("Kernel"), _("Linux"));
	row_value(ui, x + w - vw, y, vw, fl_th.text, h->kernel);
	y += ROW;
	if (h->temp_c >= 0) {
		row_text(ui, a, x, y, w - vw - 16, _("Temperature"), _("Processor, now"));
		snprintf(v, sizeof v, "%d \xc2\xb0" "C", h->temp_c);
		row_value(ui, x + w - vw, y, vw, h->temp_c >= 90 ? fl_th.err : fl_th.text, v);
		y += ROW;
	}

	y += 16;
	section(ui, a, x, y, w, _("Problems"));
	y += 28;
	int probs = 0;
	for (int i = 0; i < h->ndev; i++) {
		const struct hw_dev *d = &h->dev[i];
		if (d->status != HS_NODRIVER && d->status != HS_FIRMWARE)
			continue;
		probs++;
		fl_color sc;
		const char *sw = status_word(d, &sc);
		char what[300];
		if (d->fw_missing[0])
			snprintf(what, sizeof what, _("%s: the driver needs %s, which is not installed"), hw_cat_name(d->cat), d->fw_missing);
		else
			snprintf(what, sizeof what, _("%s: no driver took this device"), hw_cat_name(d->cat));
		row_text(ui, a, x, y, w - 180, d->name, what);
		row_value(ui, x + w - 170, y, 170, sc, sw);
		y += ROW;
	}
	if (!probs) {
		fl_fill_rect(&ui->cv, fl_r(x, y + 16, 10, 10), fl_th.accent);
		fl_text(&ui->cv, ui->f_reg, x + 20, y + 12, fl_th.text, _("Every device that needs a driver has one."), -1);
		y += 40;
	} else {
		y += paragraph(ui, a->small, x, y + 4, w, fl_th.dim,
		               _("A device without a driver does not work yet. Save a report and attach it to a bug report: it "
		                 "names the device exactly, so the driver or firmware can be added.")) + 8;
	}

	y += 14;
	if (fl_button(ui, ID_SAVE, fl_r(x, y, 220, 36), _("Save a hardware report"), FL_BTN_ACCENT)) {
		if (hw_report_save(h, a->saved, sizeof a->saved) == 0)
			say(a, 0, _("Saved as %s"), a->saved);
		else
			say(a, 1, _("Could not save the report: %s"), strerror(errno));
	}
	if (fl_button(ui, ID_COPY, fl_r(x + 232, y, 160, 36), _("Copy the report"), FL_BTN_OUTLINE)) {
		char *buf = NULL;
		size_t len = 0;
		FILE *m = open_memstream(&buf, &len);
		if (m) {
			hw_report(h, m);
			fclose(m);
			fl_clipboard_set(a->app, buf, len);
			free(buf);
			say(a, 0, "%s", _("The report is in the clipboard: paste it into a bug report or a forum post."));
		}
	}
	if (fl_button(ui, ID_RESCAN, fl_r(x + 404, y, 120, 36), _("Look again"), FL_BTN_OUTLINE)) {
		rescan(a);
		say(a, 0, "%s", _("Looked at the hardware again."));
	}
	y += 44;
	y += paragraph(ui, a->small, x, y, w, fl_th.dim,
	               _("The report lists the parts, their drivers and the missing firmware. It holds no personal files and "
	                 "no network names.")) + 20;
	return y - c.y;
}

/* ---- Devices ------------------------------------------------------------------------------------------- */

static int draw_devices(fl_ui *ui, struct app *a, fl_rect c)
{
	struct hw_info *h = &a->hw;
	int x = c.x + 28, w = c.w - 56, y = c.y + 22;
	fl_text(&ui->cv, a->title, x, y, fl_th.strong, _("Devices"), -1);
	y += 40;
	for (int cat = 0; cat < HC_N; cat++) {
		int any = 0;
		for (int i = 0; i < h->ndev; i++) {
			const struct hw_dev *d = &h->dev[i];
			if (d->cat != cat)
				continue;
			if (!any++) {
				y += 6;
				fl_flat_draw(&ui->cv, fl_flat_named(hw_cat_icon(cat)), x, y - 3, 18, 1, fl_th.panel);
				fl_text(&ui->cv, a->head, x + 26, y, fl_th.dim, hw_cat_name(cat), -1);
				fl_fill_rect(&ui->cv, fl_r(x, y + 20, w, 1), fl_th.line);
				y += 28;
			}
			char what[320];
			if (d->driver[0])
				snprintf(what, sizeof what, _("%s, driver %s%s%s"), d->bus, d->driver, d->detail[0] ? ", " : "", d->detail);
			else
				snprintf(what, sizeof what, "%s%s%s", d->bus, d->detail[0] ? ", " : "", d->detail);
			row_text(ui, a, x, y, w - 190, d->name, what);
			fl_color sc;
			const char *sw = status_word(d, &sc);
			if (*sw)
				row_value(ui, x + w - 180, y, 180, sc, sw);
			y += ROW;
			if (a->details) {
				char t[512];
				int lh = fl_font_height(a->mono) + 2;
				snprintf(t, sizeof t, "%s  %s%s%s%s%s", d->addr, d->ids[0] ? "id " : "", d->ids,
				         d->module[0] ? "  module " : "", d->module, d->driver[0] || d->module[0] ? "" : "  no driver");
				fl_text(&ui->cv, a->mono, x + 12, y - 6, fl_th.dim, t, -1);
				int dy = lh;
				if (d->modalias[0]) {
					char fit[260];
					fl_text_fit(a->mono, d->modalias, w - 12, fit, sizeof fit);
					fl_text(&ui->cv, a->mono, x + 12, y - 6 + dy, fl_th.dim, fit, -1);
					dy += lh;
				}
				if (d->fw_missing[0]) {
					snprintf(t, sizeof t, "firmware asked for, not found: %s", d->fw_missing);
					fl_text(&ui->cv, a->mono, x + 12, y - 6 + dy, amber(), t, -1);
					dy += lh;
				}
				y += dy + 6;
			}
		}
	}
	y += 14;
	y += paragraph(ui, a->small, x, y, w, fl_th.dim,
	               a->details ? _("Technical details are on (Advanced). The module is the name to use there.")
	                          : _("Technical details (IDs, modules, firmware requests) can be shown on the Advanced page.")) +
	     20;
	return y - c.y;
}

/* ---- Battery -------------------------------------------------------------------------------------------- */

static const char *bat_status(const char *s)
{
	return !strcmp(s, "Charging") ? _("Charging") : !strcmp(s, "Discharging") ? _("On battery")
	     : !strcmp(s, "Full") ? _("Full") : !strcmp(s, "Not charging") ? _("Plugged in, not charging") : s;
}

static int draw_battery(fl_ui *ui, struct app *a, fl_rect c)
{
	struct hw_info *h = &a->hw;
	int x = c.x + 28, w = c.w - 56, y = c.y + 22;
	fl_text(&ui->cv, a->title, x, y, fl_th.strong, _("Battery"), -1);
	y += 40;
	if (!h->nbat) {
		fl_text(&ui->cv, ui->f_reg, x, y, fl_th.dim, _("This computer has no battery."), -1);
		return y + 40 - c.y;
	}
	char v[200];
	for (int i = 0; i < h->nbat; i++) {
		const struct hw_battery *b = &h->bat[i];
		section(ui, a, x, y, w, h->nbat > 1 ? b->name : _("Battery"));
		y += 28;
		row_text(ui, a, x, y, w / 2, _("Charge"), bat_status(b->status));
		snprintf(v, sizeof v, b->capacity >= 0 ? "%d %%" : "-", b->capacity);
		row_value(ui, x + w / 2, y, w / 2, fl_th.text, v);
		y += ROW;
		row_text(ui, a, x, y, w / 2, _("Health"), _("What it holds now, compared with when it was new"));
		if (b->health >= 0) {
			fl_color hc = b->health >= 80 ? fl_th.accent : b->health >= 60 ? amber() : fl_th.err;
			int bw = 160, bx = x + w - bw;
			fl_stroke_rect(&ui->cv, fl_r(bx, y + 20, bw, 14), 1, fl_th.line);
			fl_fill_rect(&ui->cv, fl_r(bx + 2, y + 22, (bw - 4) * b->health / 100, 10), hc);
			snprintf(v, sizeof v, "%d %%", b->health);
			fl_text_in(&ui->cv, ui->f_med, fl_r(bx - 80, y, 70, ROW), FL_RIGHT, 0, hc, v);
		} else {
			row_value(ui, x + w / 2, y, w / 2, fl_th.dim, _("not reported"));
		}
		y += ROW;
		if (b->design_wh > 0) {
			row_text(ui, a, x, y, w / 2, _("Capacity"), _("Full now / when new"));
			snprintf(v, sizeof v, "%.1f / %.1f Wh", b->full_wh, b->design_wh);
			row_value(ui, x + w / 2, y, w / 2, fl_th.text, v);
			y += ROW;
		}
		row_text(ui, a, x, y, w / 2, _("Charge cycles"), NULL);
		if (b->cycles >= 0)
			snprintf(v, sizeof v, "%d", b->cycles);
		else
			snprintf(v, sizeof v, "%s", _("not reported"));
		row_value(ui, x + w / 2, y, w / 2, b->cycles >= 0 ? fl_th.text : fl_th.dim, v);
		y += ROW;
		row_text(ui, a, x, y, w / 2, _("Type"), NULL);
		snprintf(v, sizeof v, "%s%s%s", b->tech, b->tech[0] && b->model[0] ? ", " : "", b->model);
		row_value(ui, x + w / 2, y, w / 2, fl_th.text, v[0] ? v : "-");
		y += ROW + 8;
	}
	y += paragraph(ui, a->small, x, y, w, fl_th.dim,
	               _("A battery loses capacity as it ages. Above 80 % it is in good shape; below 60 % it holds clearly less "
	                 "than when it was new. Settings > Power has sleep and the battery warnings.")) + 20;
	return y - c.y;
}

/* ---- Advanced ---------------------------------------------------------------------------------------------- */

/* the value of KEY= in the option list S ("" when present without a value, NULL when absent) */
static const char *opt_get(const char *s, const char *key, char *val, size_t cap)
{
	size_t kl = strlen(key);
	for (const char *p = s; *p;) {
		while (*p == ' ')
			p++;
		size_t n = strcspn(p, " ");
		if (n >= kl && !strncmp(p, key, kl) && (p[kl] == '=' || n == kl)) {
			snprintf(val, cap, "%.*s", n > kl ? (int)(n - kl - 1) : 0, p + kl + 1);
			if (n == kl)
				val[0] = 0;
			return val;
		}
		p += n;
	}
	return NULL;
}

/* KEY=VAL (or KEY alone with VAL "", or removed with VAL NULL) in the option list S */
static void opt_set(char *s, size_t cap, const char *key, const char *val)
{
	char out[640] = "";
	size_t kl = strlen(key), o = 0;
	for (const char *p = s; *p;) {
		while (*p == ' ')
			p++;
		size_t n = strcspn(p, " ");
		if (n && !(n >= kl && !strncmp(p, key, kl) && (p[kl] == '=' || n == kl)))
			o += (size_t)snprintf(out + o, sizeof out - o, "%s%.*s", o ? " " : "", (int)n, p);
		p += n;
	}
	if (val)
		snprintf(out + o, sizeof out - o, "%s%s%s%s", o ? " " : "", key, *val ? "=" : "", val);
	snprintf(s, cap, "%s", out);
}

struct preset {
	const char *title, *what, *key;
	const char *label[4], *val[4]; /* val NULL: the option is not set (the default) */
};

static const struct preset presets[] = {
	{N_("Sleep mode"), N_("deep (S3) saves more power on some laptops; s2idle is what most new ones support"),
	 "mem_sleep_default", {N_("Default"), "s2idle", "deep"}, {NULL, "s2idle", "deep"}},
	{N_("PCIe power saving (ASPM)"), N_("Off can fix Wi-Fi or disk dropouts; it costs battery time"),
	 "pcie_aspm", {N_("Default"), N_("Off")}, {NULL, "off"}},
	{N_("Graphics driver"), N_("Basic: the firmware's screen, no 3D, for a graphics driver that hangs"),
	 "nomodeset", {N_("Normal"), N_("Basic")}, {NULL, ""}},
	{N_("CPU security mitigations"), N_("Off is faster on old processors and LESS SAFE: only on a computer nobody else uses"),
	 "mitigations", {N_("On"), N_("Off")}, {NULL, "off"}},
	{N_("IOMMU"), N_("Passthrough can help with some USB or network devices"),
	 "iommu", {N_("Default"), N_("Passthrough")}, {NULL, "pt"}},
};
#define NPRESETS ((int)(sizeof presets / sizeof presets[0]))

static void after_change(struct app *a, int st, const char *done)
{
	if (st == 0) {
		say(a, 0, "%s", done);
		hw_adv_read(&a->hw.adv);
		snprintf(a->pend, sizeof a->pend, "%s", a->hw.adv.extra);
	} else {
		say(a, 1, "%s", hw_helper_error(st));
	}
}

static int draw_advanced(fl_ui *ui, struct app *a, fl_rect c)
{
	struct hw_adv *adv = &a->hw.adv;
	int x = c.x + 28, w = c.w - 56, y = c.y + 22;
	fl_text(&ui->cv, a->title, x, y, fl_th.strong, _("Advanced"), -1);
	y += 40;
	/* the warning: an amber frame, always on top of this page */
	{
		const char *warn = _("For people who know what they are doing. These settings change how the computer starts: a "
		                     "wrong one can stop a device, or the whole desktop, from working. Every change asks for your "
		                     "password and applies after a restart. The boot menu always offers \"FreeLFS (without the extra "
		                     "options)\" as the way back.");
		int ph = 0;
		{
			/* measure: draw off-screen first is not possible, so count lines the same way paragraph() breaks them */
			fl_rect clip = ui->cv.clip;
			ui->cv.clip = fl_r(0, 0, 0, 0);
			ph = paragraph(ui, a->small, x + 16, y + 30, w - 32, fl_th.text, warn);
			ui->cv.clip = clip;
		}
		fl_rect box = fl_r(x, y, w, ph + 44);
		fl_fill_rect(&ui->cv, box, fl_mix(fl_th.panel, amber(), 24));
		fl_stroke_rect(&ui->cv, box, 1, amber());
		fl_text(&ui->cv, ui->f_med, x + 16, y + 10, amber(), _("ADVANCED"), -1);
		paragraph(ui, a->small, x + 16, y + 32, w - 32, fl_th.text, warn);
		y += box.h + 18;
	}
	row_text(ui, a, x, y, w - 80, _("Show technical details"), _("IDs, bus addresses, modules and firmware requests in Devices"));
	fl_switch(ui, ID_DETAILS, fl_r(x + w - 44, y + (ROW - 22) / 2, 40, 22), &a->details);
	y += ROW + 8;
	int can = adv->helper_ok && adv->installed;
	if (!adv->helper_ok) {
		y += paragraph(ui, ui->f_reg, x, y, w, fl_th.err, _("The helper flhw-set did not answer: the settings below cannot be "
		                                                        "read or changed.")) + 10;
	} else if (!adv->installed) {
		y += paragraph(ui, ui->f_reg, x, y, w, amber(), _("This is the live system: nothing here would be kept after a restart, "
		                                                   "so these settings can only be changed on an installed FreeLFS.")) + 10;
	}

	/* kernel options: the common ones as choices, all of them in one field */
	section(ui, a, x, y, w, _("Kernel options"));
	y += 28;
	for (int i = 0; i < NPRESETS; i++) {
		const struct preset *p = &presets[i];
		int nch = 0;
		while (nch < 4 && p->label[nch])
			nch++;
		int cw = 96, gap = 6, cx = x + w - nch * (cw + gap) + gap;
		row_text(ui, a, x, y, cx - x - 16, _(p->title), _(p->what));
		char cur[64];
		const char *have = opt_get(a->pend, p->key, cur, sizeof cur);
		for (int k = 0; k < nch; k++) {
			int on = p->val[k] ? have && !strcmp(cur, p->val[k]) : !have;
			if (choice(ui, ID_PRESET + (uint32_t)(i * 8 + k), fl_r(cx + k * (cw + gap), y + 12, cw, 32), _(p->label[k]), on) &&
			    !on)
				opt_set(a->pend, sizeof a->pend, p->key, p->val[k]);
		}
		y += ROW;
	}
	y += 6;
	fl_text(&ui->cv, a->small, x, y, fl_th.dim, _("All extra options (the choices above write into this line):"), -1);
	y += 20;
	fl_textfield(ui, ID_EXTRA, fl_r(x, y, w, 34), a->pend, sizeof a->pend, _("none, e.g. pcie_aspm=off"), a->mono);
	y += 44;
	int changed = strcmp(a->pend, adv->extra) != 0;
	int aw = bw(ui, _("Apply after restart"), 200);
	if (fl_button(ui, ID_APPLY, fl_r(x, y, aw, 34), _("Apply after restart"), changed && can ? FL_BTN_ACCENT : FL_BTN_OUTLINE) &&
	    changed && can) {
		char *args[] = {"extra", a->pend, NULL};
		after_change(a, hw_helper(args, NULL, 0),
		             a->pend[0] ? _("Saved. The new options apply after a restart.") : _("The extra options are removed."));
	}
	if (changed && fl_button(ui, ID_REVERT, fl_r(x + aw + 12, y, bw(ui, _("Revert"), 120), 34), _("Revert"), FL_BTN_OUTLINE))
		snprintf(a->pend, sizeof a->pend, "%s", adv->extra);
	char now[700];
	snprintf(now, sizeof now, _("Now in use: %s"), adv->extra[0] ? adv->extra : _("none"));
	fl_text(&ui->cv, a->small, x + (changed ? 344 : 212), y + 9, fl_th.dim, now, -1);
	y += 52;

	/* drivers */
	section(ui, a, x, y, w, _("Drivers"));
	y += 30;
	fl_text(&ui->cv, a->small, x, y, fl_th.dim, _("The drivers in use (click one to fill it in):"), -1);
	y += 22;
	{
		const char *seen[64];
		int ns = 0, cx = x;
		for (int i = 0; i < a->hw.ndev && ns < 64; i++) {
			const char *m = a->hw.dev[i].module;
			if (!m[0] || strchr(m, ','))
				continue;
			int dup = 0;
			for (int k = 0; k < ns; k++)
				dup |= !strcmp(seen[k], m);
			if (dup)
				continue;
			seen[ns] = m;
			int cw = fl_text_width(ui->f_reg, m, -1) + 22;
			if (cx + cw > x + w) {
				cx = x;
				y += 30;
			}
			if (choice(ui, ID_MODCHIP + (uint32_t)ns, fl_r(cx, y, cw, 26), m, !strcmp(a->mod, m)))
				snprintf(a->mod, sizeof a->mod, "%s", m);
			cx += cw + 6;
			ns++;
		}
		y += 36;
	}
	int fw1 = 220;
	fl_textfield(ui, ID_MOD, fl_r(x, y, fw1, 34), a->mod, sizeof a->mod, _("driver (module)"), a->mono);
	if (fl_button(ui, ID_BLOCK, fl_r(x + fw1 + 10, y, bw(ui, _("Do not load it"), 170), 34), _("Do not load it"), FL_BTN_OUTLINE) && can && a->mod[0]) {
		char *args[] = {"block", a->mod, "on", NULL};
		char done[200];
		snprintf(done, sizeof done, _("%s will not load after a restart."), a->mod);
		after_change(a, hw_helper(args, NULL, 0), done);
	}
	y += 44;
	fl_textfield(ui, ID_MODOPT, fl_r(x, y, w - 10 - bw(ui, _("Set the options"), 180), 34), a->modopt, sizeof a->modopt, _("options, e.g. disable_aspm_l1=Y"), a->mono);
	if (fl_button(ui, ID_SETOPT, fl_r(x + w - bw(ui, _("Set the options"), 180), y, bw(ui, _("Set the options"), 180), 34), _("Set the options"), FL_BTN_OUTLINE) && can && a->mod[0]) {
		char *args[] = {"options", a->mod, a->modopt, NULL};
		char done[200];
		snprintf(done, sizeof done, _("The options of %s apply after a restart."), a->mod);
		after_change(a, hw_helper(args, NULL, 0), done);
	}
	y += 46;
	int k = 0;
	for (int i = 0; i < adv->nblock; i++, k++) {
		char t[160];
		snprintf(t, sizeof t, _("Not loaded: %s"), adv->block[i]);
		fl_text(&ui->cv, ui->f_reg, x, y + 8, fl_th.text, t, -1);
		if (fl_button(ui, ID_UNDO + (uint32_t)k, fl_r(x + w - bw(ui, _("Load it again"), 140), y, bw(ui, _("Load it again"), 140), 30), _("Load it again"), FL_BTN_OUTLINE) && can) {
			char mod[64];
			snprintf(mod, sizeof mod, "%s", adv->block[i]);
			char *args[] = {"block", mod, "off", NULL};
			after_change(a, hw_helper(args, NULL, 0), _("Done. It loads again after a restart."));
			break;
		}
		y += 36;
	}
	for (int i = 0; i < adv->nopt; i++, k++) {
		char t[400];
		snprintf(t, sizeof t, _("Options of %s: %s"), adv->opt_mod[i], adv->opt[i]);
		fl_text(&ui->cv, ui->f_reg, x, y + 8, fl_th.text, t, -1);
		if (fl_button(ui, ID_UNDO + (uint32_t)k, fl_r(x + w - 140, y, 140, 30), _("Remove"), FL_BTN_OUTLINE) && can) {
			char mod[64];
			snprintf(mod, sizeof mod, "%s", adv->opt_mod[i]);
			char *args[] = {"options", mod, "", NULL};
			after_change(a, hw_helper(args, NULL, 0), _("Removed. The driver's defaults apply after a restart."));
			break;
		}
		y += 36;
	}
	if (adv->nblock || adv->nopt)
		y += 8;

	/* firmware requests */
	if (a->hw.nfw) {
		section(ui, a, x, y, w, _("Firmware the kernel asked for and did not find"));
		y += 28;
		for (int i = 0; i < a->hw.nfw; i++) {
			fl_text(&ui->cv, a->mono, x, y, fl_th.text, a->hw.fw_lines[i], -1);
			y += fl_font_height(a->mono) + 4;
		}
		y += 4 + paragraph(ui, a->small, x, y + 4, w, fl_th.dim,
		                   _("Often harmless: many drivers try several versions and use the one they find. A device that "
		                     "does not work and is listed here needs that file (the package linux-firmware).")) + 14;
	}

	section(ui, a, x, y, w, _("Undo"));
	y += 30;
	if (!a->confirm_reset) {
		if (fl_button(ui, ID_RESET, fl_r(x, y, bw(ui, _("Undo all advanced changes"), 240), 34), _("Undo all advanced changes"), FL_BTN_OUTLINE) && can)
			a->confirm_reset = 1;
	} else {
		fl_text(&ui->cv, ui->f_reg, x, y + 8, fl_th.text, _("Remove every extra option and driver setting?"), -1);
		int cw = bw(ui, _("Cancel"), 120), uw = bw(ui, _("Undo all"), 120);
		if (fl_button(ui, ID_RESET2, fl_r(x + w - cw - 10 - uw, y, uw, 34), _("Undo all"), FL_BTN_ACCENT)) {
			char *args[] = {"reset", NULL};
			after_change(a, hw_helper(args, NULL, 0), _("Everything is back to normal after a restart."));
			a->confirm_reset = 0;
		}
		if (fl_button(ui, ID_RESET, fl_r(x + w - cw, y, cw, 34), _("Cancel"), FL_BTN_OUTLINE))
			a->confirm_reset = 0;
	}
	y += 50;
	return y - c.y;
}

/* ---- the window ---------------------------------------------------------------------------------------------- */

static const char *page_icon(int p)
{
	static const char *const n[PAGE_N] = {"about", "display", "power", "general"};
	return n[p];
}

static int sidebar_item(fl_ui *ui, uint32_t id, fl_rect r, int page, const char *label, int on, int flag)
{
	int res = fl_widget(ui, id, r, FL_FOCUSABLE);
	fl_fill_rect(&ui->cv, r, on ? fl_th.select : (res & FL_HOVER) ? fl_th.raised : 0);
	if (on)
		fl_fill_rect(&ui->cv, fl_r(r.x, r.y, 3, r.h), fl_th.accent);
	if (res & FL_FOCUS)
		fl_stroke_rect(&ui->cv, r, 1, fl_th.accent);
	fl_flat_draw(&ui->cv, fl_flat_named(page_icon(page)), r.x + 14, r.y + (r.h - 20) / 2, 20, on, fl_th.bg);
	fl_text_in(&ui->cv, on ? ui->f_med : ui->f_reg, fl_r(r.x + 44, r.y, r.w - 44, r.h), FL_LEFT, 0,
	           on ? fl_th.strong : fl_th.text, label);
	if (flag) /* the Advanced entry: a small amber mark, like the warning on its page */
		fl_fill_rect(&ui->cv, fl_r(r.x + r.w - 18, r.y + r.h / 2 - 3, 6, 6), amber());
	if ((res & FL_FOCUS) && (ui->key == XKB_KEY_Return || ui->key == XKB_KEY_space)) {
		ui->key = 0;
		return 1;
	}
	return res & FL_CLICK;
}

static void draw(fl_ui *ui, void *ud)
{
	struct app *a = ud;
	fl_rect c = fl_win_content(ui->win);
	fl_fill_rect(&ui->cv, c, fl_th.panel);
	fl_rect side = fl_cut_left(&c, SIDEBAR);
	fl_fill_rect(&ui->cv, side, fl_th.bg);
	fl_fill_rect(&ui->cv, fl_r(side.x + side.w - 1, side.y, 1, side.h), fl_th.line);
	static const char *const names[PAGE_N] = {N_("Overview"), N_("Devices"), N_("Battery"), N_("Advanced")};
	int row = 0;
	for (int p = 0; p < PAGE_N; p++) {
		if (p == PAGE_BATTERY && !a->hw.nbat)
			continue;
		if (sidebar_item(ui, ID_PAGE + (uint32_t)p, fl_r(side.x, side.y + 12 + row * 40, side.w - 1, 40), p, _(names[p]),
		                 a->page == p, p == PAGE_ADVANCED) &&
		    a->page != p) {
			a->page = p;
			a->scroll = 0;
		}
		row++;
	}
	/* the message line at the bottom */
	if (a->msg[0] && time(NULL) - a->msg_at > 12)
		a->msg[0] = 0;
	fl_rect view = c;
	if (a->msg[0]) {
		fl_rect bar = fl_cut_bottom(&view, 34);
		fl_fill_rect(&ui->cv, bar, fl_th.bg);
		fl_fill_rect(&ui->cv, fl_r(bar.x, bar.y, bar.w, 1), fl_th.line);
		char fit[420];
		fl_text_fit(ui->f_reg, a->msg, bar.w - 40, fit, sizeof fit);
		fl_text_in(&ui->cv, ui->f_reg, fl_r(bar.x + 20, bar.y, bar.w - 40, bar.h), FL_LEFT, 0, a->msg_bad ? fl_th.err : fl_th.text, fit);
	}
	int sbw = a->content_h > view.h ? 10 : 0, max = a->content_h > view.h ? a->content_h - view.h : 0;
	if (ui->wheel && fl_in(view, ui->mx, ui->my) && max) {
		a->scroll += ui->wheel * 40;
		ui->wheel = 0;
	}
	if (ui->key == XKB_KEY_Page_Down || ui->key == XKB_KEY_Page_Up) {
		a->scroll += (ui->key == XKB_KEY_Page_Down ? 1 : -1) * (view.h - 60);
		ui->key = 0;
	}
	if (a->scroll > max)
		a->scroll = max;
	if (a->scroll < 0)
		a->scroll = 0;
	fl_rect old = ui->cv.clip;
	int mx = ui->mx, my = ui->my;
	fl_clip(&ui->cv, view);
	if (!fl_in(view, mx, my))
		ui->mx = ui->my = -10000;
	fl_rect inner = fl_r(view.x, view.y - a->scroll, view.w - sbw, view.h);
	switch (a->page) {
	case PAGE_DEVICES: a->content_h = draw_devices(ui, a, inner); break;
	case PAGE_BATTERY: a->content_h = draw_battery(ui, a, inner); break;
	case PAGE_ADVANCED: a->content_h = draw_advanced(ui, a, inner); break;
	default: a->content_h = draw_overview(ui, a, inner); break;
	}
	ui->mx = mx;
	ui->my = my;
	if (a->content_h > view.h) {
		int off = a->scroll;
		fl_scrollbar(ui, ID_SCROLL, fl_r(view.x + view.w - 10, view.y, 10, view.h), &off, a->content_h, view.h);
		a->scroll = off;
	}
	ui->cv.clip = old;
}

static void tick(void *ud)
{
	struct app *a = ud;
	if (a->msg[0] && time(NULL) - a->msg_at > 12)
		fl_win_redraw(a->win);
}

int main(int argc, char **argv)
{
	static struct app a;
	for (int i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--page") && i + 1 < argc) {
			const char *p = argv[++i];
			a.page = !strcmp(p, "devices") ? PAGE_DEVICES : !strcmp(p, "battery") ? PAGE_BATTERY
			       : !strcmp(p, "advanced") ? PAGE_ADVANCED : PAGE_OVERVIEW;
		} else if (!strcmp(argv[i], "--details")) {
			a.details = 1;
		} else if (!strcmp(argv[i], "--report")) {
			hw_scan(&a.hw);
			hw_report(&a.hw, stdout);
			hw_free(&a.hw);
			return 0;
		} else {
			fprintf(stderr, "usage: flhw [--page overview|devices|battery|advanced] [--details] | flhw --report\n"
			                "The Hardware app: the parts of this computer, their drivers, the battery, a report.\n");
			return strcmp(argv[i], "-h") && strcmp(argv[i], "--help") ? 2 : 0;
		}
	}
	rescan(&a);
	if (a.page == PAGE_BATTERY && !a.hw.nbat)
		a.page = PAGE_OVERVIEW;
	a.app = fl_app_new(NULL, NULL);
	if (!a.app) {
		fprintf(stderr, "flhw: cannot connect to a Wayland compositor\n");
		return 1;
	}
	a.title = fl_font_ui(600, 20);
	a.head = fl_font_ui(500, 11);
	a.small = fl_font_ui(400, 12);
	a.mono = fl_font_mono(400, 11.5f);
	fl_win_opts o = {
		.title = _("Hardware"), .app_id = "flhw", .w = 940, .h = 660, .min_w = 720, .min_h = 480,
		.decorated = 1, .draw = draw, .ud = &a,
	};
	const char *sz = getenv("FLHW_SIZE"); /* WxH, for screenshots */
	if (sz && getenv("FLUI_PPM"))
		sscanf(sz, "%dx%d", &o.w, &o.h);
	a.win = fl_win_new(a.app, &o);
	if (!a.win) {
		fl_app_free(a.app);
		return 1;
	}
	fl_timer *t = fl_timer_new(a.app, tick, &a);
	fl_timer_arm(t, 2000, 2000);
	fl_app_run(a.app);
	hw_free(&a.hw);
	fl_app_free(a.app);
	return 0;
}
