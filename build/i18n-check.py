#!/usr/bin/env python3
"""Validate the translation catalogs in po/.

  python3 -I build/i18n-check.py                 every app, every language: errors and the untranslated counts
  python3 -I build/i18n-check.py de              one language
  python3 -I build/i18n-check.py de --full       same, and exit 1 unless that language is 100% translated
  python3 -I build/i18n-check.py --list de       print the untranslated strings of a language (file:line, English)

Errors (exit 1): a msgstr whose printf placeholders differ from the English (count, kind, order), a wrong
number of plural forms, a duplicate msgid, a line that cannot be read, a string in a .po that the template
does not have. Untranslated strings are only counted (en_GB is meant to hold only the differing wording:
it is never counted).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import i18nlib as L  # noqa: E402


def main(argv):
    full = "--full" in argv
    lst = "--list" in argv
    want = [a for a in argv if not a.startswith("--")]
    langs = want or L.LANGS
    errs = []
    apps = L.apps()
    if not apps:
        print("no templates under po/ (run build/i18n-extract.py)")
        return 1
    table = {}
    for app in apps:
        tpl, e0 = L.parse_po(os.path.join(L.PO, app, "template.pot"))
        errs += e0
        keys = {(e.ctx, e.msgid, e.plural) for e in tpl}
        for lang in langs:
            path = os.path.join(L.PO, app, lang + ".po")
            if not os.path.exists(path):
                table[(app, lang)] = (len(tpl), 0, False)
                continue
            ents, e1 = L.parse_po(path)
            errs += e1
            seen, done = set(), 0
            for e in ents:
                k = (e.ctx, e.msgid, e.plural)
                where = "%s:%d" % (os.path.relpath(path, L.ROOT), e.line)
                if k in seen:
                    errs.append("%s: duplicate msgid %r" % (where, e.msgid))
                seen.add(k)
                if k not in keys:
                    errs.append("%s: %r is not in the template (run build/i18n-extract.py)" % (where, e.msgid))
                L.check_entry(e, lang, errs, where)
                if all(e.msgstr):
                    done += 1
                elif lst and lang != "en_GB":
                    print("%s  %s  %r" % (where, app, e.msgid))
            for k in keys - seen:
                if lang != "en_GB":
                    errs.append("%s: missing %r (run build/i18n-extract.py)" % (os.path.relpath(path, L.ROOT), k[1]))
            table[(app, lang)] = (len(tpl), done, True)
    print("%-10s" % "app" + "".join("%9s" % l for l in langs))
    for app in apps:
        row = "%-10s" % app
        for lang in langs:
            n, d, ex = table[(app, lang)]
            row += "%9s" % (("%d/%d" % (d, n)) if ex else "-")
        print(row)
    short = 0
    for lang in langs:
        tot = sum(table[(a, lang)][0] for a in apps)
        dn = sum(table[(a, lang)][1] for a in apps)
        print("%-8s %d of %d translated (%d untranslated)%s" % (lang, dn, tot, tot - dn, "  [only differing wording: not counted]" if lang == "en_GB" else ""))
        if lang != "en_GB" and dn < tot:
            short += 1
    for e in errs:
        print("ERROR", e)
    print("%d error(s)" % len(errs))
    if errs:
        return 1
    if full and short:
        print("not 100%% translated")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
