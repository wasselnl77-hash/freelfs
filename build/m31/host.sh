#!/bin/bash
# host-side checks of round A2b part 1: the four changed programs compile warning-free for what we touched (against the rootfs
# sysroot), and the flat icons of src/flui/flflat.h each draw a filled two-tone shape inside their box (flat_test.c, run through
# the rootfs loader).
cd "$(dirname "$0")/../.." || exit 1
rc=0
R=$HOME/freelfs-work/rootfs-x86_64
export PKG_CONFIG_SYSROOT_DIR=$R PKG_CONFIG_LIBDIR=$R/usr/lib/pkgconfig:$R/usr/share/pkgconfig
t=$(mktemp -d)
for f in src/flpanel/menu.c src/flpanel/deskicons.c src/flpanel/pins.c src/flsettings/flsettings.c src/flsettings/display.c \
	src/fltheme/fltheme.c src/flfiles/flfiles.c; do
	d=$(dirname "$f")
	if [ "$d" = src/flpanel ]; then	# the protocol headers are generated at build time
		cp -r "$d"/. "$t/fp"/ 2> /dev/null || { mkdir -p "$t/fp"; cp -r "$d"/. "$t/fp"/; }
		cp src/flcomp/protocol/fl-shell.xml src/flcomp/protocol/fl-screencopy.xml "$t/fp"/
		[ -f "$t/fp/fl-screencopy-client-protocol.h" ] || "$R/lib64/ld-linux-x86-64.so.2" --library-path "$R/usr/lib:$R/lib64" "$R/usr/bin/wayland-scanner" client-header "$t/fp/fl-screencopy.xml" "$t/fp/fl-screencopy-client-protocol.h"
		inc="-I$t/fp"; src="$t/fp/$(basename "$f")"
	else
		inc="-I$d"; src=$f
	fi
	if gcc --sysroot=$R -fsyntax-only -O1 -std=gnu17 -D_GNU_SOURCE -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Isrc/flui $inc \
		$(pkg-config --cflags flui wayland-client dbus-1 libpng) "$src" 2> "$t/err" && ! grep -q 'warning:' "$t/err"; then
		echo "ok compiles: $f"
	else
		echo "FAIL compiles: $f"; head -5 "$t/err"; rc=1
	fi
done
gcc --sysroot=$R -std=gnu17 -D_GNU_SOURCE -O1 -Isrc/flui $(pkg-config --cflags flui) -o "$t/flat_test" build/m31/flat_test.c -L"$R/usr/lib" -lflui -lm \
	-Wl,-rpath-link,"$R/usr/lib" 2>&1 | head -5
"$R/lib64/ld-linux-x86-64.so.2" --library-path "$R/usr/lib:$R/lib64" "$t/flat_test" | tee "$t/flat.out" | grep -v '^ok' ; grep -c '^ok' "$t/flat.out" | sed 's/$/ flat icons ok/'
[ "${PIPESTATUS[0]}" = 0 ] && ! grep -q FAIL "$t/flat.out" || { echo "FAIL flat_test"; rc=1; }
rm -rf "$t"
exit $rc
