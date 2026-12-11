#!/bin/bash
# mkfake.sh DIR SCENARIO  (ok | amber | red)
d=$1; sc=$2
rm -rf "$d"; mkdir -p "$d/sys/class/drm/card0/device" "$d/sys/class/ieee80211/phy0/device" "$d/sys/class/power_supply/BAT0" "$d/sys/firmware/efi/efivars" "$d/proc" "$d/sys/bus/platform/drivers/simple-framebuffer" "$d/sys/bus/pci/drivers/rtw89_8852be" "$d/sys/bus/pci/drivers/amdgpu"
echo Battery > "$d/sys/class/power_supply/BAT0/type"; echo 82 > "$d/sys/class/power_supply/BAT0/capacity"; echo Charging > "$d/sys/class/power_supply/BAT0/status"
echo 0x10ec > "$d/sys/class/ieee80211/phy0/device/vendor"
ln -s ../../../../bus/pci/drivers/rtw89_8852be "$d/sys/class/ieee80211/phy0/device/driver"
echo 0x1002 > "$d/sys/class/drm/card0/device/vendor"
printf 'model name\t: AMD Ryzen 5 3500U with Radeon Vega Mobile Gfx\nflags\t\t: fpu vme lm sse4_2 ssse3\n' > "$d/proc/cpuinfo"
printf '\x06\0\0\0\x00' > "$d/sys/firmware/efi/efivars/SecureBoot-8be4df61-93ca-11d2-aa0d-00e098032b8c"
case $sc in
ok) ln -s ../../../../bus/pci/drivers/amdgpu "$d/sys/class/drm/card0/device/driver"; printf 'MemTotal:       7340000 kB\n' > "$d/proc/meminfo" ;;
amber) ln -s ../../../../bus/platform/drivers/simple-framebuffer "$d/sys/class/drm/card0/device/driver"; printf 'MemTotal:       1010000 kB\n' > "$d/proc/meminfo"
  printf '\x06\0\0\0\x01' > "$d/sys/firmware/efi/efivars/SecureBoot-8be4df61-93ca-11d2-aa0d-00e098032b8c"; rm -rf "$d/sys/class/ieee80211/phy0" ;;
red) ln -s ../../../../bus/platform/drivers/simple-framebuffer "$d/sys/class/drm/card0/device/driver"; printf 'MemTotal:        560000 kB\n' > "$d/proc/meminfo"
  rm -rf "$d/sys/firmware/efi"; echo 5 > "$d/sys/class/power_supply/BAT0/capacity"; echo Discharging > "$d/sys/class/power_supply/BAT0/status" ;;
esac
