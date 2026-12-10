#!/bin/bash
# Host-side tests of round A2 against the rootfs sysroot: builds flcomp, snappel (and their test clients) in a scratch copy,
# runs tests/dnd.sh and snappel tests/run.sh through the rootfs loader. Memory and time are capped. No root, no QEMU.
set -uo pipefail
top=$(cd "$(dirname "$0")/../.." && pwd)
R=${ROOTFS:-$HOME/freelfs-work/rootfs-x86_64}
S=$(mktemp -d)
trap 'rm -rf "$S"' EXIT
ulimit -c 0
export PKG_CONFIG_SYSROOT_DIR=$R PKG_CONFIG_LIBDIR=$R/usr/lib/pkgconfig:$R/usr/share/pkgconfig
mkdir -p "$S/bin"
for t in wayland-scanner ffmpeg gst-launch-1.0; do
	printf '#!/bin/sh\nexec %s/lib64/ld-linux-x86-64.so.2 --library-path %s/usr/lib:%s/lib %s/usr/bin/%s "$@"\n' "$R" "$R" "$R" "$R" "$t" > "$S/bin/$t"
	chmod +x "$S/bin/$t"
done
export PATH=$S/bin:$PATH HOME=$S/home XDG_CONFIG_HOME=$S/home/cfg
mkdir -p "$S/home" "$S/src"
unset WAYLAND_DISPLAY DISPLAY
for d in flcomp snappel flui; do rsync -a --exclude '*.o' --exclude '*.so*' "$top/src/$d/" "$S/src/$d/"; done
mk() { (cd "$S/src/$1" && shift && nice -n 19 make -j2 CC="gcc --sysroot=$R" LDFLAGS="-Wl,-rpath-link,$R/usr/lib -Wl,-rpath-link,$R/lib" "$@") ; }
mk flcomp flcomp tests/shmclient tests/dndclient || exit 1
mk snappel snappel || exit 1
for b in flcomp/flcomp flcomp/tests/shmclient flcomp/tests/dndclient snappel/snappel; do
	mv "$S/src/$b" "$S/src/$b.real"
	printf '#!/bin/sh\nexec %s/lib64/ld-linux-x86-64.so.2 --library-path %s/usr/lib:%s/lib "$(dirname "$0")/%s.real" "$@"\n' "$R" "$R" "$R" "$(basename "$b")" > "$S/src/$b"
	chmod +x "$S/src/$b"
done
fails=0
(ulimit -v 2000000; cd "$S/src/flcomp" && timeout 150 ./tests/dnd.sh) || fails=$((fails + 1))
(ulimit -v 2000000; cd "$S/src/snappel" && timeout 280 ./tests/run.sh) || fails=$((fails + 1))
exit $fails
