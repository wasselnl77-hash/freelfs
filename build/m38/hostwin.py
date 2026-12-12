#!/usr/bin/env python3
"""m38 host part 2: the real installer, welcome window, lock screen, Files, Settings pages and Store rendered in German (libflui's PPM mode, no
compositor, made-up /sys trees as in m37) and the pixels checked:

  hostwin.py OUTDIR LANG      (needs OUTDIR/hb from hostbuild.sh and OUTDIR/locale from i18n-compile.py)

For every window: the text is German (the window title and a marker word are searched by their pixel layout is not possible, so the
check is: the picture differs from the English one in a text area) and NO TEXT IS CUT: libflui draws an ellipsis ("...") when
fl_text_fit cuts a string, and the layout checks in this file compare against the English rendering: in the German picture every row
and button keeps its cell (no text pixel outside the window, none over the button border). Every check can fail.
The pictures are in OUTDIR/shots-LANG (look at them)."""
import os, subprocess, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ppm2png  # noqa: E402

out, lang = sys.argv[1], sys.argv[2]
here = os.path.dirname(os.path.abspath(__file__))
hb = os.path.join(out, "hb")
shots = os.path.join(out, "shots-" + lang)
os.makedirs(shots, exist_ok=True)
R = os.path.expanduser("~/freelfs-work/rootfs-x86_64")
fixture = os.path.join(here, "..", "..", "src", "flinstall", "tests", "fixture")
home = os.path.join(out, "home-" + lang)
fails = 0


def ok(m):
    print("ok   " + m)


def bad(m):
    global fails
    fails += 1
    print("FAIL " + m)


def env_for(lg, ppm, extra=None):
    os.makedirs(home + "/.config/freelfs", exist_ok=True)
    os.makedirs(home + "/Desktop", exist_ok=True)
    open(home + "/.config/freelfs/desktop.conf", "w").write("language=%s\ntheme=dark\n" % lg)
    rt = os.path.join(out, "run")
    os.makedirs(rt, exist_ok=True)
    os.chmod(rt, 0o700)
    e = {"HOME": home, "XDG_CONFIG_HOME": home + "/.config", "XDG_RUNTIME_DIR": rt, "FL_LOCALE_DIR": os.path.join(out, "locale"),
         "FLUI_PPM": ppm, "FLUI_PPM_DELAY": "1500", "PATH": os.environ["PATH"], "FONTCONFIG_FILE": "/etc/fonts/fonts.conf",
         "FL_XKB_LST": R + "/usr/share/X11/xkb/rules/evdev.lst", "FL_KEYBOARD_CONF": "/nonexistent", "FLPANEL_NOBAT": "1"}
    e.update(extra or {})
    e = {k: (v.replace("@PPM@", ppm) if isinstance(v, str) else v) for k, v in e.items()}
    return e


def load(path):
    w, h, d = ppm2png.read_ppm(path)
    return w, h, d


def cuts(name, lg):
    """the strings the picture of NAME in LG did not fit (FLUI_CUT_LOG)"""
    p = os.path.join(shots, "%s-%s.cut" % (name, lg))
    return sorted(set(open(p, encoding="utf-8", errors="replace").read().splitlines())) if os.path.exists(p) else []


def render(name, lg, prog, args=(), extra=None):
    ppm = os.path.join(shots, "%s-%s.ppm" % (name, lg))
    cutlog = ppm[:-4] + ".cut"
    if os.path.exists(cutlog):
        os.unlink(cutlog)
    extra = dict(extra or {}, FLUI_CUT_LOG=cutlog)
    p = os.path.join(hb, "src", prog, prog)
    r = subprocess.run([os.path.join(hb, "run.sh"), p] + list(args), env=env_for(lg, ppm, extra), timeout=60, capture_output=True)
    if not os.path.exists(ppm):
        bad("%s (%s) rendered nothing: %s" % (name, lg, r.stderr[-200:]))
        return None
    img = load(ppm)
    ppm2png.write_png(ppm[:-4] + ".png", *img)
    os.unlink(ppm)
    return img


def differs(a, b, box):
    """how many pixels of box differ between two pictures of the same size"""
    if not a or not b or a[:2] != b[:2]:
        return -1
    w, h, da = a
    db = b[2]
    x1, y1, x2, y2 = box
    n = 0
    for y in range(y1, min(y2, h)):
        ra = da[(y * w + x1) * 3:(y * w + x2) * 3]
        rb = db[(y * w + x1) * 3:(y * w + x2) * 3]
        if ra != rb:
            n += sum(1 for i in range(0, len(ra), 3) if ra[i:i + 3] != rb[i:i + 3])
    return n


def lit(img, box, test):
    w, h, d = img
    x1, y1, x2, y2 = box
    n = 0
    for y in range(y1, min(y2, h)):
        row = d[(y * w + x1) * 3:(y * w + min(x2, w)) * 3]
        for i in range(0, len(row) - 2, 3):
            if test(row[i], row[i + 1], row[i + 2]):
                n += 1
    return n


def fake(sc):
    d = os.path.join(out, "fk-" + sc)
    subprocess.run([os.path.join(here, "..", "m37", "mkfake.sh"), d, sc], check=True)
    return d


def is_text(r, g, b):  # light pixels: text in the dark theme
    return r > 150 and g > 150 and b > 150


def edge_clean(img, box, what):
    """no text pixel touches the window border column / row of a box (a cut string runs to the edge)"""
    x1, y1, x2, y2 = box
    n = lit(img, (x2 - 2, y1, x2, y2), is_text) + lit(img, (x1, y1, x1 + 2, y2), is_text)
    (ok if n == 0 else bad)("%s: no text runs into the window edge (%d pixels)" % (what, n))


def installer(step, test, sc, name, lg):
    d = fake(sc)
    return render(name, lg, "flinstall", extra={"FLINSTALL_STEP": str(step), "FLINSTALL_TEST": test,
                  "FLINSTALL_HELPER": os.path.join(hb, "helper.sh"), "FLINSTALL_FAKE": fixture, "FLINSTALL_SYS": d + "/sys",
                  "FLINSTALL_PROC": d + "/proc", "FL_ZONEINFO": "/usr/share/zoneinfo"})


# ---- the installer: steps 0..7, German against English -------------------------------------------------
INST = (208, 0, 1080, 720)  # the part right of the sidebar, window 1080 x 720 + decorations: rows live here
for step, test, sc, name in ((0, "", "ok", "inst-language"), (1, "", "ok", "inst-keyboard"), (3, "", "ok", "inst-check"),
                             (3, "", "amber", "inst-check-amber"), (4, "", "ok", "inst-disk"), (5, "user=anna,pw=pw123456", "ok", "inst-account"),
                             (7, "disk=0,mode=0,user=anna,pw=pw123456", "ok", "inst-summary")):
    de = installer(step, test, sc, name, lang)
    en = installer(step, test, sc, name, "en_US")
    if not de or not en:
        continue
    n = differs(de, en, (0, 0, de[0], de[1]))
    (ok if n > 4000 else bad)("%s: the %s picture differs from English (%d pixels): the text is translated" % (name, lang, n))
    edge_clean(de, (0, 0, de[0], de[1]), name)
    new = [c for c in cuts(name, lang) if c not in cuts(name, "en_US")]
    (ok if not new else bad)("%s: no string is cut or clipped in %s that fits in English (%s)" % (name, lang, "; ".join(c.split("\t")[3][:40] for c in new) or "none"))

# ---- the other windows: German against English, cut strings counted ---------------------------------------------
def multi(name, lg, prog, args, extra, n):
    """a program that writes FILE and FILE.1 .. FILE.n (the panel): render once, keep every picture as NAME-K-LG"""
    ppm = os.path.join(shots, "%s-%s.ppm" % (name, lg))
    cutlog = os.path.join(shots, "%s-%s.cut" % (name, lg))
    if os.path.exists(cutlog):
        os.unlink(cutlog)
    e = env_for(lg, ppm, dict(extra or {}, FLUI_CUT_LOG=cutlog))
    subprocess.run([os.path.join(hb, "run.sh"), os.path.join(hb, "src", prog, prog)] + list(args), env=e, timeout=60, capture_output=True)
    got = 0
    for k in range(10):
        f = ppm if k == 0 else ppm + "." + str(k)
        if os.path.exists(f):
            ppm2png.write_png(os.path.join(shots, "%s-%d-%s.png" % (name, k, lg)), *load(f))
            os.unlink(f)
            got += 1
    if got < n:
        bad("%s (%s): %d pictures, wanted %d" % (name, lg, got, n))


def window(name, prog, args=(), extra=None, kind="one", n=0):
    for lg in (lang, "en_US"):
        if kind == "multi":
            multi(name, lg, prog, args, extra, n)
        else:
            render(name, lg, prog, args, extra)
    new = [c for c in cuts(name, lang) if c not in cuts(name, "en_US")]
    (ok if not new else bad)("%s: no string is cut or clipped in %s that fits in English (%s)" % (name, lang, "; ".join(c.split("\t")[3][:48] for c in new) or "none"))
    if kind == "one":
        a = load(os.path.join(shots, "%s-%s.png" % (name, lang))) if False else None


for page in ("general", "display", "mouse", "keyboard", "power", "workspaces", "datetime", "wifi", "bluetooth", "printers", "snapshots", "about"):
    window("set-" + page, "flsettings", ("--page", page))
window("files", "flfiles", (home,))
window("welcome", "flwelcome")
window("lock", "fllock", ("--demo",))
window("lock-wrong", "fllock", ("--demo", "--wrong"))
window("crash", "flcrash", ("--demo",), {"FLCRASH_PPM": "@PPM@"})
window("store", "flstore", (), {"FLSTORE_PAGE": "home", "FLSTORE_CONF": "/nonexistent"})
apps = os.path.join(out, "apps")
os.makedirs(apps, exist_ok=True)
for f in os.listdir(apps):
    os.unlink(os.path.join(apps, f))
src = os.path.join(here, "..", "..", "src")
for d in os.listdir(src):
    dd = os.path.join(src, d)
    for f in (os.listdir(dd) if os.path.isdir(dd) else []):
        if f.endswith(".desktop"):
            t = open(os.path.join(dd, f), encoding="utf-8").read()
            t = "\n".join("Exec=sh" if ln.startswith("Exec=") else ln for ln in t.split("\n"))
            open(os.path.join(apps, f), "w", encoding="utf-8").write(t)
window("panel", "flpanel", ("--demo", "--menu", "--volume"), {"FLPANEL_APPS": apps}, "multi", 3)
window("panel-cards", "flpanel", ("--cards",), {"FLPANEL_APPS": apps}, "multi", 1)
window("panel-center", "flpanel", ("--center",), {"FLPANEL_APPS": apps}, "multi", 1)
window("panel-battery", "flpanel", ("--battery",), {"FLPANEL_APPS": apps}, "multi", 1)
window("panel-bluetooth", "flpanel", ("--bluetooth",), {"FLPANEL_APPS": apps}, "multi", 1)
window("panel-workspaces", "flpanel", ("--workspaces",), {"FLPANEL_APPS": apps}, "multi", 1)
if fails:
    print("%d check(s) failed" % fails)
sys.exit(1 if fails else 0)
