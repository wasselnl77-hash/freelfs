#!/bin/bash
# gcc -fsyntax-only over the translated apps' sources (fast: finds _() in static initializers and the like). usage: syntax.sh [app ...]
here=$(cd "$(dirname "$0")" && pwd); T=$here/../..
R=$HOME/freelfs-work/rootfs-x86_64
export PKG_CONFIG_SYSROOT_DIR=$R PKG_CONFIG_LIBDIR=$R/usr/lib/pkgconfig:$R/usr/share/pkgconfig
apps=${*:-flpanel flsettings flfiles flinstall flgreet fllock flwelcome flstore flcrash flui}
rc=0
for a in $apps; do
	d=$T/src/$a
	for f in $d/*.c; do
		case $f in *protocol.c|*test*) continue;; esac
		gcc --sysroot=$R -std=c17 -D_GNU_SOURCE -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Wformat-security -fsyntax-only -I"$T/src/flui" -I"$d" -I"$T/src/flsettings" -I"$T/src/flcomp/protocol" \
			$(pkg-config --cflags dbus-1 libpng wayland-client xkbcommon libxml-2.0 libjpeg 2>/dev/null) "$f" 2>&1 | grep -E "error|warning: format|note: in expansion" | sed "s|$T/||"
	done
done
exit $rc
