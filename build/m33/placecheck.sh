#!/bin/sh
# placecheck.sh APP N centre|offset : the N-th "win APP placed at X,Y (WxH, work area ...)" line of the flcomp log says where
# the window was put. centre: in the middle of the work area (1 px of slack), inside it. offset: 32 px right and down of the
# first window of that app (the same size sitting exactly on it), inside the work area.
app=$1 n=$2 mode=$3
log=/run/user/1000/flcomp.log
re='s/.*placed at \(-\{0,1\}[0-9]*\),\(-\{0,1\}[0-9]*\) (\([0-9]*\)x\([0-9]*\), work area \(-\{0,1\}[0-9]*\),\(-\{0,1\}[0-9]*\) \([0-9]*\)x\([0-9]*\)).*/\1 \2 \3 \4 \5 \6 \7 \8/'
set -- $(grep "win $app placed at" "$log" | sed -n "${n}p" | sed "$re")
[ $# -eq 8 ] || { echo "no placement line for $app #$n in $log (an old flcomp?)"; exit 1; }
x=$1 y=$2 w=$3 h=$4 ax=$5 ay=$6 aw=$7 ah=$8
abs() { [ "$1" -lt 0 ] && echo $((-$1)) || echo "$1"; }
echo "$app #$n at $x,$y size ${w}x${h} in work area $ax,$ay ${aw}x${ah}"
[ "$x" -ge "$ax" ] && [ "$y" -ge "$ay" ] && [ $((x + w)) -le $((ax + aw)) ] && [ $((y + h)) -le $((ay + ah)) ] || { echo "OFF SCREEN"; exit 1; }
case $mode in
centre)
	dx=$(abs $((x - (ax + (aw - w) / 2)))) dy=$(abs $((y - (ay + (ah - h) / 2))))
	[ "$dx" -le 1 ] && [ "$dy" -le 1 ] || { echo "not centred (off by $dx,$dy)"; exit 1; } ;;
offset)
	set -- $(grep "win $app placed at" "$log" | sed -n "1p" | sed "$re")
	[ "$x" -eq $(($1 + 32)) ] && [ "$y" -eq $(($2 + 32)) ] || { echo "not offset by 32 from $1,$2"; exit 1; } ;;
esac
echo "placement ok ($mode)"
