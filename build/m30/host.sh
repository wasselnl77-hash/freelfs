#!/bin/bash
# host-side checks of round A2c part 2: flterm make check (rounded corners drawn from the cell), libflui's make check (compiled against
# the rootfs sysroot: the host has no xkbcommon headers) and the placement test of a headless flcomp (src/flcomp/tests/place.sh, which
# needs flcomp built: skipped with a note when it is not).
cd "$(dirname "$0")/../.." || exit 1
rc=0
make -C src/flterm check 2>&1 | grep -E 'rounded|checks,' || rc=1
make -C src/flterm check >/dev/null 2>&1 || { echo "FAIL flterm make check"; rc=1; }
R=$HOME/freelfs-work/rootfs-x86_64
export PKG_CONFIG_SYSROOT_DIR=$R PKG_CONFIG_LIBDIR=$R/usr/lib/pkgconfig:$R/usr/share/pkgconfig
t=$(mktemp -d)
gcc --sysroot=$R -std=c17 -D_GNU_SOURCE -O1 $(pkg-config --cflags xkbcommon) -o "$t/test-scroll" src/flui/test-scroll.c src/flui/ui.c src/flui/gfx.c -lm \
	&& "$R/lib64/ld-linux-x86-64.so.2" --library-path "$R/usr/lib:$R/lib64" "$t/test-scroll" | tail -1 || { echo "FAIL flui test-scroll"; rc=1; }
rm -rf "$t"
if [ -x src/flcomp/flcomp ] && [ -x src/flcomp/tests/shmclient ]; then
	sh src/flcomp/tests/place.sh || rc=1
else
	echo "flcomp tests/place.sh: NOT RUN here (flcomp is not built in the tree; it runs in make check of the flcomp package)"
fi
exit $rc
