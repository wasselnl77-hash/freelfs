#!/usr/bin/env python3
"""m37 pixel checks on the screendumps of the VM runs (hw, install, installed, fail). Window position: WX WY given as env M37_WX / M37_WY
(default 100, 18). usage: pix.py OUTDIR [hw] [install] [installed] [fail]. Prints ok/FAIL lines, exit 1 on any FAIL."""
import os, re, sys

out = sys.argv[1]
only = sys.argv[2:]
WX, WY = int(os.environ.get("M37_WX", "100")), int(os.environ.get("M37_WY", "18"))
fails = 0
ACCENT = (0x3f, 0x9b, 0x63)


def load(name):
    for d in (out, os.path.join(out, "hw"), os.path.join(out, "install"), os.path.join(out, "installed"), os.path.join(out, "fail")):
        try:
            data = open(os.path.join(d, name + ".ppm"), "rb").read()
        except OSError:
            continue
        m = re.match(rb"P6\s+(\d+)\s+(\d+)\s+255\s", data)
        return int(m.group(1)), int(m.group(2)), data[m.end():]
    return None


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


red = lambda r, g, b: r > 200 and g < 130 and b < 130
amber = lambda r, g, b: r > 210 and 140 < g < 190 and b < 80
# the accent, or its hover shade (the pointer rests on the button or box that was just clicked)
accent = lambda r, g, b: abs(r - ACCENT[0]) < 30 and abs(g - ACCENT[1]) < 30 and abs(b - ACCENT[2]) < 30 and g > r + 40


def win(x1, y1, x2, y2):
    return (WX + x1, WY + y1, WX + x2, WY + y2)


def check(cond, msg):
    global fails
    print(("ok   " if cond else "FAIL ") + msg)
    if not cond:
        fails += 1


def need(name):
    img = load(name)
    if img is None:
        check(False, name + ": the screendump is missing")
    return img


def want(k):
    return not only or k in only


CONT = win(905, 660, 1042, 706)
SQ = win(245, 120, 265, 440)
if want("hw"):
    c = need("hw-03-check")
    if c:
        check(count(c, SQ, red) > 100, "hw: the check has a red row (the 6 GB disk), %d red pixels" % count(c, SQ, red))
        check(count(c, SQ, amber) > 300, "hw: the check has an amber row (1 GB memory, no Wi-Fi), %d amber pixels" % count(c, SQ, amber))
        check(count(c, CONT, accent) == 0, "hw: Continue is dead on a red check (%d accent pixels)" % count(c, CONT, accent))
if want("install"):
    c = need("i-05-check")
    if c:
        check(count(c, SQ, amber) > 100, "install: the check shows an amber row (no Wi-Fi), %d pixels" % count(c, SQ, amber))
        check(count(c, SQ, red) == 0, "install: no red row on the install machine, %d" % count(c, SQ, red))
        check(count(c, CONT, accent) > 3000, "install: Continue is lit, %d" % count(c, CONT, accent))
    k = need("i-03-keyboard-chosen-and-tried")
    if k:
        check(count(k, win(249, 176, 1040, 346), accent) > 60, "install: a row of the layout list is marked as chosen")
        # French (AZERTY): the key preview starts with A Z E R T Y (the lit keys): a Q at the first place would be QWERTY
        check(count(k, win(249, 360, 900, 500), accent) > 2000, "install: the key preview is drawn")
        check(count(k, win(249, 530, 1040, 572), lambda r, g, b: r > 180 and g > 180 and b > 180) > 30, "install: the test field shows what was typed")
    d = need("i-12-done")
    if d:
        check(count(d, win(249, 280, 1040, 600), accent) > 3000, "install: the finished screen has its green Restart button")
    s = need("i-10-summary")
    if s:
        check(count(s, win(245, 335, 275, 365), accent) > 50, "install: the summary has the zram box ticked")
    a = need("i-08-account-autologin")
    if a:
        check(count(a, win(655, 228, 685, 252), accent) > 50, "install: the auto-login box is ticked")
if want("installed"):
    d = need("n-01-first-desktop-after-autologin")
    if d:
        w, h, px = d
        # the desktop has a panel along the bottom (many colours); the login screen is one card on a plain background
        cols = len({px[(y * w + x) * 3:(y * w + x) * 3 + 3] for y in range(745, 798, 2) for x in range(0, w, 7)})
        check(cols > 12, "installed: the first screen after power-on has the panel (%d colours in the bottom strip)" % cols)
        check(count(d, (0, 740, w, h), accent) > 200, "installed: the panel's accent colour is there")
if want("fail"):
    f = need("f-03-failed")
    if f:
        check(count(f, win(249, 150, 1040, 420), red) > 800, "fail: the failure screen has red (the step, the bar, the heading), %d" % count(f, win(249, 150, 1040, 420), red))
        check(count(f, win(249, 380, 420, 440), accent) > 3000, "fail: the Save report button is on the screen")
    g = need("f-04-report-saved")
    if g:
        check(count(g, win(249, 380, 420, 440), accent) < 1500, "fail: after Save report the button is gone and the paths are shown")
print("%d failure(s)" % fails)
sys.exit(1 if fails else 0)
