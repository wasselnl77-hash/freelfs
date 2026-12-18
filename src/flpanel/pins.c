/* pins.c -- programs pinned to the taskbar
 *
 * panel_pinned=flfiles,flterm,freebws,flstore in desktop.conf (the ids are the .desktop file names without .desktop,
 * which is also the program's app_id). The panel draws the pins left of the window entries; a running pinned program
 * has no second entry (panel.c). Pin and Unpin are in the right-click menus; both write the key, which flpanel
 * (and anybody else) sees through the config watcher. A pin whose program is not installed here is skipped, not
 * removed: it comes back when the program does.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <flui.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "flpanel.h"

#define DEFAULT_PINS "flfiles,flterm,freebws,flstore"

static struct {
	char conf[512];		/* the value the list below was made from */
	char id[MAX_PINS][64];
	int n, app[MAX_PINS];
	int have;
} P;

static int find_app(struct panel *p, const char *id)
{
	for (int i = 0; i < p->napps; i++)
		if (!strcmp(p->apps[i].id, id))
			return i;
	return -1;
}

static void parse(struct panel *p)
{
	const char *c = fl_conf_get("panel_pinned", DEFAULT_PINS);
	if (!c)
		c = "";
	static int napps_seen = -1;
	if (P.have && !strcmp(P.conf, c) && napps_seen == p->napps)
		return;
	napps_seen = p->napps;
	P.have = 1;
	snprintf(P.conf, sizeof P.conf, "%s", c);
	P.n = 0;
	char tmp[512];
	snprintf(tmp, sizeof tmp, "%s", c);
	for (char *save = NULL, *t = strtok_r(tmp, ", ", &save); t && P.n < MAX_PINS; t = strtok_r(NULL, ", ", &save)) {
		int a = find_app(p, t);
		if (a < 0)
			continue;
		int dup = 0;
		for (int k = 0; k < P.n; k++)
			dup |= !strcmp(P.id[k], t);
		if (dup)
			continue;
		snprintf(P.id[P.n], sizeof P.id[0], "%s", t);
		P.app[P.n++] = a;
	}
}

int pins_count(struct panel *p)
{
	parse(p);
	return P.n;
}

const char *pins_id(struct panel *p, int k)
{
	parse(p);
	return k >= 0 && k < P.n ? P.id[k] : "";
}

int pins_app_index(struct panel *p, int k)
{
	parse(p);
	return k >= 0 && k < P.n ? P.app[k] : -1;
}

const struct entry *pins_entry(struct panel *p, int k)
{
	int a = pins_app_index(p, k);
	return a >= 0 ? &p->apps[a] : NULL;
}

int pins_is(struct panel *p, const char *app_id)
{
	parse(p);
	for (int k = 0; k < P.n; k++)
		if (!strcmp(P.id[k], app_id))
			return 1;
	return 0;
}

int pins_app_known(struct panel *p, const char *app_id)
{
	return find_app(p, app_id) >= 0;
}

void pins_toggle(struct panel *p, const char *app_id)
{
	const char *c = fl_conf_get("panel_pinned", DEFAULT_PINS);
	char out[512] = "", tmp[512];
	snprintf(tmp, sizeof tmp, "%s", c ? c : "");
	int found = 0, n = 0;
	for (char *save = NULL, *t = strtok_r(tmp, ", ", &save); t; t = strtok_r(NULL, ", ", &save)) {
		if (!strcmp(t, app_id)) {
			found = 1;	/* unpin: leave it out */
			continue;
		}
		size_t l = strlen(out);
		snprintf(out + l, sizeof out - l, "%s%s", n ? "," : "", t);
		n++;
	}
	if (!found && n < MAX_PINS) {
		size_t l = strlen(out);
		snprintf(out + l, sizeof out - l, "%s%s", n ? "," : "", app_id);
	}
	fl_conf_set("panel_pinned", out);
	P.have = 0;
	if (p->pw)
		fl_win_redraw(p->pw);
}

/* ---- a program dragged from the start menu onto the taskbar: pin it ---- */

/* the app id of the first program .desktop file in a text/uri-list, or "" */
static void drop_app_id(const char *list, char *id, size_t cap)
{
	id[0] = 0;
	for (const char *s = list; s && *s;) {
		const char *e = strpbrk(s, "\r\n");
		size_t len = e ? (size_t)(e - s) : strlen(s);
		if (len > 8 && !strncmp(s, "file:///", 8) && !strncmp(s + len - 8, ".desktop", 8)) {
			const char *b = s + len;
			while (b > s && b[-1] != '/')
				b--;
			size_t n = (size_t)(s + len - b) - 8;
			if (n > 0 && n < cap) {
				memcpy(id, b, n);
				id[n] = 0;
				return;
			}
		}
		if (!e)
			break;
		s = e + 1;
	}
}

static int pins_drop(void *ud, int ev, int x, int y, int actions, const char *data, size_t len)
{
	struct panel *p = ud;
	(void)x; (void)y; (void)len;
	if (ev == FL_DROP_ENTER || ev == FL_DROP_MOVE)
		return actions & FL_DND_COPY ? FL_DND_COPY : FL_DND_NONE;
	if (ev != FL_DROP_DROP || !data)
		return FL_DND_NONE;
	char id[64];
	drop_app_id(data, id, sizeof id);
	if (!id[0] || !pins_app_known(p, id))
		return FL_DND_NONE;
	if (!pins_is(p, id))
		pins_toggle(p, id);
	return FL_DND_COPY;
}

void pins_drop_install(struct panel *p)
{
	if (p->pw)
		fl_win_set_drop(p->pw, pins_drop, p);
}
