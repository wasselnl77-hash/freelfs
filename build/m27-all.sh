#!/bin/bash
# Alpha round A2: drag and drop, taskbar previews (close button, MPRIS media buttons), dev mode (git, fldev, flpkg build --local),
# Snappel (the Print bar, screen recording).
#
#   build/m27-all.sh TWIN.iso
#
# TWIN is the serial twin of the A2 ISO (FLFS_DEV_ROOT=1 build/53-iso.sh --cmdline console=ttyS0,115200). Steps:
#   host      flcomp tests/dnd.sh (the wl_data_device protocol: start_drag, enter, motion, drop, cancel, actions) and snappel
#             tests/run.sh (the bar, recordings) against a headless flcomp, built against the rootfs by build/m27/host.sh
#   snappel   Print opens the bar, Full screen / Region / Esc, Shift+Print, a recording of a region (red dot in the tray,
#             Print stops it, the MP4 decodes), the default place ~/Videos
#   preview   hover on a taskbar entry: the popup with a picture and the x; the x closes the window; the media strip of
#             flmusic (MPRIS) shows its buttons; play/pause really pauses the player
#   pins      pinned apps on the taskbar: the four default pins, the tooltip of one that is not running, a running pin is the
#             window entry, right-click Pin / Unpin writes panel_pinned=
#   desktop   icons without a tile: normal, hover, selected
#   dnd       Files: a drag between two Files windows copies/moves the file; Esc cancels; the file arrives
#   dev       git and fldev are installed; fldev setup clones a (local) repository; flpkg build --local goes through fldev
#   ram       idle memory at 1 GB (free -m used)
#   regress   m26 + m25 clip/path + m10-features 1G
# Logs: $OUT (default ~/freelfs-work/scratch/m27), table: $OUT/table.txt. STEPS="snappel dev" runs some.
# Memory: QEMU runs with 1G (2G for the preview and dev steps), one VM at a time.
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd)
cd "$here/.." || exit 1
twin=${1:-}
out=${OUT:-$HOME/freelfs-work/scratch/m27}
only=${STEPS:-}
want() { [ -z "$only" ] || [[ " $only " == *" $1 "* ]]; }
mkdir -p "$out"
: > "$out/table.txt"
row() { printf '%-16s %-8s %5d s   %s\n' "$1" "$2" "$3" "$4" | tee -a "$out/table.txt"; }
suite() { local n=$1; shift; local t0=$SECONDS r; if "$@" > "$out/$n.log" 2>&1; then r=PASS; else r=FAIL; fi; row "$n" "$r" $((SECONDS - t0)) "$out/$n.log"; }
ENVSTR='export XDG_RUNTIME_DIR=/run/user/1000 WAYLAND_DISPLAY=wayland-0 DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/1000/bus;'
want host && suite host bash "$here/m27/host.sh"
[ -n "$twin" ] && [ -f "$twin" ] || { for n in snappel dnd pins desktop ram preview dev; do row $n "NOT RUN" 0 "no TWIN.iso given"; done; exit 0; }
qemu() { # qemu NAME MEM [live-run args...]
	local n=$1 mem=$2; shift 2
	sed "s|@OUT@|$out|g; s|@HERE@|$here/m27|g; s|@ENV@|$ENVSTR|g" "$here/m27/$n.cmds" > "$out/$n.run"
	suite "$n" nice -n 10 python3 -u "$here/live-run.py" --mem "$mem" "$@" "$out/$n.run" -- -device usb-tablet ${QX:-}
}
for n in snappel dnd pins desktop ram; do want $n && qemu $n 1G --iso "$twin"; done
want preview && qemu preview 2G --iso "$twin"	# 17 terminals for the right end of the taskbar
want dev && qemu dev 2G --iso "$twin"
if want regress; then
	OUT=$out/m26 bash build/m26-all.sh "$twin" > "$out/regress-m26.log" 2>&1
	grep -E "PASS|FAIL" "$out/m26/table.txt" | while read -r l; do row "regress-$(echo "$l" | cut -d' ' -f1)" "$(echo "$l" | grep -o 'PASS\|FAIL' | head -1)" 0 "$out/m26"; done
fi
