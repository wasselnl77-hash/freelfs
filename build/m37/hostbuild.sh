#!/bin/bash
# Build libflui, flinstall, flinstall-helper and flsetup from the tree against the rootfs sysroot into OUTDIR/hb (no install, no root),
# and write OUTDIR/hb/run.sh (runs a program through the rootfs loader with the fresh libflui). usage: hostbuild.sh OUTDIR
set -e
here=$(cd "$(dirname "$0")" && pwd)
T=$here/../..
out=${1:?outdir}
R=$HOME/freelfs-work/rootfs-x86_64
HB=$out/hb
export PKG_CONFIG_SYSROOT_DIR=$R PKG_CONFIG_LIBDIR=$R/usr/lib/pkgconfig:$R/usr/share/pkgconfig
CF="-std=c17 -D_GNU_SOURCE -O1 -g -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation"
rm -rf "$HB"; mkdir -p "$HB/lib"
cd "$T/src/flui"
for f in gfx text conf i18n ui icons kbd worldmap worldmap_data wl xdg-shell-protocol; do
	gcc --sysroot=$R $CF -Werror -fPIC -fvisibility=hidden $(pkg-config --cflags wayland-client freetype2 harfbuzz fontconfig xkbcommon libpng) -c -o "$HB/lib/$f.o" $f.c
done
gcc --sysroot=$R -shared -o "$HB/lib/libflui.so" "$HB"/lib/*.o $(pkg-config --libs wayland-client freetype2 harfbuzz fontconfig xkbcommon libpng) -lm
cd "$T/src/flinstall"
cp ../flsettings/wifi.c ../flsettings/wifi.h "$HB/"
gcc --sysroot=$R $CF -Werror -I"$T/src/flui" -I. -I"$HB" $(pkg-config --cflags dbus-1) -o "$HB/flinstall" flinstall.c "$HB/wifi.c" -L"$HB/lib" -lflui $(pkg-config --libs dbus-1) -Wl,-rpath-link,$R/usr/lib
gcc --sysroot=$R $CF -Werror -o "$HB/flinstall-helper" helper.c -lcrypt
cd "$T/src/flsetup"
gcc --sysroot=$R $CF -Werror -I"$T/src/flui" -o "$HB/flsetup" flsetup.c -L"$HB/lib" -lflui -Wl,-rpath-link,$R/usr/lib
cd "$T/src/flgreet"
gcc --sysroot=$R $CF -Werror -fsyntax-only flgreet.c
printf '#!/bin/sh\nexec %s/usr/lib/ld-linux-x86-64.so.2 --library-path %s/lib:%s/usr/lib "$@"\n' "$R" "$HB" "$R" > "$HB/run.sh"
chmod +x "$HB/run.sh"
printf '#!/bin/sh\nexec %s/run.sh %s/flinstall-helper --dry-run --source %s "$@"\n' "$HB" "$HB" "$R" > "$HB/helper.sh"
chmod +x "$HB/helper.sh"
echo "built in $HB"
