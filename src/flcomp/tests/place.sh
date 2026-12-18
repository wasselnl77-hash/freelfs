#!/bin/sh
# Where new windows open: centred in the work area; a second window of the same app that would sit exactly on the first is
# offset by 32 px (and again for a third); never off screen. Headless, reads the placement lines of the log.
# SPDX-License-Identifier: Apache-2.0
cd "$(dirname "$0")/.." || exit 1
dir=$(mktemp -d)
trap 'kill $(jobs -p) 2>/dev/null; rm -rf "$dir"' EXIT
export XDG_RUNTIME_DIR=$dir WAYLAND_DISPLAY=wayland-0
export FLCOMP_WALLPAPER= FLCOMP_HEADLESS=640x400 FLCOMP_PANEL= FLCOMP_SESSION= FLCOMP_SCREENSHOT=$dir/shot.ppm
export FLCOMP_TEST_FIFO=$dir/in FLCOMP_KEYBOARD_CONF=$dir/none
mkfifo "$dir/in"
fails=0
ok() { echo "ok   $1"; }
bad() { echo "FAIL $1"; fails=$((fails + 1)); }
./flcomp 2>"$dir/log" &
i=0
while [ ! -S "$dir/wayland-0" ] && [ $i -lt 50 ]; do sleep 0.1; i=$((i + 1)); done
[ -S "$dir/wayland-0" ] || { cat "$dir/log"; echo "FAIL flcomp did not start"; exit 1; }
placed() { grep 'placed at' "$dir/log" | sed -n "$1p" | sed 's/.*placed at \([0-9-]*\),\([0-9-]*\) (\([0-9]*\)x\([0-9]*\).*/\1 \2 \3 \4/'; }

./tests/shmclient -w 200 -h 100 -c 3f9b63 -t one -s 20 >"$dir/a.out" &
sleep 0.6
./tests/shmclient -w 200 -h 100 -c ff0000 -t two -s 20 >"$dir/b.out" &
sleep 0.6
./tests/shmclient -w 200 -h 100 -c 0000ff -t three -s 20 >"$dir/c.out" &
sleep 0.6
./tests/shmclient -w 120 -h 60 -c ffff00 -t other -s 20 >"$dir/d.out" &
sleep 0.6
set -- $(placed 1); [ "$1 $2" = "220 150" ] && ok "the first window is centred ($*)" || bad "first window: $*"
set -- $(placed 2); [ "$1 $2" = "252 182" ] && ok "a second window of the same app is offset by 32 px ($*)" || bad "second window: $*"
set -- $(placed 3); [ "$1 $2" = "284 214" ] && ok "a third one steps again ($*)" || bad "third window: $*"
set -- $(placed 4); [ "$1 $2" = "260 170" ] && ok "a window of another size is centred, not offset ($*)" || bad "fourth window: $*"
for n in 1 2 3 4; do
	set -- $(placed $n)
	[ "$1" -ge 0 ] && [ "$2" -ge 0 ] && [ $(($1 + $3)) -le 640 ] && [ $(($2 + $4)) -le 400 ] || bad "window $n is off screen: $*"
done
# a window bigger than the work area (900x700 on 640x400): flcomp sends configure_bounds and asks for what fits, then centres it
./tests/shmclient -w 900 -h 700 -c 00ffff -t big -s 20 >"$dir/e.out" &
sleep 1
grep -q '^configure_bounds' "$dir/e.out" && ok "the client got configure_bounds" || bad "no configure_bounds ($(cat "$dir/e.out" | tr '\n' ' '))"
set -- $(placed $(grep -c "placed at" "$dir/log"))
[ -n "$1" ] && [ "$1" -ge 0 ] && [ "$2" -ge 0 ] && [ $(($1 + $3)) -le 640 ] && [ $(($2 + $4)) -le 400 ] && ok "a window bigger than the screen is clamped and on screen ($*)" || bad "big window is off screen: $*"
[ "$3" -le 640 ] && [ "$4" -le 400 ] && ok "its size was brought down to the work area ($*)" || bad "big window kept its size: $*"
grep -q 'asking for' "$dir/log" && ok "the log says the window was too big" || bad "no clamp line in the log"
[ $fails -eq 0 ] && echo "all tests passed" || echo "$fails test(s) failed"
exit $fails
