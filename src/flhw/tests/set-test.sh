#!/bin/bash
# Tests of flhw-set (the Hardware app's privileged helper), built without the setuid/password parts (FLHW_TEST) and
# with every path in a scratch tree. usage: tests/set-test.sh   (from src/flhw)
# SPDX-License-Identifier: Apache-2.0
set -u
cd "$(dirname "$0")/.."
w=$(mktemp -d)
trap 'rm -rf "$w"' EXIT
fails=0
ok() { printf '  %-66s ok\n' "$1"; }
bad() { printf '  %-66s FAIL\n' "$1"; fails=$((fails + 1)); }
check() { if eval "$2"; then ok "$1"; else bad "$1"; fi; }

mkdir -p "$w/etc" "$w/boot/flboot" "$w/mod/9.9.9" "$w/run"
cc -std=c17 -D_GNU_SOURCE -Wall -Wextra -Werror -DFLHW_TEST -DETCDIR="\"$w/etc\"" -DESPDIR="\"$w/boot\"" \
	-DMODDIR="\"$w/mod\"" -DKMSG="\"$w/kmsg\"" -DLIVEMARK="\"$w/run/live\"" -o "$w/flhw-set" flhw-set.c || exit 1
S() { FLHW_TEST_RELEASE=9.9.9 "$w/flhw-set" "$@"; }
printf 'kernel/drivers/net/wireless/realtek/rtw89/rtw89_8852be.ko.zst: kernel/x/rtw89_pci.ko.zst\nkernel/x/rtw89_pci.ko.zst:\nkernel/drivers/gpu/drm/nouveau/nouveau.ko.zst:\nkernel/fs/btrfs/btrfs.ko.zst:\n' > "$w/mod/9.9.9/modules.dep"
printf 'kernel/drivers/video/fbdev/core/fb.ko\n' > "$w/mod/9.9.9/modules.builtin"
conf='# flboot.conf -- written by the installer
timeout 5
cmdline root=PARTUUID=abc rootwait ro quiet panic=30'
printf '%s\n' "$conf" > "$w/boot/flboot/flboot.conf"

check "show on a fresh install: installed 1, nothing else" '[ "$(S show)" = "installed 1" ]'
S extra "pcie_aspm=off  mem_sleep_default=deep" 2>/dev/null
check "extra: one extra line, single spaces" 'grep -qx "extra pcie_aspm=off mem_sleep_default=deep" "$w/boot/flboot/flboot.conf"'
check "extra: the cmdline line is untouched" 'grep -qx "cmdline root=PARTUUID=abc rootwait ro quiet panic=30" "$w/boot/flboot/flboot.conf"'
check "extra: the first change keeps the installer's file" 'cmp -s <(printf "%s\n" "$conf") "$w/boot/flboot/flboot.conf.before-flhw"'
S extra "nomodeset" 2>/dev/null
check "extra again: replaced, still one line" '[ "$(grep -c ^extra "$w/boot/flboot/flboot.conf")" = 1 ] && grep -qx "extra nomodeset" "$w/boot/flboot/flboot.conf"'
check "show lists the extra options" 'S show | grep -qx "extra nomodeset"'
for bad in "init=/bin/sh" "rdinit=/x" "root=/dev/sda1" "rw" "single" "flive.id=x" 'a;reboot' 'a$(id)' "quiet	init=/bin/sh"; do
	S extra "$bad" 2>/dev/null; r=$?
	check "extra refuses '$bad' (exit 3)" '[ $r = 3 ]'
done
check "a refused extra changed nothing" 'grep -qx "extra nomodeset" "$w/boot/flboot/flboot.conf"'
S extra "" 2>/dev/null
check "extra '': the line is gone" '! grep -q ^extra "$w/boot/flboot/flboot.conf" && cmp -s <(printf "%s\n" "$conf") "$w/boot/flboot/flboot.conf"'

S block nouveau on 2>/dev/null
check "block: blacklist + install /bin/false" 'grep -qx "blacklist nouveau" "$w/etc/modprobe.d/flhw.conf" && grep -qx "install nouveau /bin/false" "$w/etc/modprobe.d/flhw.conf"'
S block rtw89-8852be on 2>/dev/null
check "block: - and _ are the same (rtw89-8852be is rtw89_8852be)" 'grep -qx "blacklist rtw89_8852be" "$w/etc/modprobe.d/flhw.conf"'
S block nouveau on 2>/dev/null
check "block twice: listed once" '[ "$(grep -c "blacklist nouveau" "$w/etc/modprobe.d/flhw.conf")" = 1 ]'
S block btrfs on 2>/dev/null; r=$?
check "block refuses a driver the computer needs to start (btrfs, exit 3)" '[ $r = 3 ] && ! grep -q btrfs "$w/etc/modprobe.d/flhw.conf"'
S block fb on 2>/dev/null; r=$?
check "block refuses a built-in driver (exit 5)" '[ $r = 5 ]'
S block nosuchdriver on 2>/dev/null; r=$?
check "block refuses an unknown driver (exit 3)" '[ $r = 3 ]'
S block "../../etc/x" on 2>/dev/null; r=$?
check "block refuses a path (exit 3)" '[ $r = 3 ]'
S options rtw89_pci "disable_aspm_l1=Y disable_clkreq=Y" 2>/dev/null
check "options: written" 'grep -qx "options rtw89_pci disable_aspm_l1=Y disable_clkreq=Y" "$w/etc/modprobe.d/flhw.conf"'
S options rtw89_pci 'x=1 ; rm' 2>/dev/null; r=$?
check "options refuse ; (exit 3)" '[ $r = 3 ]'
S options rtw89_pci "" 2>/dev/null
check "options '': removed" '! grep -q "^options rtw89_pci" "$w/etc/modprobe.d/flhw.conf"'
S block nouveau off 2>/dev/null
check "block off: unblocked, the other stays" '! grep -q nouveau "$w/etc/modprobe.d/flhw.conf" && grep -q rtw89_8852be "$w/etc/modprobe.d/flhw.conf"'
check "show lists the blocked driver" 'S show | grep -qx "block rtw89_8852be"'
S extra "quiet_extra=1" 2>/dev/null
S reset 2>/dev/null
check "reset: no flhw.conf, no extra line" '[ ! -e "$w/etc/modprobe.d/flhw.conf" ] && ! grep -q ^extra "$w/boot/flboot/flboot.conf"'

cat > "$w/kmsg" <<'K'
6,100,2000,-;rtw89_8852be 0000:02:00.0: Direct firmware load for rtw89/rtw8852b_fw-1.bin failed with error -2
 SUBSYSTEM=pci
 DEVICE=+pci:0000:02:00.0
6,101,2001,-;rtw89_8852be 0000:02:00.0: Direct firmware load for rtw89/rtw8852b_fw-1.bin failed with error -2
4,102,2002,-;Bluetooth: hci0: RTL: firmware file rtl_bt/rtl8852bu_fw.bin not found
4,103,2003,-;bluetooth hci0: Direct firmware load for rtl_bt/rtl8852bu_fw.bin failed with error -2
6,104,2004,-;usb 1-3: some other line with a secret
4,105,2005,-;i915 0000:00:02.0: Direct firmware load for i915/x$(id).bin failed with error -2
K
out=$(S firmware)
check "firmware: one line per device and file" '[ "$(grep -c rtw8852b_fw-1.bin <<< "$out")" = 1 ] && grep -qx "fw 0000:02:00.0 rtw89/rtw8852b_fw-1.bin" <<< "$out"'
check "firmware: the Bluetooth device's line" 'grep -qx "fw hci0 rtl_bt/rtl8852bu_fw.bin" <<< "$out"'
check "firmware: nothing else of the log" '[ "$(wc -l <<< "$out")" = 2 ] && ! grep -q secret <<< "$out"'

touch "$w/run/live"
S extra "nomodeset" 2>/dev/null; r=$?
check "on the live system changes are refused (exit 4)" '[ $r = 4 ] && ! grep -q ^extra "$w/boot/flboot/flboot.conf"'
check "on the live system show says installed 0" 'S show | grep -qx "installed 0"'
S frobnicate 2>/dev/null; r=$?
check "unknown command: usage (exit 2)" '[ $r = 2 ]'
if [ "$fails" -ne 0 ]; then echo "$fails flhw-set test(s) failed"; exit 1; fi
echo "flhw-set tests passed"
