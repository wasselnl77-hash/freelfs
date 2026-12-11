#!/usr/bin/env python3
"""m37: writes the live-run command files for the installer runs.

  mkcmds.py OUTDIR WX WY            (WX, WY: the installer window's top left corner on the 1280x800 screen)

hw.run       the hardware check on a 1 GB machine with a 6 GB disk: amber rows (memory, Wi-Fi) and a red one (disk), Continue is dead
install.run  a REAL install onto the blank virtual disk, as a person does it: French (AZERTY) found through the keyboard search, a name typed
             with the AZERTY keys, the computer name left at its default, auto-login ticked, a time zone clicked on the map, zram left on
installed.run  the installed disk booted alone (live-run --disk --rootpw): auto-login lands on the desktop, the hostname, keyboard.conf,
             time zone, zram, the install log
fail.run     the install made to fail at step 2 with a root-owned switch, then "Save report": the report in /var/log and on the stick
The window is the one the live user starts from a shell, so its position is the compositor's centring (see the first picture)."""
import os, sys

out, WX, WY = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
REPORTY = int(sys.argv[4]) if len(sys.argv) > 4 else 412   # where the Save report button is (window coordinates)
TZ = sys.argv[5] if len(sys.argv) > 5 else "Asia/Tokyo"
PW = "flfsinstall1"
TOKYO = (910, 283)   # on the map (window coordinates); the zone the click picks is checked on the installed system
AZ = {"a": "q", "q": "a", "z": "w", "w": "z", "m": "semicolon", " ": "spc", "-": "6", ".": "shift-semicolon"}


def az_keys(text):
    k = []
    for ch in text:
        if ch in AZ:
            k.append(AZ[ch])
        elif ch.isdigit():
            k.append("shift-" + ch)
        elif ch.isupper():
            k.append("shift-" + AZ.get(ch.lower(), ch.lower()))
        else:
            k.append(ch)
    return "@keys " + " ".join(k)


def click(x, y, wait=1.0):
    return ["@mouse %d %d" % (WX + x, WY + y), "@click", "@wait %s" % wait]


def cont(wait=2.0):
    return click(973, 682, wait)


HEAD = """@desktop
@ok session environment copied from the panel :: tr '\\0' '\\n' < /proc/$(pgrep -u tester -x flpanel | head -1)/environ | grep -E '^[A-Z_]+=[A-Za-z0-9_/:.@,=+-]*$' > /tmp/sessenv && grep -q WAYLAND_DISPLAY /tmp/sessenv && chmod 644 /tmp/sessenv
@ok the live system runs zram (compressed swap in RAM) :: grep -q '^/dev/zram0' /proc/swaps
@ok the zram device is zstd (the kernel has ZRAM_BACKEND_ZSTD) :: grep -q '\\[zstd\\]' /sys/block/zram0/comp_algorithm
@ok the target disk is /dev/vda and blank :: [ -b /dev/vda ] && ! sfdisk -d /dev/vda 2>/dev/null | grep -q start=
su -s /bin/sh tester -c 'set -a; . /tmp/sessenv; setsid flinstall >/tmp/fi.log 2>&1 </dev/null &'
@waitok 30 the installer runs :: pgrep -u tester -x flinstall
@wait 5
""".splitlines()


def shot(name):
    return "@shot @OUT@/%s.ppm" % name


def write(name, lines):
    with open(os.path.join(out, name), "w") as f:
        f.write("\n".join(lines) + "\n")


# ---- hw: the check with amber and red rows ----------------------------------------------------------------------------------------
L = list(HEAD)
L += [shot("hw-00-language")] + cont() + [shot("hw-01-keyboard")] + cont() + [shot("hw-02-wifi")] + cont(1.0)
L += ["@wait 6", shot("hw-03-check")]
L += click(973, 682, 1.5) + [shot("hw-04-check-after-continue")]
L += ["@shotsame @OUT@/hw-03-check.ppm @OUT@/hw-04-check-after-continue.ppm 60 0 0 1280 740"]
L += ["@ok the helper's hardware check ran and found the small disk red :: pgrep -u tester -x flinstall >/dev/null && printf 'hwcheck\\nquit\\n' | /usr/libexec/flinstall-helper --dry-run 2>/dev/null | grep -q $'^HW\\tbad\\tDisk'"]
L += ["@ok the check names the memory, boot mode, graphics, Wi-Fi, battery :: printf 'hwcheck\\nquit\\n' | /usr/libexec/flinstall-helper --dry-run 2>/dev/null | grep -c $'^HW\\t' | grep -qx 8",
      "@ok UEFI is detected :: printf 'hwcheck\\nquit\\n' | /usr/libexec/flinstall-helper --dry-run 2>/dev/null | grep -q $'^HW\\tok\\tBoot mode'",
      "printf 'hwcheck\\nquit\\n' | /usr/libexec/flinstall-helper --dry-run 2>/dev/null | grep '^HW'"]
L += ["@ok power off :: (sleep 2; poweroff) >/dev/null 2>&1 &", "@poweroffwait 90"]
write("hw.run", L)

# ---- install: the real thing -------------------------------------------------------------------------------------------------------
L = list(HEAD)
L += [shot("i-01-language")] + cont()
L += click(640, 150, 0.5) + ["@type french azerty", "@wait 1.5", shot("i-02-keyboard-search"), "@key ret", "@wait 1"]
L += click(640, 550, 0.5) + ["@keys q w e r t y", "@wait 1", shot("i-03-keyboard-chosen-and-tried")]
L += cont() + [shot("i-04-wifi")] + cont(1.0) + ["@wait 6", shot("i-05-check")] + cont() + ["@wait 1", shot("i-06-disk")] + cont()
L += click(438, 170, 0.5) + [az_keys("Anna Berger")]
L += click(438, 341, 0.5) + [az_keys(PW)]
L += click(438, 417, 0.5) + [az_keys(PW), "@wait 1", shot("i-07-account")]
L += click(669, 239, 0.5) + [shot("i-08-account-autologin")] + cont()
L += click(*TOKYO, wait=1.5) + [shot("i-09-timezone")] + cont(4.0) + [shot("i-10-summary")]
L += click(944, 682, 0.5) + ["@wait 25", shot("i-11-progress")]
L += ["@waitok 1500 the install finished (DONE in the log) :: grep -q 'DONE' /run/flinstall.log", "@wait 3", shot("i-12-done")]
L += ["@ok the install log exists in the live system with steps and exit codes :: grep -q 'FreeLFS installer log' /run/flinstall.log && grep -q 'STEP' /run/flinstall.log && grep -q 'exit 0 (mkfs.btrfs)' /run/flinstall.log",
      "@ok the log does not hold the password :: ! grep -q %s /run/flinstall.log" % PW,
      "@ok the disk got an ESP and a root partition :: sfdisk -l /dev/vda | grep -q 'EFI System' && sfdisk -l /dev/vda | grep -q 'Linux root'",
      "sed -n 1,12p /run/flinstall.log; tail -n 8 /run/flinstall.log",
      "@ok power off :: (sleep 2; poweroff) >/dev/null 2>&1 &", "@poweroffwait 90"]
write("install.run", L)

# ---- installed: the disk alone -----------------------------------------------------------------------------------------------------
L = [
    "@waitok 240 auto-login: anna's desktop (flpanel) came up without anybody touching the login screen :: pgrep -u anna -x flpanel",
    "@wait 8", shot("n-01-first-desktop-after-autologin"),
    "@ok no login screen is running (flgreet-ui is gone) :: ! pgrep -x flgreet-ui",
    "@ok the login was automatic, once (marker) :: test -e /run/flgreet-autologin-done",
    "@ok /etc/flgreet.conf is root's and has autologin=anna :: grep -qx 'autologin=anna' /etc/flgreet.conf && [ \"$(stat -c %u /etc/flgreet.conf)\" = 0 ]",
    "@ok the session runs as anna (compositor and panel) :: pgrep -u anna -x flcomp && pgrep -u anna -x flpanel",
    "@ok the hostname is anna-freelfs (kernel, /etc/hostname, /etc/hosts) :: [ \"$(hostname)\" = anna-freelfs ] && [ \"$(cat /etc/hostname)\" = anna-freelfs ] && grep -qx '127.0.1.1  anna-freelfs' /etc/hosts && grep -q localhost /etc/hosts",
    "@ok keyboard.conf has LAYOUT=fr and VARIANT=azerty :: [ \"$(cat /etc/keyboard.conf)\" = \"$(printf 'LAYOUT=fr\\nVARIANT=azerty')\" ]",
    "@ok the time zone is the one clicked on the map (%s) :: [ \"$(readlink /etc/localtime)\" = /usr/share/zoneinfo/%s ] && [ \"$(cat /etc/timezone)\" = %s ]" % (TZ, TZ, TZ),
    "@ok zram is active as swap :: grep -q '^/dev/zram0' /proc/swaps",
    "@ok zram uses zstd :: grep -q '\\[zstd\\]' /sys/block/zram0/comp_algorithm",
    "@ok vm.swappiness is 100 with zram :: [ \"$(cat /proc/sys/vm/swappiness)\" = 100 ]",
    "@ok zram is half the RAM, at most 8 GiB :: s=$(awk '/zram0/ {print $3}' /proc/swaps); m=$(awk '/MemTotal/ {print $2}' /proc/meminfo); [ $s -gt $((m*45/100)) ] && [ $s -lt $((m*55/100)) ]",
    "@ok /var/log/flinstall.log exists, with the steps and the exit codes :: grep -q 'FreeLFS installer log' /var/log/flinstall.log && grep -q 'STEP' /var/log/flinstall.log && grep -q 'exit 0 (mkfs.fat)' /var/log/flinstall.log",
    "@ok the log has no password :: ! grep -q %s /var/log/flinstall.log" % PW,
    "@ok the account: anna, uid 1000, group users :: id anna | grep -q 'uid=1000(anna) gid=999(users)'",
    "@ok no live user is left :: [ \"$(grep -c '^tester:' /etc/passwd)\" = 0 ]",
    "@ok the root file system is btrfs @ with @home :: grep -q ' / btrfs' /proc/mounts && grep -q 'subvol=/@home' /proc/mounts",
    "cat /etc/hostname /etc/keyboard.conf /etc/flgreet.conf; readlink /etc/localtime; cat /proc/swaps; cat /proc/sys/vm/swappiness; head -n 4 /var/log/flinstall.log",
    # the installed system has no console=ttyS0: its shutdown messages are not on the serial port, so no @poweroffwait
    "@ok power off :: (sleep 2; poweroff) >/dev/null 2>&1 &", "@wait 15",
]
write("installed.run", L)

# ---- fail: the switch, then Save report ----------------------------------------------------------------------------------------------
L = list(HEAD)
L += ["@ok arm the test switch: fail at step 2 (root-owned /run/flinstall.fail) :: echo 2 > /run/flinstall.fail && chmod 644 /run/flinstall.fail"]
L += cont(1.5) + cont(1.5) + cont(1.5) + ["@wait 6", shot("f-01-check")] + cont() + ["@wait 1"] + cont()   # language, keyboard, wifi, check, disk
L += click(438, 170, 0.5) + ["@type Anna Berger"]
L += click(438, 341, 0.5) + ["@type " + PW]
L += click(438, 417, 0.5) + ["@type " + PW, "@wait 1"] + cont()
L += click(*TOKYO, wait=1.0) + cont(4.0) + [shot("f-02-summary")]
L += click(944, 682, 0.5)
L += ["@waitok 600 the install stopped at the switch (FAIL in the log) :: grep -q '^.*FAIL' /run/flinstall.log", "@wait 4", shot("f-03-failed")]
L += ["@ok the log has the reason :: grep -q 'stopping on purpose' /run/flinstall.log",
      "@ok no report exists yet :: ! ls /var/log/flinstall-report-*.txt 2> /dev/null"]
L += click(324, REPORTY, 0.5) + ["@waitok 60 the report was written in /var/log :: ls /var/log/flinstall-report-*.txt", "@wait 3", shot("f-04-report-saved")]
L += ["@ok the report holds the log, the hardware check, lsblk and dmesg :: f=$(ls /var/log/flinstall-report-*.txt | tail -n 1); grep -q 'stopping on purpose' $f && grep -q '==== hardware check' $f && grep -q '==== disks' $f && grep -q '==== dmesg' $f && grep -q 'FreeLFS installer log' $f",
      "@ok the report is not world readable :: f=$(ls /var/log/flinstall-report-*.txt | tail -n 1); [ \"$(stat -c %a $f)\" = 640 ]",
      "@ok a copy is on the stick (freelfs-reports/) and identical :: d=$(flmount list | awk -F'\\t' '$6 == \"boot\" {print $5; exit}'); f=$(ls /var/log/flinstall-report-*.txt | tail -n 1); cmp $f $d/freelfs-reports/$(basename $f)",
      "@ok the report has no password :: ! grep -q %s $(ls /var/log/flinstall-report-*.txt | tail -n 1)" % PW,
      "ls -l /var/log/flinstall-report-*.txt; head -n 30 $(ls /var/log/flinstall-report-*.txt | tail -n 1)",
      "@ok disarm :: rm -f /run/flinstall.fail",
      "@ok power off :: (sleep 2; poweroff) >/dev/null 2>&1 &", "@poweroffwait 90"]
write("fail.run", L)
