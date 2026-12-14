"""Shared code of build/i18n-extract.py, i18n-check.py and i18n-compile.py: the .po subset and the printf checks.

The .po files are plain gettext syntax, restricted so that a person or an agent cannot get it wrong:
  #. a note for the translator          (from a /* TR: ... */ comment in the C code)
  #: src/flsettings/pages.c:322         (where the English is used)
  msgid "Brightness"
  msgstr "Helligkeit"
  msgid "%d file"                        a plural entry (fl_trn)
  msgid_plural "%d files"
  msgstr[0] "%d Datei"
  msgstr[1] "%d Dateien"
One line per string, no wrapping, no msgctxt, no fuzzy flags. An empty msgstr means "not translated yet".
"""
import os
import re

LANGS = ["en_GB", "de", "fr", "es", "it", "pt_BR", "nl", "pl", "cs", "sv", "tr"]
# number of plural forms per language (src/flui/i18n.c has the rules)
NFORMS = {"pl": 3, "cs": 3}
ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
PO = os.environ.get("FL_PO_DIR") or os.path.join(ROOT, "po")  # FL_PO_DIR: another catalog tree (the suite breaks a copy on purpose)

# No space flag: "80 % it is" in a sentence is text, and no FreeLFS string uses "% d".
SPEC = re.compile(r"%(?:\d+\$)?[-+#0']*(?:\d+|\*)?(?:\.(?:\d+|\*))?(?:hh|h|ll|l|z|j|t|L)?[diouxXeEfFgGaAcspn%]")


def specs(s):
    """the printf conversions of s, in order, without %%"""
    return [m for m in SPEC.findall(s) if m != "%%"]


def norm_spec(m):
    return re.sub(r"^%\d+\$", "%", m)


def esc(s):
    return s.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n").replace("\t", "\\t")


def unesc(s):
    out, i = [], 0
    while i < len(s):
        c = s[i]
        if c == "\\" and i + 1 < len(s):
            i += 1
            c = s[i]
            out.append({"n": "\n", "t": "\t", "\\": "\\", '"': '"'}.get(c, "\\" + c))
        else:
            out.append(c)
        i += 1
    return "".join(out)


class Entry:
    def __init__(self, msgid, plural=None, ctx=None):
        self.msgid, self.plural, self.ctx = msgid, plural, ctx
        self.msgstr = [""] * (2 if plural is not None else 1)
        self.notes, self.refs = [], []
        self.line = 0


def parse_po(path):
    """-> (entries in file order, errors). Entries: Entry list."""
    ents, errs = [], []
    cur, field, notes, refs, ctx = None, None, [], [], None
    with open(path, encoding="utf-8") as f:
        lines = f.read().split("\n")
    for n, ln in enumerate(lines, 1):
        s = ln.strip()
        if not s:
            continue
        if s.startswith("#."):
            notes.append(s[2:].strip())
            continue
        if s.startswith("#:"):
            refs.append(s[2:].strip())
            continue
        if s.startswith("#~"):
            continue  # obsolete, kept for the translator's eyes
        if s.startswith("#"):
            continue
        m = re.match(r'^(msgctxt|msgid_plural|msgid|msgstr(?:\[(\d)\])?)\s+"(.*)"$', s)
        if m:
            kw, idx, val = m.group(1), m.group(2), unesc(m.group(3))
            if kw == "msgctxt":
                ctx = val
                field = ("ctx",)
            elif kw == "msgid":
                cur = Entry(val, None, ctx)
                ctx = None
                cur.notes, cur.refs, cur.line = notes, refs, n
                notes, refs = [], []
                ents.append(cur)
                field = ("id",)
            elif kw == "msgid_plural":
                if cur is None:
                    errs.append("%s:%d: msgid_plural without msgid" % (path, n))
                    continue
                cur.plural = val
                cur.msgstr = [""] * 2
                field = ("pl",)
            else:
                if cur is None:
                    errs.append("%s:%d: msgstr without msgid" % (path, n))
                    continue
                i = int(idx) if idx is not None else 0
                while len(cur.msgstr) <= i:
                    cur.msgstr.append("")
                cur.msgstr[i] = val
                field = ("str", i)
            continue
        m = re.match(r'^"(.*)"$', s)
        if m and cur is not None and field:  # a continuation line
            val = unesc(m.group(1))
            if field[0] == "ctx":
                ctx += val
            elif field[0] == "id":
                cur.msgid += val
            elif field[0] == "pl":
                cur.plural += val
            else:
                cur.msgstr[field[1]] += val
            continue
        errs.append("%s:%d: cannot read this line: %s" % (path, n, s[:60]))
    return ents, errs


def write_po(path, ents, header):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    out = [header.rstrip("\n"), ""]
    for e in ents:
        for nt in e.notes:
            out.append("#. " + nt)
        for r in e.refs:
            out.append("#: " + r)
        if e.ctx:
            out.append('msgctxt "%s"' % esc(e.ctx))
        out.append('msgid "%s"' % esc(e.msgid))
        if e.plural is not None:
            out.append('msgid_plural "%s"' % esc(e.plural))
            for i, t in enumerate(e.msgstr):
                out.append('msgstr[%d] "%s"' % (i, esc(t)))
        else:
            out.append('msgstr "%s"' % esc(e.msgstr[0]))
        out.append("")
    tmp = path + ".tmp"
    with open(tmp, "w", encoding="utf-8") as f:
        f.write("\n".join(out))
    os.replace(tmp, path)


def apps():
    """the apps that have a template"""
    if not os.path.isdir(PO):
        return []
    return sorted(d for d in os.listdir(PO) if os.path.exists(os.path.join(PO, d, "template.pot")))


def check_entry(e, lang, errs, where):
    """printf conversions equal, plural forms count, no stray control bytes"""
    want = [norm_spec(x) for x in specs(e.msgid)]
    want2 = [norm_spec(x) for x in specs(e.plural)] if e.plural is not None else None
    nf = NFORMS.get(lang, 2)
    if e.plural is not None and any(t for t in e.msgstr) and len(e.msgstr) != nf:
        errs.append("%s: %d plural forms, %s needs %d: %r" % (where, len(e.msgstr), lang, nf, e.msgid))
    for i, t in enumerate(e.msgstr):
        if not t:
            continue
        if "\x02" in t or "\x00" in t:
            errs.append("%s: control byte in the translation of %r" % (where, e.msgid))
        got = specs(t)
        pos = [m for m in got if re.match(r"^%\d+\$", m)]
        gn = [norm_spec(x) for x in got]
        ok = False
        for w in ([want] + ([want2] if want2 is not None else [])):
            if pos:
                ok = ok or sorted(gn) == sorted(w)
            else:
                ok = ok or gn == w
        if not ok:
            errs.append("%s: placeholders differ in the translation of %r (wanted %s, got %s)" %
                        (where, e.msgid, " ".join(want) or "none", " ".join(got) or "none"))
        # a newline at the start or the end must be kept (a layout depends on it)
        if (t[:1] == "\n") != (e.msgid[:1] == "\n") or (t[-1:] == "\n") != (e.msgid[-1:] == "\n"):
            errs.append("%s: leading/trailing newline differs in the translation of %r" % (where, e.msgid))
