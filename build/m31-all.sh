#!/bin/bash
# Alpha round A2b part 1: start menu right-click menu, program shortcuts on the desktop, drag from the start menu, sharp icon corners,
# the description ellipsis, flat sidebar icons in Themes/Files/Settings, no empty row on the Settings Display page.
#
#   build/m31-all.sh TWIN.iso
#
# TWIN is the serial twin of the A2b ISO (53-iso.sh --cmdline "console=ttyS0,115200", FLFS_DEV_ROOT=1). Steps:
#   host     m31/host.sh: the changed programs compile without warnings against the rootfs sysroot, every flat icon draws (m31/flat_test.c)
#   shots    as the live user on the real desktop: m31/shots.cmds (ellipsis, right-click menu, Add to desktop, shortcut icon/name from
#            $XDG_RUNTIME_DIR/flpanel-desktop.list, double click, Remove from desktop, Pin/Unpin, drag onto desktop and taskbar, sidebars),
#            then m31/pix.py reads the screenshots (corners, ellipsis, sidebar icon pixels, the Display page gap)
# The negative control is the A2c twin: NEG=OLD.iso runs "shots" against it; the guest checks and the pixel checks must FAIL (it has no
# Add to desktop, rounded corners, line-style sidebar icons, the empty row). Logs: $OUT (default ~/freelfs-work/scratch/m31), table:
# $OUT/table.txt. STEPS="host" runs some. QEMU 1G, one VM at a time.
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd)
cd "$here/.." || exit 1
twin=${1:-}
out=${OUT:-$HOME/freelfs-work/scratch/m31}
only=${STEPS:-}
want() { [ -z "$only" ] || [[ " $only " == *" $1 "* ]]; }
mkdir -p "$out"
: > "$out/table.txt"
row() { printf '%-18s %-8s %5d s   %s\n' "$1" "$2" "$3" "$4" | tee -a "$out/table.txt"; }
suite() { local n=$1; shift; local t0=$SECONDS r; if "$@" > "$out/$n.log" 2>&1; then r=PASS; else r=FAIL; fi; row "$n" "$r" $((SECONDS - t0)) "$out/$n.log"; }
ENVSTR='export XDG_RUNTIME_DIR=/run/user/1000 WAYLAND_DISPLAY=wayland-0 DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/1000/bus;'
want host && suite host bash "$here/m31/host.sh"
[ -n "$twin" ] && [ -f "$twin" ] || { for n in shots shots-pixels; do row $n "NOT RUN" 0 "no TWIN.iso given"; done; exit 0; }
run_vm() { # run_vm NAME ISO OUTDIR : fill the cmds file and boot
	local n=$1 iso=$2 o=$3
	mkdir -p "$o"
	sed "s|@OUT@|$o|g; s|@HERE@|$here/m31|g; s|@ENV@|$ENVSTR|g" "$here/m31/$n.cmds" > "$o/$n.run"
	( ulimit -v 4000000; nice -n 10 flock "$HOME/freelfs-work/.rootfs.lock" python3 -u "$here/live-run.py" --mem 1G --iso "$iso" "$o/$n.run" -- -device usb-tablet ${QX:-} )
}
if want shots; then
	suite shots run_vm shots "$twin" "$out"
	suite shots-pixels python3 -I "$here/m31/pix.py" "$out"
fi
if [ -n "${NEG:-}" ] && [ -f "$NEG" ] && want shots; then	# must FAIL: the old desktop
	mkdir -p "$out/neg"
	run_vm shots "$NEG" "$out/neg" > "$out/neg-shots.log" 2>&1
	python3 -I "$here/m31/pix.py" "$out/neg" > "$out/neg-pixels.log" 2>&1
	nfail=$(grep -c '^FAIL' "$out/neg-pixels.log")
	gfail=$(grep -c '^FAIL\|NOT ok' "$out/neg-shots.log")
	if [ "$nfail" -ge 5 ] && [ "$gfail" -ge 3 ]; then r="PASS (the old system fails $nfail pixel checks and $gfail guest checks, as it must)"; else r="FAIL (the control passed: the tests cannot fail; $nfail pixel failures, $gfail guest failures)"; fi
	row neg-shots "${r%% *}" 0 "$r"
fi
