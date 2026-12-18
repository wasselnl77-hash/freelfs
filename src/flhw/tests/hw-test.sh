#!/bin/bash
# The Hardware app's reading of a fake computer (tests/mkfake.sh): devices, drivers, problems, battery, report.
# usage: tests/hw-test.sh   (from src/flhw; host gcc, no libflui needed)
# SPDX-License-Identifier: Apache-2.0
set -u
cd "$(dirname "$0")/.."
w=$(mktemp -d)
trap 'rm -rf "$w"' EXIT
fails=0
ok() { printf '  %-66s ok\n' "$1"; }
bad() { printf '  %-66s FAIL\n' "$1"; fails=$((fails + 1)); }
check() { if eval "$2"; then ok "$1"; else bad "$1"; fi; }
tests/mkfake.sh "$w/root"
mkdir -p "$w/inc" "$w/etc" "$w/boot/flboot"
printf 'const char *fl_tr(const char *s);\n' > "$w/inc/flui.h"
cc -std=c17 -D_GNU_SOURCE -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Werror -I"$w/inc" -I../flui -o "$w/hwdump" hw.c tests/hwdump.c || exit 1
cc -std=c17 -D_GNU_SOURCE -DFLHW_TEST -DETCDIR="\"$w/etc\"" -DESPDIR="\"$w/boot\"" -DKMSG="\"$w/root/kmsg\"" \
	-DLIVEMARK="\"$w/nolive\"" -o "$w/flhw-set" flhw-set.c || exit 1
out=$(FLHW_ROOT=$w/root FLHW_SET=$w/flhw-set "$w/hwdump")
check "the model and processor" 'grep -q "^Computer: HP 255 15.6 inch G10 Notebook PC" <<< "$out" && grep -q "AMD Ryzen 5 7520U with Radeon Graphics (4 cores, 8 threads)" <<< "$out"'
check "Secure Boot on (efivar byte 1)" 'grep -q "UEFI, Secure Boot on" <<< "$out"'
check "the GPU by its short pci.ids name, with its driver" 'grep -A1 "^- AMD/ATI Radeon 610M" <<< "$out" | grep -q "driver amdgpu"'
check "the Wi-Fi card keeps its full name (no [1T1R])" 'grep -q "^- Realtek RTL8852BE PCIe 802.11ax Wireless Network Controller \[1T1R\]" <<< "$out"'
check "the Wi-Fi card: firmware missing, and which file" 'grep -A2 "RTL8852BE" <<< "$out" | grep -q "FIRMWARE MISSING" && grep -A2 "RTL8852BE" <<< "$out" | grep -q "not found: rtw89/rtw8852b_fw-1.bin"'
check "the IOMMU (no driver ever) is not a problem" 'grep -A1 "IOMMU" <<< "$out" | grep -q "\[-\]"'
check "bridges are left out" '! grep -q "1022:14b5" <<< "$out"'
check "the disk, not its controller, with the controller's driver" 'grep -A1 "^- SK hynix BC901" <<< "$out" | grep -q "NVMe nvme0n1.*driver nvme.*512 GB" && ! grep -q "1c5c:1d59" <<< "$out"'
check "the webcam is a camera, driver uvcvideo" 'grep -A3 "== Camera" <<< "$out" | grep -q "Quanta HP True Vision HD Camera" && grep -A1 "True Vision" <<< "$out" | grep -q uvcvideo'
check "the PS/2 keyboard with atkbd" 'grep -A1 "AT Translated Set 2 keyboard" <<< "$out" | grep -q "PS/2.*driver atkbd"'
check "battery health 72 %, 412 cycles" 'grep -q "Battery BAT0: Discharging, 55% charged, health 72% (27.1 of 37.6 Wh), 412 cycles" <<< "$out"'
check "the advanced settings: none (fresh install)" 'grep -A1 "== Advanced settings" <<< "$out" | grep -qx none'
out=$(FLHW_ROOT=$w/root FLHW_SET=/nonexistent "$w/hwdump")
check "without the helper: still a report, saying so" 'grep -q "flhw-set did not answer" <<< "$out" && grep -q "RTL8852BE" <<< "$out"'
if [ "$fails" -ne 0 ]; then echo "$fails hardware test(s) failed"; exit 1; fi
echo "hardware tests passed"
