#!/usr/bin/env python3
"""po/<app>/<lang>.po -> OUTDIR/<lang>/<app>.cat (the format src/flui/i18n.c reads).

  python3 -I build/i18n-compile.py OUTDIR [PODIR] [--app NAME]

Only translated entries whose text differs from the English are written. Sorted by key, one per line:
key TAB text NEWLINE, with \\\\ \\n \\t escaped; the forms of a plural joined by the byte 0x02.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import i18nlib as L  # noqa: E402


def enc(s):
    return s.replace("\\", "\\\\").replace("\n", "\\n").replace("\t", "\\t")


def main(argv):
    only = None
    if "--app" in argv:  # one app's catalogs only (a recipe packs its own)
        i = argv.index("--app")
        only = argv[i + 1]
        argv = argv[:i] + argv[i + 2:]
    out = argv[0]
    po = argv[1] if len(argv) > 1 else L.PO
    n = 0
    for app in sorted(os.listdir(po)):
        d = os.path.join(po, app)
        if not os.path.isdir(d) or (only and app != only):
            continue
        for fn in sorted(os.listdir(d)):
            if not fn.endswith(".po"):
                continue
            lang = fn[:-3]
            ents, errs = L.parse_po(os.path.join(d, fn))
            if errs:
                print("\n".join(errs), file=sys.stderr)
                return 1
            rows = []
            for e in ents:
                forms = [t for t in e.msgstr]
                if not any(forms):
                    continue
                if e.plural is None and forms[0] == e.msgid:
                    continue
                forms = [t or forms[0] for t in forms]
                rows.append(((enc(e.ctx) + "\x04" if e.ctx else "").encode("utf-8") + enc(e.msgid).encode("utf-8"), "\x02".join(enc(t) for t in forms).encode("utf-8")))
            if not rows:
                continue
            rows.sort()
            dst = os.path.join(out, lang)
            os.makedirs(dst, exist_ok=True)
            with open(os.path.join(dst, app + ".cat"), "wb") as f:
                for k, v in rows:
                    f.write(k + b"\t" + v + b"\n")
            n += 1
    print("compiled %d catalogs into %s" % (n, out))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
