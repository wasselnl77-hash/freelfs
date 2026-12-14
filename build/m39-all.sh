#!/bin/bash
# Round A5b: the translations, the Hardware app (flhw) and its helper (flhw-set), flboot's "extra" options.
#   build/m39-all.sh [TWIN.iso]      STEPS="host live install adv" picks steps; OUT= the result folder
# host: the helper's tests, the hardware reading of a fake computer, flboot's menu tests, the translation checks of all 12
# languages. live: the app and the helper in the live session (real UI, screenshots). install + adv: a real install onto a
# virtual disk, then three starts of it: root sets a kernel option and blocks a driver, the next start has both, undo,
# the start after that is back to normal.
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd)
cd "$here/.." || exit 1
twin=${1:-}
out=${OUT:-$HOME/freelfs-work/scratch/m39}
only=${STEPS:-}
want() { [ -z "$only" ] || [[ " $only " == *" $1 "* ]]; }
mkdir -p "$out"
: > "$out/table.txt"
row() { printf '%-18s %-8s %5d s   %s\n' "$1" "$2" "$3" "$4" | tee -a "$out/table.txt"; }
suite() { local n=$1; shift; local t0=$SECONDS r; if "$@" > "$out/$n.log" 2>&1; then r=PASS; else r=FAIL; fi; row "$n" "$r" $((SECONDS - t0)) "$out/$n.log"; }
host() {
	src/flhw/tests/set-test.sh || return 1
	src/flhw/tests/hw-test.sh || return 1
	FONT=${FONT:-$HOME/freelfs-work/rootfs-x86_64/.bootstrap/pkg/root/usr/share/consolefonts/Lat2-Terminus16.psfu.gz} \
		bash src/flboot/tests/menu-test.sh || return 1
	local l r=0
	for l in de en_GB fr es it pt_BR nl pl cs sv tr; do
		python3 -I build/i18n-check.py "$l" --full | tail -2 | tee /dev/stderr | grep -q '^0 error' || r=1
	done
	python3 -I build/i18n-extract.py --check || r=1
	return $r
}
want host && suite host host
[ -n "$twin" ] && [ -f "$twin" ] || { for n in live install adv; do row $n "NOT RUN" 0 "no TWIN.iso given"; done; exit 0; }
vm() { # vm CMDS OUTDIR [live-run args...]
	local c=$1 o=$2; shift 2
	mkdir -p "$o"
	sed "s|@OUT@|$o|g" "$c" > "$o/$(basename "$c" .cmds).run"
	( ulimit -v 6000000; nice -n 10 flock "$HOME/freelfs-work/.rootfs.lock" python3 -u "$here/live-run.py" --mem 2G "$@" "$o/$(basename "$c" .cmds).run" -- -device usb-tablet )
}
want live && suite live vm "$here/m39/live.cmds" "$out/live" --iso "$twin"
if want install; then
	inst() {
		local o=$out/inst
		mkdir -p "$o"
		python3 build/m21/mkstick.py "$twin" "$o/stick.img" --name freelfs-live-m37.iso >/dev/null || return 1
		rm -f "$o/target.img"; truncate -s 16G "$o/target.img"
		sed "s|@OUT@|$o|g" "$here/m39/install.cmds" > "$o/install.run"
		( ulimit -v 6000000; nice -n 10 flock "$HOME/freelfs-work/.rootfs.lock" python3 -u "$here/live-run.py" --mem 2G --stick "$o/stick.img" \
			"$o/install.run" -- -device usb-tablet -drive "file=$o/target.img,format=raw,if=virtio" -no-reboot ) || return 1
		rm -f "$o/stick.img"
	}
	suite install inst
fi
if want adv; then
	adv() {
		local n o=$out/inst
		vm "$here/m39/installed.cmds" "$out/installed" --disk "$o/target.img" --rootpw flfsinstall1 || return 1
		for n in adv1 adv2 adv3; do
			vm "$here/m39/$n.cmds" "$out/$n" --disk "$o/target.img" --rootpw flfsinstall1 || return 1
		done
	}
	suite adv adv
fi
