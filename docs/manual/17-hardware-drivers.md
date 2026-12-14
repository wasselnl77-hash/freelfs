# 17. Hardware and drivers: GPUs, firmware, sound, Bluetooth, printing, displays and power

> This chapter lists the drivers and firmware that FreeLFS builds in, how graphics, sound, Bluetooth, printing,
> displays and power are wired, and what has been tested on real hardware. It is for administrators and for testers
> who want to know what to report.

## In this chapter

- [Support at a glance](#support-at-a-glance)
- [Graphics](#graphics)
- [Kernel drivers by vendor](#kernel-drivers-by-vendor)
- [Firmware and microcode](#firmware-and-microcode)
- [Sound](#sound)
- [Bluetooth](#bluetooth)
- [Printing](#printing)
- [Displays and night light](#displays-and-night-light)
- [Power](#power)
- [Backlight and keys](#backlight-and-keys)
- [Safe graphics and failure reports](#safe-graphics-and-failure-reports)
- [Known limits](#known-limits)

## Support at a glance

FreeLFS targets x86_64 laptops and desktops with UEFI, from about 2015 on, with 1 GB of RAM or more.

| Area | Status |
|---|---|
| AMD laptop (Ryzen 5 7520U, Radeon 610M, Realtek rtw89 Wi-Fi) | **tested on a real laptop**: desktop, Wi-Fi, Bluetooth and sound; suspend, lid and power key |
| Intel laptop (Intel Ice Lake, i915, Atheros ath10k Wi-Fi) | **tested on a real laptop**: the desktop and Wi-Fi worked. The 3D renderer was not checked |
| NVIDIA | phase 1 only: the nouveau driver and the Safe graphics entry are built. **Not run on a real NVIDIA card** |
| Old Intel (HD 2500, Ivy Bridge) | Safe graphics and failure reports are in place; not tried on the real machine |
| VMware, VirtualBox, Hyper-V | kernel drivers built in. Desktop tested on QEMU's VMware-compatible device; VirtualBox and Hyper-V not tested |
| QEMU/KVM | tested in QEMU (virtio-gpu, `-vga std`, `-vga vmware`) |

Intel 3D is built (see below), but no real Intel GPU has confirmed it yet. Drivers that the kernel has but no test
has run are listed as "built" in this chapter, not as "working".

## Graphics

### Kernel modesetting

| Vendor | Drivers (kernel modules unless noted) |
|---|---|
| AMD | `amdgpu` with the display core (GCN and newer, and also GCN 1 and 2); `radeon` (TeraScale, modesetting only) |
| Intel | `i915` (Gen 4 to Alder Lake, DG1); `xe` (Xe2, Lunar Lake, Battlemage; Tiger Lake and newer only with `xe.force_probe`) |
| NVIDIA | `nouveau` with KMS (module); firmware for Turing and newer is in `linux-firmware` (the GSP files) |
| Virtual machines | `vmwgfx` (VMware and VirtualBox VMSVGA), `vboxvideo` (VirtualBox VBoxVGA), `hyperv_drm` (Hyper-V generation 2), `virtio_gpu`, `bochs`, `qxl`, `cirrus-qemu`, and `simpledrm` (built in, the firmware framebuffer) |

### Userspace (Mesa 26.1.7, recipe `mesa`)

| Driver | Built | Notes |
|---|---|---|
| `radeonsi` | yes | AMD OpenGL |
| `nouveau` | yes | NVIDIA OpenGL with the classic driver; limited on Turing and newer |
| `iris` and `crocus` | yes | Intel OpenGL (iris: Gen 8 and newer; crocus: Gen 4 to Haswell) |
| `llvmpipe`, `softpipe` | yes | software OpenGL, the fallback for any GPU without a driver |
| `virgl`, `zink` | yes | QEMU's 3D, and OpenGL on Vulkan |
| `svga` | **not yet** | VMware and VirtualBox 3D; in the recipe but the package does not contain it yet (the next build bumps the release) |
| Vulkan: `radv`, `amd` | yes | AMD Vulkan |
| Vulkan: `anv`, `hasvk` | yes | Intel Vulkan (anv: Gen 9 and newer; hasvk: Ivy Bridge to Broadwell) |
| Vulkan: `lavapipe` (`swrast`) | yes | software Vulkan |
| `r600` | no | TeraScale draws through llvmpipe |

The Intel drivers need the clang toolchain at build time (`llvm`, `spirv-llvm-translator`, `libclc`, group `deferred`).
They were built on a rented cloud machine with enough RAM for clang's link step; the build host (7 GB RAM) was too small
for it. Until an Intel GPU reports a working 3D renderer, treat Intel 3D as built but unconfirmed.

## Kernel drivers by vendor

The kernel is `linux` 7.3 (`config/kernel/freelfs.config`); `linux-lts` 6.18 is the fallback. Built in: the drivers
the root device needs (btrfs, NVMe, SATA/AHCI, Intel VMD), so an installed system needs no initramfs. Everything else
is a module that udev loads.

| Area | Intel | AMD |
|---|---|---|
| CPU frequency | `intel_pstate`; `acpi-cpufreq` for old CPUs | `amd-pstate` (mode active; flpower writes the energy preference); `acpi-cpufreq` |
| Idle and suspend | `intel_idle`, `pmc_core` | `amd_pmc` |
| Graphics | see above | see above |
| Audio | HDA codecs (Realtek, Conexant, Cirrus, Sigmatel, Analog, VIA, CA0132), HDMI audio, SOF for Apollo Lake to Lunar Lake, SoundWire | HDA, HDMI audio, ACP6x (Ryzen 6000 and 7020), ACP 6.3 (7040, 8040), SOF for Renoir and ACP63 |
| Wi-Fi | `iwlwifi` (iwlmvm, iwldvm, iwlmld for Wi-Fi 7) | Realtek `rtw88` and `rtw89`; MediaTek `mt7921`, `mt7922`, `mt7925`; these chips are on both vendors' laptops |
| Wi-Fi (other) | Atheros `ath9k`, `ath10k`, `ath11k`, `ath12k`; Broadcom `brcmfmac`; Realtek `rtl8xxxu` and the older `rtlwifi`; MediaTek `mt76x2e`, `mt7915e` | the same list |
| Bluetooth | `btusb` with `btintel`, `btrtl`, `btmtk`, `btbcm`; Intel PCIe Bluetooth | `btusb` (Realtek and MediaTek chips) |
| Ethernet | `e1000e`, `igb`, `igc` | `r8169`, `r8152` (USB), CDC USB tethering |
| Storage | NVMe, SATA/AHCI, Intel VMD (built in), SD readers | NVMe, SATA/AHCI |
| Touchpad and sensors | Intel LPSS and pin controllers, I2C-HID, SMBus touchpads, Intel ISH | I2C-HID, SMBus touchpads, `amd_sfh` |
| Temperatures | `coretemp`, `int340x`, `powerclamp`, `RAPL` | `k10temp` |
| Laptop extras | ThinkPad, IdeaPad, Dell, HP, ASUS and Acer extras (hotkeys, platform profile) | the same drivers by maker |

Not enabled: AMD PMF, AMD PSP and `ccp`, Intel MEI, webcams (there is no camera app), and the Thunderbolt or USB4
drivers are present but not tested.

## Firmware and microcode

| Package | Content |
|---|---|
| `linux-firmware` (20261019) | amdgpu, radeon, i915 (GuC, HuC, DMC), xe, NVIDIA (`nvidia/`: GSP and booter files for Turing to Blackwell), Intel Bluetooth (`intel/ibt`), Intel ISH, iwlwifi, rtw88, rtw89, rtl_nic, rtl_bt, MediaTek, Cirrus amplifiers, Atheros (`ath9k_htc`, `ath10k`, `ath11k`, `ath12k` with their Bluetooth files), Broadcom `brcm`, Realtek `rtlwifi` |
| `sof-firmware` (2026.09.2) | Sound Open Firmware for Intel SOF audio and SoundWire codecs |
| `microcode` (20261110) | Intel and AMD CPU microcode in `/boot/ucode.img` |

The package is pruned to keep the image small. Only the newest files of each Wi-Fi family are kept, and the Intel camera,
NPU, server and audio-DSP firmware, the Tegra SoC firmware and the MediaTek router firmware are left out.

**Early microcode:** the installer copies `/boot/ucode.img` to the EFI partition and writes `initrd=\ucode.img` before
the root line in `flboot.conf`. The kernel loads it first. The live ISO's boot image is too small for it, so the live
system runs without early microcode. An **existing** install keeps its `flboot.conf` until that line and the file are
added by hand (see [11](11-boot-process.md)). Check with `dmesg | grep -i microcode`.

## Graphics userspace: video decoding

- VA-API: `libva` 2.24.1 with the DRM and Wayland backends.
- AMD: Mesa's `radeonsi` video driver, with all the codecs Mesa has.
- Intel: `intel-media-driver` 26.4.2 with `gmmlib`, for Broadwell and newer. Older Intel GPUs have no VA-API driver.
- flvideo and mpv use `hwdec=auto-copy-safe`: the hardware path when a driver works, software decoding otherwise.
- FreeBWS decodes in software. GStreamer's `va` plugin is not built.

## Sound

The sound stack is **PipeWire** 1.6.8 as the sound server, **WirePlumber** 0.5.15 as the session policy, and
**pipewire-pulse** for programs that speak PulseAudio. The session script starts them (see [14](14-services-init.md)).
The ALSA drivers come from the kernel.

- **flsound** (`src/flsound`) plays the five system sounds: login, notification, error, volume tick and screenshot.
  They are computed in the program at start, not stored as files. `flsound --list` shows the names.
- **Settings > General > System sounds** writes `sounds=0` to `~/.config/freelfs/desktop.conf` to turn them off.
- The volume and microphone keys (XF86AudioRaiseVolume, XF86AudioLowerVolume, XF86AudioMute, XF86AudioMicMute) change
  the volume and show the on-screen indicator. Play, Stop, Next and Previous go to the music player over MPRIS
  (`flmusic --ctl`).

## Bluetooth

- **BlueZ** 5.88 (`bluetoothd`) with the SBC codec, for headphones and speakers. PipeWire's bluez5 plugin takes the
  audio. The other audio codecs are switched off in the PipeWire recipe.
- The rc service `bluetooth` runs `bluetoothd` **only while an adapter is present** (`/sys/class/bluetooth/hci*`).
  The udev rule `90-flbluetooth.rules` starts the service when an adapter appears. Without an adapter nothing runs.
- A default pairing agent (NoInputNoOutput) runs with `bluetoothd`, so that a pairing from Settings does not fail with
  "No agent is registered". Pairing is the "just works" kind: headphones, speakers and mice.
- The D-Bus policy `seat-dbus.conf` lets members of group `seat` use `org.bluez`.
- **Settings > Bluetooth** (`src/flsettings/bluetooth.c`) runs `bluetoothctl` only. It lists paired devices with their
  battery level where the device reports one, and it can connect, disconnect, forget a device, scan for 10 seconds,
  and pair (pair, trust and connect in one go). "No Bluetooth adapter found" appears when there is none.
- Tested: the Bluetooth adapter came back by itself after suspend on the AMD laptop. Pairing with a device has not been
  described in the test notes.

## Printing

- **CUPS** 2.4.20 (`recipes/cups`) with avahi for printer discovery and libusb for USB printers. It is **driverless**:
  printers that support IPP Everywhere need no driver. `lpadmin -E -m everywhere` builds the queue.
- Two small filters, `pdftopdf` and `pdftopwg`, stand in for cups-filters, which would need qpdf (a C++ program).
- **On demand:** the rc service `cups` starts only `flsocketd`, which listens on `/run/cups/cups.sock`. It starts
  `cupsd` and avahi when a client connects (`lp`, `lpstat`, `lpadmin`, or Settings > Printers). `flcupsd` stops them
  again after 60 seconds without a job.
- **Settings > Printers** (`src/flsettings/printers.c`) uses only the CUPS tools: search for printers, add one with
  `lpadmin -E -m everywhere`, remove one (asked first), set the default, print a test page, cancel jobs. Without `lpstat`
  the page says "Printing is not installed".
- Not tested with a real printer.

## Displays and night light

**flcomp** (the compositor) treats every connector as an **output**, named for example `eDP-1` or `HDMI-A-1`.

- Enabled outputs form one desktop. The **primary** output carries the panel, the start menu and notifications.
- Each output has its own mode and scale. The Settings choices are 100, 125, 150, 175 and 200 percent. `fldisplay` takes
  the same values as 1, 1.25, 1.5, 1.75 and 2. Clients draw at scale 1, and flcomp enlarges the picture, so fractional
  scales look a little soft.
- flcomp re-reads the outputs when the kernel reports a change (a `drm` udev event). The panel, the overview and the
  desktop icons assume that the primary output is at the top left.

```text
fldisplay list                                       one line per output
fldisplay set NAME [mode=WxH@HZ] [scale=S] [pos=X,Y] [enabled=0|1] [primary=1]
fldisplay revert                                     return to the settings before the last change
fldisplay nightlight on|off|auto [temp=2700..6500] [from=HH:MM] [to=HH:MM]
```

- **Settings > Display** applies a change at once and then shows "Keep these settings?" with a countdown of 15 seconds.
  If nobody keeps the change, `fldisplay revert` runs. The same happens if Settings closes during the countdown.
- **Night light** fades the colours to warmer light over 2 seconds. The default is 4000 K. In `auto` mode the default
  times are 20:00 to 07:00, checked every 30 seconds (`src/flcomp/nightlight.c`). The keys are `nightlight=`,
  `nightlight_temp=`, `nightlight_from=` and `nightlight_to=` in `desktop.conf`.
- Multi-monitor and night light were checked in QEMU and headless only. Real multi-monitor hardware is not yet tested.

## Power

| Feature | How it works |
|---|---|
| Power menu | the panel runs `flpower off`, `flpower restart` or `flpower logout` |
| Sleep | `flpower suspend` asks flcomp to lock the screen first, then sleeps. Without a desktop it sleeps at once |
| Sleep itself | `flpower sleep-now` runs the programs in `/etc/flpower/sleep.d/` with `pre`, writes `mem` to `/sys/power/state` (or `freeze` when `mem` is not offered), then runs them with `post`. The hook programs are `10-wifi`, `20-audio` and `30-bluetooth` |
| Log | `/var/log/flpower.log` records each step, the kernel's suspend statistics and any hook that failed |
| Power saving | `flpower saver on` or `off` sets the `powersave` governor and the power-saving energy preference on every CPU. In the desktop, `power_saver=1` caps the frame rate at 30 per second and dims the backlight to 70 percent |
| Performance mode | `performance=auto`, `on` or `off` in `desktop.conf`. Performance mode removes the frame cap; `auto` turns it on while a fullscreen window is on top |
| Battery | the panel's battery flyout reads `/sys/class/power_supply` |

**Settings > Power** holds the choices, with these keys:

| Setting | Key | Choices |
|---|---|---|
| When the lid is closed | `lid_action` | suspend, lock or nothing |
| What one press of the power button does | `power_key_action` | the Settings page offers ask, suspend, shut down and nothing |
| Battery critically low | `battery_critical_action` | the page's choice; the notice says it acts after 60 seconds unless the charger is plugged in |
| Sleep when idle on battery | `idle_suspend_battery_min` | minutes, from Never to 30 minutes (the default is 15) |
| Sleep when idle on mains | `idle_suspend_ac_min` | minutes, the same list |
| Say when the charger is plugged in or out | `notify_power_source` | a notice with the charge and the time left |

The kernel decides the sleep mode. `/sys/power/mem_sleep` shows which one is used (on the AMD laptop: `s2idle`). Sleep from
the menu, the lid, the power key and idle suspend were tested on the AMD laptop, and Wi-Fi, Bluetooth and audio came back
by themselves after resume. Battery-triggered suspend and the battery flyout have not been tested on a real battery.

FreeLFS installs no thermal daemon and no power-profiles daemon. The kernel drivers and the firmware throttle the CPU,
and flpower writes the governor and the energy preference directly.

## Backlight and keys

- `/sys/class/backlight/*` is used by flsettings and flcomp. When a laptop has more than one backlight, the preference
  is `firmware`, then `platform`, then `raw`.
- The udev rule `90-flsettings-backlight.rules` gives group `seat` write access to each backlight, so Settings can change
  the brightness without a password.
- XF86MonBrightnessUp and XF86MonBrightnessDown change the brightness. The `brightness=` key in `desktop.conf` sets it at
  start.

## Safe graphics and failure reports

- The boot menu always offers **FreeLFS (Safe graphics, kernel ...)** (`src/flboot/conf.c`). It starts the newest kernel
  with `nomodeset nouveau.modeset=0`. No GPU driver takes the screen; the firmware framebuffer stays the display, and
  flcomp drives it as a plain KMS device with one dumb buffer. Use it when a GPU driver hangs or the screen stays black.
- When the desktop does not start, `flmount fail-report` saves dmesg, the graphics devices and their drivers, and the
  start log in `/var/log/flfail-*.txt`. A copy goes to the folder `freelfs-reports` on the live stick, if the stick is
  writable.
- Settings > About > **Save a report** and `flreport` collect the device lists and logs for a report ([19](19-admin-reference.md)).

## Diagnostics

| Tool or file | Shows |
|---|---|
| `dmesg` | kernel messages, including driver and firmware lines (filter for `firmware` or `microcode`) |
| `lsmod` | loaded modules |
| `lspci -nnk` | PCI devices and the driver bound to each (pciutils is in the image) |
| `lsusb` | USB devices (usbutils is in the image) |
| `ls /sys/class/backlight` | backlight devices |
| `vainfo` | VA-API drivers (libva-utils is not in the image; `libva` is) |
| `flreport` | a tarball with logs, kernel messages, `/sys` device lists, settings and the network ([19](19-admin-reference.md)) |

`vulkaninfo --summary` and `glxinfo` are not packaged yet, so the 3D status of a machine cannot be read from the image.

## Known limits

| Item | Status |
|---|---|
| Intel 3D (iris, crocus, anv, hasvk) | built with the clang toolchain; no real Intel GPU has confirmed it |
| VMware and VirtualBox 3D (`svga`) | in the recipe, not in the package yet |
| r600 (TeraScale 3D) | not built; modesetting only |
| NVIDIA | phase 1 (nouveau, firmware, Safe graphics) is built; no real NVIDIA card has run it |
| Secure Boot | not supported. flboot and the kernels are not signed, so Secure Boot must be off ([15](15-users-security.md)) |
| Webcams | not enabled in the kernel |
| Multi-monitor, real printers, Bluetooth audio on other hardware | not tested on real hardware |
| VirtualBox and Hyper-V guests | drivers built; not tested |
| Battery flyout and battery-triggered suspend | not tested on a real battery (the image has no battery in QEMU) |

**Testers wanted:** an Intel laptop with VMD or RST NVMe, one with SOF audio, one with Wi-Fi 7, an AMD laptop with
MT7922 or MT7925, and a Ryzen 7040 or 8040 machine. Please send the `flreport` tarball, and the output of `dmesg`,
`lsmod`, `lspci -nnk` and `/sys/class/backlight`.

## See also

- [16. Networking](16-networking.md): the Wi-Fi and wired stack that uses these drivers.
- [14. Services and init](14-services-init.md): the Bluetooth, CUPS and power services.
- [15. Users, login and security](15-users-security.md): group `seat`, and the password for root actions.
- [18. Performance and RAM](18-performance-ram.md): the memory cost of these services.
- [19. Command reference](19-admin-reference.md): `flpower`, `fldisplay`, `flsound` and the other tools.
