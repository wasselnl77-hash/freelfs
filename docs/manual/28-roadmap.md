# 28. Roadmap

> What FreeLFS is built to do now, what is planned, and what is still open. For people who want to know where the project is
> going and how far each part has been tested. Nothing planned is a promise.

## In this chapter
- [Release stages](#release-stages)
- [How to read the status](#how-to-read-the-status)
- [Built, and how far it is tested](#built-and-how-far-it-is-tested)
- [The steps to the alpha](#the-steps-to-the-alpha)
- [Open items in the installer](#open-items-in-the-installer)
- [Planned after the alpha](#planned-after-the-alpha)
- [Hardware and the build machine](#hardware-and-the-build-machine)
- [Architectures and editions](#architectures-and-editions)
- [Security work](#security-work)

## Release stages

FreeLFS has four release stages. The project is in the first one.

1. **Pre-alpha** (now). Things break, and the tree and the repository change without notice. Use it only on a spare machine or in a
   virtual machine.
2. **Alpha.** Reached after the last of the steps listed below. It is for testers who report on real machines.
3. **Beta.** Features are frozen. Only fixes and polish go in.
4. **1.0 "stable".** Ready for daily use. FreeLFS stays a rolling release after 1.0. "Stable" means that an update does not break the system.

The criteria for 1.0 are:

- It works on 5 to 10 different real machines, with AMD, Intel and NVIDIA graphics, and checked Wi-Fi, sound, suspend and battery.
- Weeks of daily use by the project and its testers without data loss.
- Safe updates: a signed repository that is always current, and snapshots before each change ([chapter 13](13-packages-flpkg.md)).
- A reliable installer, including dual boot with Windows (see [the open items](#open-items-in-the-installer)).
- Secure Boot.
- No known serious bugs (crashes, data loss, security).
- Complete documentation: the manual, a FAQ and a list of tested hardware.

The alpha will take weeks of work. 1.0 needs months, because it needs testers with real hardware.

## How to read the status

- **Built** means the code is in the tree. It does not mean that it was run on real hardware. This manual says where it was tested.
- **Planned** means written down as a plan. It is not started, or not finished.
- **Not verified** means the repository does not show it. Nothing marked this way should be read as working.

The per-item status is in `docs/ROADMAP-NEXT.md`, and the open items per area are in `docs/INTEGRATION-TODO.md`.

## Built, and how far it is tested

The desktop has these parts. The test level is what the repository records.

| Area | Built | Tested |
|---|---|---|
| Desktop, panel, start menu, windows, workspaces, notifications, lock screen | yes | QEMU; the first laptop reports led to fixes |
| Settings, Themes, Files, Terminal, Text editor, images, documents, music, videos, archives | yes | QEMU; some on laptops |
| Software Store, with Flathub and FreeLFS packages | yes | QEMU |
| Package manager `flpkg`, snapshots and the signed repository | yes | QEMU, and the repository is public |
| Installer (whole disk, and free space next to existing partitions) | yes | QEMU with a virtual disk. Not on a real disk |
| Sleep, lid and power button, battery warning | yes | QEMU, and one AMD laptop for sleep and the lid |
| FreeBWS, the browser | yes | QEMU. Google sign-in and Cloudflare's check are not verified |
| Snappel, screenshots and screen recording | yes | QEMU |
| Drag and drop | yes | QEMU. X11 programs do not take part yet |
| Intel 3D graphics (Mesa with LLVM, clang) | in a test image, not in the released image | QEMU only. Not checked on an Intel laptop |
| Plouk (optional package) | yes | QEMU |

The laptop tests so far were run on an AMD laptop and an Intel laptop. "QEMU only" means that the feature has not been run on a
real machine.

Open items in the built features, from the repository's notes:

- **Night light and fractional scale** on a real panel are not verified.
- **USB sticks:** a partitioned stick, a stick written with `dd` and ejecting on real hardware are not verified.
- **Suspend** works on the tested laptop. Other machines are not tested. The real S3 suspend path is not run under QEMU.
- **Gaming:** Steam through Flatpak was not tested through the portals. Gamepad support is not done.
- **The old Intel HD 2500** has no desktop yet. There are no logs from it.

## The steps to the alpha

The work before the alpha is in three steps. They are named by what they contain. Step 1 is nearly done; steps 2 and 3 are planned.

**Step 1: translations and the Hardware app.**

- Translations of the desktop, its programs and the installer into the languages the installer offers. German is complete. The
  language pickers list a language as soon as its translation is installed. The other languages are open ([docs/TRANSLATING.md](../TRANSLATING.md)).
- The Hardware app is built ([chapter 6](06-apps.md#hardware)): devices and drivers, missing firmware, battery health, a report, and an
  Advanced page for kernel options and driver settings. Still open: disk health (SMART), sensors beyond the processor temperature, and the
  CPU governor.

**Step 2: Themes 2.0, a camera app and a scriptable desktop.**

- Themes 2.0: three looks (Flat, Glass and Rounded), and theme files that users can make.
- A camera app.
- "Hackable flde": Lua scripting with a FreeLFS API. The plan is a file `~/.config/flde/init.lua` with panel widgets, key bindings,
  window rules and hooks. Lua is the choice for the language. A FreeLFS language of its own is not planned.
- `flpkg source NAME` and `flpkg build --local NAME`, so that a user can get the source of a package and build it, with a snapshot first.

**Step 3: updates from the live stick, Secure Boot, and the security leftovers.**

- Self-update for the live stick.
- Secure Boot, through MOK enrollment. Today `flboot` is not signed, and Secure Boot is not implemented.
- The security items that are still open in `docs/SECURITY.md`.
- Then the alpha release: a new signed repository and the ISO, and an update of the website.

## Open items in the installer

The installer has the whole-disk install, the install next to existing partitions in free space, and a manual partition editor. The
keyboard step lists every xkb layout with a search field. It has a hostname and automatic login, a hardware check, and an install log
with a report.

The installer's README lists these as not supported: dual boot with Windows, other boot loaders, BIOS boot, disk encryption, LVM and RAID,
and a swap file. Dual boot with Windows is also one of the criteria for 1.0. So dual boot is an open decision, not a planned feature.
The installer's `docs/PLAN-installer.md` describes the ideas, and it is not a commitment.

## Planned after the alpha

These are planned for the time before 1.0 or after it:

- **Gaming performance.** Direct scanout for fullscreen programs, and Xwayland with glamor and DRI3. This needs a real GPU to test. A
  performance mode already exists in `flcomp` for fullscreen programs.
- **Fonts for more scripts.** Optional Noto fonts for Chinese, Japanese and Korean, Arabic and Indic scripts, offered in the Store.
- **Editions.** FreeLFS Plasma (KDE) and FreeLFS Legacy (32-bit) come after 1.0. See below.

## Hardware and the build machine

The project needs testers with real hardware. The list of wanted machines is in `docs/HARDWARE.md` ("Wanted testers"). It asks for:

- an Intel laptop with VMD or RST NVMe;
- an Intel laptop with SOF audio;
- a laptop with a Wi-Fi 7 card (BE200);
- an AMD laptop with MT7922 or MT7925 Wi-Fi;
- an AMD Ryzen 7040 or 8040 (Phoenix) machine.

NVIDIA graphics are not verified. The plan is nouveau and NVK first, and the proprietary driver later.

Heavy builds (LLVM and clang, Rust, Mesa's Intel 3D drivers, KDE) need a larger build machine. The project plans to build on a desktop PC with
a 16 GB RAM and a Ryzen 7 class processor. It is planned and not set up. Until then, the Intel 3D drivers are not in the released image.
Linking clang needs about 8 GB of RAM ([chapter 20](20-building-from-source.md)).

## Architectures and editions

- **x86_64** is the only architecture. Nothing has been built for aarch64. The C code is meant to stay portable, but the port has not started.
- **32-bit (FreeLFS Legacy)** is planned after 1.0. It would have a smaller package set, without Flathub, Nix and Distrobox, and would
  receive security fixes only. For the alpha, the plan is only a 32-bit UEFI boot loader, for devices with a 64-bit CPU and 32-bit UEFI firmware.
- **FreeLFS Plasma (KDE)** is planned after 1.0, on the build machine.

## Security work

From `docs/SECURITY.md` and the notes:

- The repository is signed, and its index has an expiry date. The index must be re-signed and uploaded before it expires, or
  updates are refused ([chapter 13](13-packages-flpkg.md)).
- A second signing key, with a transition period, is planned. The mechanism exists (`flpkg key introduce`).
- Known vulnerabilities are tracked by `build/cve-check.py` and `build/cve-kernel.py`. The plan is to run the check every week and before each release.
- Secure Boot is planned for the alpha. See [the steps](#the-steps-to-the-alpha).

## See also
- [Chapter 1: Introduction](01-introduction.md), for what FreeLFS is.
- [Chapter 17: Hardware and drivers](17-hardware-drivers.md), for what is tested on which hardware.
- [Chapter 25: Testing](25-testing.md), for what the QEMU tests prove and what they do not.
- [Chapter 26: Contributing](26-contributing.md), for how to test, report and help.
- [docs/ROADMAP-NEXT.md](../ROADMAP-NEXT.md), the per-item status.
