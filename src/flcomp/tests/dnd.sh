#!/bin/sh
# Drag and drop (wl_data_device) against a headless flcomp: tests/dndclient is source and target in one window.
# Needs python3? no: plain sh. The pointer is driven through FLCOMP_TEST_FIFO.
#   - a press starts a drag (the client says so), the pointer leaves the window for the drag's length
#   - moving gives enter, then motion; the receiver's accept and set_actions reach the source (target, action)
#   - the release drops: drop, the data, finished; the icon is drawn at the pointer
#   - a receiver that refuses gets no drop; the source is cancelled
#   - Esc cancels a drag; a receiver that only allows copy gets copy
# SPDX-License-Identifier: Apache-2.0
cd "$(dirname "$0")/.." || exit 1
dir=$(mktemp -d)
trap 'kill $(jobs -p) 2>/dev/null; rm -rf "$dir"' EXIT
export XDG_RUNTIME_DIR=$dir
export FLCOMP_WALLPAPER= FLCOMP_HEADLESS=640x400 FLCOMP_PANEL= FLCOMP_SESSION= FLCOMP_SCREENSHOT=$dir/shot.ppm
export FLCOMP_TEST_FIFO=$dir/in FLCOMP_KEYBOARD_CONF=$dir/none
unset WAYLAND_DISPLAY DISPLAY
ulimit -c 0
mkfifo "$dir/in"
fails=0
ok() { echo "ok   $1"; }
bad() { echo "FAIL $1"; fails=$((fails + 1)); }
send() { echo "$1" >"$dir/in"; sleep 0.15; }

./flcomp 2>"$dir/log" &
comp=$!
i=0
while [ ! -S "$dir/wayland-0" ] && [ $i -lt 50 ]; do sleep 0.1; i=$((i + 1)); done
[ -S "$dir/wayland-0" ] || { cat "$dir/log"; echo "FAIL flcomp did not start"; exit 1; }

has() { grep -q "$2" "$1" && ok "$3" || { bad "$3 (no '$2')"; sed 's/^/     | /' "$1" | tail -12; }; }
hasnt() { grep -q "$2" "$1" && { bad "$3 (found '$2')"; sed 's/^/     | /' "$1" | tail -12; } || ok "$3"; }
start_client() {	# OUT ARGS...
	out=$1; shift
	./tests/dndclient "$@" >"$out" &
	cpid=$!
	i=0
	while ! grep -q mapped "$out" 2>/dev/null && [ $i -lt 50 ]; do sleep 0.1; i=$((i + 1)); done
	send "move 300 200"
	sleep 0.2
}
stop_client() { kill $cpid 2>/dev/null; wait $cpid 2>/dev/null; }
pixel() {
	python3 -I - "$@" <<'PY'
import sys
f = open(sys.argv[1], 'rb'); x = int(sys.argv[2]); y = int(sys.argv[3])
assert f.readline() == b'P6\n'; w, h = map(int, f.readline().split()); f.readline()
d = f.read(); o = (y * w + x) * 3
print('%02x%02x%02x' % tuple(d[o:o + 3]))
PY
}

# 1. a full drag: press, move, release over the window
start_client "$dir/a.out" -r
send "button 272 1"
has "$dir/a.out" "dnd-start serial" "the press starts a drag"
has "$dir/a.out" "pointer leave" "the origin loses the pointer for the drag"
send "move 320 210"
send "move 340 220"
has "$dir/a.out" "^enter " "the drag enters the window under the pointer"
has "$dir/a.out" "offer src_actions 3" "the offer says what the source allows (copy and move)"
has "$dir/a.out" "^motion " "motion arrives while it is over the window"
has "$dir/a.out" "src target text/uri-list" "the source hears the accepted type"
has "$dir/a.out" "src action 2" "move was chosen (the receiver prefers it, the source allows it)"
has "$dir/a.out" "offer action 2" "the receiver is told the action too"
kill -USR1 $comp; sleep 0.4
[ "$(pixel "$dir/shot.ppm" 370 235)" = "e5484d" ] && ok "the drag icon is drawn at the pointer" || bad "no icon at 370,235: $(pixel "$dir/shot.ppm" 370 235)"
send "button 272 0"
sleep 0.4
has "$dir/a.out" "^drop" "the release drops"
has "$dir/a.out" "data file:///tmp/dnd-test.txt" "the data arrives through receive"
has "$dir/a.out" "src drop_performed" "the source hears drop_performed"
has "$dir/a.out" "src finished" "and finished"
hasnt "$dir/a.out" "src cancelled" "no cancel after a good drop"
kill -USR1 $comp; sleep 0.4
[ "$(pixel "$dir/shot.ppm" 370 235)" != "e5484d" ] && ok "the icon is gone after the drop" || bad "the icon is still there"
send "move 100 100"
send "button 272 1"
has "$dir/a.out" "pointer button 272 state 1" "after a drag the window gets pointer buttons again"
send "button 272 0"
stop_client

# 2. Ctrl is not needed: a receiver that only allows copy gets copy
start_client "$dir/b.out" -m 1 -p 1
send "button 272 1"; send "move 320 210"; send "move 330 215"
has "$dir/b.out" "src action 1" "a copy-only receiver gets copy"
send "button 272 0"
sleep 0.3
has "$dir/b.out" "src finished" "copy: finished"
stop_client

# 2b. Ctrl during the drag turns move into copy, Shift back to move (both sides allow both)
start_client "$dir/b2.out"
send "button 272 1"; send "move 320 210"; send "move 330 215"
has "$dir/b2.out" "src action 2" "no modifier: the receiver's preferred action, move"
send "key 29 1"
has "$dir/b2.out" "src action 1" "Ctrl held: copy"
send "key 42 1"
send "key 29 0"
has "$dir/b2.out" "src action 2" "Shift (Ctrl up): move"
send "key 42 0"
send "button 272 0"
sleep 0.3
stop_client

# 3. a receiver that refuses: no drop, the source is cancelled
start_client "$dir/c.out" -n
send "button 272 1"; send "move 320 210"; send "move 330 215"
send "button 272 0"
sleep 0.3
hasnt "$dir/c.out" "^drop" "a refusing receiver gets no drop"
has "$dir/c.out" "src cancelled" "the source is cancelled"
stop_client

# 4. Esc cancels
start_client "$dir/d.out"
send "button 272 1"; send "move 320 210"; send "move 330 215"
send "key 1 1"; send "key 1 0"
sleep 0.3
has "$dir/d.out" "src cancelled" "Esc cancels the drag"
has "$dir/d.out" "^leave" "the target hears leave"
send "button 272 0"
sleep 0.2
hasnt "$dir/d.out" "^drop" "no drop after Esc"
stop_client

# 5. the pointer goes on working: a drag, then a second one
start_client "$dir/e.out" -r
for n in 1 2; do
	send "button 272 1"; send "move 320 210"; send "move 330 215"; send "button 272 0"
	sleep 0.4
	send "move 300 200"
done
[ "$(grep -c '^drop' "$dir/e.out")" = 2 ] && ok "two drags in a row both drop" || bad "drops: $(grep -c '^drop' "$dir/e.out")"
stop_client

kill $comp 2>/dev/null
wait $comp 2>/dev/null
if [ "$fails" = 0 ]; then echo "dnd: all passed"; else echo "dnd: $fails failed"; fi
exit $fails
