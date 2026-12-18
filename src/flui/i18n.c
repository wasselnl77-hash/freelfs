/* i18n.c -- translation catalogs: fl_tr(), fl_trn(), the desktop language
 * SPDX-License-Identifier: Apache-2.0
 *
 * The source language is English (en_US): the English text of a string IS its key, so a missing catalog,
 * a missing entry or the language "en_US" costs nothing and shows the English. A catalog is the text file
 * $FL_LOCALE_DIR (default /usr/share/locale-fl) / LANG / NAME.cat, made from po/NAME/LANG.po by
 * build/i18n-compile.py: one entry per line, sorted by key, "key TAB text NEWLINE", the characters
 * backslash, newline and tab written \\ \n \t, plural forms of one entry separated by the byte 0x02.
 * Two catalogs are loaded: the one of this program (its name, program_invocation_short_name) and
 * flui.cat (the texts inside the toolkit). The file is read into one block and cut up in place, plus
 * 16 bytes of index per entry: no per-string allocation.
 *
 * The language: $FL_LANG, else language= in desktop.conf, else /etc/freelfs/language (the installer's
 * choice; the greeter has no user conf), else LC_ALL / LC_MESSAGES / LANG. "de_DE.UTF-8" is "de";
 * en_GB and pt_BR keep their country.
 */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "internal.h"

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct ent {
	const char *id, *str; /* str: the first form; more follow, each NUL-terminated (the 0x02 cut to NUL) */
	int nf;
};
struct cat {
	char *blob;
	struct ent *e;
	int n;
};

static struct cat cats[2]; /* [0] this program, [1] flui */
static char lang[16];
static int inited, nforms = 2, rule, forced;

enum { R_GERMANIC, R_FRENCH, R_SLAVIC3, R_CZECH };

static void cat_free(struct cat *c)
{
	free(c->blob);
	free(c->e);
	*c = (struct cat){0};
}

static int cmp_ent(const void *a, const void *b)
{
	return strcmp(((const struct ent *)a)->id, ((const struct ent *)b)->id);
}

/* cut "\\", "\n", "\t" out of s in place */
static void unescape(char *s)
{
	char *o = s;
	for (; *s; s++) {
		if (*s == '\\' && s[1]) {
			s++;
			*o++ = *s == 'n' ? '\n' : *s == 't' ? '\t' : *s;
		} else
			*o++ = *s;
	}
	*o = 0;
}

static void cat_load(struct cat *c, const char *dir, const char *code, const char *name)
{
	char path[600];
	snprintf(path, sizeof path, "%s/%s/%s.cat", dir, code, name);
	FILE *f = fopen(path, "r");
	if (!f)
		return;
	fseek(f, 0, SEEK_END);
	long sz = ftell(f);
	rewind(f);
	if (sz <= 0 || sz > (8 << 20) || !(c->blob = malloc((size_t)sz + 1))) {
		fclose(f);
		return;
	}
	size_t got = fread(c->blob, 1, (size_t)sz, f);
	fclose(f);
	c->blob[got] = 0;
	int lines = 0;
	for (size_t i = 0; i < got; i++)
		lines += c->blob[i] == '\n';
	c->e = malloc((size_t)(lines + 1) * sizeof *c->e);
	if (!c->e) {
		cat_free(c);
		return;
	}
	char *p = c->blob;
	while (*p) {
		char *nl = strchr(p, '\n'), *tab = strchr(p, '\t');
		if (nl)
			*nl = 0;
		if (tab && (!nl || tab < nl)) {
			*tab = 0;
			unescape(p);
			unescape(tab + 1);
			if (tab[1]) {
				int nf = 1;
				for (char *q = tab + 1; *q; q++)
					if (*q == 2) {
						*q = 0;
						nf++;
					}
				c->e[c->n] = (struct ent){p, tab + 1, nf};
				c->n++;
			}
		}
		if (!nl)
			break;
		p = nl + 1;
	}
	qsort(c->e, (size_t)c->n, sizeof *c->e, cmp_ent); /* sorted by the build already: cheap, and safe */
}

/* "de_DE.UTF-8" -> "de"; en_GB and pt_BR stay; C, POSIX, en_US -> "" */
static void norm(const char *in, char *out, size_t cap)
{
	size_t n = 0;
	out[0] = 0;
	if (!in)
		return;
	while (in[n] && in[n] != '.' && in[n] != '@' && n + 1 < cap) {
		out[n] = in[n];
		n++;
	}
	out[n] = 0;
	if (!strcmp(out, "C") || !strcmp(out, "POSIX") || (!strncmp(out, "en", 2) && strcmp(out, "en_GB")))
		out[0] = 0;
	else if (strcmp(out, "en_GB") && strcmp(out, "pt_BR")) {
		char *u = strchr(out, '_');
		if (u)
			*u = 0;
	}
}

static void pick_lang(const char *want)
{
	char e[16] = "";
	if (want) {
		norm(want, e, sizeof e);
	} else {
		const char *s = getenv("FL_LANG");
		if (s && *s)
			norm(s, e, sizeof e);
		else if ((s = fl_conf_get("language", NULL)) && *s)
			norm(s, e, sizeof e);
		else {
			FILE *f = fopen("/etc/freelfs/language", "r");
			char b[40] = "";
			if (f) {
				if (fgets(b, sizeof b, f))
					b[strcspn(b, "\r\n")] = 0;
				fclose(f);
			}
			if (b[0])
				norm(b, e, sizeof e);
			else {
				const char *v = getenv("LC_ALL");
				if (!v || !*v)
					v = getenv("LC_MESSAGES");
				if (!v || !*v)
					v = getenv("LANG");
				norm(v, e, sizeof e);
			}
		}
	}
	snprintf(lang, sizeof lang, "%s", e);
}

static void init(const char *want)
{
	forced = want != NULL;
	cat_free(&cats[0]);
	cat_free(&cats[1]);
	inited = 1;
	fl_conf_ensure();
	pick_lang(want);
	rule = R_GERMANIC;
	nforms = 2;
	if (!strcmp(lang, "fr") || !strcmp(lang, "pt_BR"))
		rule = R_FRENCH;
	else if (!strcmp(lang, "pl") || !strcmp(lang, "cs")) {
		rule = strcmp(lang, "cs") ? R_SLAVIC3 : R_CZECH; /* Polish: 22 souborY; Czech: 22 souborŮ */
		nforms = 3;
	}
	if (!lang[0])
		return;
	const char *dir = getenv("FL_LOCALE_DIR");
	if (!dir || !*dir)
		dir = "/usr/share/locale-fl";
	cat_load(&cats[0], dir, lang, program_invocation_short_name);
	if (!cats[0].blob) { /* flgreet-ui reads flgreet.cat */
		char nm[64];
		snprintf(nm, sizeof nm, "%s", program_invocation_short_name);
		char *d = strchr(nm, '-');
		if (d) {
			*d = 0;
			cat_load(&cats[0], dir, lang, nm);
		}
	}
	cat_load(&cats[1], dir, lang, "flui");
}

static const struct ent *find(const char *id)
{
	struct ent k = {id, NULL, 0};
	for (int i = 0; i < 2; i++) {
		if (!cats[i].n)
			continue;
		struct ent *r = bsearch(&k, cats[i].e, (size_t)cats[i].n, sizeof *r, cmp_ent);
		if (r)
			return r;
	}
	return NULL;
}

const char *fl_tr(const char *msgid)
{
	if (!msgid || !*msgid)
		return msgid;
	if (!inited)
		init(NULL);
	if (!lang[0])
		return msgid;
	const struct ent *e = find(msgid);
	return e ? e->str : msgid;
}

/* a string that needs a context to be told apart ("Install" the step, "Install" the button): the key is CONTEXT, byte 4, TEXT */
const char *fl_trc(const char *ctx, const char *msgid)
{
	if (!msgid || !*msgid)
		return msgid;
	if (!inited)
		init(NULL);
	char key[300];
	if (!lang[0] || snprintf(key, sizeof key, "%s\x04%s", ctx, msgid) >= (int)sizeof key)
		return msgid;
	const struct ent *e = find(key);
	return e ? e->str : msgid;
}

const char *fl_trn(const char *singular, const char *plural, unsigned long n)
{
	if (!inited)
		init(NULL);
	int idx;
	if (rule == R_FRENCH)
		idx = n > 1;
	else if (rule == R_SLAVIC3)
		idx = n == 1 ? 0 : (n % 10 >= 2 && n % 10 <= 4 && (n % 100 < 12 || n % 100 > 14)) ? 1 : 2;
	else if (rule == R_CZECH)
		idx = n == 1 ? 0 : n >= 2 && n <= 4 ? 1 : 2;
	else
		idx = n != 1;
	const struct ent *e = lang[0] ? find(singular) : NULL;
	if (!e)
		return n == 1 ? singular : plural; /* English */
	const char *s = e->str;
	for (int i = 0; i < idx && i + 1 < e->nf; i++)
		s += strlen(s) + 1;
	return s;
}

const char *fl_lang(void)
{
	if (!inited)
		init(NULL);
	return lang;
}

void fl_lang_set(const char *code)
{
	init(code ? code : NULL);
}

void fl_lang_reload(void)
{
	init(NULL);
}

/* desktop.conf was read again: follow a changed language= (unless a program chose its language itself) */
void fl_lang_conf_changed(void)
{
	if (!inited || forced)
		return;
	char old[16];
	snprintf(old, sizeof old, "%s", lang);
	pick_lang(NULL);
	if (strcmp(old, lang))
		init(NULL);
}

/* Day and month names in the desktop language (strftime's own come from LANG, which the desktop language
 * does not set). The tables are English; each name has its own context because "May" is both a full and a
 * short month name. */
static const char *const wday_long[7] = {NC_("weekday", "Sunday"), NC_("weekday", "Monday"),
	NC_("weekday", "Tuesday"), NC_("weekday", "Wednesday"), NC_("weekday", "Thursday"),
	NC_("weekday", "Friday"), NC_("weekday", "Saturday")};
static const char *const wday_short[7] = {NC_("weekday short", "Sun"), NC_("weekday short", "Mon"),
	NC_("weekday short", "Tue"), NC_("weekday short", "Wed"), NC_("weekday short", "Thu"),
	NC_("weekday short", "Fri"), NC_("weekday short", "Sat")};
static const char *const mon_long[12] = {NC_("month", "January"), NC_("month", "February"),
	NC_("month", "March"), NC_("month", "April"), NC_("month", "May"), NC_("month", "June"),
	NC_("month", "July"), NC_("month", "August"), NC_("month", "September"), NC_("month", "October"),
	NC_("month", "November"), NC_("month", "December")};
static const char *const mon_short[12] = {NC_("month short", "Jan"), NC_("month short", "Feb"),
	NC_("month short", "Mar"), NC_("month short", "Apr"), NC_("month short", "May"),
	NC_("month short", "Jun"), NC_("month short", "Jul"), NC_("month short", "Aug"),
	NC_("month short", "Sep"), NC_("month short", "Oct"), NC_("month short", "Nov"),
	NC_("month short", "Dec")};

/* strftime with %a %A %b %B taken from the catalog; everything else goes to strftime. The format itself is
 * usually translated too (the caller passes _C("date format", "%A %-d %B")), so German can say
 * "%A, %-d. %B". */
size_t fl_strftime(char *out, size_t cap, const char *fmt, const struct tm *tm)
{
	char f[256];
	size_t o = 0;
	for (const char *p = fmt; *p && o + 1 < sizeof f; p++) {
		const char *name = NULL;
		if (p[0] == '%' && p[1]) {
			int wd = tm->tm_wday >= 0 && tm->tm_wday < 7, mo = tm->tm_mon >= 0 && tm->tm_mon < 12;
			switch (p[1]) {
			case 'a': name = wd ? fl_trc("weekday short", wday_short[tm->tm_wday]) : NULL; break;
			case 'A': name = wd ? fl_trc("weekday", wday_long[tm->tm_wday]) : NULL; break;
			case 'b': case 'h': name = mo ? fl_trc("month short", mon_short[tm->tm_mon]) : NULL; break;
			case 'B': name = mo ? fl_trc("month", mon_long[tm->tm_mon]) : NULL; break;
			}
			if (!name) { /* any other conversion: copy "%x" (and "%%") through to strftime */
				f[o++] = *p++;
				if (o + 1 < sizeof f)
					f[o++] = *p;
				continue;
			}
			p++;
			for (; *name && o + 2 < sizeof f; name++) { /* a literal name: double any % in it */
				if (*name == '%')
					f[o++] = '%';
				f[o++] = *name;
			}
			continue;
		}
		f[o++] = *p;
	}
	f[o] = 0;
	if (!cap)
		return 0;
	size_t n = strftime(out, cap, f, tm);
	if (!n)
		out[0] = 0;
	return n;
}

/* A language with a translation installed: its catalog folder holds at least one .cat. US English (the source) always
 * is; "de_DE.UTF-8" and "de" are the same. The language pickers list only these, so nobody picks a language and then
 * sees English everywhere. */
int fl_lang_available(const char *code)
{
	char c[16];
	norm(code, c, sizeof c);
	if (!c[0])
		return 1;
	const char *dir = getenv("FL_LOCALE_DIR");
	if (!dir || !*dir)
		dir = "/usr/share/locale-fl";
	char p[600];
	snprintf(p, sizeof p, "%s/%s", dir, c);
	DIR *d = opendir(p);
	if (!d)
		return 0;
	int found = 0;
	for (struct dirent *e; !found && (e = readdir(d));) {
		size_t l = strlen(e->d_name);
		found = l > 4 && !strcmp(e->d_name + l - 4, ".cat");
	}
	closedir(d);
	return found;
}
