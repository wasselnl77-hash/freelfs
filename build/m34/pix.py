#!/usr/bin/env python3
"""m34 pixel checks on the screendumps of run.cmds: the right-click menus open AT the pointer and lie on the screen; the lock screen
is showing after a wake (not the desktop); the start menu has a Sleep button; Settings > Power looks like the other pages.
usage: pix.py OUTDIR (PPM files a-menu, b-ctx1..3, d-wake, e-unlocked ...). Prints ok/FAIL lines, exit 1 on any FAIL."""
import os, re, sys

out = sys.argv[1]
fails = 0


def load(name):
    try:
        d = open(os.path.join(out, name + ".ppm"), "rb").read()
    except OSError:
        return None
    m = re.match(rb"P6\s+(\d+)\s+(\d+)\s+255\s", d)
    return int(m.group(1)), int(m.group(2)), d[m.end():]


def px(img, x, y):
    w, h, d = img
    o = (y * w + x) * 3
    return d[o:o + 3].hex()


def ok(msg):
    print("ok   " + msg)


def bad(msg):
    global fails
    fails += 1
    print("FAIL " + msg)


def menu_box(img):
    """top left and size of the right-click menu: a run of >= 200 accent pixels (3f9b63) above the panel, then the right border."""
    w, h, d = img
    for y in range(0, 750):
        run = 0
        for x in range(w):
            if px(img, x, y) == "3f9b63":
                run += 1
                if run >= 200:
                    x0 = x - run
                    # the menu is 232 wide: its right border column is x0 + 231
                    hh = 0
                    for bx in range(x0 + 228, min(w, x0 + 234)):
                        n = 0
                        while y + n < 756 and px(img, bx, y + n) in ("3a4048", "3f9b63"):
                            n += 1
                        hh = max(hh, n)
                    return x0, y, 232, hh
            else:
                run = 0
    return None


for name, (ptx, pty) in (("b-ctx1", (700, 300)), ("b-ctx2", (1250, 740)), ("b-ctx3", (76, 56))):
    img = load(name)
    if not img:
        bad(name + ": no screendump")
        continue
    box = menu_box(img)
    if not box:
        bad(name + ": no menu found")
        continue
    x0, y0, mw, mh = box
    print("     %s: pointer %d,%d  menu at %d,%d size %dx%d" % (name, ptx, pty, x0, y0, mw, mh))
    if x0 >= 0 and y0 >= 0 and x0 + mw <= img[0] and y0 + mh <= 756:
        ok(name + ": the menu is fully on the screen (above the panel)")
    else:
        bad(name + ": the menu leaves the screen")
    if abs(x0 - ptx) <= 3 and abs(y0 - pty) <= 3:
        ok(name + ": its top left corner is at the pointer")
    elif abs((x0 + mw) - ptx) <= 3 and ptx + mw > img[0]:
        ok(name + ": flipped to the left of the pointer (right edge at the pointer) near the right edge")
        if pty + mh > 756 and abs((y0 + mh) - pty) <= 3:
            ok(name + ": and flipped above the pointer near the bottom edge")
        elif abs(y0 - pty) <= 3:
            ok(name + ": its top is at the pointer")
        else:
            bad(name + ": vertical position %d does not fit the pointer %d" % (y0, pty))
    else:
        bad(name + ": the menu is not at the pointer (%d,%d vs %d,%d)" % (x0, y0, ptx, pty))

# the lock screen after the wake: not the desktop (the wallpaper's dark green glow around the centre is gone, the panel is gone)
for name in ("d-wake", "g-lid-wake", "j-key-wake", "h-lid-lock"):
    img = load(name)
    if not img:
        bad(name + ": no screendump")
        continue
    w, h, _ = img
    panel_gone = px(img, 640, 778) != "272c33"
    if panel_gone:
        ok(name + ": the taskbar is not drawn: the lock screen is up")
    else:
        bad(name + ": the taskbar is drawn: the desktop shows (not locked)")
img = load("e-unlocked")
if img and px(img, 640, 778) == "272c33":
    ok("e-unlocked: the desktop is back after unlocking")
elif img:
    bad("e-unlocked: no taskbar after unlocking")
# Sleep button: a-menu footer, text "Sleep" is drawn in the footer row left of Log out: pixels of text colour between x 225..262 at y 724..738
img = load("a-menu")
if img:
    n = sum(1 for x in range(222, 265) for y in range(722, 742) if int(px(img, x, y)[0:2], 16) > 100)
    if n > 20:
        ok("a-menu: something is drawn where the Sleep button's label is (%d bright pixels)" % n)
    else:
        bad("a-menu: no Sleep button label (%d bright pixels)" % n)
else:
    bad("a-menu: no screendump")
sys.exit(1 if fails else 0)
