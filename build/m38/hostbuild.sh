#!/bin/bash
# Build libflui and the translated apps from the tree against the rootfs sysroot, into OUTDIR/hb (no install, no root, no VM).
# usage: hostbuild.sh OUTDIR [app ...]   (default: every app of the round)
# Writes OUTDIR/hb/run.sh PROGRAM...: runs a program from OUTDIR/hb/src/APP through the rootfs loader with the fresh libflui.
set -e
here=$(cd "$(dirname "$0")" && pwd)
T=$here/../..
out=${1:?outdir}; shift
apps=${*:-flpanel flsettings flfiles flinstall flgreet fllock flwelcome flstore flcrash}
R=$HOME/freelfs-work/rootfs-x86_64
HB=$out/hb
export PKG_CONFIG_SYSROOT_DIR=$R PKG_CONFIG_LIBDIR=$R/usr/lib/pkgconfig:$R/usr/share/pkgconfig
rm -rf "$HB"; mkdir -p "$HB/bin"
# the host has no wayland-scanner: the rootfs one, through its own loader
printf '#!/bin/sh\nexec %s/usr/lib/ld-linux-x86-64.so.2 --library-path %s/usr/lib %s/usr/bin/wayland-scanner "$@"\n' "$R" "$R" "$R" > "$HB/bin/wayland-scanner"
chmod +x "$HB/bin/wayland-scanner"
export PATH=$HB/bin:$PATH
cp -r "$T/src" "$HB/src"
find "$HB/src" -name '*.o' -delete
export CC="gcc --sysroot=$R" CFLAGS="-O1 -g -I$HB/src/flui" LDFLAGS="-L$HB/src/flui -Wl,-rpath-link,$R/usr/lib"
make -C "$HB/src/flui" libflui.so.0 libflui.so flui.pc -j4 > "$HB/flui.log" 2>&1 || { cat "$HB/flui.log"; exit 1; }
for a in $apps; do
	echo "== $a"
	if ! make -C "$HB/src/$a" -j2 > "$HB/$a.log" 2>&1; then
		grep -E "error|Error" "$HB/$a.log" | head -30
		exit 1
	fi
	grep -E "warning" "$HB/$a.log" | grep -v "Wno\|format-truncation" | head -10 || true
done
printf '#!/bin/sh\nexec %s/usr/lib/ld-linux-x86-64.so.2 --library-path %s/src/flui:%s/usr/lib "$@"\n' "$R" "$HB" "$R" > "$HB/run.sh"
chmod +x "$HB/run.sh"
printf '#!/bin/sh\nexec %s/run.sh %s/src/flinstall/flinstall-helper --dry-run --source %s "$@"\n' "$HB" "$HB" "$R" > "$HB/helper.sh"
chmod +x "$HB/helper.sh"
echo "built in $HB"
