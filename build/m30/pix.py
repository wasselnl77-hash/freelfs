#!/usr/bin/env python3
"""Pixel checks of the m30 screenshots (host side, no PIL). usage: pix.py DIR   (DIR has the s-*.ppm of shots.cmds)
Prints one line per check: 'PASS|FAIL name :: detail'; exit 1 when any failed. Every check can fail: the old twin must fail
the placement, icon and switch checks (that is the negative control)."""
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


def top_line(im, minrun=400, colour=ACC):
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
                    # extend
                    while x + 1 < im.w and row[(x + 1) * 3:(x + 1) * 3 + 3] == want:
                        x += 1
                        run += 1
                    return start, y, run
            else:
                run = 0
    return None


results = []


def check(name, ok, detail=""):
    results.append(ok)
    print(("PASS" if ok else "FAIL"), name, "::", detail, flush=True)


def load(d, n):
    fn = os.path.join(d, n)
    return Img(fn) if os.path.exists(fn) else None


def greenish(c):
    return c[1] - c[0] >= 50 and c[1] - c[2] >= 30


def main(d):
    # ---- placement from pixels: the top edge of the window
    f1, f2 = load(d, "s-files-1.ppm"), load(d, "s-files-2.ppm")
    t1 = top_line(f1, 600) if f1 else None
    check("files: the window edge is found", t1 is not None, str(t1))
    if t1:
        x0, y0, ln = t1
        check("files: horizontally centred on the 1280 px screen", ln == 860 and abs(x0 - (1280 - ln) // 2) <= 1, "x0=%d width=%d" % (x0, ln))
        check("files: vertically centred in the work area above the 44 px panel", abs(y0 - (756 - 560) // 2) <= 1, "y0=%d wanted %d" % (y0, (756 - 560) // 2))
        # the app icon: green pixels left of the title, under the accent line
        n = f1.count((x0 + 10, y0 + 6, x0 + 40, y0 + 32), greenish)
        check("files: the title bar shows the app icon (green pixels left of the title)", n >= 50, "%d green pixels" % n)
        n2 = f1.count((x0 + 6, y0 + 3, x0 + 10, y0 + 33), greenish)
        check("files: title bar icon is inside the bar", n2 == 0, "%d" % n2)
    t2 = top_line(f2, 600) if f2 else None
    if t1 and t2:
        check("files: the second window is 32 px right and down of the first", (t2[0], t2[1]) == (t1[0] + 32, t1[1] + 32), "%s vs %s" % (t2[:2], t1[:2]))
    else:
        check("files: the second window's edge is found", False, str(t2))
    for n, app in (("s-term-1.ppm", "terminal"), ("s-settings-1.ppm", "settings")):
        im = load(d, n)
        t = top_line(im, 500) if im else None
        if not t:
            check("%s: window edge" % app, False, "not found")
            continue
        check("%s: horizontally centred" % app, abs(t[0] - (1280 - t[2]) // 2) <= 1, "x0=%d width=%d" % (t[0], t[2]))
        n = im.count((t[0] + 10, t[1] + 6, t[0] + 40, t[1] + 32), greenish)
        check("%s: the title bar shows the app icon" % app, n >= 8, "%d green pixels" % n)
    t3, t4 = (load(d, "s-term-1.ppm"), load(d, "s-term-2.ppm"))
    if t3 and t4 and top_line(t3, 500) and top_line(t4, 500):
        a, b = top_line(t3, 500), top_line(t4, 500)
        check("terminals: the second one is 32 px right and down of the first", (b[0], b[1]) == (a[0] + 32, a[1] + 32), "%s vs %s" % (b[:2], a[:2]))
    else:
        check("terminals: both edges found", False, "")

    # ---- the switches in Settings
    s1, s2 = load(d, "s-settings-1.ppm"), load(d, "s-settings-2.ppm")
    t = top_line(s1, 500) if s1 else None
    if t:
        ox, oy = t[0], t[1]
        off = (ox + 708, oy + 321, ox + 754, oy + 351)      # Show names: off at first
        on = (ox + 708, oy + 429, ox + 754, oy + 459)       # System sounds: on by default
        is_acc = lambda c: c == ACC
        white = lambda c: c == (255, 255, 255)
        dim = lambda c: c == (0x8a, 0x91, 0x99)
        check("switch OFF: no accent fill", s1.count(off, is_acc) == 0, "%d accent pixels" % s1.count(off, is_acc))
        check("switch OFF: a grey knob of 16 x 16 on the left", s1.count(off, dim) >= 200, "%d knob pixels" % s1.count(off, dim))
        check("switch ON: an accent fill of about 40 x 22", s1.count(on, is_acc) >= 500, "%d accent pixels" % s1.count(on, is_acc))
        check("switch ON: a white knob of 16 x 16", s1.count(on, white) >= 240, "%d white pixels" % s1.count(on, white))
        if s2:
            ts = top_line(s2, 500)
            check("switch clicked: now ON (accent fill and white knob)", s2.count(off, is_acc) >= 500 and s2.count(off, white) >= 200,
                  "%d accent, %d white (the pointer covers a few)" % (s2.count(off, is_acc), s2.count(off, white)))
            ring = s2.count((off[0], off[1], off[2], off[3]), lambda c: c == (0xf0, 0xf2, 0xf4))
            check("switch clicked: the keyboard focus ring is visible", ring >= 100, "%d ring pixels" % ring)
    else:
        check("settings: window edge", False, "not found")

    # ---- the box corners in flterm
    b = load(d, "s-box.ppm")
    if b:
        def bbox(col):
            xs = ys = None
            x1 = y1 = 10 ** 9
            x2 = y2 = -1
            for y in range(b.h):
                for x in range(b.w):
                    if b.at(x, y) == col:
                        x1, x2, y1, y2 = min(x1, x), max(x2, x), min(y1, y), max(y2, y)
            return (x1, y1, x2, y2) if x2 >= 0 else None
        bad = 0
        for name, col, want_pure in (("rounded (red)", (255, 0, 0), False), ("square (green)", (0, 255, 0), True)):
            bb = bbox(col)
            if not bb:
                check("box %s: found" % name, False, "no pixels of the colour")
                continue
            x1, y1, x2, y2 = bb
            corners = [(x1, y1), (x2, y1), (x1, y2), (x2, y2)]
            pure = [b.at(x, y) == col for x, y in corners]
            check("box %s: the corner pixel is %s" % (name, "solid" if want_pure else "cut off (rounded)"),
                  all(pure) if want_pure else not any(pure), "corner solid: %s, bbox %s" % (pure, bb))
            if not want_pure:
                # an anti-aliased arc: pixels that are neither the background nor the pure colour next to each corner
                def blended(c):
                    return c != col and c[0] > 0x16 + 20 and c[1] < 0x40 and c[2] < 0x40
                sizes = []
                for cx, cy in corners:
                    sizes.append(b.count((cx - 6, cy - 6, cx + 7, cy + 7), blended))
                check("box %s: the arc is anti-aliased" % name, min(sizes) >= 3, "blended pixels per corner %s" % sizes)
    else:
        check("box: screenshot", False, "missing")
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1]))
