#!/bin/bash
# Alpha round A3 part 2: VM graphics (VMware, VirtualBox kernel drivers, virtio, default), Safe graphics (nomodeset, simpledrm), a failed
# desktop start leaves a report and a message, Realtek Bluetooth pieces, the Bluetooth sleep hook, small polish.
#
#   build/m35-all.sh TWIN.iso
#
# Steps: host   (flfail-report unit test, the flpower hooks test, flcomp/flcrash compile check)
#        std    (-vga std, module/config checks, Bluetooth, the three sleep hooks)
#        vmware (-vga vmware: vmwgfx loads and probes; QEMU refuses the device, see m35/vmware.cmds)      virtio (virtio-vga)      safe (boot menu: Safe graphics, nomodeset)
#        fail   (a Ventoy-style stick image, a made-up "no display": message, report in /var/log and on the stick)
#        pix    (build/m35/pix.py on the screendumps)
# NEG=OLD.iso (the A3 part 1 twin) runs std and fail against a system without any of it: both must FAIL.
# Logs and the table: $OUT (default ~/freelfs-work/scratch/m35), table.txt. QEMU 1G (stick 2G), one VM at a time.
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd)
cd "$here/.." || exit 1
twin=${1:-}
out=${OUT:-$HOME/freelfs-work/scratch/m35}
only=${STEPS:-}
want() { [ -z "$only" ] || [[ " $only " == *" $1 "* ]]; }
mkdir -p "$out"
[ -n "$only" ] || : > "$out/table.txt"
row() { printf '%-18s %-8s %5d s   %s\n' "$1" "$2" "$3" "$4" | tee -a "$out/table.txt"; }
suite() { local n=$1; shift; local t0=$SECONDS r; if "$@" > "$out/$n.log" 2>&1; then r=PASS; else r=FAIL; fi; row "$n" "$r" $((SECONDS - t0)) "$out/$n.log"; }
R=$HOME/freelfs-work/rootfs-x86_64
host() {
	"$here/m35/failreport.sh" || return 1
	"$here/m35/flcomp-host.sh" "$out" || return 1
	( cd src/flpanel && cc -std=c17 -D_GNU_SOURCE -Wall -Wextra -O2 -o flpower flpower.c && ./tests/power.sh ) || return 1
	local f
	for f in drm.c output.c main.c; do
		gcc --sysroot=$R -fsyntax-only -std=c17 -D_GNU_SOURCE -Wall -Wextra -Wshadow -Werror -Wno-unused-parameter -Isrc/flcomp -Isrc/flui \
			-I$R/usr/include/libdrm src/flcomp/$f || return 1
	done
	gcc --sysroot=$R -fsyntax-only -std=c17 -D_GNU_SOURCE -Wall -Wextra -Werror -Wno-unused-parameter -Isrc/flui -I$R/usr/include/libdrm src/flcrash/flcrash.c || return 1
	sh -n src/flcomp/desktop.sh && sh -n src/flmount/flfail-report && sh -n src/flpanel/sleep.d/30-bluetooth || return 1
	# the crash screen with a report (a picture to look at)
	local sysr="--sysroot=$R"
	( cd src/flcrash && gcc $sysr -O2 -std=c17 -D_GNU_SOURCE -I../flui -I$R/usr/include/libdrm -o "$out/flcrash-host" flcrash.c -L$R/usr/lib -lflui -lseat -linput -ldrm -lm -Wl,-rpath-link,$R/usr/lib ) 2> "$out/flcrash-build.log" || return 1
	FLCRASH_PPM="$out/host-flcrash-nodisplay.ppm" "$R/usr/lib/ld-linux-x86-64.so.2" --library-path "$R/usr/lib" "$out/flcrash-host" --demo NO-DISPLAY --report "/var/log/flfail-20261211-120000.txt /drives/Ventoy/freelfs-reports/flfail-20261211-120000.txt" --size 1280x800 || return 1
	[ -s "$out/host-flcrash-nodisplay.ppm" ]
}
want host && suite host host
[ -n "$twin" ] && [ -f "$twin" ] || { for n in std vmware virtio safe fail pix; do row $n "NOT RUN" 0 "no TWIN.iso given"; done; exit 0; }
mkcmds() { # mkcmds NAME TAG [parts...]: head + common + tail
	local n=$1 tag=$2
	{ cat "$here/m35/$n.head" 2> /dev/null; sed "s|@TAG@|$tag|g" "$here/m35/common.cmds"; cat "$here/m35/$n.tail" 2> /dev/null; } | sed "s|@OUT@|$3|g"
}
run_vm() { # run_vm NAME ISO OUTDIR [LIVE-RUN ARGS before --] -- [QEMU ARGS]
	local n=$1 iso=$2 o=$3; shift 3
	local pre=() qa=()
	while [ $# -gt 0 ] && [ "$1" != -- ]; do pre+=("$1"); shift; done
	[ "${1:-}" = -- ] && { shift; qa=("$@"); }
	mkdir -p "$o"
	( ulimit -v 4000000; nice -n 10 flock "$HOME/freelfs-work/.rootfs.lock" python3 -u "$here/live-run.py" --mem 1G --iso "$iso" "${pre[@]}" "$o/$n.run" -- -device usb-tablet "${qa[@]}" )
}
S3="-global PIIX4_PM.disable_s3=0"
if want std; then
	mkcmds std std "$out" "$out" > "$out/std.run"
	suite std run_vm std "$twin" "$out" -- $S3
fi
if want vmware; then
	sed "s|@OUT@|$out|g" "$here/m35/vmware.cmds" > "$out/vmware.run"
	suite vmware run_vm vmware "$twin" "$out" -- -vga vmware
fi
if want virtio; then
	mkcmds virtio virtio "$out" > "$out/virtio.run"
	suite virtio run_vm virtio "$twin" "$out" -- -vga none -device virtio-vga
fi
if want safe; then
	{ cat "$here/m35/safe.cmds" | sed "s|@OUT@|$out|g"; sed "s|@TAG@|safe|g; s|@OUT@|$out|g" "$here/m35/common.cmds" | grep -v '^@desktop'; } > "$out/safe.run"
	suite safe run_vm safe "$twin" "$out" --bootkeys "${SAFE_KEYS:-1:spc,1.5:spc,2:spc,2.5:spc,3:spc,3.5:spc,4:spc,4.5:spc,5:spc,6:spc,6.5:down,6.8:down,7.1:down,7.6:ret}"
fi
stick() { python3 "$here/m21/mkstick.py" "$twin" "$out/stick.img" --name freelfs-live-m35.iso > /dev/null; }
run_fail() { # run_fail ISO OUTDIR
	local iso=$1 o=$2
	mkdir -p "$o"
	python3 "$here/m21/mkstick.py" "$iso" "$o/stick.img" --name freelfs-live-m35.iso > /dev/null || return 1
	sed "s|@OUT@|$o|g" "$here/m35/fail.cmds" > "$o/fail.run"
	( ulimit -v 4000000; nice -n 10 flock "$HOME/freelfs-work/.rootfs.lock" python3 -u "$here/live-run.py" --mem 2G --stick "$o/stick.img" "$o/fail.run" -- -device usb-tablet )
}
want fail && suite fail run_fail "$twin" "$out"
if want pix; then
	suite pix python3 -I "$here/m35/pix.py" "$out"
fi
if [ -n "${NEG:-}" ] && [ -f "$NEG" ] && want neg; then
	mkdir -p "$out/neg"
	mkcmds std std "$out/neg" > "$out/neg/std.run"
	run_vm std "$NEG" "$out/neg" -- $S3 > "$out/neg-std.log" 2>&1
	run_fail "$NEG" "$out/neg" > "$out/neg-fail.log" 2>&1
	python3 -I "$here/m35/pix.py" "$out/neg" fail > "$out/neg-pix.log" 2>&1
	n1=$(grep -c '^NOT ok\|^FAIL' "$out/neg-std.log"); n2=$(grep -c '^NOT ok\|^FAIL' "$out/neg-fail.log"); n3=$(grep -c '^FAIL' "$out/neg-pix.log")
	if [ "$n1" -ge 8 ] && [ "$n2" -ge 5 ] && [ "$n3" -ge 2 ]; then r="PASS (the A3 part 1 system fails $n1 std checks, $n2 fail checks, $n3 pixel checks, as it must)"; else r="FAIL (the control passed too much: std $n1, fail $n2, pix $n3)"; fi
	row neg "${r%% *}" 0 "$r"
fi
