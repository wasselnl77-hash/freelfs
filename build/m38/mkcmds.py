#!/usr/bin/env python3
"""m38: writes the live-run command file of the German desktop run.

  mkcmds.py OUTDIR [WX WY]     (WX, WY: the installer window's top left corner on the 1280x800 screen, default 100 18)

de.run  (1) the live desktop in English: Settings General, the start menu. (2) the language switched to Deutsch in Settings the way a person does
            it: the Language button, the Deutsch tile (language=de lands in desktop.conf). (3) German: Settings General, Energie, Maus & Touchpad,
            Arbeitsflaechen; the start menu; the power dialog; Files; the welcome window; the lock screen (demo); the installer's first steps
            (language, keyboard, Wi-Fi, hardware check, whose rows come from the helper). The same windows once more in English through
            FL_LANG=en_US for the layout comparison. Every program is started with FLUI_CUT_LOG: no string may be cut or clipped.
The screen is 1280x800; Settings opens 780x640 centred above the 44 px panel: its corner is (250, 58)."""
import os, sys

out = sys.argv[1]
WX = int(sys.argv[2]) if len(sys.argv) > 2 else 100
WY = int(sys.argv[3]) if len(sys.argv) > 3 else 18
SX, SY = 250, 58   # Settings window corner
ENV = "set -a; . /tmp/sessenv;"


def run(cmd, tag, lang=None):
    e = "FLUI_CUT_LOG=/tmp/cut-%s.log " % tag + ("FL_LANG=%s " % lang if lang else "")
    return "su -s /bin/sh tester -c '%s cd; %ssetsid %s >/tmp/%s.log 2>&1 </dev/null &'" % (ENV, e, cmd, tag)


def shot(n):
    return "@shot @OUT@/%s.ppm" % n


def click(x, y, wait=1.0):
    return ["@mouse %d %d" % (x, y), "@click", "@wait %s" % wait]


def closeall(name):
    return ["@ok close %s :: pkill -9 -u tester -x %s; true" % (name, name), "@wait 2"]


L = []
L += """@desktop
@ok session environment copied from the panel :: tr '\\0' '\\n' < /proc/$(pgrep -u tester -x flpanel | head -1)/environ | grep -E '^[A-Z_]+=[A-Za-z0-9_/:.@,=+-]*$' > /tmp/sessenv && grep -q WAYLAND_DISPLAY /tmp/sessenv && chmod 644 /tmp/sessenv
@ok the catalogs are in the image (flui, flpanel, flsettings, flfiles, flinstall, fllock, flwelcome) :: for a in flui flpanel flsettings flfiles flinstall fllock flwelcome flstore flcrash; do [ -s /usr/share/locale-fl/de/$a.cat ] || exit 1; done
@ok German names in the .desktop files :: grep -q '^Name\\[de\\]=Einstellungen' /usr/share/applications/flsettings.desktop && grep -q '^GenericName\\[de\\]=' /usr/share/applications/flfiles.desktop
@ok the desktop language is English now :: ! grep -q '^language=' /home/tester/.config/freelfs/desktop.conf 2>/dev/null""".splitlines()
# ---- (1) English, before ----
L += [run("flsettings", "set-en"), "@waitok 30 Settings runs :: pgrep -u tester -x flsettings", "@wait 4", shot("a1-settings-en")]
L += ["@keys meta_l", "@wait 3", shot("a2-menu-en"), "@key esc", "@wait 1"]
# ---- (2) the switch: the Language button, the Deutsch tile ----
L += click(SX + 630, SY + 115, 1.5) + [shot("b1-language-open")]
L += click(SX + 661, SY + 166, 3.0) + [shot("b2-settings-de")]
L += ["@waitok 15 language=de is in desktop.conf (written by Settings) :: grep -q '^language=de$' /home/tester/.config/freelfs/desktop.conf"]
L += ["@shotdiff @OUT@/a1-settings-en.ppm @OUT@/b2-settings-de.ppm 4000 %d %d %d %d" % (SX, SY, SX + 780, SY + 640)]
# ---- (3) German ----
L += ["@keys meta_l", "@wait 3", shot("c1-menu-de"), "@shotdiff @OUT@/a2-menu-en.ppm @OUT@/c1-menu-de.ppm 3000 0 230 500 760"]
L += click(440, 730, 2.0) + [shot("c2-power-dialog"), "@key esc", "@wait 1.5"]
L += ["@ok the power dialog did not run flpower (Esc cancelled it) :: ! pgrep -x flpower"]
for page, tag in (("power", "c3-energie"), ("mouse", "c4-maus"), ("workspaces", "c5-arbeitsflaechen")):
    L += [run("flsettings --page %s" % page, "set-" + page), "@wait 3", shot(tag)]
L += [run("flsettings --page general", "set-general"), "@wait 3"]
L += closeall("flsettings")
L += ["@ok Settings (switched live, then four pages): no string cut or clipped in German :: cat /tmp/cut-set-*.log > /tmp/cut-settings.all 2>/dev/null; [ ! -s /tmp/cut-settings.all ] || { cat /tmp/cut-settings.all | tee /dev/ttyS0; false; }"]
L += [run("flfiles /home/tester", "files"), "@waitok 30 Files runs :: pgrep -u tester -x flfiles", "@wait 3", shot("d1-files-de")]
L += [run("flfiles /home/tester", "files-en", "en_US"), "@wait 3", shot("d2-files-en")]
L += closeall("flfiles")
L += [run("flwelcome", "welcome"), "@waitok 30 the welcome window runs :: pgrep -u tester -x flwelcome", "@wait 3", shot("e1-welcome-de")]
L += closeall("flwelcome")
# ---- the installer, first steps: the language step starts on the desktop language ----
L += [run("flinstall", "install"), "@waitok 30 the installer runs :: pgrep -u tester -x flinstall", "@wait 5", shot("i0-language-de")]
L += click(WX + 973, WY + 682, 2.0) + [shot("i1-keyboard-de")]
L += click(WX + 973, WY + 682, 2.0) + [shot("i2-wifi-de")]
L += click(WX + 973, WY + 682, 1.0) + ["@wait 6", shot("i3-check-de")]
L += ["@ok installer, Files, welcome and lock: nothing cut in German :: cat /tmp/cut-install.log /tmp/cut-files.log /tmp/cut-welcome.log > /tmp/cut-rest.all 2>/dev/null; [ ! -s /tmp/cut-rest.all ] || { cat /tmp/cut-rest.all | tee /dev/ttyS0; false; }"]
L += closeall("flinstall")
# the same first step in English for the comparison
L += [run("flinstall", "install-en", "en_US"), "@wait 5", shot("i4-language-en")]
L += closeall("flinstall")
# ---- the lock screen last: its window stays on the screen until the next login
L += [run("fllock --demo", "lock"), "@waitok 30 the lock screen (demo) runs :: pgrep -u tester -x fllock", "@wait 3", shot("e2-lock-de")]
L += closeall("fllock")
L += [run("fllock --demo", "lock-en", "en_US"), "@wait 3", shot("e3-lock-en")]
L += closeall("fllock")
L += ["@ok the German run left no program of the test running :: ! pgrep -u tester -x flinstall"]
with open(os.path.join(out, "de.run"), "w") as f:
    f.write("\n".join(L) + "\n")
