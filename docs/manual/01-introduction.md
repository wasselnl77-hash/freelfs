# 1. Introduction

> FreeLFS is a Linux distribution built from scratch, with its own package manager, boot loader, shell, window
> compositor and desktop. It is **pre-alpha**: useful for trying things out, not for anything you cannot lose.
> This chapter explains what FreeLFS is, what it can do today and what to expect. It is for people who are new to it.

## In this chapter

- [What FreeLFS is](#what-freelfs-is)
- [Pre-alpha: read this first](#pre-alpha-read-this-first)
- [Goals](#goals)
- [Memory use](#memory-use)
- [What is included](#what-is-included)
- [How it differs from other systems](#how-it-differs-from-other-systems)
- [Known limits](#known-limits)
- [Where to go next](#where-to-go-next)

## What FreeLFS is

Linux is the kernel, the core that runs the computer. A Linux distribution is everything around the kernel: the
programs, the desktop, the installer, and the way software is installed and updated.

Most distributions are based on another one. FreeLFS is not. It builds its whole system from the source code of
the upstream programs (the kernel, the C library, the compiler and so on). The build instructions for each program
are called recipes; there are about 300 of them in the `recipes/` folder of the project.

The parts that FreeLFS itself provides are written in C:

| Part | Command or name | What it does |
|---|---|---|
| Package manager | `flpkg` | Installs, upgrades and removes packages. Each change is a transaction, and snapshots are taken before it |
| Boot loader | `flboot` | Shows the boot menu and starts the kernel from the EFI system partition |
| Shell | `flsh` | The command line in the Terminal |
| Compositor | `flcomp` | The display server that draws the windows |
| Panel | `flpanel` | The bar at the bottom: start menu, taskbar, tray and notifications |
| Toolkit | `libflui` | The library that all FreeLFS windows are drawn with |
| Apps | `flfiles`, `flsettings`, `fledit` and others | Files, Settings, the text editor and the other programs |

The desktop is called flde. It has a panel at the bottom, a start menu, windows that you can move, resize and minimize,
and a tray. It has a dark and a light theme, which you choose in Settings.

The project is developed in the open. The source code, the status and the plans are in the GitHub repository and
in the `docs/` folder.

## Pre-alpha: read this first

FreeLFS is **pre-alpha**. In practice this means:

- **Things break.** Expect crashes, missing features and changes that are not compatible with older versions.
- **Nothing is stable.** Not the package format, not the package repository, not the configuration files.
- **Installing erases the disk you pick.** Only install on a spare computer or in a virtual machine, and read
  [03-installing.md](03-installing.md) first.
- **There is no security support.** Known vulnerabilities are listed in [docs/SECURITY.md](../SECURITY.md). There is no
  security team, no advisory list and no guaranteed update schedule. The browser runs its web content in a sandbox,
  but that is not a full protection.
- **Do not trust it with your data.** Back up anything you care about.

Testing so far:

- The project runs an automated test suite in QEMU, a virtual machine.
- Two real laptops have been tested: one with an AMD processor and Realtek Wi-Fi, and one with an Intel processor
  and Qualcomm Atheros Wi-Fi. On the Intel laptop, the 3D graphics have not been confirmed.
- Most other computers have not been tested. See [docs/HARDWARE.md](../HARDWARE.md) for the full list of hardware
  status.
- The newest changes in each preview are often tested in QEMU only.

If you are curious, try the live system on a spare computer or in a virtual machine, and send bug reports. Bug reports
are the most useful help right now. See [09-troubleshooting.md](09-troubleshooting.md) for how to make a report.

## Goals

The project works towards these aims:

- **Independent.** No parent distribution. Every package comes from a recipe that the project keeps.
- **Traditional desktop.** A desktop that works the way most people expect: a panel, a start menu, windows and a tray.
- **Light.** It should run on a computer with 1 GB of RAM.
- **Rolling release.** Packages move forward continuously. The kernel is the newest stable 7.x release, and an LTS kernel
  stays in the boot menu as a fallback.
- **Recoverable.** Btrfs snapshots are taken before package changes. You can start an earlier state from the boot menu.
  See [09-troubleshooting.md](09-troubleshooting.md).

## Memory use

The 1 GB target is measured in QEMU, so real computers will differ. In the project's first measurement, an idle live
desktop used about 85 MB of RAM in a 1 GB virtual machine. The details are in
[docs/RAM-PROFILE.md](../RAM-PROFILE.md).

The live system keeps its files in RAM, and so do the programs you install into it. One gigabyte is enough to look
around and do light work. Two gigabytes or more is more comfortable.

## What is included

**The desktop**

- The panel with the start menu, a workspace switcher, Wi-Fi, volume, battery, Bluetooth, night light, keyboard
  layout and a clock.
- Notifications, a lock screen, a login screen, a boot screen and a message window for crashes.
- The Settings app, the Themes app, General Manager (the task manager) and the Software Store.
- Snappel, for screenshots and screen recordings.
- Xwayland, so programs written for the older X11 system also run.

**Apps**

- Files, Terminal, Text Editor, Images, Videos, Music, Documents (PDF and e-books) and Archives.
- FreeBWS, the web browser. It is built on WPE WebKit.
- FreeLFS install, the graphical installer.
- The Welcome window, which opens at login. A switch in the window turns this off.

**Software from outside**

- The Software Store installs apps from Flathub, and FreeLFS packages. See [06-apps.md](06-apps.md).

## How it differs from other systems

| Topic | FreeLFS |
|---|---|
| Base | Built from its own recipes, with no parent distribution |
| Package manager | `flpkg`, with its own package format |
| Boot loader | `flboot`, which reads the kernels from the EFI system partition |
| Init system | sysvinit with shell scripts in `/etc/rc.d`. There is no systemd |
| Shell | `flsh`, which follows POSIX shell syntax |
| Snapshots | Btrfs snapshots before each package change, and a boot menu entry to start an earlier one |
| Desktop | Its own compositor and toolkit |

## Known limits

- **UEFI only.** The computer must start in UEFI mode. Older BIOS-only computers are not supported.
- **Secure Boot must be off.** The boot loader and the kernels are not signed yet.
- **No dual boot with Windows.** The installer does not shrink Windows partitions or add boot entries for other systems.
- **No disk encryption.** The installer does not encrypt the disk.
- **No ARM computers.** Only 64-bit x86 (Intel and AMD) is supported.
- **Hardware support is limited.** Many machines are untested. Check [docs/HARDWARE.md](../HARDWARE.md) before you install.

## Where to go next

| If you want to | Read |
|---|---|
| Try the live system | [02-getting-started.md](02-getting-started.md) |
| Install FreeLFS on a disk | [03-installing.md](03-installing.md) |
| Learn the desktop | [04-the-desktop.md](04-the-desktop.md) |
| Look up key combinations | [05-keyboard-shortcuts.md](05-keyboard-shortcuts.md) |
| Learn each app | [06-apps.md](06-apps.md) |
| Use USB sticks and files | [07-files-drives-usb.md](07-files-drives-usb.md) |
| Look up every setting | [08-settings-reference.md](08-settings-reference.md) |
| Fix a problem | [09-troubleshooting.md](09-troubleshooting.md) |
| The full table of contents | [README.md](README.md) |

## See also

- [02-getting-started.md](02-getting-started.md)
- [03-installing.md](03-installing.md)
- [docs/HARDWARE.md](../HARDWARE.md)
- [docs/SECURITY.md](../SECURITY.md)
