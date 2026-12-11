HOME=$PWD/h
mkdir h
echo a > ~/out1
echo b >> ~/out1
cat ~/out1
cat < ~/out1
echo err 2> ~/out2 >&2
cat ~/out2
{ echo e1 >&2; } 2> ~/out3
cat ~/out3
echo x 1> ~/out4
cat ~/out4
echo both > ~/out5 2>&1
cat ~/out5
echo c >| ~/out6
cat ~/out6
echo "[~]" > "~"
ls
echo q > ~/'a b'
ls h
case ~ in "$HOME") echo case-ok;; *) echo case-bad;; esac
