# 10. Architecture: how the pieces fit together

> This chapter maps the components of FreeLFS: what each one does, where its source is, and how they talk to each
> other. It is for administrators, testers and contributors. The boot sequence is in [chapter 11](11-boot-process.md),
> the disk layout in [chapter 12](12-filesystem-layout.md).

## In this chapter

- [The big picture](#the-big-picture)
- [Layers](#layers)
- [Components](#components)
- [How the components talk](#how-the-components-talk)
- [Design rules](#design-rules)
- [Dependencies between the sources](#dependencies-between-the-sources)

## The big picture

FreeLFS is an independent Linux distribution with no parent distribution. The kernel is the upstream Linux kernel. The
rest of the system is a mix of upstream software (glibc, Mesa, PipeWire, WPE WebKit and others) and programs that the
project writes itself, mostly in C. The project's own programs are the ones named `fl*` and the desktop, which is called
flde.

```mermaid
flowchart TB
  FW["UEFI firmware"] --> FB["flboot<br/>EFI/BOOT/BOOTX64.EFI on the ESP"]
  FB -->|"kernel and command line"| K["Linux kernel"]
  FB -.->|"live ISO only: initrd.img"| FI["flinitrd (/init)"]
  FI -.-> SQ["live/root.sfs (squashfs) and a tmpfs overlay"]
  K --> INIT["sysvinit (PID 1), /etc/inittab"]
  SQ -.-> INIT
  INIT --> RCS["rc.sysinit: mounts, udev, fsck"]
  RCS --> RC["rc 3: services from /etc/rc.conf"]
  INIT --> GREET["flgreet on tty1"]
  GREET -->|"login -f USER"| PROF["/etc/profile.d/desktop.sh"]
  PROF --> FCOMP["flcomp: Wayland compositor"]
  FCOMP -->|"fl_shell protocol"| PANEL["flpanel: panel, start menu, tray"]
  FCOMP --> APPS["apps: flsettings, flfiles, flterm, fledit, flstore, ..."]
  PANEL --> FLUI["libflui: the toolkit"]
  APPS --> FLUI
  APPS -.->|"Flatpak apps"| PORTAL["xdg-desktop-portal with flportal"]
  APPS -.->|"root actions"| HELP["setuid helpers: flpower, flmount, flsnap, flauth, flinstall-helper, ..."]
  HELP --> FLPKG["flpkg and its SQLite database"]
  FLPKG --> SNAP["flsnap: btrfs snapshot before each change"]
```

Solid arrows are the normal path. Dashed arrows are optional: the live ISO only, Flatpak apps, and the root helpers.

## Layers

| Layer | What it contains | Chapter |
|---|---|---|
| Firmware and boot | UEFI firmware, `flboot` (the boot loader), `flboot-install`, the boot menu | [11](11-boot-process.md) |
| Kernel | `linux` (newest stable series, currently 7.3.4) and `linux-lts` (6.18.63, optional fallback), built from one shared config fragment `config/kernel/freelfs.config` | [11](11-boot-process.md), [17](17-hardware-drivers.md) |
| Live initramfs | `flinitrd`, the init that finds `root.sfs` on a CD or a USB stick | [11](11-boot-process.md) |
| Init and boot scripts | sysvinit, `/etc/inittab`, `/etc/rc.conf`, `/etc/rc.d/rc`, `rc.sysinit`, `rc.shutdown`, and the scripts in `/etc/rc.d/init.d/` | [14](14-services-init.md) |
| Base system | glibc, udev (from the systemd source, built without logind), D-Bus, seatd, iwd, dhcpcd, btrfs-progs and the other packages of the Linux From Scratch 13.1 baseline (see `docs/PLAN.md`) | [14](14-services-init.md), [16](16-networking.md) |
| Packages and snapshots | `flpkg` (package manager), `flsnap` (btrfs snapshots), `flupdate` (update notice), `flstore` (Software Store) | [13](13-packages-flpkg.md) |
| Desktop core | `flcomp` (compositor), `flpanel` (panel), `flsplash` (boot screen), `flgreet` (login), `flcrash` (crash screen), `fllock` (lock screen), `flsh` (shell) | [11](11-boot-process.md), [15](15-users-security.md) |
| Toolkit | `libflui`, the C library that draws every FreeLFS window, with the colours in `src/flui/flpalette.h` | [22](22-flui-toolkit.md) |
| Apps | Settings, Files, Terminal, Editor, Images, Documents, Music, Videos, Archives, Store, Packages, Installer, General Manager, Snappel, Themes, the Web Browser (FreeBWS) and the rest | [6](06-apps.md), [19](19-admin-reference.md) |
| Portal | xdg-desktop-portal (upstream) with `flportal`, our backend, for Flatpak apps | [15](15-users-security.md) |
| Root helpers | setuid programs that do root actions for the group `seat`, or after a password check by `flauth` | [15](15-users-security.md) |

## Components

The table lists the components that a reader meets most often. Every component of the tree (41 programs and libraries
at the time of writing) has a block with its key files, dependencies and users in
[docs/graph/AGENT-MAP.md](../graph/AGENT-MAP.md). The recipe of each package is in `recipes/`; the version of a package is
set there.

| Component | What it does | Source |
|---|---|---|
| `flboot` | UEFI boot loader and boot menu | `src/flboot` |
| `flinitrd` | Init of the live initramfs: finds the live ISO | `src/flinitrd` |
| initscripts | `inittab`, `rc.conf`, the `rc` scripts and the services | `config/etc` |
| udev | Device manager, with the FreeLFS rules (for example `90-flmount.rules`) | `recipes/udev` |
| `flcomp` | Wayland compositor and display server; starts `flpanel` and the session services | `src/flcomp` |
| `flpanel` | Panel, start menu, notifications, desktop icons, tray; also `flpower` | `src/flpanel` |
| `flsplash` | Boot screen, drawn straight to KMS dumb buffers | `src/flsplash` |
| `flgreet` | Login screen on tty1, with `flgreet-ui` for the card | `src/flgreet` |
| `flcrash` | "Something went wrong" screen after a failed desktop start | `src/flcrash` |
| `fllock` | Lock screen; `fllock-check` checks the password | `src/fllock` |
| `flsetup` | First-boot keyboard choice | `src/flsetup` |
| `libflui` | The toolkit: drawing, text, widgets, configuration, event loop | `src/flui` |
| `flsh` | Login and interactive shell (POSIX syntax) | `src/flsh` |
| `flpkg` | Package manager: SQLite database, signed repositories, transactions | `src/flpkg` |
| `flsnap` | btrfs snapshots and rollback; writes the list that flboot shows | `src/flsnap` |
| `flupdate` | Update notice; it never installs anything | `src/flupdate` |
| `flstore` | Software Store (FreeLFS packages and Flathub) | `src/flstore` |
| `flpackages` | Packages window, and `flpkg-seat`, a setuid helper | `src/flpackages` |
| `flinstall` | Installer window, and `flinstall-helper`, its setuid root part | `src/flinstall` |
| `flsettings` | Settings: display, mouse, keyboard, Wi-Fi, Bluetooth, printers, date, snapshots, about | `src/flsettings` |
| `fltheme` | Themes: colours, fonts, panel and animations | `src/fltheme` |
| `flgm` | General Manager (task manager, startup apps) | `src/flgm` |
| `flfiles` | Files | `src/flfiles` |
| `flterm` | Terminal | `src/flterm` |
| `fledit` | Text editor | `src/fledit` |
| `flview`, `flpdf`, `flmusic`, `flvideo` | Images, Documents, Music, Videos | `src/flview`, `src/flpdf`, `src/flmusic`, `src/flvideo` |
| `snappel` | Screenshots and screen recording, through `flcomp`'s screencopy protocol | `src/snappel` |
| `freebws` | Web Browser: WPE WebKit in a window, sandboxed with bubblewrap | `src/freebws` |
| `flportal` | Backend of xdg-desktop-portal for Flatpak apps | `src/flportal` |
| `flmount` | Removable drives under `/drives`, run by udev; setuid | `src/flmount` |
| `flauth` | Password prompt for root actions | `src/flauth` |
| `fltime` | Time zone and NTP helpers (`fltime-set`, `fl-sntp`) | `src/fltime` |
| `flsocketd` | Starts CUPS when a client connects to its socket | `src/flsocketd` |
| `flreport` | Collects logs and state for a bug report | `src/flreport` |
| `libdssl` | Style language used by the browser's ad blocker | `src/libdssl` |

## How the components talk

| Link | Mechanism | Notes |
|---|---|---|
| Firmware to flboot | The UEFI boot path `EFI/BOOT/BOOTX64.EFI` on the EFI system partition | No NVRAM boot entry is needed. [Chapter 11](11-boot-process.md#flboot-and-the-boot-menu). |
| flboot to the kernel | The kernel's EFI stub, with the command line as load options | `initrd=` loads the microcode and, on the live ISO, `initrd.img`. |
| init to the boot scripts | `/etc/inittab` runs `rc.sysinit` once, then `rc N` for each runlevel | |
| `rc` to services | Each name in `SERVICES` of `/etc/rc.conf` runs `/etc/rc.d/init.d/NAME start` or `stop` | [Chapter 14](14-services-init.md) |
| Login | `flgreet` runs `login -f NAME` after the password check | The login shell then reads `/etc/profile`. |
| Desktop start | `/etc/profile.d/desktop.sh` runs `flcomp` on tty1 for ordinary users | On failure it runs `flcrash`. |
| Compositor to clients | Wayland: `wl_compositor`, `xdg_wm_base`, `zwp_linux_dmabuf_v1`, `wl_seat` and more | |
| Compositor to the panel, Settings and the lock screen | The private protocol `fl_shell` (`src/flcomp/protocol/fl-shell.xml`); only trusted programs may call its privileged requests | [Chapter 15](15-users-security.md) |
| Session services | `flcomp` runs `/usr/lib/flcomp/session`, which starts the D-Bus session bus, PipeWire, WirePlumber, `flupdate-notify` and `flsnap-notice` | The script stops what it started when the session ends. |
| Notifications | `org.freedesktop.Notifications` on the session bus, served by `flpanel` | |
| Wi-Fi | iwd on the system bus (`net.connman.iwd`); `config/iwd/seat-dbus.conf` lets group `seat` use it | [Chapter 16](16-networking.md) |
| Printing | CUPS socket `/run/cups/cups.sock`, opened by `flsocketd`; `cupsd` starts on the first connection | The `cups` service only runs `flsocketd`. |
| Flatpak apps | xdg-desktop-portal on the session bus, with `flportal` as the backend | |
| Root actions | setuid helpers, mode 4750, group `seat`; some ask for a password through `flauth` | [Chapter 15](15-users-security.md) |
| Hardware events | udev rules run `flmount --hotplug` when a drive appears and `flmount --gone` when it goes | `src/flmount/90-flmount.rules` |
| Packages | `flpkg` keeps its database in `/var/lib/flpkg/db.sqlite` and checks signed repository indexes | [Chapter 13](13-packages-flpkg.md) |
| Snapshots | `flpkg` runs a hook before each transaction, which calls `flsnap create`; `flsnap` writes `\flboot\snapshots` for the boot menu | [Chapter 12](12-filesystem-layout.md) |

## Design rules

These rules come from `docs/PLAN.md` and `docs/AGENT-RULES.md`. They explain many of the choices in the code.

- **Small memory.** The target is a 1 GB machine. `flcomp` composites on the CPU and loads EGL, GBM and GLES only when a
  client asks for a GPU buffer (`gl.c` uses `dlopen`). A session of plain Wayland programs does not load Mesa. See
  [chapter 18](18-performance-ram.md).
- **No systemd.** The init is sysvinit with shell scripts. udev is built from the systemd source with `logind=false` and
  `vconsole=false`. There is no logind, so seats are handled by seatd and by the group `seat` (GID 98).
- **Own code where the user sees it.** The compositor, panel, toolkit, apps, boot loader, package manager and shell are
  written by the project. Codecs, parsers, fonts, the browser engine and the kernel are upstream.
- **Rolling release.** Each package follows the newest stable upstream release of its series; nothing is backported.
  The safety nets are a btrfs snapshot before each package change and the optional LTS kernel in the boot menu.
  See [chapter 11](11-boot-process.md) and [chapter 13](13-packages-flpkg.md).
- **Rootless build.** The build runs as an ordinary user. Ownership that a rootless build cannot set is recorded in
  `ownership.list` and applied at boot by `rc.sysinit`.
- **One look.** Flat surfaces, sharp corners, one palette (`src/flui/flpalette.h`) and the IBM Plex fonts.

## Dependencies between the sources

The build rebuilds a component when one of its inputs changes. A change to a shared header therefore rebuilds every
program that includes it. The most widely used inputs are:

| File changed | Rebuilt |
|---|---|
| `src/flui/flui.h` (the toolkit header) | The 25 programs that build on `libflui`, from `flarchive` to `snappel` |
| `src/flui/flpalette.h` (colours) | `flcomp`, `fltheme`, `flui` |
| `src/flui/fluserdir.h` (home folders) | `flcomp`, `flfiles`, `flmusic`, `flpanel`, `flportal`, `flui`, `flview`, `freebws`, `snappel` |
| `src/flcomp/protocol/fl-shell.xml` (protocol) | `flcomp`, `fldisplay`, `fllock`, `flpanel`, `flsettings`, `flui` |
| `src/flcomp/protocol/fl-screencopy.xml` | `flcomp`, `flpanel`, `snappel` |
| `src/flsettings/wifi.h` | `flinstall`, `flsettings` |

The complete list is in [docs/graph/AGENT-MAP.md](../graph/AGENT-MAP.md), in its "Change impact" section. Before you change a
protocol or a shared header, read that list and the protocol's own chapter ([chapter 23](23-compositor-protocols.md)).

## Known limits

- The build targets x86_64. Only that architecture is built and tested.
- The system is tested in QEMU and on two laptops (an AMD and an Intel machine). See [docs/HARDWARE.md](../HARDWARE.md) for
  what was run on which machine.
- Shutdown does not always finish on every machine. The rc scripts force the power-off after 15 seconds, but the cause
  of one reported failure is not found. See [chapter 9](09-troubleshooting.md) and
  [docs/TROUBLESHOOTING.md](../TROUBLESHOOTING.md#9-shutdown-and-restart-do-not-finish).
- Secure Boot is not implemented. `flboot` and the kernel are not signed. See [chapter 15](15-users-security.md).

## See also

- [11. Boot process](11-boot-process.md): from the firmware to the login screen, and the shutdown.
- [12. Filesystem layout](12-filesystem-layout.md): the disk, the subvolumes and the folders of the system.
- [22. The libflui toolkit](22-flui-toolkit.md) and [23. Compositor protocols](23-compositor-protocols.md): the code layers
  that the apps use.
- [29. Glossary](29-glossary.md): every `fl*` name in one list.
- [docs/graph/AGENT-MAP.md](../graph/AGENT-MAP.md): the code map with key files and dependencies.
