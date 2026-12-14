# Translating FreeLFS

The desktop speaks the language in `language=` of `desktop.conf` (Settings > General > Language; the installer sets it).
The English text of a string is its key: a missing catalog or a missing entry shows the English, never an error.
en_US is the source. The twelve languages are en_US, en_GB, de, fr, es, it, pt_BR, nl, pl, cs, sv, tr.
All twelve are filled in. German was written and checked by hand; French, Spanish, Italian, Portuguese (Brazil), Dutch, Polish,
Czech, Swedish and Turkish were first drafted by an AI model and need a native speaker's review: corrections are very welcome.
The installer and Settings list only the languages that have a catalog installed (`fl_lang_available()` in libflui).

## How it works

- `src/flui/i18n.c` (in libflui): `_("text")` returns the translation or the text; `N_("text")` only marks a string in a static
  table (translate it where it is shown with `fl_tr(x)`); `fl_trn("%d file", "%d files", n)` picks the plural form;
  `_C("ctx", "text")` / `NC_` tell the same English text apart ("Install" the step, "Install" the button).
- A program loads `/usr/share/locale-fl/LANG/PROGRAM.cat` and `LANG/flui.cat` (the texts inside the toolkit) when it first needs a
  string. `flgreet-ui` reads `flgreet.cat`. The catalog is one plain-text file read into one block: 16 bytes of index per
  entry, no allocation per string. Measured (host render of Settings, peak RSS, 3 runs each): English 13.1 to 13.2 MB, German 13.2 MB, i.e. no change beyond noise; the German catalog is 23 KB on disk (+ about 6 KB of index in RAM).
- Language choice: `$FL_LANG`, then `language=`, then `/etc/freelfs/language`, then `LC_ALL`/`LC_MESSAGES`/`LANG`.
  A change of `language=` while a program runs is picked up when it re-reads `desktop.conf`.
- The installer helper (`flinstall-helper`, a separate root program) has a tiny copy of the lookup and reads `flinstall.cat`;
  its log and the bug-report text stay English.
- Not translated on purpose: log lines for bug reports, config keys, command names, file paths, the console (text mode) screens.

## Files

| What | Where |
| --- | --- |
| Template per program | `po/PROGRAM/template.pot` (made by `build/i18n-extract.py`, do not edit) |
| A language | `po/PROGRAM/LANG.po` |
| Compiled catalog (not in git) | `/usr/share/locale-fl/LANG/PROGRAM.cat`, made by `build/i18n-compile.py` in each recipe's `package()` |
| `.desktop` names | `Name[de]=`, `GenericName[de]=`, `Comment[de]=` in `src/*/*.desktop` (the start menu and its search read them; search also matches the English name) |

Programs: flui (shared), flpanel, flsettings, flfiles, flinstall, flgreet, fllock, flwelcome, flstore, flcrash, flhw.
Not yet marked: flterm, fledit, flgm, fltheme, flview, flmusic, flvideo, flpdf, flarchive, snappel, freebws, flpackages.

## Add a language (for example French)

1. `python3 -I build/i18n-extract.py --init fr` creates `po/PROGRAM/fr.po` for every program (empty `msgstr ""`).
2. Fill them in. One entry looks like this:

   ```
   #: src/flsettings/pages.c:322
   #. a note for the translator (when the English is ambiguous)
   msgid "Brightness"
   msgstr "Luminosité"
   ```

   Plurals: `msgstr[0]` is the singular, `msgstr[1]` the plural; Polish and Czech have three (`msgstr[0..2]`: 1, 2-4, 5+;
   Polish also uses [1] for 22-24, 32-34 ..., Czech does not).
   Keep every `%d`, `%s`, `%lu`, `%%` exactly and in the same order, keep a leading or trailing space or newline,
   keep the text short (a button has about the width of the English word plus 50%; German is the guide: if it fits German it fits most).
   Do not translate commands, file names or the word FreeLFS. Neutral, polite UI style (infinitive on buttons).
3. `python3 -I build/i18n-check.py fr` must say `0 error(s)`; it lists what is still untranslated per program.
   `python3 -I build/i18n-check.py fr --list` prints the missing strings, `--full` makes 100% the pass condition.
4. Rebuild the programs' packages (the recipes compile the catalogs). Look at the result: Settings, the start menu, Files and the
   installer in that language; `FL_LANG=fr` (and `FL_LOCALE_DIR=DIR` for uncompiled catalogs from
   `python3 -I build/i18n-compile.py DIR`) starts one program in it. `FLUI_CUT_LOG=FILE` writes every string that did not fit.
5. For the `.desktop` files add `Name[fr]=` and `Comment[fr]=` lines.

en_GB only holds the entries whose wording differs ("colour"); an empty `msgstr` there means "same as English".

## After changing the code

`python3 -I build/i18n-extract.py` updates every template and merges the new strings into the existing `LANG.po` (translations are kept,
removed strings become `#~` comments). `--check` only reports whether templates are current. Add `_()` around a new visible string;
put it in the same commit as the code. Tests: `build/m38-all.sh`.
