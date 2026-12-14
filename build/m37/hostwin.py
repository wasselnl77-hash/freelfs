#!/usr/bin/env python3
"""m37 host test of the installer window: renders the real flinstall (libflui's PPM mode, no compositor) against its dry-run helper
and made-up /sys and /proc trees (mkfake.sh: ok, amber, red), then looks at the pixels.

  hostwin.py OUTDIR      (needs OUTDIR/hb from hostbuild.sh)

  - hardware check, all green: no red or amber squares, the Continue button is lit (accent colour)
  - hardware check with amber rows: amber squares, Continue still lit
  - hardware check with red rows (RAM too small, legacy BIOS): red squares, Continue is GREY (cannot continue)
  - the keyboard step has the search field, the list and the key preview in it (the chosen row is lit), the account step the
    computer name field and the auto-login box, the summary the zram box, the failure screen the Save report button
Every check can fail. The pictures stay in OUTDIR/shots (look at them)."""
import os, re, subprocess, sys

out = sys.argv[1]
here = os.path.dirname(os.path.abspath(__file__))
hb = os.path.join(out, "hb")
shots = os.path.join(out, "shots")
os.makedirs(shots, exist_ok=True)
R = os.path.expanduser("~/freelfs-work/rootfs-x86_64")
fixture = os.path.join(here, "..", "..", "src", "flinstall", "tests", "fixture")
fails = 0
ACCENT = (0x3f, 0x9b, 0x63)


def ok(m):
    print("ok   " + m)


def bad(m):
    global fails
    fails += 1
    print("FAIL " + m)


def fake(sc):
    d = os.path.join(out, "fk-" + sc)
    subprocess.run([os.path.join(here, "mkfake.sh"), d, sc], check=True)
    return d


def shoot(name, step, test, sc="ok", zone="/usr/share/zoneinfo"):
    d = fake(sc)
    ppm = os.path.join(shots, name + ".ppm")
    env = dict(os.environ, FLUI_PPM=ppm, FLUI_PPM_DELAY="1500", FLINSTALL_STEP=str(step), FLINSTALL_TEST=test,
               FLINSTALL_HELPER=os.path.join(hb, "helper.sh"), FLINSTALL_FAKE=fixture, FLINSTALL_SYS=d + "/sys", FLINSTALL_PROC=d + "/proc",
               FL_XKB_LST=R + "/usr/share/X11/xkb/rules/evdev.lst", FL_KEYBOARD_CONF="/nonexistent", FL_ZONEINFO=zone)
    subprocess.run([os.path.join(hb, "run.sh"), os.path.join(hb, "flinstall")], env=env, timeout=40, check=True)
    subprocess.run(["magick", ppm, os.path.join(shots, name + ".png")], check=True)
    data = open(ppm, "rb").read()
    m = re.match(rb"P6\s+(\d+)\s+(\d+)\s+255\s", data)
    os.unlink(ppm)
    return int(m.group(1)), int(m.group(2)), data[m.end():]


def count(img, box, test):
    w, h, d = img
    x1, y1, x2, y2 = box
    n = 0
    for y in range(y1, min(y2, h)):
        row = d[(y * w + x1) * 3:(y * w + min(x2, w)) * 3]
        for i in range(0, len(row) - 2, 3):
            if test(row[i], row[i + 1], row[i + 2]):
                n += 1
    return n


red = lambda r, g, b: r > 200 and g < 130 and b < 130
amber = lambda r, g, b: r > 210 and 140 < g < 190 and b < 80
accent = lambda r, g, b: abs(r - ACCENT[0]) < 6 and abs(g - ACCENT[1]) < 6 and abs(b - ACCENT[2]) < 6
CONT = (905, 660, 1042, 706)   # the Continue button
SQ = (245, 120, 265, 440)      # the status squares of the check rows

g = shoot("check-green", 3, "", "ok")
ok_ = count(g, CONT, accent)
(ok if ok_ > 3000 else bad)("hardware check, all green: Continue is lit (%d accent pixels)" % ok_)
n = count(g, SQ, red) + count(g, SQ, amber)
(ok if n == 0 else bad)("hardware check, all green: no red or amber squares (%d)" % n)
a = shoot("check-amber", 3, "", "amber")
n = count(a, SQ, amber)
(ok if n > 300 else bad)("hardware check with amber rows: amber squares (%d pixels)" % n)
n = count(a, CONT, accent)
(ok if n > 3000 else bad)("hardware check with amber rows: Continue is still lit (%d)" % n)
r = shoot("check-red", 3, "", "red")
n = count(r, SQ, red)
(ok if n > 300 else bad)("hardware check with red rows: red squares (%d pixels)" % n)
n = count(r, CONT, accent)
(ok if n == 0 else bad)("hardware check with red rows: Continue is NOT lit (%d accent pixels)" % n)

k = shoot("keyboard", 1, "kbd=fr:azerty,kbdq=french azerty", "ok")
n = count(k, (249, 130, 1040, 172), lambda r, g, b: r > 180 and g > 180 and b > 180)
(ok if n > 40 else bad)("keyboard: the search field shows the typed text (%d light pixels)" % n)
n = count(k, (249, 176, 1040, 346), accent)
(ok if n > 60 else bad)("keyboard: the list shows the chosen row marked (%d accent pixels)" % n)
n = count(k, (249, 360, 900, 500), accent)
(ok if n > 2000 else bad)("keyboard: the key preview has its lit keys (%d)" % n)
u = shoot("account", 5, "full=Anna Berger,user=anna,host=anna-freelfs,pw=secret123,autologin", "ok")
n = count(u, (660, 150, 1040, 190), lambda r, g, b: r > 180 and g > 180 and b > 180)
(ok if n > 40 else bad)("account: the computer name field holds anna-freelfs (%d light pixels)" % n)
n = count(u, (655, 228, 685, 252), accent)
(ok if n > 50 else bad)("account: the auto-login box is ticked (%d)" % n)
u2 = shoot("account-noauto", 5, "full=Anna Berger,user=anna,host=anna-freelfs,pw=secret123", "ok")
n = count(u2, (655, 228, 685, 252), accent)
(ok if n == 0 else bad)("account: the auto-login box is empty by default (%d)" % n)
s1 = shoot("summary", 7, "disk=0,mode=0,user=anna,full=Anna Berger,pw=secret123,host=anna-freelfs,autologin,kbd=fr:azerty,zone=Asia/Tokyo,nodry", "ok")
n = count(s1, (245, 360, 275, 390), accent)  # below the Administrator row
(ok if n > 50 else bad)("summary: the zram box is ticked (%d)" % n)
s2 = shoot("summary-nozram", 7, "disk=0,mode=0,user=anna,full=Anna Berger,pw=secret123,host=anna-freelfs,nozram,nodry", "ok")
n = count(s2, (245, 360, 275, 390), accent)
(ok if n == 0 else bad)("summary: the zram box can be unticked (%d)" % n)
f = shoot("failed", 8, "failed,nodry", "ok")
n = count(f, (249, 394, 400, 432), accent)
(ok if n > 3000 else bad)("failure screen: the Save report button is there (%d accent pixels)" % n)
f2 = shoot("failed-saved", 8, "failed,nodry,reportdone", "ok")
n = count(f2, (249, 394, 400, 432), accent)
(ok if n < 600 else bad)("failure screen after the report: the button is gone (%d)" % n)
print("%d failure(s)" % fails)
sys.exit(1 if fails else 0)
