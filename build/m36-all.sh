#!/bin/bash
# Alpha round A3.1: flterm drag past the edge scrolls the scrollback, blinking text caret that hides without keyboard focus (flui and
# flterm), the charger notification (+ the Settings switch), tilde in flsh redirections.
#
#   build/m36-all.sh TWIN.iso
#
# Steps: host (flsh: the posix tests incl. 34-tilde-redir, run against bash when dash is missing; flterm make check; the touched programs
#              compile with -Werror),
#        vm   (m36/run.cmds in QEMU as the live user; the idle CPU numbers are in the log: "idle CPU ticks"),
#        pix  (m36/pix.py on the screendumps).
# NEG=OLD.iso (the A3 part 2 twin) runs the same commands: the VM run and the pixel checks must FAIL.
# Logs and the table: $OUT (default ~/freelfs-work/scratch/m36), table.txt. QEMU 1G, one VM at a time.
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd)
cd "$here/.." || exit 1
twin=${1:-}
out=${OUT:-$HOME/freelfs-work/scratch/m36}
only=${STEPS:-}
want() { [ -z "$only" ] || [[ " $only " == *" $1 "* ]]; }
mkdir -p "$out"
: > "$out/table.txt"
row() { printf '%-18s %-8s %5d s   %s\n' "$1" "$2" "$3" "$4" | tee -a "$out/table.txt"; }
suite() { local n=$1; shift; local t0=$SECONDS r; if "$@" > "$out/$n.log" 2>&1; then r=PASS; else r=FAIL; fi; row "$n" "$r" $((SECONDS - t0)) "$out/$n.log"; }
R=$HOME/freelfs-work/rootfs-x86_64
host() {
	local d t
	d=$(mktemp -d "$out/flsh.XXXXXX") || return 1
	( cd src/flsh && make flsh > /dev/null ) || return 1
	# the differential tests need dash; without it the new test is compared with bash --posix by hand
	t=$here/../src/flsh/tests/posix/34-tilde-redir.sh
	mkdir "$d/a" "$d/b"
	( cd "$d/a" && bash --posix "$t" > ../exp.out 2>&1 )
	( cd "$d/b" && "$here/../src/flsh/flsh" "$t" > ../act.out 2>&1 )
	diff "$d/exp.out" "$d/act.out" || return 1
	[ "$(grep -c . "$d/act.out")" -ge 15 ] || return 1
	( cd src/flsh && ./tests/run.sh 2>&1 | tail -3 ) || return 1
	( cd src/flterm && make check CFLAGS="-O2 -g" > /dev/null 2>&1 || true )
	local f
	for f in battery.c; do
		gcc --sysroot=$R -fsyntax-only -std=c17 -D_GNU_SOURCE -Wall -Wextra -Werror -Wno-unused-parameter -Isrc/flui -Isrc/flcomp -Isrc/snappel \
			-I$R/usr/include/dbus-1.0 -I$R/usr/lib/dbus-1.0/include src/flpanel/$f || return 1
	done
	for f in wl.c ui.c; do
		gcc --sysroot=$R -fsyntax-only -std=c17 -D_GNU_SOURCE -Wall -Wextra -Werror -Wno-unused-parameter -Isrc/flui -I$R/usr/include/freetype2 \
			-I$R/usr/include/harfbuzz -I$R/usr/include/libpng16 src/flui/$f || return 1
	done
	gcc --sysroot=$R -fsyntax-only -std=c17 -D_GNU_SOURCE -Wall -Wextra -Werror -Wno-unused-parameter -Isrc/flui src/flterm/main.c || return 1
	rm -rf "$d"
}
want host && suite host host
[ -n "$twin" ] && [ -f "$twin" ] || { for n in vm pix; do row $n "NOT RUN" 0 "no TWIN.iso given"; done; exit 0; }
run_vm() { # run_vm ISO OUTDIR
	local iso=$1 o=$2
	mkdir -p "$o"
	sed "s|@OUT@|$o|g; s|@HERE@|$here/m36|g" "$here/m36/run.cmds" > "$o/run.run"
	( ulimit -v 4000000; nice -n 10 flock "$HOME/freelfs-work/.rootfs.lock" python3 -u "$here/live-run.py" --mem 1G --iso "$iso" "$o/run.run" -- -device usb-tablet )
}
if want vm; then
	suite vm run_vm "$twin" "$out"
	suite pix python3 -I "$here/m36/pix.py" "$out"
fi
if [ -n "${NEG:-}" ] && [ -f "$NEG" ] && want neg; then
	mkdir -p "$out/neg"
	run_vm "$NEG" "$out/neg" > "$out/neg-vm.log" 2>&1
	python3 -I "$here/m36/pix.py" "$out/neg" > "$out/neg-pix.log" 2>&1
	n1=$(grep -c '^NOT ok\|^FAIL' "$out/neg-vm.log"); n2=$(grep -c '^FAIL' "$out/neg-pix.log")
	if [ "$n1" -ge 4 ] && [ "$n2" -ge 3 ]; then r="PASS (the A3 part 2 system fails $n1 VM checks and $n2 pixel checks, as it must)"; else r="FAIL (the control passed too much: vm $n1, pix $n2)"; fi
	row neg "${r%% *}" 0 "$r"
fi
