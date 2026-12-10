#!/bin/bash
# Alpha round A2.1: several FreeLFS ISOs on one Ventoy-style stick.
#
#   build/m28-all.sh TWIN.iso [OLD.iso]
#
# TWIN is the serial twin of the A2.1 ISO. OLD (default ~/freelfs-work/freelfs-live-r24.iso) is an older FreeLFS ISO.
# The stick (build/m21/mkstick.py) holds OLD as freelfs-live.iso (first in the directory and dated NEWER than TWIN: the trap)
# and TWIN as freelfs-live-a21.iso. Steps:
#   id        the system booted from the stick must be TWIN's (live/build-id = flive.id of the boot, loop device on
#             freelfs-live-a21.iso, fldev exists), and the console must show the "found 2 ISOs" and "skipping" lines
#   fallback  flive.id= (empty) switches the id off: flinitrd must take the NEWEST ISO (OLD here, the wrong one: the
#             negative control that shows the trap works) and log both candidates
# Memory: QEMU 1G, one VM at a time. Logs: $OUT (default ~/freelfs-work/scratch/a21), table: $OUT/table.txt
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd)
cd "$here/.." || exit 1
twin=${1:?usage: m28-all.sh TWIN.iso [OLD.iso]}
old=${2:-$HOME/freelfs-work/freelfs-live-r24.iso}
out=${OUT:-$HOME/freelfs-work/scratch/a21}
mkdir -p "$out"; : > "$out/table.txt"
row() { printf '%-12s %-8s %s\n' "$1" "$2" "$3" | tee -a "$out/table.txt"; }
# kind: id (trap stick, id on), fallback (old ISO older, id off: newest wins = A2.1), control (trap stick, id off: the
# newest is the OLD ISO, so the r24 root boots; its serial console cannot log in, so only the console log is judged)
for kind in id fallback control; do
	extra=""; date=2026-12-05
	[ $kind = fallback ] && { extra="flive.id="; date=2026-11-01; }
	[ $kind = control ] && extra="flive.id="
	cmds=$kind; [ $kind = control ] && cmds=fallback
	python3 build/m21/mkstick.py "$twin" "$out/$kind.stick" --name freelfs-live-a21.iso --first "$old:freelfs-live.iso:$date" --free 100 ${extra:+--extra "$extra"} > "$out/$kind.mk.log" 2>&1 || { row $kind FAIL "mkstick: $out/$kind.mk.log"; continue; }
	if timeout 900 nice -n 10 python3 -u build/live-run.py --mem 1G --stick "$out/$kind.stick" "build/m28/$cmds.cmds" > "$out/$kind.out" 2>&1; then r=PASS; else r=FAIL; fi
	[ $kind = control ] && r=n/a
	cp "$HOME/freelfs-work/logs/live-run.log" "$out/$kind-console.log"
	row "$kind" "$r" "$out/$kind.out"
	rm -f "$out/$kind.stick"
done
chk() { if grep -q "$2" "$out/$1-console.log"; then row "$1-log" PASS "$3"; else row "$1-log" FAIL "$3 (no line /$2/)"; fi; }
chk id 'flinitrd: found 2 ISOs on /dev/sda1 (newest first): /freelfs-live.iso, /freelfs-live-a21.iso; wanted build id: [0-9a-f]\{24\}' "both candidates logged, id wanted"
chk id 'flinitrd: skipping an ISO with build id "none"' "the old ISO is skipped"
chk id 'flinitrd: live system in /freelfs-live-a21.iso' "the A2.1 ISO is used"
chk fallback 'wanted build id: any' "fallback logs the candidates"
chk fallback 'flinitrd: live system in /freelfs-live-a21.iso' "fallback takes the newest (A2.1)"
chk control 'flinitrd: live system in /freelfs-live.iso on' "negative control: without the id the NEWER old ISO wins (the old bug)"
