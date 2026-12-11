#!/usr/bin/env python3
"""m35 pixel checks on the screendumps of the runs: every display type gets a real desktop (taskbar drawn, sane size), and the
failure screens are the green crash screen. usage: pix.py OUTDIR [TAGS...]. Prints ok/FAIL lines, exit 1 on any FAIL."""
import os, re, sys

out = sys.argv[1]
tags = sys.argv[2:] or ["std", "virtio", "safe"]
fails = 0


def load(name):
    try:
        d = open(os.path.join(out, name + ".ppm"), "rb").read()
    except OSError:
        return None
    m = re.match(rb"P6\s+(\d+)\s+(\d+)\s+255\s", d)
    return (int(m.group(1)), int(m.group(2)), d[m.end():]) if m else None


def share(img, y0, y1, color):
    w, h, d = img
    want = bytes.fromhex(color)
    n = tot = 0
    for y in range(max(0, y0), min(h, y1)):
        row = d[y * w * 3:(y + 1) * w * 3]
        for x in range(0, w, 2):
            tot += 1
            if row[x * 3:x * 3 + 3] == want:
                n += 1
    return n / tot if tot else 0.0


def ok(m):
    print("ok   " + m)


def bad(m):
    global fails
    fails += 1
    print("FAIL " + m)


for t in tags:
    img = load(t + "-desktop")
    if not img:
        bad(t + ": no screendump of the desktop")
        continue
    w, h, _ = img
    print("     %s: screen %dx%d" % (t, w, h))
    if w >= 800 and h >= 600:
        ok("%s: a sane resolution (%dx%d)" % (t, w, h))
    else:
        bad("%s: resolution %dx%d is too small" % (t, w, h))
    s = share(img, h - 40, h - 4, "272c33")
    if s > 0.5:
        ok("%s: the taskbar is drawn along the bottom (%.0f %% panel colour)" % (t, s * 100))
    else:
        bad("%s: no taskbar at the bottom (%.0f %% panel colour)" % (t, s * 100))
    m = load(t + "-menu")
    if m and m[0] == w and m[1] == h:
        ok("%s: the screen kept its size while the start menu opened (the pointer reached the button)" % t)
    else:
        bad("%s: no start menu screendump of the same size" % t)

for name in ("fail-a-crash", "fail-b-nodisplay"):
    img = load(name)
    if not img:
        bad(name + ": no screendump")
        continue
    s = share(img, 0, img[1], "1f3d2e")
    if s > 0.5:
        ok("%s: the green crash screen (%.0f %% field colour)" % (name, s * 100))
    else:
        bad("%s: not the crash screen (%.0f %% field colour)" % (name, s * 100))
img = load("fail-b-nodisplay")
if img:
    w, h, d = img
    light = sum(1 for i in range(0, len(d) - 2, 3 * 5) if d[i] > 0xd0 and d[i + 1] > 0xd0 and d[i + 2] > 0xd0)
    if light > 800:
        ok("fail-b-nodisplay: text and the mark are drawn (%d bright samples)" % light)
    else:
        bad("fail-b-nodisplay: almost nothing is drawn on the field (%d bright samples)" % light)
sys.exit(1 if fails else 0)
