#!/usr/bin/env python3
"""m36 pixel checks on the screendumps of run.cmds.
  - the caret in a flui text field (the Find field of fledit) BLINKS while the window has the keyboard focus: the frames e1-find-N differ
    in a small box (a 1-3 px wide, 8-40 px high bar) and show at least two different states;
  - with the keyboard focus elsewhere (the start menu is open) the same field shows NO caret and does not change (e2-unfocused-N);
  - the flterm cursor blinks (f-term-N) and is a hollow box when the window is not focused (g-term-unfocused-N);
  - the drag above the top scrolled the terminal (c-term-dragging differs from the bottom view in many pixels);
  - the charger notifications are cards in the top right corner (i-before vs i-charging, i-onbattery).
usage: pix.py OUTDIR [NAME-PREFIX-TO-RUN ...]. Prints ok/FAIL lines, exit 1 on any FAIL."""
import os, re, sys

out = sys.argv[1]
only = sys.argv[2:]
fails = 0
PANEL_Y = 740  # below this: the panel with its clock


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
    return d[o:o + 3]


def ok(msg):
    print("ok   " + msg)


def bad(msg):
    global fails
    fails += 1
    print("FAIL " + msg)


def frames(prefix, n):
    fs = [load("%s-%d" % (prefix, i)) for i in range(n)]
    if any(f is None for f in fs):
        bad("%s: screendumps missing" % prefix)
        return None
    return fs


def diff_box(fs, x0=0, y0=0, x1=1280, y1=PANEL_Y):
    """bounding box (x0, y0, x1, y1) of the pixels that are not the same in all frames, or None; and the pixel count"""
    w = fs[0][0]
    minx = miny = 10 ** 6
    maxx = maxy = -1
    n = 0
    for y in range(y0, y1):
        rows = [f[2][(y * w + x0) * 3:(y * w + x1) * 3] for f in fs]
        if all(r == rows[0] for r in rows[1:]):
            continue
        for x in range(x1 - x0):
            c = rows[0][x * 3:x * 3 + 3]
            if any(r[x * 3:x * 3 + 3] != c for r in rows[1:]):
                n += 1
                minx, maxx = min(minx, x + x0), max(maxx, x + x0)
                miny, maxy = min(miny, y), max(maxy, y)
    return ((minx, miny, maxx, maxy), n) if maxx >= 0 else (None, 0)


def states(fs, box, pad=0):
    x0, y0, x1, y1 = box
    w = fs[0][0]
    seen = set()
    for f in fs:
        seen.add(b"".join(f[2][(y * w + x0) * 3:(y * w + x1 + 1) * 3] for y in range(y0, y1 + 1)))
    return len(seen)


def want(n):
    return not only or n in only


def caret_checks(label, pre, region, minw, maxw):
    """pre: frame prefix with the focus, region: where to look. Returns the caret box or None."""
    fs = frames(pre, 8)
    if not fs:
        return None
    box, n = diff_box(fs, *region)
    if not box:
        bad("%s: nothing changes between 8 frames: the caret does not blink" % label)
        return None
    w, h = box[2] - box[0] + 1, box[3] - box[1] + 1
    if minw <= w <= maxw and 8 <= h <= 40 and states(fs, box) >= 2:
        ok("%s: the caret flips (box %dx%d at %d,%d, %d states)" % (label, w, h, box[0], box[1], states(fs, box)))
        return box, fs
    bad("%s: what changes is not a caret bar (box %dx%d at %d,%d, %d pixels)" % (label, w, h, box[0], box[1], n))
    return None


if want("blink"):
    us = frames("e2-unfocused", 6)
    for label, region in (("find field (flui text field)", (170, 148, 475, 178)), ("editor text (fledit)", (210, 186, 300, 210))):
        r = caret_checks("blink, " + label, "e1-find", region, 1, 3)
        if not r or not us:
            continue
        box, fs = r
        x0, y0, x1, y1 = box
        ub, un = diff_box(us, x0 - 6, y0 - 4, x1 + 7, y1 + 5)
        if ub:
            bad("unfocused, %s: something at the caret position still changes (%d pixels, box %s): a caret drawn without focus" % (label, un, ub))
            continue
        ym = (y0 + y1) // 2
        lit = max(set(px(f, x0, ym) for f in fs), key=lambda c: sum(c))  # the caret colour: the brighter state
        shown = [px(f, x0, ym) for f in us]
        if all(c != lit for c in shown):
            ok("unfocused, %s: no caret (6 frames, the bar's column is %s, the caret colour is %s)" % (label, shown[0].hex(), lit.hex()))
        else:
            bad("unfocused, %s: the caret colour %s is drawn without focus" % (label, lit.hex()))

if want("term"):
    fs = frames("f-term", 8)
    if fs:
        box, n = diff_box(fs)
        if not box:
            bad("term: the flterm cursor never changed between 8 frames: it does not blink")
        else:
            w, h = box[2] - box[0] + 1, box[3] - box[1] + 1
            if 4 <= w <= 30 and 10 <= h <= 40 and states(fs, box) >= 2:
                ok("term: the flterm cursor blinks (box %dx%d at %d,%d, %d states)" % (w, h, box[0], box[1], states(fs, box)))
            else:
                bad("term: what changes is not a cursor cell (box %dx%d at %d,%d)" % (w, h, box[0], box[1]))
            gs = frames("g-term-unfocused", 4)
            if gs:
                gb, gn = diff_box(gs, box[0] - 4, box[1] - 4, box[2] + 5, box[3] + 5)
                if gb:
                    bad("term unfocused: the cursor box still changes (%s)" % (gb,))
                else:
                    x0, y0, x1, y1 = box
                    bg = px(gs[0], x1 + 30, y0 + 3)
                    inner = px(gs[0], (x0 + x1) // 2, (y0 + y1) // 2)
                    edge = px(gs[0], x0, (y0 + y1) // 2)
                    if inner == bg and edge != bg:
                        ok("term unfocused: a hollow box (edge %s, inside %s = background)" % (edge.hex(), inner.hex()))
                    else:
                        bad("term unfocused: not a hollow box (edge %s, inside %s, background %s)" % (edge.hex(), inner.hex(), bg.hex()))

if want("drag"):
    a, c = load("a-term-bottom"), load("c-term-dragging")
    if not a or not c:
        bad("drag: screendumps missing")
    else:
        n = sum(1 for y in range(0, PANEL_Y, 2) for x in range(0, 1280, 2) if px(a, x, y) != px(c, x, y))
        if n >= 800:
            ok("drag: the terminal scrolled while the pointer was above the text (%d of ~%d sampled pixels differ)" % (n, 1280 * PANEL_Y // 4))
        else:
            bad("drag: the picture hardly changed during the drag (%d sampled pixels)" % n)

if want("notice"):
    b, c1, c2 = load("i-before"), load("i-charging"), load("i-onbattery")
    if not (b and c1 and c2):
        bad("notice: screendumps missing")
    else:
        for name, img in (("charging", c1), ("on battery", c2)):
            n = sum(1 for y in range(0, 260) for x in range(800, 1280) if px(b, x, y) != px(img, x, y))
            if n >= 2500:
                ok("notice: a card appears in the top right corner for '%s' (%d pixels differ)" % (name, n))
            else:
                bad("notice: no card in the top right corner for '%s' (%d pixels differ)" % (name, n))

sys.exit(1 if fails else 0)
