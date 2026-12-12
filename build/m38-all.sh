#!/bin/bash
# Alpha round A5a: the translation system (libflui fl_tr / fl_trn / fl_trc, catalogs under /usr/share/locale-fl) and German.
#
#   build/m38-all.sh TWIN.iso
#
# Steps: host (i18n tools: the templates are current, de is 100% with 0 errors, and the checker FAILS on a catalog broken on purpose;
#              the fl_tr unit test (fallback, plural, format safety, live switch); every translated program built from the tree and
#              rendered in German through libflui's PPM mode: Settings pages, Files, welcome, lock, crash, Store, the panel's menu,
#              cards, centre, battery, Bluetooth and workspace popups, the installer steps; none may differ from the English
#              rendering by a cut or clipped string (FLUI_CUT_LOG); the pictures are in $OUT/hostwin/shots-de)
#        vm   (build/m38/de.run in QEMU as the live user: Settings switched to Deutsch with the mouse, then the desktop in German)
#        pix  (build/m38/pix.py on the screendumps)
# NEG=OLD.iso (the A4 twin, no catalogs, no Language row) runs the same VM commands: vm and pix must FAIL.
# Logs and the table: $OUT (default ~/freelfs-work/scratch/m38), table.txt. QEMU 2G, one VM at a time.
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd)
cd "$here/.." || exit 1
twin=${1:-}
out=${OUT:-$HOME/freelfs-work/scratch/m38}
only=${STEPS:-}
want() { [ -z "$only" ] || [[ " $only " == *" $1 "* ]]; }
mkdir -p "$out"
[ -n "$only" ] || : > "$out/table.txt"
row() { printf '%-18s %-8s %5d s   %s\n' "$1" "$2" "$3" "$4" | tee -a "$out/table.txt"; }
suite() { local n=$1; shift; local t0=$SECONDS r; if "$@" > "$out/$n.log" 2>&1; then r=PASS; else r=FAIL; fi; row "$n" "$r" $((SECONDS - t0)) "$out/$n.log"; }
R=$HOME/freelfs-work/rootfs-x86_64
host() {
	python3 -I build/i18n-extract.py --check || return 1
	python3 -I build/i18n-check.py de --full || return 1
	# the checker must be able to fail: a copy of the catalogs with a placeholder removed, one added, a wrong plural count
	local bad=$out/po-broken
	rm -rf "$bad"; cp -r po "$bad"
	python3 - "$bad" << 'PY'
import sys, re
d = sys.argv[1]
p = d + "/flsettings/de.po"
s = open(p, encoding="utf-8").read()
s = s.replace('msgstr "Verbunden mit %s"', 'msgstr "Verbunden mit"', 1)           # a placeholder gone
s = s.replace('msgstr "Passwort für %s"', 'msgstr "Passwort für %s %d"', 1)        # one too many
s = re.sub(r'(msgid "%d workspace"\nmsgid_plural "%d workspaces"\nmsgstr\[0\] "[^"]*"\n)msgstr\[1\] "[^"]*"', r'\1msgstr[1] "%s Arbeitsflächen"', s, 1)  # the wrong conversion
open(p, "w", encoding="utf-8").write(s)
PY
	if FL_PO_DIR="$bad" python3 -I build/i18n-check.py de > "$out/check-broken.log" 2>&1; then echo "FAIL: the checker accepted broken catalogs"; return 1; fi
	[ "$(grep -c '^ERROR' "$out/check-broken.log")" -ge 3 ] || { echo "FAIL: the checker found fewer than 3 of the 3 planted errors"; cat "$out/check-broken.log"; return 1; }
	echo "ok   the checker fails on 3 planted errors ($(grep -c '^ERROR' "$out/check-broken.log") reported)"
	"$here/m38/hostbuild.sh" "$out/hostwin" > "$out/hostbuild.log" 2>&1 || { tail -20 "$out/hostbuild.log"; return 1; }
	python3 -I build/i18n-compile.py "$out/hostwin/locale" po || return 1
	local H=$out/hostwin/hb
	export PKG_CONFIG_SYSROOT_DIR=$R PKG_CONFIG_LIBDIR=$R/usr/lib/pkgconfig
	gcc --sysroot=$R -std=c17 -D_GNU_SOURCE -Wall -Wextra -Werror -I"$H/src/flui" -o "$H/flsettings-trtest" "$here/m38/trtest.c" -L"$H/src/flui" -lflui -Wl,-rpath-link,$R/usr/lib || return 1
	FL_LOCALE_DIR=$out/hostwin/locale "$H/run.sh" "$H/flsettings-trtest" | tee "$out/trtest.out" | grep -v '^ok'
	grep -q '^all ok' "$out/trtest.out" || return 1
	python3 -I "$here/m38/hostwin.py" "$out/hostwin" de || return 1
}
# hostbuild writes OUT/hb: hostwin.py wants OUTDIR/hb, OUTDIR/locale
want host && suite host host
[ -n "$twin" ] && [ -f "$twin" ] || { for n in vm pix; do row $n "NOT RUN" 0 "no TWIN.iso given"; done; exit 0; }
run_vm() { # run_vm ISO OUTDIR
	local iso=$1 o=$2
	mkdir -p "$o"
	python3 "$here/m38/mkcmds.py" "$o"
	sed -i "s|@OUT@|$o|g" "$o/de.run"
	( ulimit -v 6000000; nice -n 10 flock "$HOME/freelfs-work/.rootfs.lock" python3 -u "$here/live-run.py" --mem 2G --iso "$iso" "$o/de.run" -- -device usb-tablet )
}
if want vm; then
	suite vm run_vm "$twin" "$out/vm"
	suite pix python3 -I "$here/m38/pix.py" "$out/vm"
fi
if [ -n "${NEG:-}" ] && [ -f "$NEG" ] && want neg; then
	mkdir -p "$out/neg"
	run_vm "$NEG" "$out/neg" > "$out/neg-vm.log" 2>&1
	python3 -I "$here/m38/pix.py" "$out/neg" > "$out/neg-pix.log" 2>&1
	n1=$(grep -c '^NOT ok\|^FAIL' "$out/neg-vm.log"); n2=$(grep -c '^FAIL' "$out/neg-pix.log")
	if [ "$n1" -ge 3 ] && [ "$n2" -ge 3 ]; then r="PASS (the A4 system fails $n1 VM checks and $n2 pixel checks, as it must)"; else r="FAIL (the control passed too much: vm $n1, pix $n2)"; fi
	row neg "${r%% *}" 0 "$r"
fi
