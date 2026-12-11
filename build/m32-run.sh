#!/bin/bash
# helper: serve the local repo and run a cmds file in the twin
here=$(cd "$(dirname "$0")" && pwd)
cmds=${1:?cmds}; iso=${2:?iso}; out=${3:?out}
port=$((20000 + RANDOM % 20000))
mkdir -p "$out"
(cd "$HOME/freelfs-work/repo/x86_64" && exec python3 -m http.server "$port" --bind 127.0.0.1 > "$out/http.log" 2>&1) & srv=$!
trap 'kill $srv 2>/dev/null' EXIT
sleep 1
cdir=$(cd "$(dirname "$cmds")" && pwd)
sed "s|@OUT@|$out|g; s|@PORT@|$port|g; s|@HERE@|$cdir|g" "$cmds" > "$out/run.cmds"
( ulimit -v 6000000; timeout 1500 nice -n 10 flock "$HOME/freelfs-work/.rootfs.lock" python3 -u "$here/live-run.py" --mem 2G --iso "$iso" "$out/run.cmds" -- -device usb-tablet )
