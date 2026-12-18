#!/bin/bash
# A small fake computer for the Hardware app's tests: tests/mkfake.sh DIR
#   GPU 1002:1506 with amdgpu, Wi-Fi 10ec:b85b WITHOUT a driver (its firmware is missing), a USB webcam, an NVMe disk,
#   a PS/2 keyboard, a battery at 72 % health, the IOMMU (no driver, never has one).
# SPDX-License-Identifier: Apache-2.0
set -e
d=${1:?dir}
rm -rf "$d"; mkdir -p "$d"
cd "$d"
pci() { # ADDR CLASS VEN DEV DRIVER MODULE
	local p=sys/devices/pci0000:00/$1
	mkdir -p "$p" sys/bus/pci/devices
	echo "$2" > "$p/class"; echo "$3" > "$p/vendor"; echo "$4" > "$p/device"
	echo "pci:v0000${3#0x}d0000${4#0x}" > "$p/modalias"
	if [ -n "$5" ]; then
		mkdir -p "sys/bus/pci/drivers/$5"
		ln -s "../../../bus/pci/drivers/$5" "$p/driver"
		[ -n "$6" ] && mkdir -p "sys/module/$6" && ln -s "../../../../module/$6" "sys/bus/pci/drivers/$5/module"
	fi
	ln -s "../../../devices/pci0000:00/$1" "sys/bus/pci/devices/$1"
}
pci 0000:03:00.0 0x030000 0x1002 0x1506 amdgpu amdgpu
echo 1 > sys/devices/pci0000:00/0000:03:00.0/boot_vga
pci 0000:02:00.0 0x028000 0x10ec 0xb85b "" ""
pci 0000:00:00.2 0x080600 0x1022 0x14b6 "" ""
pci 0000:00:01.0 0x060000 0x1022 0x14b5 "" ""
# NVMe controller and its disk
pci 0000:01:00.0 0x010802 0x1c5c 0x1d59 nvme nvme
mkdir -p sys/devices/pci0000:00/0000:01:00.0/nvme/nvme0/nvme0n1 sys/block
echo "SK hynix BC901 HFS512GEJ9X108N" > sys/devices/pci0000:00/0000:01:00.0/nvme/nvme0/model
ln -s .. sys/devices/pci0000:00/0000:01:00.0/nvme/nvme0/nvme0n1/device
echo 1000215216 > sys/devices/pci0000:00/0000:01:00.0/nvme/nvme0/nvme0n1/size
ln -s ../devices/pci0000:00/0000:01:00.0/nvme/nvme0/nvme0n1 sys/block/nvme0n1
# a USB webcam on a port of a USB controller
pci 0000:03:00.3 0x0c0330 0x1022 0x1503 xhci_hcd xhci_pci
u=sys/devices/pci0000:00/0000:03:00.3/usb5/5-1
mkdir -p "$u/5-1:1.0" sys/bus/usb/devices sys/bus/usb/drivers/uvcvideo sys/module/uvcvideo
echo ef > "$u/bDeviceClass"; echo Quanta > "$u/manufacturer"; echo "HP True Vision HD Camera" > "$u/product"
echo 0408 > "$u/idVendor"; echo 5489 > "$u/idProduct"
echo 0e > "$u/5-1:1.0/bInterfaceClass"; echo "usb:v0408p5489ic0E" > "$u/5-1:1.0/modalias"
ln -s ../../../../../../bus/usb/drivers/uvcvideo "$u/5-1:1.0/driver"
ln -s ../../../module/uvcvideo sys/bus/usb/drivers/uvcvideo/module
ln -s ../../../devices/pci0000:00/0000:03:00.3/usb5/5-1 sys/bus/usb/devices/5-1
ln -s ../../../devices/pci0000:00/0000:03:00.3/usb5/5-1/5-1:1.0 sys/bus/usb/devices/5-1:1.0
# a PS/2 keyboard
k=sys/devices/platform/i8042/serio0
mkdir -p "$k/input/input0/id" sys/class/input sys/bus/serio/drivers/atkbd
echo "AT Translated Set 2 keyboard" > "$k/input/input0/name"
echo 0011 > "$k/input/input0/id/bustype"; echo 0001 > "$k/input/input0/id/vendor"; echo 0001 > "$k/input/input0/id/product"
ln -s ../../../../bus/serio/drivers/atkbd "$k/driver"
ln -s ../../../serio0 "$k/input/input0/device"
ln -s ../../devices/platform/i8042/serio0/input/input0 sys/class/input/input0
# a worn battery
b=sys/class/power_supply/BAT0
mkdir -p "$b"
echo Battery > "$b/type"; echo Discharging > "$b/status"; echo Li-ion > "$b/technology"; echo 55 > "$b/capacity"
echo 412 > "$b/cycle_count"; echo 27100000 > "$b/energy_full"; echo 37600000 > "$b/energy_full_design"
echo HP > "$b/manufacturer"; echo Primary > "$b/model_name"
# the computer
mkdir -p sys/class/dmi/id proc/sys/kernel sys/firmware/efi/efivars usr/share/hwdata
echo HP > sys/class/dmi/id/sys_vendor; echo "HP 255 15.6 inch G10 Notebook PC" > sys/class/dmi/id/product_name
printf 'processor\t: 0\nmodel name\t: AMD Ryzen 5 7520U with Radeon Graphics\ncpu cores\t: 4\nphysical id\t: 0\nprocessor\t: 1\nprocessor\t: 2\nprocessor\t: 3\nprocessor\t: 4\nprocessor\t: 5\nprocessor\t: 6\nprocessor\t: 7\n' > proc/cpuinfo
echo "MemTotal:        7340032 kB" > proc/meminfo
echo 7.0.1-freelfs > proc/sys/kernel/osrelease
echo "root=PARTUUID=x ro quiet" > proc/cmdline
printf '\x06\x00\x00\x00\x01' > sys/firmware/efi/efivars/SecureBoot-8be4df61-93ca-11d2-aa0d-00e098032b8c
printf '1002  Advanced Micro Devices, Inc. [AMD/ATI]\n\t1506  Mendocino [Radeon 610M]\n10ec  Realtek Semiconductor Co., Ltd.\n\tb85b  RTL8852BE PCIe 802.11ax Wireless Network Controller [1T1R]\n1022  Advanced Micro Devices, Inc. [AMD]\n\t14b6  Family 17h-19h IOMMU\n\t1503  Rembrandt USB4 XHCI controller\n1c5c  SK hynix\n\t1d59  BC901 NVMe Solid State Drive\n' > usr/share/hwdata/pci.ids
printf '6,1,1,-;rtw89_8852be 0000:02:00.0: Direct firmware load for rtw89/rtw8852b_fw-1.bin failed with error -2\n' > kmsg
