#!/bin/bash
# Alpha round A1 (= round 24c): the m25 tests, one table, PASS / FAIL / NOT RUN. Every bug of report-6 has a row.
#
#   build/m25-all.sh TWIN.iso
#
# TWIN is the serial twin of the new ISO (FLFS_DEV_ROOT=1 build/53-iso.sh --cmdline console=ttyS0,115200). Host side:
# m24c/host.sh (flpkg message, flsh PATH, /etc/profile). QEMU, as the live user through real keyboard and mouse input
# (German layout):
#   clip          bug 1+2  fledit <-> fledit, fledit -> terminal, terminal selection/copy/paste (Ctrl+Shift+C/V, Ctrl+C with a
#                          selection, right click, middle click)
#   clipbws       bug 1    FreeBWS <-> desktop clipboard both ways
#   path          bug 3+4  typed URLs (three Shift styles), curl, flpkg install apt/nix then run the program in the SAME terminal
#                          (real network, long: containers and nixpkgs)
#   fledit-stick  bug 5    Ventoy-style stick + "Load into RAM": new file, over it, again
#   fledit-fail   bug 5a   a save that cannot work keeps the text and offers "Save to Home"
#   store         bug 6    the Software Store installs a small app from Flathub and a Nix package (real network, UI clicks)
#   firefox       bug 7    Firefox from Flathub: maximize button, double click, restore size, the upload picker (real network;
#                          the Flatpak data is on a second disk image, FF_IMG, built once and reused)
# Logs: $OUT (default ~/freelfs-work/scratch/m25), table: $OUT/table.txt. STEPS="clip path" runs some.
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd)
cd "$here/.." || exit 1
twin=${1:-}
out=${OUT:-$HOME/freelfs-work/scratch/m25}
only=${STEPS:-}
want() { [ -z "$only" ] || [[ " $only " == *" $1 "* ]]; }
mkdir -p "$out"
: > "$out/table.txt"
row() { printf '%-16s %-14s %5d s   %s\n' "$1" "$2" "$3" "$4" | tee -a "$out/table.txt"; }
suite() { # suite NAME CMD...
	local n=$1; shift
	local t0=$SECONDS r
	if "$@" > "$out/$n.log" 2>&1; then r=PASS; else r="FAIL"; fi
	row "$n" "$r" $((SECONDS - t0)) "$out/$n.log"
}
want host && suite host bash build/m24c/host.sh
[ -n "$twin" ] && [ -f "$twin" ] || { for n in clip clipbws path fledit-stick fledit-fail store firefox; do row $n "NOT RUN" 0 "no TWIN.iso given"; done; exit 0; }
qemu() { # qemu NAME MEM [live-run args...]  (the cmds file is build/m24c/NAME.cmds)
	local n=$1 mem=$2; shift 2
	local d=m24c; [ -f "$here/m25/$n.cmds" ] && d=m25
	sed "s|@OUT@|$out|g; s|@HERE@|$here/m24c|g" "$here/$d/$n.cmds" > "$out/$n.run"
	suite "$n" nice -n 10 python3 -u "$here/live-run.py" --mem "$mem" "$@" "$out/$n.run" -- -device usb-tablet ${QX:-}
}
want clip && qemu clip 1G --iso "$twin"
want clipbws && qemu clipbws 2G --iso "$twin"
want path && qemu path "${M24C_PATH_MEM:-3G}" --iso "$twin"
if want fledit-stick; then
	python3 "$here/m21/mkstick.py" "$twin" "$out/stick-ram.img" --name freelfs-live-r24.iso --extra flive.toram=1 > /dev/null &&
		qemu fledit-stick 3G --stick "$out/stick-ram.img"
fi
want fledit-fail && qemu fledit-fail 1G --iso "$twin"
if want store; then
	img=$out/store-flatpak.img
	rm -f "$img" && truncate -s 5G "$img" && /sbin/mkfs.ext4 -q -F "$img" &&
		QX="-drive file=$img,if=virtio,format=raw" qemu store 4G --iso "$twin"
fi
if want firefox; then
	img=${FF_IMG:-$HOME/freelfs-work/scratch/m25-ff.img}
	[ -f "$img" ] || { truncate -s 5G "$img" && /sbin/mkfs.ext4 -q -F "$img"; }
	QX="-drive file=$img,if=virtio,format=raw" qemu firefox 4G --iso "$twin"
fi
