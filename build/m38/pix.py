#!/usr/bin/env python3
"""m38 pixel checks on the screendumps of the German VM run. usage: pix.py OUTDIR. Settings corner SX SY = 250 58, installer corner M38_WX/WY (100 18).
Prints ok/FAIL lines, exit 1 on any FAIL."""
import os, re, sys

out = sys.argv[1]
WX, WY = int(os.environ.get("M38_WX", "100")), int(os.environ.get("M38_WY", "18"))
SX, SY = 250, 58
fails = 0
ACCENT = (0x3f, 0x9b, 0x63)


def load(name):
    try:
        data = open(os.path.join(out, name + ".ppm"), "rb").read()
    except OSError:
        return None
    m = re.match(rb"P6\s+(\d+)\s+(\d+)\s+255\s", data)
    return int(m.group(1)), int(m.group(2)), data[m.end():]


def count(img, box, test):
    w, h, d = img
    x1, y1, x2, y2 = box
    n = 0
    for y in range(max(0, y1), min(y2, h)):
        row = d[(y * w + max(0, x1)) * 3:(y * w + min(x2, w)) * 3]
        for i in range(0, len(row) - 2, 3):
            if test(row[i], row[i + 1], row[i + 2]):
                n += 1
    return n


def diff(a, b, box):
    w, h, da = a
    db = b[2]
    x1, y1, x2, y2 = box
    n = 0
    for y in range(y1, min(y2, h)):
        ra, rb = da[(y * w + x1) * 3:(y * w + x2) * 3], db[(y * w + x1) * 3:(y * w + x2) * 3]
        if ra != rb:
            n += sum(1 for i in range(0, len(ra), 3) if ra[i:i + 3] != rb[i:i + 3])
    return n


def check(c, m):
    global fails
    print(("ok   " if c else "FAIL ") + m)
    if not c:
        fails += 1


def need(n):
    i = load(n)
    check(i is not None, "screendump %s exists" % n)
    return i


accent = lambda r, g, b: abs(r - ACCENT[0]) < 30 and abs(g - ACCENT[1]) < 30 and abs(b - ACCENT[2]) < 30 and g > r + 40
text = lambda r, g, b: r > 150 and g > 150 and b > 150
SET = (SX, SY, SX + 780, SY + 640)

o = need("b1-language-open")
if o:
    # the language grid: 12 tiles, the current one (English US) lit
    check(count(o, (SX + 190, SY + 140, SX + 760, SY + 400), accent) > 80, "language list open: the current language is marked (accent)")
d = need("b2-settings-de")
e = need("a1-settings-en")
if d and e:
    check(diff(e, d, SET) > 4000, "Settings General differs between English and German (%d pixels)" % diff(e, d, SET))
    # nothing runs into the window's right edge (a cut string)
    check(count(d, (SX + 770, SY + 40, SX + 780, SY + 630), text) == 0, "Settings German: no text at the right edge")
for n in ("c3-energie", "c4-maus", "c5-arbeitsflaechen"):
    i = need(n)
    if i:
        check(count(i, (SX + 770, SY + 40, SX + 780, SY + 630), text) == 0, "%s: no text at the right edge" % n)
        check(diff(i, e, (SX + 168, SY + 40, SX + 780, SY + 630)) > 4000, "%s: the page is drawn (differs from the General page)" % n)
m = need("c1-menu-de")
if m:
    check(count(m, (0, 700, 500, 760), text) > 150, "start menu German: the footer buttons are there")
f1, f2 = load("d1-files-de"), load("d2-files-en")
if f1 and f2:
    check(diff(f1, f2, (0, 40, 1280, 740)) > 1500, "Files German differs from English (%d)" % diff(f1, f2, (0, 40, 1280, 740)))
l1, l2 = load("e2-lock-de"), load("e3-lock-en")
if l1 and l2:
    check(diff(l1, l2, (0, 0, 1280, 800)) > 500, "lock screen German differs from English (%d)" % diff(l1, l2, (0, 0, 1280, 800)))
i0, i4 = need("i0-language-de"), need("i4-language-en")
if i0 and i4:
    check(diff(i0, i4, (WX, WY, WX + 1080, WY + 720)) > 8000, "installer language step German differs from English (%d)" % diff(i0, i4, (WX, WY, WX + 1080, WY + 720)))
    # the Deutsch tile (3rd of the first row) is lit, the English one is not
    check(count(i0, (WX + 780, WY + 130, WX + 1040, WY + 195), lambda r, g, b: abs(r - 0x2f) < 12 and abs(g - 0x4a) < 12 and abs(b - 0x3b) < 12) > 3000, "installer: Deutsch is the chosen language on a German desktop")
c = need("i3-check-de")
if c:
    check(count(c, (WX + 245, WY + 120, WX + 265, WY + 440), lambda r, g, b: g > 120 and r < 100) > 100, "installer check step: the rows are drawn (green squares)")
print("%d failure(s)" % fails)
sys.exit(1 if fails else 0)
