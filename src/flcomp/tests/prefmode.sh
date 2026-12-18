#!/bin/sh
# The desktop follows a display's new preferred mode (a VM window was resized): headless, through the test fifo's "pref W H".
#   1. on the old preferred mode, nothing chosen in Settings: it switches;
#   2. a mode chosen in Settings (output.NAME saved in desktop.conf): it stays, and the log says why;
#   3. a second resize follows too.
# SPDX-License-Identifier: Apache-2.0
cd "$(dirname "$0")/.." || exit 1
fails=0
ok() { echo "ok   $1"; }
bad() { echo "FAIL $1"; fails=$((fails + 1)); }
run() { # run NAME CONF-LINE  -> $dir/NAME.log ; sends "pref 1280 800", then (when $3) a second "pref"
	dir=$(mktemp -d)
	export XDG_RUNTIME_DIR=$dir WAYLAND_DISPLAY=wayland-0 XDG_CONFIG_HOME=$dir/cfg FLUI_CONF=$dir/cfg/freelfs/desktop.conf
	export FLCOMP_WALLPAPER= FLCOMP_HEADLESS=1024x768 FLCOMP_PANEL= FLCOMP_SESSION= FLCOMP_TEST_FIFO=$dir/in FLCOMP_KEYBOARD_CONF=$dir/none
	mkdir -p "$dir/cfg/freelfs"; [ -z "$2" ] || echo "$2" > "$dir/cfg/freelfs/desktop.conf"
	mkfifo "$dir/in"
	${FLCOMP:-./flcomp} 2>"$dir/$1.log" &
	pid=$!
	i=0; while [ ! -S "$dir/wayland-0" ] && [ $i -lt 50 ]; do sleep 0.1; i=$((i + 1)); done
	sleep 0.5
	echo "pref 1280 800" > "$dir/in"; sleep 0.8
	[ -z "$3" ] || { echo "$3" > "$dir/in"; sleep 0.8; }
	kill $pid 2>/dev/null; wait $pid 2>/dev/null
	LOG=$dir/$1.log
}
run follow ""
grep -q 'the preferred mode changed 1024x768 -> 1280x800' "$LOG" && ok "the change of the preferred mode is noticed" || bad "not noticed: $(cat "$LOG")"
grep -q 'follows the new preferred mode 1280x800' "$LOG" && grep -q 'desktop 1280x800' "$LOG" && ok "on the old preferred mode: the desktop switched to 1280x800" || bad "did not follow: $(cat "$LOG")"
run chosen "output.HEADLESS-1=mode=1024x768@60 scale=1 pos=0,0 enabled=1 primary=1"
grep -q 'new preferred mode 1280x800, the desktop keeps 1024x768 (mode chosen in Settings)' "$LOG" && ! grep -q 'follows the new' "$LOG" && ok "a mode chosen in Settings stays" || bad "chosen mode overridden: $(cat "$LOG")"
run twice "" "pref 1366 768"
grep -q 'follows the new preferred mode 1280x800' "$LOG" && grep -q 'follows the new preferred mode 1366x768' "$LOG" && ok "a second resize is followed too" || bad "second resize: $(cat "$LOG")"
[ $fails -eq 0 ] && echo "all tests passed" || echo "$fails test(s) failed"
exit $fails
