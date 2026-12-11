#!/bin/bash
# m35 host test: build flcomp against the rootfs sysroot (no wayland-protocols needed: the generated protocol files are in the tree),
# run it through the rootfs loader and run src/flcomp/tests/prefmode.sh. usage: flcomp-host.sh OUTDIR
set -u
here=$(cd "$(dirname "$0")" && pwd)
top=$here/../..
out=${1:?outdir}
R=$HOME/freelfs-work/rootfs-x86_64
S=$out/flcomp-host
rm -rf "$S"; mkdir -p "$S"
export PKG_CONFIG_SYSROOT_DIR=$R PKG_CONFIG_LIBDIR=$R/usr/lib/pkgconfig:$R/usr/share/pkgconfig
cd "$top/src/flcomp" || exit 1
CF="$(pkg-config --cflags wayland-server libdrm libinput libseat xkbcommon libudev libpng xcb xcb-xfixes xcb-composite xcb-res egl gbm glesv2) -I. -I../flui"
LF="$(pkg-config --libs wayland-server libdrm libinput libseat xkbcommon libudev libpng xcb xcb-xfixes xcb-composite xcb-res) -lz -lm"
for f in main nightlight render surface xdg seat flshell drm dmabuf gl config output media osd switcher shot lock sleep power perf theme sound anim overview popup screencopy xwm xwsel xwdeco xdg-decoration-unstable-v1-protocol xdg-shell-protocol fl-shell-protocol fl-screencopy-protocol linux-dmabuf-unstable-v1-protocol xwayland-shell-protocol; do
	echo "gcc --sysroot=$R -O1 -std=c17 -D_GNU_SOURCE -Wall -Wextra -Wshadow -Wno-unused-parameter $CF -c -o $S/$f.o $f.c"
done | nice -n 10 xargs -P 2 -I{} sh -c "{}" > "$S/build.log" 2>&1
gcc --sysroot=$R -o "$S/flcomp" "$S"/*.o $LF -Wl,-rpath-link,$R/usr/lib >> "$S/build.log" 2>&1 || { cat "$S/build.log"; exit 1; }
printf '#!/bin/sh\nexec %s/usr/lib/ld-linux-x86-64.so.2 --library-path %s/usr/lib %s/flcomp "$@"\n' "$R" "$R" "$S" > "$S/flcomp.sh"
chmod +x "$S/flcomp.sh"
FLCOMP=$S/flcomp.sh timeout 120 ./tests/prefmode.sh
