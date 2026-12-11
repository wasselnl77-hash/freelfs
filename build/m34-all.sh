#!/bin/bash
# Alpha round A3 part 1: sleep, wake, lock first, lid, power button, idle and battery sleep, menus at the pointer, Settings > Power.
#
#   build/m34-all.sh TWIN.iso
#
# Steps: host (flpower unit test with a made-up /sys/power, the programs compile, the flcomp lock/lid test),
#        vm   (m34/run.cmds in QEMU with S3: PIIX4_PM.disable_s3=0; wake with the monitor's system_wakeup),
#        pix  (m34/pix.py on the screendumps).
# NEG=OLD.iso (the A2b twin) runs the same commands against a system without sleep: the VM run and the pixel checks must FAIL.
# Logs and the table: $OUT (default ~/freelfs-work/scratch/m34), table.txt. QEMU 1G, one VM at a time.
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd)
cd "$here/.." || exit 1
twin=${1:-}
out=${OUT:-$HOME/freelfs-work/scratch/m34}
only=${STEPS:-}
want() { [ -z "$only" ] || [[ " $only " == *" $1 "* ]]; }
mkdir -p "$out"
: > "$out/table.txt"
row() { printf '%-18s %-8s %5d s   %s\n' "$1" "$2" "$3" "$4" | tee -a "$out/table.txt"; }
suite() { local n=$1; shift; local t0=$SECONDS r; if "$@" > "$out/$n.log" 2>&1; then r=PASS; else r=FAIL; fi; row "$n" "$r" $((SECONDS - t0)) "$out/$n.log"; }
R=$HOME/freelfs-work/rootfs-x86_64
host() {
	( cd src/flpanel && cc -std=c17 -D_GNU_SOURCE -Wall -Wextra -O2 -o flpower flpower.c && ./tests/power.sh ) || return 1
	gcc --sysroot=$R -O2 -Wall -Werror -o "$out/lid" "$here/m34/lid.c" || return 1
}
want host && suite host host
[ -f "$out/lid" ] || gcc --sysroot=$R -O2 -Wall -o "$out/lid" "$here/m34/lid.c"
[ -n "$twin" ] && [ -f "$twin" ] || { for n in vm pix; do row $n "NOT RUN" 0 "no TWIN.iso given"; done; exit 0; }
run_vm() { # run_vm ISO OUTDIR
	local iso=$1 o=$2
	mkdir -p "$o"
	sed "s|@OUT@|$o|g; s|@HERE@|$here/m34|g; s|@LID@|$out/lid|g" "$here/m34/run.cmds" > "$o/run.run"
	( ulimit -v 4000000; nice -n 10 flock "$HOME/freelfs-work/.rootfs.lock" python3 -u "$here/live-run.py" --mem 1G --iso "$iso" "$o/run.run" -- -device usb-tablet -global PIIX4_PM.disable_s3=0 )
}
if want vm; then
	suite vm run_vm "$twin" "$out"
	suite pix python3 -I "$here/m34/pix.py" "$out"
fi
if [ -n "${NEG:-}" ] && [ -f "$NEG" ] && want vm; then
	mkdir -p "$out/neg"
	run_vm "$NEG" "$out/neg" > "$out/neg-vm.log" 2>&1
	python3 -I "$here/m34/pix.py" "$out/neg" > "$out/neg-pix.log" 2>&1
	nfail=$(grep -c '^FAIL' "$out/neg-pix.log")
	gfail=$(grep -c '^NOT ok\|^FAIL' "$out/neg-vm.log")
	if [ "$nfail" -ge 3 ] && [ "$gfail" -ge 6 ]; then r="PASS (the A2b system fails $nfail pixel checks and $gfail guest checks, as it must)"; else r="FAIL (the control passed: $nfail pixel failures, $gfail guest failures)"; fi
	row neg "${r%% *}" 0 "$r"
fi
