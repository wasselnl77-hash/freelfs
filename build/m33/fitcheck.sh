#!/bin/sh
# fitcheck.sh APP : the LAST "win APP placed at X,Y (WxH, work area ...)" line of the flcomp log (a window that was too big is placed
# twice: first at the size it came with, then, after flcomp asked for a size that fits, again) must lie fully inside the work area.
app=$1
log=/run/user/1000/flcomp.log
re='s/.*placed at \(-\{0,1\}[0-9]*\),\(-\{0,1\}[0-9]*\) (\([0-9]*\)x\([0-9]*\), work area \(-\{0,1\}[0-9]*\),\(-\{0,1\}[0-9]*\) \([0-9]*\)x\([0-9]*\)).*/\1 \2 \3 \4 \5 \6 \7 \8/'
set -- $(grep "win $app placed at" "$log" | tail -1 | sed "$re")
[ $# -eq 8 ] || { echo "no placement line for $app in $log"; grep -i "placed at" "$log" | tail -5; exit 1; }
x=$1 y=$2 w=$3 h=$4 ax=$5 ay=$6 aw=$7 ah=$8
echo "$app last placement: $x,$y size ${w}x${h} in work area $ax,$ay ${aw}x${ah}"
[ "$x" -ge "$ax" ] && [ "$y" -ge "$ay" ] && [ $((x + w)) -le $((ax + aw)) ] && [ $((y + h)) -le $((ay + ah)) ] || { echo "OFF SCREEN"; exit 1; }
echo "inside the work area"
