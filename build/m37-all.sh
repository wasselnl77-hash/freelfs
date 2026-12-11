#!/bin/bash
# Alpha round A4: the installer. A hardware check (green/amber/red), every xkb keyboard layout with a search, computer name and automatic login,
# zram + swappiness, an install log and a failure report. Real installs onto a blank virtual disk, then the installed disk booted.
#
#   build/m37-all.sh TWIN.iso
#
# Steps: host      (libflui + flinstall + helper + flsetup + flgreet built from the tree; the keyboard list test; the window rendered on made-up
#                   /sys trees and its pixels looked at; the helper's image tests on sparse files (hostname, keyboard variant, auto-login file,
#                   zram.conf, install log, refusals, hardware rows, failure switch + report); sh -n of the rc script and the report script)
#        hw        (live, 1 GB, a 6 GB disk: amber and red rows, Continue dead)
#        install   (live, 2 GB, a blank 16 GiB disk: the whole installer, French (AZERTY) via the search, time zone on the map, hostname,
#                   auto-login, zram; a REAL install)
#        installed (that disk booted alone: auto-login lands on the desktop, hostname, keyboard.conf, /etc/localtime, zram + swappiness,
#                   /var/log/flinstall.log)
#        fail      (live from a Ventoy-style stick: the install made to fail at step 2, Save report: report in /var/log and on the stick)
#        pix       (build/m37/pix.py on the screendumps)
# NEG=OLD.iso (the A3.1 twin) runs hw: it has no zram, no hardware check and the old four-layout keyboard: the checks must FAIL.
# M37_WX / M37_WY: the installer window's corner on the screen (default 100 18); M37_REPORTY / M37_TZ: where "Save report" is, the zone the map click picks.
# Logs and the table: $OUT (default ~/freelfs-work/scratch/m37), table.txt. One VM at a time (QEMU 1G/2G), the root lock is held per VM run.
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd)
cd "$here/.." || exit 1
twin=${1:-}
out=${OUT:-$HOME/freelfs-work/scratch/m37}
only=${STEPS:-}
want() { [ -z "$only" ] || [[ " $only " == *" $1 "* ]]; }
mkdir -p "$out"
[ -n "$only" ] || : > "$out/table.txt"
row() { printf '%-18s %-8s %5d s   %s\n' "$1" "$2" "$3" "$4" | tee -a "$out/table.txt"; }
suite() { local n=$1; shift; local t0=$SECONDS r; if "$@" > "$out/$n.log" 2>&1; then r=PASS; else r=FAIL; fi; row "$n" "$r" $((SECONDS - t0)) "$out/$n.log"; }
R=$HOME/freelfs-work/rootfs-x86_64
WX=${M37_WX:-100}; WY=${M37_WY:-18}; REPORTY=${M37_REPORTY:-412}; TZ_=${M37_TZ:-Asia/Tokyo}
export M37_WX=$WX M37_WY=$WY
host() {
	"$here/m37/hostbuild.sh" "$out" || return 1
	local H=$out/hb
	export PKG_CONFIG_SYSROOT_DIR=$R PKG_CONFIG_LIBDIR=$R/usr/lib/pkgconfig
	gcc --sysroot=$R -std=c17 -D_GNU_SOURCE -Wall -Wextra -Werror -I"$here/../src/flui" -o "$H/kbdtest" "$here/m37/kbdtest.c" -L"$H/lib" -lflui -Wl,-rpath-link,$R/usr/lib || return 1
	FL_XKB_LST=$R/usr/share/X11/xkb/rules/evdev.lst "$H/run.sh" "$H/kbdtest" || return 1
	python3 -I "$here/m37/hostwin.py" "$out" || return 1
	sh -n "$here/../config/etc/rc.d/zram" && bash -n "$here/../config/etc/rc.d/rc.sysinit" && sh -n "$here/../src/flinstall/flinstall-report" || return 1
	# the helper (built native: the image test runs FreeLFS's own tools through its loader)
	cc -std=c17 -D_GNU_SOURCE -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -O1 -o "$out/helper-native" "$here/../src/flinstall/helper.c" -lcrypt || return 1
	nice -n 10 "$here/../src/flinstall/tests/image-test.sh" "$out/image-test" "$out/helper-native" || return 1
	# the old tests still pass: the keyboard of flsetup
	( cd "$here/../src/flsetup" && FLUI_PPM="$out/flsetup.ppm" FLUI_PPM_DELAY=800 FL_XKB_LST=$R/usr/share/X11/xkb/rules/evdev.lst FL_KEYBOARD_CONF=/nonexistent "$H/run.sh" "$H/flsetup" ) || true
	[ -s "$out/flsetup.ppm" ] || { echo "FAIL flsetup rendered nothing"; return 1; }
	echo "flsetup renders"
}
want host && suite host host
[ -n "$twin" ] && [ -f "$twin" ] || { for n in hw install installed fail pix; do row $n "NOT RUN" 0 "no TWIN.iso given"; done; exit 0; }
stick() { python3 "$here/m21/mkstick.py" "$1" "$2" --name freelfs-live-m37.iso > /dev/null; }
blank() { rm -f "$1"; truncate -s "$2" "$1"; }
cmds() { python3 "$here/m37/mkcmds.py" "$1" "$WX" "$WY" "$REPORTY" "$TZ_"; for f in hw install installed fail; do sed -i "s|@OUT@|$2|g" "$1/$f.run"; done; }
run_hw() { # run_hw ISO OUTDIR
	local iso=$1 o=$2
	mkdir -p "$o"; cmds "$o" "$o"
	stick "$iso" "$o/stick.img" || return 1
	blank "$o/target.img" 6G
	( ulimit -v 6000000; nice -n 10 flock "$HOME/freelfs-work/.rootfs.lock" python3 -u "$here/live-run.py" --mem 1G --stick "$o/stick.img" "$o/hw.run" -- -device usb-tablet -drive "file=$o/target.img,format=raw,if=virtio" )
	local rc=$?; rm -f "$o/stick.img" "$o/target.img"; return $rc
}
run_install() {
	local iso=$1 o=$2
	mkdir -p "$o"; cmds "$o" "$o"
	stick "$iso" "$o/stick.img" || return 1
	blank "$o/target.img" 16G
	( ulimit -v 6000000; nice -n 10 flock "$HOME/freelfs-work/.rootfs.lock" python3 -u "$here/live-run.py" --mem 2G --stick "$o/stick.img" "$o/install.run" -- -device usb-tablet -drive "file=$o/target.img,format=raw,if=virtio" )
	local rc=$?; rm -f "$o/stick.img"; return $rc
}
run_installed() {
	local o=$2
	[ -f "$o/target.img" ] || { echo "no installed disk (the install run did not leave one)"; return 1; }
	( ulimit -v 6000000; nice -n 10 flock "$HOME/freelfs-work/.rootfs.lock" python3 -u "$here/live-run.py" --mem 2G --disk "$o/target.img" --rootpw flfsinstall1 "$o/installed.run" -- -device usb-tablet )
	local rc=$?; return $rc
}
run_fail() {
	local iso=$1 o=$2
	mkdir -p "$o"; cmds "$o" "$o"
	stick "$iso" "$o/stick.img" || return 1
	blank "$o/target.img" 16G
	( ulimit -v 6000000; nice -n 10 flock "$HOME/freelfs-work/.rootfs.lock" python3 -u "$here/live-run.py" --mem 2G --stick "$o/stick.img" "$o/fail.run" -- -device usb-tablet -drive "file=$o/target.img,format=raw,if=virtio" )
	local rc=$?; rm -f "$o/stick.img" "$o/target.img"; return $rc
}
want hw && suite hw run_hw "$twin" "$out/hw"
want install && suite install run_install "$twin" "$out/install"
want installed && suite installed run_installed "$twin" "$out/install"
want fail && suite fail run_fail "$twin" "$out/fail"
if want pix; then
	mkdir -p "$out/all"
	for d in hw install fail; do cp "$out/$d"/*.ppm "$out/all/" 2> /dev/null; done
	cp "$out/install"/n-*.ppm "$out/all/" 2> /dev/null
	suite pix python3 -I "$here/m37/pix.py" "$out/all"
fi
if [ -n "${NEG:-}" ] && [ -f "$NEG" ] && want neg; then
	mkdir -p "$out/neg"
	run_hw "$NEG" "$out/neg" > "$out/neg-hw.log" 2>&1
	python3 -I "$here/m37/pix.py" "$out/neg" hw > "$out/neg-pix.log" 2>&1
	n1=$(grep -c '^NOT ok\|^FAIL' "$out/neg-hw.log"); n2=$(grep -c '^FAIL' "$out/neg-pix.log")
	if [ "$n1" -ge 4 ] && [ "$n2" -ge 2 ]; then r="PASS (the A3.1 system fails $n1 VM checks and $n2 pixel checks, as it must)"; else r="FAIL (the control passed too much: vm $n1, pix $n2)"; fi
	row neg "${r%% *}" 0 "$r"
fi
