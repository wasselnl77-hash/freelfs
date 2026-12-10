#!/bin/bash
# Alpha round A2c part 2: making the apps look polished.
#
#   build/m30-all.sh TWIN.iso
#
# TWIN is the serial twin of the A2c2 ISO. Steps:
#   host     make check in src/flterm (rounded corners U+256D..2570 as anti-aliased arcs), libflui make check, flcomp place.sh if built
#   shots    the apps as the live user: Files centred, the second Files offset by 32 px, Settings (switches off, on, clicked, focus ring),
#            Themes, General Manager, two terminals, a box with rounded and one with square corners, htop in flterm; the placement
#            from the flcomp log and from the PIXELS (the window's top edge), the app icon in the title bar from pixels, the switch
#            states from pixels (m30/pix.py)
#   files    Files: list view button, sorting by clicking the headers (order read from FLFILES_DEBUG), the status line for one and
#            for several items, the choice remembered across windows, back to the grid
# The negative control is the old twin (A2c part 1): NEG=OLD.iso runs "shots" against it, and its placement, icon, switch and
# rounded-corner checks must FAIL. Logs: $OUT (default ~/freelfs-work/scratch/m30), table: $OUT/table.txt. STEPS="shots" runs some.
# QEMU 1G, one VM at a time.
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd)
cd "$here/.." || exit 1
twin=${1:-}
out=${OUT:-$HOME/freelfs-work/scratch/m30}
only=${STEPS:-}
want() { [ -z "$only" ] || [[ " $only " == *" $1 "* ]]; }
mkdir -p "$out"
: > "$out/table.txt"
row() { printf '%-18s %-8s %5d s   %s\n' "$1" "$2" "$3" "$4" | tee -a "$out/table.txt"; }
suite() { local n=$1; shift; local t0=$SECONDS r; if "$@" > "$out/$n.log" 2>&1; then r=PASS; else r=FAIL; fi; row "$n" "$r" $((SECONDS - t0)) "$out/$n.log"; }
ENVSTR='export XDG_RUNTIME_DIR=/run/user/1000 WAYLAND_DISPLAY=wayland-0 DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/1000/bus;'
want host && suite host bash "$here/m30/host.sh"
[ -n "$twin" ] && [ -f "$twin" ] || { for n in shots shots-pixels files; do row $n "NOT RUN" 0 "no TWIN.iso given"; done; exit 0; }
run_vm() { # run_vm NAME ISO OUTDIR : fill the cmds file and boot
	local n=$1 iso=$2 o=$3
	mkdir -p "$o"
	sed "s|@OUT@|$o|g; s|@HERE@|$here/m30|g; s|@ENV@|$ENVSTR|g" "$here/m30/$n.cmds" > "$o/$n.run"
	( ulimit -v 4000000; nice -n 10 python3 -u "$here/live-run.py" --mem 1G --iso "$iso" "$o/$n.run" -- -device usb-tablet ${QX:-} )
}
if want shots; then
	suite shots run_vm shots "$twin" "$out"
	suite shots-pixels python3 -I "$here/m30/pix.py" "$out"
fi
want files && suite files run_vm files "$twin" "$out"
if [ -n "${NEG:-}" ] && [ -f "$NEG" ] && want shots; then	# must FAIL: the old desktop
	mkdir -p "$out/neg"
	run_vm shots "$NEG" "$out/neg" > "$out/neg-shots.log" 2>&1
	python3 -I "$here/m30/pix.py" "$out/neg" > "$out/neg-pixels.log" 2>&1
	nfail=$(grep -c '^FAIL' "$out/neg-pixels.log")
	if [ "$nfail" -ge 6 ] && grep -q 'FAIL' "$out/neg-shots.log"; then r="PASS (the old system fails $nfail pixel checks and the log checks, as it must)"; else r="FAIL (the control passed: the tests cannot fail; $nfail pixel failures)"; fi
	row neg-shots "${r%% *}" 0 "$r"
fi
