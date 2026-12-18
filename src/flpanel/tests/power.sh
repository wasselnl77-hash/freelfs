#!/bin/sh
# flpower saver on/off against a made-up /sys/devices/system/cpu (FLPOWER_CPU, FLPOWER_STATE:
# honoured only when not running as root). `make check`.
# SPDX-License-Identifier: Apache-2.0
cd "$(dirname "$0")/.." || exit 1
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
export FLPOWER_CPU=$dir/cpu FLPOWER_STATE=$dir/state
fails=0
ok() { echo "ok   $1"; }
bad() { echo "FAIL $1"; fails=$((fails + 1)); }
mk() {	# cpu governor epp
	d=$FLPOWER_CPU/cpu$1/cpufreq
	mkdir -p "$d"
	echo "$2" >"$d/scaling_governor"
	echo "performance powersave schedutil" >"$d/scaling_available_governors"
	if [ -n "$3" ]; then
		echo "$3" >"$d/energy_performance_preference"
		echo "default performance balance_performance balance_power power" >"$d/energy_performance_available_preferences"
	fi
}
mk 0 schedutil balance_performance
mk 1 performance balance_performance
mk 2 schedutil ""
mkdir -p "$FLPOWER_CPU/cpufreq" "$FLPOWER_CPU/cpuidle"	# not CPUs
g() { cat "$FLPOWER_CPU/cpu$1/cpufreq/scaling_governor"; }
e() { cat "$FLPOWER_CPU/cpu$1/cpufreq/energy_performance_preference" 2>/dev/null; }

./flpower saver on && ok "saver on runs" || bad "saver on failed"
[ "$(g 0)" = powersave ] && [ "$(g 1)" = powersave ] && [ "$(g 2)" = powersave ] && ok "governors are powersave" || bad "governors: $(g 0) $(g 1) $(g 2)"
[ "$(e 0)" = power ] && [ "$(e 1)" = power ] && ok "energy preference is power" || bad "epp: $(e 0) $(e 1)"
[ -z "$(e 2)" ] && ok "a CPU without the preference file is left alone" || bad "epp on cpu2"
./flpower saver on
./flpower saver off && ok "saver off runs" || bad "saver off failed"
[ "$(g 0)" = schedutil ] && [ "$(g 1)" = performance ] && [ "$(g 2)" = schedutil ] && ok "governors are back (a second 'on' did not overwrite the saved ones)" || bad "restore: $(g 0) $(g 1) $(g 2)"
[ "$(e 0)" = balance_performance ] && [ "$(e 1)" = balance_performance ] && ok "energy preference is back" || bad "epp restore: $(e 0) $(e 1)"
[ ! -e "$FLPOWER_STATE" ] && ok "state file removed" || bad "state file left"
./flpower saver off && ok "off without on does nothing" || bad "off without on"
./flpower saver sideways 2>/dev/null; [ $? = 2 ] && ok "other words are refused" || bad "bad word accepted"
./flpower 2>/dev/null; [ $? = 2 ] && ok "no words: usage" || bad "usage"
# a governor the kernel does not offer is not written
echo "performance schedutil" >"$FLPOWER_CPU/cpu0/cpufreq/scaling_available_governors"
./flpower saver on
[ "$(g 0)" = schedutil ] && ok "no powersave governor: unchanged" || bad "wrote an unavailable governor"
./flpower saver off

# ---- sleep: flpower sleep-now against a made-up /sys/power, hook directory and log ------------------
sysd=$dir/syspower sleepd=$dir/sleep.d
mkdir -p "$sysd" "$sleepd"
export FLPOWER_SYS=$sysd FLPOWER_SLEEPD=$sleepd FLPOWER_LOG=$dir/flpower.log FLPOWER_RUN=$dir
echo "freeze mem disk" >"$sysd/state"
echo "s2idle [deep]" >"$sysd/mem_sleep"
printf '#!/bin/sh\necho "hook one $1" >>"%s/hooks"\n' "$dir" >"$sleepd/10-one"
printf '#!/bin/sh\necho "hook two $1" >>"%s/hooks"\nexit 3\n' "$dir" >"$sleepd/20-two"
printf '#!/bin/sh\necho "hook loose $1" >>"%s/hooks"\n' "$dir" >"$sleepd/30-loose"
printf '#!/bin/sh\necho "hook notx $1" >>"%s/hooks"\n' "$dir" >"$sleepd/40-notx"
chmod 755 "$sleepd/10-one" "$sleepd/20-two"; chmod 777 "$sleepd/30-loose"; chmod 644 "$sleepd/40-notx"
./flpower sleep-now key 2>/dev/null && ok "sleep-now runs" || bad "sleep-now failed"
head -c3 "$sysd/state" | grep -q "^mem" && ok "mem was written to state" || bad "state: $(cat "$sysd/state")"
[ "$(cat "$dir/hooks")" = "$(printf 'hook one pre\nhook two pre\nhook one post\nhook two post')" ] && ok "hooks ran pre and post in name order" || bad "hooks: $(cat "$dir/hooks")"
grep -q "30-loose pre: skipped (writable by others)" "$dir/flpower.log" && grep -q "40-notx pre: skipped (not executable)" "$dir/flpower.log" && ok "loose and non-executable hooks are skipped and logged" || bad "skips not logged"
grep -q "20-two post: FAILED" "$dir/flpower.log" && grep -q "why=key" "$dir/flpower.log" && grep -q "mem_sleep='s2idle \[deep\]'" "$dir/flpower.log" && grep -q "awake again: resumed" "$dir/flpower.log" && ok "the log names the reason, the mode, the failing hook and the resume" || bad "log: $(cat "$dir/flpower.log")"
echo "freeze disk" >"$sysd/state"; : >"$dir/hooks"
./flpower sleep-now >/dev/null 2>&1; head -c6 "$sysd/state" | grep -q "^freeze" && ok "only freeze offered: freeze is written" || bad "freeze: $(cat "$sysd/state")"
echo "disk" >"$sysd/state"; : >"$dir/hooks"
./flpower sleep-now 2>/dev/null; [ $? = 1 ] && [ ! -s "$dir/hooks" ] && ok "no mem and no freeze: refused before any hook" || bad "no sleep state accepted"
./flpower sleep-now '$(id)' 2>/dev/null; [ $? = 2 ] && ok "a reason outside the fixed list is refused" || bad "odd reason accepted"
./flpower suspend a b 2>/dev/null; [ $? = 2 ] && ok "suspend with extra words is refused" || bad "extra words"
chmod 777 "$sleepd"; echo "freeze mem" >"$sysd/state"; : >"$dir/hooks"
./flpower sleep-now >/dev/null 2>&1; [ ! -s "$dir/hooks" ] && grep -q "closed to others: no hook is run" "$dir/flpower.log" && ok "a hook directory others can write is not used" || bad "open directory used"
chmod 755 "$sleepd"
unset FLPOWER_SYS FLPOWER_SLEEPD FLPOWER_LOG FLPOWER_RUN
# ---- the Bluetooth sleep hook (sleep.d/30-bluetooth): adapter gone after the wake-up -> btusb reloaded ------------
bt=$dir/bt; mkdir -p "$bt/sys/class/bluetooth" "$bt/bin"
cat >"$bt/bin/modprobe" <<EOT
#!/bin/sh
echo "modprobe \$*" >>"$bt/mods"
[ "\$1" = btusb ] && mkdir -p "$bt/sys/class/bluetooth/hci0"
exit 0
EOT
printf '#!/bin/sh\necho "rfkill $*" >>"%s/mods"\n' "$bt" >"$bt/bin/rfkill"
printf '#!/bin/sh\necho "rc $*" >>"%s/mods"\n' "$bt" >"$bt/rc"
chmod +x "$bt/bin/modprobe" "$bt/bin/rfkill" "$bt/rc"
btrun() { PATH=$bt/bin:$PATH FLBT_SYS=$bt/sys FLBT_STATE=$bt/state FLBT_WAIT=0 FLBT_RC=$bt/rc sh ./sleep.d/30-bluetooth "$@"; }
rm -f "$bt/mods"; mkdir -p "$bt/sys/class/bluetooth/hci0"
btrun pre >"$bt/o1"; rmdir "$bt/sys/class/bluetooth/hci0"; btrun post >"$bt/o2"; sleep 3
grep -q "adapter present" "$bt/o1" && grep -q "modprobe -r btusb" "$bt/mods" && grep -q "^modprobe btusb" "$bt/mods" && grep -q "rfkill unblock bluetooth" "$bt/mods" && grep -q "rc start" "$bt/mods" && ok "adapter gone after the wake-up: btusb reloaded, radio unblocked, service started" || bad "bt hook: $(cat "$bt/mods" 2>&1)"
rm -f "$bt/mods"; btrun pre >/dev/null; btrun post >/dev/null; sleep 2
[ ! -e "$bt/mods" ] && ok "adapter still there after the wake-up: left alone" || bad "bt hook touched a working adapter"
rm -rf "$bt/sys/class/bluetooth/hci0"; rm -f "$bt/mods"; btrun pre >/dev/null; btrun post >"$bt/o3"; sleep 1
[ ! -e "$bt/mods" ] && grep -q "no adapter before" "$bt/o3" && ok "no adapter before the sleep: nothing done" || bad "bt hook acted without an adapter"
[ $fails = 0 ] && echo "all tests passed" || echo "$fails test(s) failed"
exit $fails
