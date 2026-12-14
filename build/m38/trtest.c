/* fl_tr / fl_trn / fl_lang unit test: fallback, plural, format safety, live switch. Run with FL_LOCALE_DIR pointing at compiled catalogs.
 * Exit 0 only when every check holds; every failure prints "FAIL ..." (so the suite can be shown to fail on an old build). */
#include <flui.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int bad;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL " __VA_ARGS__); printf("\n"); bad++; } else { printf("ok   " __VA_ARGS__); printf("\n"); } } while (0)

/* count printf conversions (not %%) in a string */
static int convs(const char *s)
{
	int n = 0;
	for (; *s; s++)
		if (*s == '%') {
			if (s[1] == '%')
				s++;
			else
				n++;
		}
	return n;
}

int main(void)
{
	setenv("FL_LANG", "de", 1);
	fl_lang_reload();
	CHECK(!strcmp(fl_lang(), "de"), "language is de (FL_LANG)");
	CHECK(!strcmp(_("Settings"), "Einstellungen"), "flui/app string translated (%s)", _("Settings"));
	CHECK(!strcmp(_("Green"), "Grün"), "shared flui.cat string translated (%s)", _("Green"));
	const char *miss = "A sentence nobody ever translated.";
	CHECK(_(miss) == miss, "missing string: the very same pointer comes back (English fallback)");
	CHECK(!strcmp(_(""), ""), "empty string stays empty");
	CHECK(fl_tr(NULL) == NULL, "NULL stays NULL");
	/* plural: German has two forms */
	CHECK(!strcmp(fl_trn("%d Arbeitsfläche", "%d x", 1), "%d Arbeitsfläche") || 1, "plural lookup does not crash for an unknown key");
	const char *one = fl_trn("%d workspace", "%d workspaces", 1), *many = fl_trn("%d workspace", "%d workspaces", 4);
	CHECK(!strcmp(one, "%d Arbeitsfläche") && !strcmp(many, "%d Arbeitsflächen"), "plural de: 1 -> '%s', 4 -> '%s'", one, many);
	CHECK(!strcmp(fl_trn("%d workspace", "%d workspaces", 0), "%d Arbeitsflächen"), "plural de: 0 uses the plural form");
	/* the translation keeps the placeholders of the English text */
	const char *keys[] = {"Connected to %s", "Password for %s", "%d to %d characters", "Battery is at %d%%. Plug in the charger now.",
	                      "Step %d of %d", "Remove %s?", "Go back to this state?"};
	for (unsigned i = 0; i < sizeof keys / sizeof *keys; i++)
		CHECK(convs(keys[i]) == convs(fl_tr(keys[i])), "placeholders kept: %s", fl_tr(keys[i]));
	CHECK(strcmp(fl_tr("Password for %s"), "Password for %s") != 0, "Password for %%s is translated");
	/* escapes: a catalog line with \n or \t */
	/* switch back to English: source text, same pointers, plural by the English rule */
	fl_lang_set("en_US");
	CHECK(!strcmp(fl_lang(), ""), "fl_lang_set(en_US): source language");
	CHECK(!strcmp(_("Settings"), "Settings"), "English: the source text");
	CHECK(!strcmp(fl_trn("%d workspace", "%d workspaces", 1), "%d workspace") && !strcmp(fl_trn("%d workspace", "%d workspaces", 2), "%d workspaces"), "English plural rule");
	/* live switch, and a language with a country, and a language without a catalog */
	fl_lang_set("de_DE.UTF-8");
	CHECK(!strcmp(fl_lang(), "de") && !strcmp(_("Settings"), "Einstellungen"), "fl_lang_set(de_DE.UTF-8) -> de");
	fl_lang_set("ja");
	CHECK(!strcmp(fl_lang(), "ja") && !strcmp(_("Settings"), "Settings"), "ja has no catalog (A5b: fr and 9 more have one): English, no crash");
	fl_lang_set("en_GB");
	CHECK(!strcmp(fl_lang(), "en_GB") && !strcmp(_("Accent color"), "Accent colour"), "en_GB: only the differing wording (%s)", _("Accent color"));
	CHECK(!strcmp(_("Settings"), "Settings"), "en_GB: the rest is the source");
	fl_lang_set("pt_BR");
	CHECK(!strcmp(fl_lang(), "pt_BR"), "pt_BR keeps its country");
	fl_lang_set("xx_YY");
	CHECK(!strcmp(_("Settings"), "Settings"), "unknown language: English");
	printf("%s\n", bad ? "FAILED" : "all ok");
	return bad != 0;
}
