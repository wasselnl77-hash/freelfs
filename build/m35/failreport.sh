#!/bin/bash
# m35 host test: src/flmount/flfail-report against a made-up /var/log, /sys and stick folder (no root needed).
# Every check can fail: the second half runs the script with the stick folder as a symlink and as a missing folder.
set -u
here=$(cd "$(dirname "$0")" && pwd)
script=$here/../../src/flmount/flfail-report
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
fails=0
ok() { echo "ok   $1"; }
bad() { echo "FAIL $1"; fails=$((fails + 1)); }
mkdir -p "$t/log" "$t/sys/bus/pci/devices/0000:00:02.0" "$t/sys/class/drm/card0/device" "$t/sys/class/drm/card0-Virtual-1" "$t/stick" "$t/sys/class/dmi/id"
echo 0x030000 > "$t/sys/bus/pci/devices/0000:00:02.0/class"
echo 0x8086 > "$t/sys/bus/pci/devices/0000:00:02.0/vendor"; echo 0x0162 > "$t/sys/bus/pci/devices/0000:00:02.0/device"
echo Acer > "$t/sys/class/dmi/id/sys_vendor"
echo connected > "$t/sys/class/drm/card0-Virtual-1/status"; printf '1024x768\n800x600\n' > "$t/sys/class/drm/card0-Virtual-1/modes"
printf 'flcomp: no usable display found in /dev/dri\nSECRETLINE-FROM-STDIN\n' > "$t/in.log"
run() { FLFAIL_OUT=$t/log FLFAIL_SYS=$t/sys FLFAIL_STICK=$1 sh "$script" < "$t/in.log"; }
out=$(run "$t/stick"); rc=$?
f=$(ls "$t"/log/flfail-*.txt 2> /dev/null | head -1)
[ $rc = 0 ] && [ -n "$f" ] && ok "a report file is written in the log folder" || bad "no report ($rc): $out"
for s in '==== dmesg ====' '==== graphics devices from sysfs' 'vendor=0x8086 device=0x0162' 'driver=NONE' '/sys/class/drm' 'card0-Virtual-1: status=connected' 'mode 1024x768' 'sys_vendor: Acer' 'SECRETLINE-FROM-STDIN' 'no usable display found'; do
	grep -qF -- "$s" "$f" && ok "the report has: $s" || bad "the report lacks: $s"
done
[ "$(stat -c %a "$f")" = 640 ] && ok "mode 640" || bad "mode $(stat -c %a "$f")"
c=$t/stick/freelfs-reports/$(basename "$f")
cmp -s "$f" "$c" && ok "the copy on the stick is identical" || bad "no identical copy on the stick"
case $out in "$f $c") ok "the script prints both paths" ;; *) bad "output: $out" ;; esac
# a second run in the same second does not overwrite (noclobber, -1 suffix)
run "$t/stick" > /dev/null; [ "$(ls "$t"/log/flfail-*.txt | wc -l)" = 2 ] && ok "a second report is a new file" || bad "second report overwrote"
# no stick: one path only
out=$(run "$t/nostick"); case $out in *" "*) bad "copy made without a stick: $out" ;; *flfail-*) ok "no stick folder: only the log path" ;; *) bad "output: $out" ;; esac
# a symlinked freelfs-reports folder on the stick is not followed
mkdir -p "$t/elsewhere" "$t/stick2"; ln -s "$t/elsewhere" "$t/stick2/freelfs-reports"
run "$t/stick2" > /dev/null; [ -z "$(ls "$t/elsewhere")" ] && ok "a symlink in place of freelfs-reports is not followed" || bad "wrote through a symlink"
[ $fails = 0 ] && echo "all tests passed" || echo "$fails test(s) failed"
exit $fails
