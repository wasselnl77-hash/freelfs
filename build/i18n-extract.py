#!/usr/bin/env python3
"""Find every _("...") / N_("...") / fl_trn("...", "...", n) in src/<app>/ and write po/<app>/template.pot.

  python3 -I build/i18n-extract.py            update every template.pot, and merge the new strings into the
                                              existing po/<app>/<lang>.po (translations are kept, strings
                                              that are gone move to the end as #~ comments)
  python3 -I build/i18n-extract.py --init de  create po/<app>/de.po for every app (empty msgstr) when missing
  python3 -I build/i18n-extract.py --check    only report whether the templates are current (exit 1 if not)

A translator note for an ambiguous English text: a comment  /* TR: "Sleep" is the verb, a button */  on the
line of the string or on the line before it ends up as "#. ..." above the entry.
"""
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import i18nlib as L  # noqa: E402

SRC = os.path.join(L.ROOT, "src")
# an app's catalog also holds the strings of files it compiles from another directory
EXTRA = {"flinstall": ["flsettings/wifi.c", "flsettings/wifi.h"], "flsetup": []}
LIT = r'(?:"(?:[^"\\\n]|\\.)*"\s*)+'
RX = re.compile(r'(?<![A-Za-z0-9_])(_C|NC_)\s*\(\s*(' + LIT + r'),\s*(' + LIT + r')\)|(?<![A-Za-z0-9_])(_|N_)\s*\(\s*(' + LIT + r')\)|(?<![A-Za-z0-9_])fl_trn\s*\(\s*(' + LIT + r'),\s*(' + LIT + r'),')
RXC = re.compile(r'/\*\s*TR:\s*(.*?)\s*\*/')


def cdecode(lit):
    """the value of one or more adjacent C string literals"""
    out = b""
    for m in re.finditer(r'"((?:[^"\\\n]|\\.)*)"', lit):
        s = m.group(1)
        i = 0
        while i < len(s):
            c = s[i]
            if c != "\\":
                out += c.encode("utf-8")
                i += 1
                continue
            i += 1
            c = s[i]
            if c in "01234567":
                j = i
                while j < len(s) and j < i + 3 and s[j] in "01234567":
                    j += 1
                out += bytes([int(s[i:j], 8)])
                i = j
            elif c == "x":
                j = i + 1
                while j < len(s) and s[j] in "0123456789abcdefABCDEF":
                    j += 1
                out += bytes([int(s[i + 1:j], 16) & 255])
                i = j
            else:
                out += {"n": b"\n", "t": b"\t", "r": b"\r", "\\": b"\\", '"': b'"', "'": b"'", "a": b"\a", "e": b"\x1b"}.get(c, c.encode())
                i += 1
    return out.decode("utf-8", "replace")


def blank_comments(t):
    """comments replaced by spaces (newlines kept, so line numbers stay); string literals are skipped over"""
    out, i, n = [], 0, len(t)
    while i < n:
        c = t[i]
        if c == '"' or c == "'":
            j = i + 1
            while j < n and t[j] != c and t[j] != "\n":
                j += 2 if t[j] == "\\" else 1
            out.append(t[i:j + 1])
            i = j + 1
        elif t.startswith("/*", i):
            j = t.find("*/", i + 2)
            j = n if j < 0 else j + 2
            out.append(re.sub(r"[^\n]", " ", t[i:j]))
            i = j
        elif t.startswith("//", i):
            j = t.find("\n", i)
            j = n if j < 0 else j
            out.append(" " * (j - i))
            i = j
        else:
            out.append(c)
            i += 1
    return "".join(out)


def files_of(app):
    d = os.path.join(SRC, app)
    fs = []
    for root, _, names in os.walk(d):
        if "/tests" in root or "/test" in root:
            continue
        for n in names:
            if n.endswith((".c", ".h")) and not n.endswith("-protocol.c") and "protocol" not in n:
                fs.append(os.path.join(root, n))
    for x in EXTRA.get(app, []):
        fs.append(os.path.join(SRC, x))
    return sorted(set(fs))


def scan(app):
    found = {}  # (msgid, plural) -> Entry
    for fn in files_of(app):
        text = open(fn, encoding="utf-8", errors="replace").read()
        rel = os.path.relpath(fn, L.ROOT)
        lines = text.split("\n")
        text = blank_comments(text)  # an example in a comment is not a string of the program
        for m in RX.finditer(text):
            ln = text.count("\n", 0, m.start()) + 1
            ctx = None
            if m.group(1):
                ctx, key = cdecode(m.group(2)), (cdecode(m.group(3)), None)
            elif m.group(4):
                key = (cdecode(m.group(5)), None)
            else:
                key = (cdecode(m.group(6)), cdecode(m.group(7)))
            if not key[0]:
                continue
            e = found.get((ctx,) + key)
            if e is None:
                e = found[(ctx,) + key] = L.Entry(key[0], key[1], ctx)
            ref = "%s:%d" % (rel, ln)
            if len(e.refs) < 3 and ref not in e.refs:
                e.refs.append(ref)
            for l2 in (ln - 2, ln - 1):
                if 0 <= l2 < len(lines):
                    mc = RXC.search(lines[l2])
                    if mc and mc.group(1) not in e.notes and (l2 == ln - 1 or lines[l2].strip().startswith("/*")):
                        e.notes.append(mc.group(1))
    # a plural's singular must not also stand alone with different text: the lookup key is the singular
    ents = sorted(found.values(), key=lambda e: (e.refs[0].rsplit(":", 1)[0], int(e.refs[0].rsplit(":", 1)[1])))
    return ents


HEAD = '''# FreeLFS translation catalog: %s, %s
# Fill in every msgstr "" (empty means: not translated yet, the English shows).
# Keep the %%d / %%s / %%lu placeholders exactly, in the same order. Keep a leading or trailing newline.
# Do not translate: commands, file names, the word FreeLFS. Check with: python3 -I build/i18n-check.py %s
'''


def main(argv):
    init = None
    check = "--check" in argv
    if "--init" in argv:
        init = argv[argv.index("--init") + 1]
    stale = 0
    appnames = sorted(d for d in os.listdir(SRC) if os.path.isdir(os.path.join(SRC, d)))
    for app in appnames:
        ents = scan(app)
        if not ents:
            continue
        tpl = os.path.join(L.PO, app, "template.pot")
        if check:
            old = open(tpl, encoding="utf-8").read() if os.path.exists(tpl) else ""
            tmp = tpl + ".chk"
            L.write_po(tmp, ents, HEAD % (app, "template", app))
            new = open(tmp, encoding="utf-8").read()
            os.remove(tmp)
            if new != old:
                print("stale:", tpl)
                stale += 1
            continue
        L.write_po(tpl, ents, HEAD % (app, "template", app))
        print("%-10s %4d strings" % (app, len(ents)))
        langs = [l for l in L.LANGS if os.path.exists(os.path.join(L.PO, app, l + ".po"))]
        if init and init not in langs:
            langs.append(init)
        for lang in langs:
            path = os.path.join(L.PO, app, lang + ".po")
            have = {}
            if os.path.exists(path):
                old, errs = L.parse_po(path)
                for e in old:
                    have[(e.ctx, e.msgid, e.plural)] = e
            out = []
            for e in ents:
                n = L.Entry(e.msgid, e.plural, e.ctx)
                n.notes, n.refs = e.notes, e.refs
                o = have.get((e.ctx, e.msgid, e.plural))
                if o is not None:
                    n.msgstr = o.msgstr
                if n.plural is not None:
                    nf = L.NFORMS.get(lang, 2)
                    n.msgstr = (n.msgstr + [""] * nf)[:nf]
                out.append(n)
            L.write_po(path, out, HEAD % (app, lang, "po/%s/%s.po" % (app, lang)))
    return 1 if stale else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
