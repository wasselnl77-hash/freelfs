/* m37 host test of the keyboard list in libflui (src/flui/kbd.c): the xkb rules file is read, every layout and variant is there, the
 * names are the ones keyboard.conf and flcomp use, and keyboard.conf round-trips with LAYOUT, VARIANT and OPTIONS. */
#include <flui.h>
#include <stdio.h>
#include <stdlib.h>
#include <strings.h>
#include <string.h>
#include <unistd.h>

static int fails;
#define CHECK(c, what) do { int ok_ = !!(c); printf("%s %s\n", ok_ ? "ok  " : "FAIL", what); if (!ok_) fails++; } while (0)

int main(void)
{
	int n = fl_xkb_count();
	CHECK(n >= 150, "the list has at least 150 layouts and variants");
	int fr = fl_xkb_find("fr", ""), az = fl_xkb_find("fr", "azerty"), gb = fl_xkb_find("gb", ""), uk = fl_xkb_find("uk", "");
	CHECK(fr >= 0 && az >= 0 && fr != az, "fr and fr:azerty are both there");
	CHECK(gb >= 0 && gb == uk, "uk (the old name) is gb");
	CHECK(fl_xkb_find("de", "nodeadkeys") >= 0 && fl_xkb_find("us", "intl") >= 0 && fl_xkb_find("us", "dvorak") >= 0, "de:nodeadkeys, us:intl, us:dvorak");
	CHECK(fl_xkb_find("xx", "") < 0, "an unknown layout is not found");
	CHECK(az >= 0 && !strcmp(fl_xkb_get(az)->desc, "French (AZERTY)"), "the description of fr:azerty is French (AZERTY)");
	char nm[40];
	fl_xkb_name(az, nm, sizeof nm);
	CHECK(!strcmp(nm, "fr:azerty"), "the name for flcomp is fr:azerty");
	fl_xkb_name(fr, nm, sizeof nm);
	CHECK(!strcmp(nm, "fr"), "the name of plain French is fr");
	int sorted = 1;
	for (int i = 1; i < n; i++)
		if (strcasecmp(fl_xkb_get(i - 1)->desc, fl_xkb_get(i)->desc) > 0)
			sorted = 0;
	CHECK(sorted, "the list is sorted by name");
	char path[] = "/tmp/m37-kbd-XXXXXX";
	int fd = mkstemp(path);
	close(fd);
	setenv("FL_KEYBOARD_CONF", path, 1);
	FILE *f = fopen(path, "w");
	fputs("LAYOUT=de\nOPTIONS=ctrl:nocaps\n", f);
	fclose(f);
	CHECK(fl_xkb_conf_read() == fl_xkb_find("de", ""), "an old keyboard.conf (LAYOUT=de) is read");
	CHECK(fl_xkb_conf_write("fr", "azerty") == 0, "keyboard.conf is written");
	CHECK(fl_xkb_conf_read() == az, "LAYOUT=fr + VARIANT=azerty reads back as fr:azerty");
	char b[300] = "";
	f = fopen(path, "r");
	size_t k = fread(b, 1, sizeof b - 1, f);
	b[k] = 0;
	fclose(f);
	CHECK(strstr(b, "LAYOUT=fr\n") && strstr(b, "VARIANT=azerty\n") && strstr(b, "OPTIONS=ctrl:nocaps\n"), "the file has LAYOUT, VARIANT and the old OPTIONS");
	CHECK(fl_xkb_conf_write("us", NULL) == 0 && fl_xkb_conf_read() == fl_xkb_find("us", ""), "a plain layout drops the variant");
	f = fopen(path, "w");
	fputs("LAYOUT=uk\n", f);
	fclose(f);
	CHECK(fl_xkb_conf_read() == gb, "LAYOUT=uk (written by the old four-tile version) is gb");
	unlink(path);
	/* the old API still works: Settings of older systems, the panel */
	CHECK(fl_kbd_find("fr") == 3, "the old four layouts are still there (fl_kbd_find)");
	printf(fails ? "%d FAILED\n" : "all passed\n", fails);
	return fails != 0;
}
