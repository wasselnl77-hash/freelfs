# 29. Glossary

> The names of the programs, libraries and terms used in FreeLFS and in this manual, each in a line or two, with the chapter
> that explains it. Names are the programs as they are installed. Where the start menu shows a different name, it is in brackets.

## In this chapter
- [The desktop and the programs](#the-desktop-and-the-programs)
- [Helpers and tools](#helpers-and-tools)
- [Libraries](#libraries)
- [Build and package terms](#build-and-package-terms)
- [Desktop and graphics terms](#desktop-and-graphics-terms)
- [System and security terms](#system-and-security-terms)
- [Project terms](#project-terms)

## The desktop and the programs

| Name | What it is | Chapter |
|---|---|---|
| `flde` | the name of the desktop as a whole: compositor, panel, apps and settings | 04 |
| `flcomp` | the Wayland compositor. It draws the screen, the windows and the workspaces, and starts the session | 23 |
| `flpanel` | the bottom panel: the start menu, the tray, the clock, notifications and the flyouts for volume and battery | 04 |
| `flnotify` | sends a notification to the panel: `flnotify "Title" "Text"` | 04 |
| `flpower` | the power actions: shut down, restart, log out, power saver, CPU governor, suspend. Runs with the `seat` group's rights | 17 |
| `fllock` (lock screen) | the lock screen. `flcomp` starts it on **Super+L**, when the lid closes, and at restart | 04 |
| `flgreet` | the login screen's start program | 14 |
| `flgreet-ui` | the login screen itself, a libflui program | 14 |
| `flsetup` | the first-boot screen for the keyboard layout | 03 |
| `flsettings` (Settings) | the settings app: Display, Wi-Fi, sound, keyboard, date and time, language, workspaces, Bluetooth, printers, wallpaper, About | 08 |
| `fldisplay` | a command line tool for the screens: `list`, `set`, `revert` and `nightlight` | 23 |
| `fltheme` (Themes) | the colour scheme, the accent, the fonts, the buttons and the presets | 08 |
| `flfiles` (Files) | the file manager: folders, drives, Open with, the trash and the desktop icon menu | 04, 07 |
| `flterm` (Terminal) | the terminal emulator | 06 |
| `flsh` | the FreeLFS shell: POSIX syntax, colours as you type, suggestions from history, and Tab menus | 06 |
| `fledit` (Text Editor) | the text editor, with tabs and syntax colours | 06 |
| `flview` (Images) | the image viewer for PNG, JPEG and WebP | 06 |
| `flvideo` (Videos) | the video player, on libmpv | 06 |
| `flmusic` (Music) | the music player. `flmusic --ctl play-pause` answers the media keys (MPRIS) | 06 |
| `flpdf` (Documents) | the document viewer (PDF) | 06 |
| `flarchive` (Archives) | the archive tool, for zip, tar and others | 06 |
| `flwelcome` (Welcome) | the first-login window, with the mascot | 06 |
| `snappel` (Snappel) | the screenshot and screen recording tool: full screen, window, region, delay and the Print bar. The Print key opens its bar | 06 |
| `flgm` (General Manager) | the task manager: processes, performance and startup programs. Its program is `general-manager` | 04 |
| `flstore` (Software Store) | the store, with Flathub and FreeLFS packages | 13 |
| `flpackages` (Packages) | the package app. It provides `flpkg-seat`, the helper the Store uses | 13 |
| `flinstall` (FreeLFS install) | the installer: language, keyboard, Wi-Fi, disk, account, time zone, summary and install | 03 |
| `flcrash` (crash screen) | the "Something went wrong" screen, shown when the desktop session ends badly. `flcrash --cant` shows the "You can't do that." message | 09 |
| `flreport` | collects the report of the machine for bug reports | 09, 26 |
| `flportal` | the backend of the desktop portal for Flatpak apps: the file chooser, notifications, settings and screenshots | 27 |
| `freebws` (Web Browser) | FreeBWS, the browser on WPE WebKit | 27 |
| `flupdate` | the update notifier. It checks once a day and never installs anything. Its session helper is `flupdate-notify` | 13 |
| `flsnap` | btrfs snapshots of the system: create, list, prune, roll back. The boot menu can start an earlier snapshot | 13 |
| `flsnap-notice` | says so when the system runs from an earlier snapshot | 13 |
| `flsocketd` | starts a program when a client connects to its socket (used for printing on demand) | 16 |
| `flsound` | the system sounds, made by the program and played through PipeWire | 17 |
| `fltime` | the time package. It holds `fl-sntp` (the time client) and `fltime-set` (the helper for the time zone and the clock) | 16 |
| `flmount` | mounts, unmounts and ejects removable drives. Its source also builds `flfail-report`, which writes the report of a failed desktop start | 07 |
| `flpersist` | keeps the persistent part of a live stick, the file that becomes `/home` | 07 |
| `flauth` | asks for the password before an action that needs root. It shows its dialog with `flauth-dialog` | 15 |
| `flpkg` | the package manager: install, remove, upgrade, build, repository, signatures and snapshots | 13 |
| `flboot` | the UEFI boot loader, with its graphical menu. `flboot-install` installs it | 11 |
| `flinitrd` | the init program of the live ISO's initramfs. It finds the ISO on the stick | 11 |
| `flsplash` | the boot screen, with the animated logo. `flsplash-set` is its settings helper | 11 |
| `flui` (libflui) | the FreeLFS toolkit for the desktop programs: immediate-mode widgets, text, theme and the `desktop.conf` helpers | 22 |
| `flpalette.h` | the colour tokens of both colour schemes, shared by libflui and `flcomp` | 22 |
| `flflat.h` | the shared flat sidebar icons of the Settings, Themes and Files programs | 22 |

`flcomp` and `flpanel` start with the session, and are not in the start menu.

## Helpers and tools

| Name | What it is | Chapter |
|---|---|---|
| `fl-shell` | the private protocol between `flcomp` and its trusted clients, for example the panel and the lock screen | 23 |
| `fl-screencopy` | the private protocol for screenshots | 23 |
| `fl-drawtest` | a check that EGL and OpenGL ES work on the screen through GBM, as a normal user | 17 |
| `fldev` | the developer mode: `fldev setup`, `fldev build NAME` and `fldev install NAME` for one component from a git clone | 13, 26 |
| `flpkg-seat` | the helper that lets the Packages and Store apps install packages, through `flauth` | 13 |
| `flinstall-helper` | the root helper of the installer for the privileged steps | 03 |
| `fllock-check` | checks the password for `fllock`, as a setuid program in the `seat` group | 15 |
| `flauth-dialog` | the window `flauth` shows | 15 |
| `flcrash-test` | a test program for the crash screen | 25 |
| `gaming-config` | the recipe for the game controller rules and the performance values for games | 17 |
| `dssl2css` | the command line tool that turns DSSL style files into CSS | 27 |
| `freebws-abpconv` | converts an ABP filter list into the browser's rules | 27 |
| `genart` | renders the logo for the boot screen | 11 |
| `recipe.sh` | the shell helper `flpkg` uses to read a recipe | 21 |
| `session` | the session services started by `flcomp`: the D-Bus session, PipeWire and WirePlumber | 23 |
| `desktop.sh` | in `/etc/profile.d/`: starts `flcomp` for ordinary users on the first console | 23 |

## Libraries

| Name | What it is | Chapter |
|---|---|---|
| libflui | see `flui` above: the toolkit that the desktop programs use | 22 |
| libdssl | the native DSSL style library, used by FreeBWS | 27 |
| `fl_` (prefix) | the prefix of the functions of libflui, for example `fl_button` and `fl_win_new` | 22 |
| `libdrm`, `libinput`, `libseat` | the libraries `flcomp` uses for the screen, the mice and keyboards, and the devices without root | 23 |

## Build and package terms

| Term | Meaning | Chapter |
|---|---|---|
| Bootstrap | the first stages of the build that make the target root | 20 |
| Build root | the root in which the packages are built and installed | 20 |
| Chroot (rootless) | a user namespace in which the target root is `/`. Only one user ID exists in it | 20 |
| Deferred (group) | recipes that cannot be built yet, for example the LLVM helpers. They are built only when named | 21 |
| Group | a named set of recipes, such as `base`, `desktop`, `live` or `deferred` | 21 |
| Minisign | the signature format of packages and of the repository index (Ed25519) | 13 |
| Ownership list | `config/ownership.list`: file owners that the rootless build cannot set | 20 |
| Pax archive | the format inside a package file (`NAME-VERSION-RELEASE-ARCH.flpkg`) | 13, 21 |
| Recipe | `recipes/NAME/recipe`: the file that says how to build one package | 21 |
| Release (of a recipe) | the revision number of a package, raised when the recipe changes and the upstream version does not | 21 |
| Repository | a static, signed directory of packages and an index (`index.zst`) | 13, 20 |
| Release ISO | the image for users: it boots as a live system, with the root account locked | 20 |
| Twin ISO | the same image with a serial console (`console=ttyS0,115200`), used by the test scripts. It is not for users | 25 |
| Sources lock | `sources.lock`: the SHA256 of every upstream source. The build trusts it | 20 |
| Stamp | an empty file that marks a build step as done, so that a stage can resume | 20 |
| Stage | one script in `build/`, for example `60-packages.sh` | 20 |
| `tsort` | the tool that puts the recipes in build order from their dependencies | 21 |
| Transaction (`flpkg`) | an install, removal or upgrade that either finishes or rolls back, with a journal | 13 |
| Ventoy | a tool that puts several ISO files on one USB stick and lets you choose one at boot | 03 |

## Desktop and graphics terms

| Term | Meaning | Chapter |
|---|---|---|
| Accent | the colour for focus and buttons. The choices are in Themes | 08 |
| Client-side decoration | a window that draws its own title bar | 22 |
| `desktop.conf` | the desktop's settings file, `~/.config/freelfs/desktop.conf` | 22, 23 |
| dmabuf | a GPU buffer shared between programs by a file descriptor (`zwp_linux_dmabuf_v1`) | 23, 27 |
| DRM/KMS | the kernel's interface to the screen, which `flcomp` uses | 23 |
| Immediate mode | the model of libflui: the draw function runs on each event, and the widgets draw and report in one call | 22 |
| `keyboard.conf` | the keyboard layout file, `/etc/keyboard.conf` (`LAYOUT=`, `VARIANT=`, `OPTIONS=`) | 22, 23 |
| Layer shell | a Wayland protocol for panels and overlays. `flcomp` does not implement it; `fl-shell` does that job | 23 |
| Night light | the warmer picture in the evening, made by the screen's gamma tables | 23 |
| Output | a monitor connector and the picture on it, such as `eDP-1` | 23 |
| Performance mode | `flcomp` stays out of the way of a fullscreen program (`performance=` in `desktop.conf`) | 23 |
| Power saver | `flcomp` draws at most 30 frames a second and dims the backlight | 23 |
| Shm | shared memory buffers (`wl_shm`), the CPU path for pictures | 23, 27 |
| Snapping | dragging or a key puts a window on half the screen or maximizes it | 23 |
| Subsurface | a surface drawn inside another one (`wl_subsurface`). FreeBWS draws its page this way | 27 |
| Wayland global | a service that the compositor offers to its clients, such as `wl_compositor` | 23 |
| Wallpaper | the picture behind the windows. The `.flw` files are FreeLFS's own wallpaper format | 08 |
| Workspace | one of the virtual desktops of the grid | 23 |
| Xwayland | the X11 server inside the Wayland session, for older X11 programs | 23 |

## System and security terms

| Term | Meaning | Chapter |
|---|---|---|
| Btrfs | the file system of the installed system, with subvolumes | 12 |
| `@`, `@home`, `@snapshots` | the btrfs subvolumes of the system, the homes and the snapshots | 12 |
| `seat` group | the group of the programs that use `libseat` and of the helpers that need root for one action (for example `flpower` and `fltime-set`) | 15 |
| setuid | a program that runs with the owner's rights (usually root) when a user starts it. FreeLFS limits these where it can | 15 |
| Trusted client | a program that may use the privileged `fl-shell` requests (for example the panel, the lock screen and Settings) | 23 |
| Snapshot | a read-only copy of the system, made before an update | 13 |
| Secure Boot | the UEFI feature that starts only signed boot code. Not implemented in FreeLFS yet | 28 |
| zram | compressed memory that the kernel uses as swap. Set up by `rc.d/zram` | 18 |
| Swappiness | how eagerly the kernel moves memory to swap | 18 |
| Flathub | the online catalogue of Flatpak apps | 13 |
| Flatpak | a way to install apps with their own libraries. FreeLFS uses it per user | 13 |
| Crash screen | see `flcrash` above | 09 |
| CVE | a published security vulnerability. `build/cve-check.py` checks the recipes against them | 26, 28 |
| EFI system partition (ESP) | the FAT partition with the boot loader and the kernels | 11, 12 |
| Captain Captain | the FreeLFS mascot: a green pigeon pirate with a tricorn hat and a RAM stick in its beak. It appears in the welcome window and on the website | 01 |

## Project terms

| Term | Meaning | Chapter |
|---|---|---|
| `AGENT-RULES` | `docs/AGENT-RULES.md`: the working rules for the automated agents that write parts of the code | 26 |
| Bug scan | a review of the code by area, kept in `docs/bugscan-*` | 27 |
| Contributor application | the GitHub issue with that title, the way to apply to contribute | 26 |
| Milestone | a step of the plan in `docs/PLAN.md` | 28 |
| Preview | a GitHub prerelease of an ISO, marked as not for real use. Its tag has the date, for example `preview-YYYYMMDD-NAME` | 02 |
| QEMU | the virtual machine that the tests run in. OVMF is its UEFI firmware | 25 |
| Suite | a test script in `build/`, for example `build/m37-*.sh` | 25 |
| Tester | a person who runs the live ISO on a machine and reports what happens | 26 |

## See also
- [Chapter 1: Introduction](01-introduction.md), for what FreeLFS is.
- [Chapter 19: Admin reference](19-admin-reference.md), for the command line tools and their options.
- [Chapter 22: The flui toolkit](22-flui-toolkit.md), for libflui.
- [Chapter 23: Compositor and protocols](23-compositor-protocols.md), for `flcomp` and `fl-shell`.
- [docs/graph/AGENT-MAP.md](../graph/AGENT-MAP.md), the map of every component and what it uses.
