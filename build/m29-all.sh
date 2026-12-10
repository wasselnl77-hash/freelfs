#!/bin/bash
# Alpha round A2c part 1: copy buttons in FreeBWS, terminal TUIs in flterm, one set of home folders, General Manager uptime.
#
#   build/m29-all.sh TWIN.iso
#
# TWIN is the serial twin of the A2c ISO. Steps:
#   host      make check in src/flterm (the emulator, the key encoders and boxdraw.c into a pixel buffer), the General Manager
#             data tests (fmt_uptime), the fluserdir.h helper (XDG file, Name, name, nothing)
#   tui       flterm through the real UI: box-drawing borders and full blocks are exact pixels (no gaps between rows), vim, top,
#             less and fastfetch work with the keyboard, a failing -e command keeps its window and says why
#   clipbtn   FreeBWS: a button doing navigator.clipboard.writeText and one doing document.execCommand('copy'); the text is
#             pasted into fledit (the desktop clipboard)
#   folders   a fresh home has Desktop Documents Downloads Music Pictures Videos and user-dirs.dirs, no lower-case twins, and Print
#             saves into ~/Pictures; Files' sidebar shows them (screenshot)
# The negative control for tui and clipbtn is an older twin (C1): its flterm / FreeBWS must FAIL those steps (NEG=OLD.iso).
# Logs: $OUT (default ~/freelfs-work/scratch/m29), table: $OUT/table.txt. STEPS="tui clipbtn" runs some. QEMU 1G, one VM at a time.
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd)
cd "$here/.." || exit 1
twin=${1:-}
out=${OUT:-$HOME/freelfs-work/scratch/m29}
only=${STEPS:-}
want() { [ -z "$only" ] || [[ " $only " == *" $1 "* ]]; }
mkdir -p "$out"
: > "$out/table.txt"
row() { printf '%-16s %-8s %5d s   %s\n' "$1" "$2" "$3" "$4" | tee -a "$out/table.txt"; }
suite() { local n=$1; shift; local t0=$SECONDS r; if "$@" > "$out/$n.log" 2>&1; then r=PASS; else r=FAIL; fi; row "$n" "$r" $((SECONDS - t0)) "$out/$n.log"; }
ENVSTR='export XDG_RUNTIME_DIR=/run/user/1000 WAYLAND_DISPLAY=wayland-0 DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/1000/bus;'
want host && suite host bash "$here/m29/host.sh"
[ -n "$twin" ] && [ -f "$twin" ] || { for n in tui clipbtn folders; do row $n "NOT RUN" 0 "no TWIN.iso given"; done; exit 0; }
qemu() { # qemu NAME ISO [live-run args...]
	local n=$1 iso=$2 tag=${3:-$1}; shift 3
	sed "s|@OUT@|$out|g; s|@HERE@|$here/m29|g; s|@ENV@|$ENVSTR|g; s|@REDMIN@|${REDMIN:-0}|g; s|@GREENMIN@|${GREENMIN:-0}|g" "$here/m29/$n.cmds" > "$out/$tag.run"
	suite "$tag" nice -n 10 python3 -u "$here/live-run.py" --mem 1G --iso "$iso" "$@" "$out/$tag.run" -- -device usb-tablet ${QX:-}
}
for n in tui clipbtn folders; do want $n && qemu $n "$twin" $n; done
if [ -n "${NEG:-}" ] && [ -f "$NEG" ]; then	# must FAIL: the old terminal and the old browser
	for n in tui clipbtn; do
		want $n || continue
		sed "s|@OUT@|$out/neg|g; s|@HERE@|$here/m29|g; s|@ENV@|$ENVSTR|g; s|@REDMIN@|${REDMIN:-0}|g; s|@GREENMIN@|${GREENMIN:-0}|g" "$here/m29/$n.cmds" > "$out/neg-$n.run"
		mkdir -p "$out/neg"
		if nice -n 10 python3 -u "$here/live-run.py" --mem 1G --iso "$NEG" "$out/neg-$n.run" -- -device usb-tablet > "$out/neg-$n.log" 2>&1; then r="FAIL (control passed: the test cannot fail)"; else r="PASS (the old system fails, as it must)"; fi
		row "neg-$n" "${r%% *}" 0 "$r"
	done
fi
