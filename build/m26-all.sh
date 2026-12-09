#!/bin/bash
# Alpha round A1b: flterm (everything a modern terminal needs), the Claude Code and opencode installers + TUIs, the welcome app.
#
#   build/m26-all.sh TWIN.iso
#
# TWIN is the serial twin of the A1b ISO (FLFS_DEV_ROOT=1 build/53-iso.sh --cmdline console=ttyS0,115200). Steps:
#   host        flterm `make check` (byte strings into the emulator, key and mouse encoders; ASan+UBSan), flwelcome builds
#   term        flterm in the real UI: replies, keys (legacy, kitty, modifyOtherKeys), mouse, paste, focus, colours, scrollback,
#               zoom, search, tabs, links
#   welcome     the welcome window at first login: autostart, picture, buttons, hide switch
#   installers  the two curl|bash installers (real network) and both TUIs in flterm (never signs in)
#   regress     m25 clip + path, m10-features 1G
# Logs: $OUT (default ~/freelfs-work/scratch/m26), table: $OUT/table.txt. STEPS="term welcome" runs some.
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd)
cd "$here/.." || exit 1
twin=${1:-}
out=${OUT:-$HOME/freelfs-work/scratch/m26}
only=${STEPS:-}
want() { [ -z "$only" ] || [[ " $only " == *" $1 "* ]]; }
mkdir -p "$out"
: > "$out/table.txt"
row() { printf '%-16s %-8s %5d s   %s\n' "$1" "$2" "$3" "$4" | tee -a "$out/table.txt"; }
suite() { local n=$1; shift; local t0=$SECONDS r; if "$@" > "$out/$n.log" 2>&1; then r=PASS; else r=FAIL; fi; row "$n" "$r" $((SECONDS - t0)) "$out/$n.log"; }
ENVSTR='export XDG_RUNTIME_DIR=/run/user/1000 WAYLAND_DISPLAY=wayland-0 DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/1000/bus;'
want host && suite host make -C src/flterm check
[ -n "$twin" ] && [ -f "$twin" ] || { for n in term welcome installers; do row $n "NOT RUN" 0 "no TWIN.iso given"; done; exit 0; }
qemu() { # qemu NAME MEM [live-run args...]
	local n=$1 mem=$2; shift 2
	sed "s|@OUT@|$out|g; s|@HERE@|$here/m26|g; s|@ENV@|$ENVSTR|g" "$here/m26/$n.cmds" > "$out/$n.run"
	suite "$n" nice -n 10 python3 -u "$here/live-run.py" --mem "$mem" "$@" "$out/$n.run" -- -device usb-tablet ${QX:-}
}
want term && qemu term 1G --iso "$twin"
want welcome && qemu welcome 1G --iso "$twin"
want installers && qemu installers "${M26_MEM:-4G}" --iso "$twin"
if want regress; then
	OUT=$out/m25 STEPS="clip path" bash build/m25-all.sh "$twin" > "$out/regress-m25.log" 2>&1
	grep -E "PASS|FAIL" "$out/m25/table.txt" | while read -r l; do row "regress-$(echo "$l" | cut -d' ' -f1)" "$(echo "$l" | grep -o 'PASS\|FAIL' | head -1)" 0 "$out/m25"; done
fi
