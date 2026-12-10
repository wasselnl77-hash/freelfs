#!/usr/bin/env python3
"""Pixel checks of the m31 screenshots (host side, no PIL). usage: pix.py DIR   (DIR has the s-*.ppm of shots.cmds)
Prints one line per check: 'PASS|FAIL name :: detail'; exit 1 when any failed. Every check can fail: the A2c twin (NEG) must fail the
corner, ellipsis, shortcut, pin, drag, context menu, sidebar icon and Display page gap checks."""
import os, re, sys

ACC = (0x3f, 0x9b, 0x63)


class Img:
    def __init__(self, fn):
        d = open(fn, "rb").read()
        m = re.match(rb"P6\s+(\d+)\s+(\d+)\s+255\s", d)
        self.w, self.h = int(m.group(1)), int(m.group(2))
        self.p = d[m.end():]

    def at(self, x, y):
        o = (y * self.w + x) * 3
        return tuple(self.p[o:o + 3])

    def count(self, box, pred):
        x1, y1, x2, y2 = box
        n = 0
        for y in range(max(0, y1), min(self.h, y2)):
            for x in range(max(0, x1), min(self.w, x2)):
                if pred(self.at(x, y)):
                    n += 1
        return n


results = []


def check(name, ok, detail=""):
    results.append(ok)
    print(("PASS" if ok else "FAIL"), name, "::", detail, flush=True)


def load(d, n):
    fn = os.path.join(d, n)
    return Img(fn) if os.path.exists(fn) else None


def diff(a, b):
    return max(abs(x - y) for x, y in zip(a, b))


def accent(c):
    return c[1] - c[0] >= 40 and c[1] >= 80 and c[1] - c[2] >= 15


def colourful(c):
    return max(c) - min(c) > 60


def top_line(im, minrun, colour=ACC):
    """(x0, y0, length) of the first row with a run of the accent colour at least minrun long: the top edge of a focused window."""
    want = bytes(colour)
    for y in range(im.h):
        row = im.p[y * im.w * 3:(y + 1) * im.w * 3]
        run = start = 0
        for x in range(im.w):
            if row[x * 3:x * 3 + 3] == want:
                if run == 0:
                    start = x
                run += 1
                if run >= minrun:
                    while x + 1 < im.w and row[(x + 1) * 3:(x + 1) * 3 + 3] == want:
                        x += 1
                        run += 1
                    return start, y, run
            else:
                run = 0
    return None


ICON_BOX = (50, 128, 102, 178)	# the 48 px icon of the shortcut in grid cell (0, 1): x 24+28.., y 24+98+8..


def main(d):
    # ---- 1: sharp corners of the hover wash and the selection (the box is cell (0,1): x 28..124, y 124..206)
    corners = [(28, 124, -3, -3), (123, 124, 3, -3), (28, 205, -3, 3), (123, 205, 3, 3)]
    hov = load(d, "s-desktop-hover.ppm")
    if hov:
        ds = [diff(hov.at(x, y), hov.at(x + dx, y + dy)) for x, y, dx, dy in corners]
        check("hover: the wash reaches all four corners (square, not rounded)", min(ds) >= 20, "corner minus outside: %s" % ds)
    else:
        check("hover: screenshot present", False, "no s-desktop-hover.ppm")
    sel = load(d, "s-desktop-selected.ppm")
    if sel:
        cs = [accent(sel.at(x, y)) for x, y, dx, dy in corners]
        check("selected: the accent outline runs through all four corners", all(cs), "corner pixels %s" % [sel.at(x, y) for x, y, _, _ in corners])
    else:
        check("selected: screenshot present", False, "no s-desktop-selected.ppm")

    # ---- 2: a long description ends in an ellipsis, not cut at the row edge (the row clip ends at x=485)
    ml = load(d, "s-menu-long.ppm")
    if ml:
        bg = ml.at(490, 365)
        edge = ml.count((483, 350, 486, 368), lambda c: diff(c, bg) > 25)
        body = ml.count((440, 350, 482, 368), lambda c: diff(c, bg) > 25)
        check("start menu: the long description stops before the row edge (ellipsis)", body > 20 and edge == 0,
              "text pixels in the last 3 columns: %d, in the 40 before: %d" % (edge, body))
    else:
        check("start menu: screenshot present", False, "no s-menu-long.ppm")

    # ---- 3: the right-click menu of a program: its accent top line at y=351 inside the menu window
    mc = load(d, "s-menu-ctx.ppm")
    if mc:
        n = mc.count((299, 351, 499, 352), accent)
        check("start menu: the right-click menu is open (accent top edge)", n >= 150, "accent pixels in the top line: %d" % n)
    else:
        check("start menu ctx: screenshot present", False, "no s-menu-ctx.ppm")

    # ---- 4: the shortcut on the desktop shows the program's own icon (colourful palette) and the dark label box
    for fn, what in (("s-desktop-shortcut.ppm", "Add to desktop"), ("s-drag-desktop-done.ppm", "dragging onto the desktop")):
        im = load(d, fn)
        if im:
            n = im.count(ICON_BOX, colourful)
            lab = im.count((52, 188, 100, 202), lambda c: max(c) < 40)
            check("shortcut after %s: the program's own icon and its label are on the desktop" % what, n >= 150 and lab >= 100,
                  "colourful icon pixels %d, dark label pixels %d" % (n, lab))
        else:
            check("shortcut screenshot present: " + fn, False, "missing")
    rm = load(d, "s-desktop-removed.ppm")
    if rm:
        n = rm.count(ICON_BOX, colourful)
        check("Remove from desktop: the icon is gone", n < 20, "colourful icon pixels %d" % n)

    # ---- 5: the taskbar pin (the new button is the fifth, x ~ 264)
    for fn, what in (("s-taskbar-pin.ppm", "Pin to taskbar"), ("s-drag-taskbar-done.ppm", "dragging onto the taskbar")):
        im = load(d, fn)
        if im:
            n = im.count((246, 762, 282, 794), colourful)
            check("taskbar after %s: the program's icon is pinned" % what, n >= 30, "colourful pixels in the new slot: %d" % n)
        else:
            check("taskbar screenshot present: " + fn, False, "missing")

    # ---- 6: the drag label (a small box with an accent outline follows the pointer, here at 500,150)
    dg = load(d, "s-drag-desktop.ppm")
    if dg:
        n = dg.count((496, 146, 580, 182), lambda c: c == ACC)	# the exact accent of the label's 1 px outline (the wallpaper has no such pixel)
        check("drag: the label with the program's name follows the pointer", n >= 60, "accent outline pixels: %d" % n)
    else:
        check("drag screenshot present", False, "missing")

    # ---- 7: the sidebars use the flat two-tone icons: accent pixels in the icon of EVERY row (the old line icons were grey off the
    # active row). Themes: 7 rows 40 px apart; Files: 8 places and the drive.
    th = load(d, "s-themes-sidebar.ppm")
    wl = top_line(th, 600) if th else None
    if wl:
        x0, y0, _ = wl
        rows = [th.count((x0 + 12, y0 + 67 + 40 * i - 12, x0 + 36, y0 + 67 + 40 * i + 12), accent) for i in range(7)]
        check("Themes sidebar: all 7 icons are flat two-tone shapes with accent", min(rows) >= 12, "accent pixels per row %s (window at %d,%d)" % (rows, x0, y0))
    else:
        check("Themes sidebar: window found", False, "no accent top edge")
    fl = load(d, "s-files-sidebar.ppm")
    wl = top_line(fl, 600) if fl else None
    if wl:
        x0, y0, _ = wl
        ys = [y0 + 131 + 30 * i for i in range(1, 8)] + [y0 + 413]	# Desktop..Trash (Home is the active row) and the drive
        rows = [fl.count((x0 + 12, y - 11, x0 + 36, y + 11), accent) for y in ys]
        check("Files sidebar: the icons of the other places and the drive are flat two-tone shapes", min(rows) >= 4, "accent pixels per row %s (window at %d,%d)" % (rows, x0, y0))
    else:
        check("Files sidebar: window found", False, "no accent top edge")

    # ---- 8: the Display page of Settings: no empty row between the screens and Night light (gap < 60 px)
    sd = load(d, "s-settings-display.ppm")
    wl = top_line(sd, 600) if sd else None
    if wl:
        x0, y0, _ = wl
        x1, x2 = x0 + 195, x0 + 745
        bg = sd.at(x1 + 5, y0 + 540)
        best = run = 0
        last_text = 0
        for y in range(y0 + 440, y0 + 636):
            blank = all(sd.at(x, y) == bg for x in range(x1, x2, 2))
            if blank:
                run += 1
                best = max(best, run)
            else:
                run = 0
                last_text = y
        check("Settings Display: no big empty gap before Night light", best < 60, "longest blank run %d px (window at %d,%d)" % (best, x0, y0))
    else:
        check("Settings Display: window found", False, "no accent top edge")
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1]))
