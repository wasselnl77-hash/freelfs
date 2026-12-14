# 19. Command reference: every FreeLFS tool on the command line

> This chapter lists the programs that the `fl*` packages install to `/usr/bin`, `/usr/sbin`, `/usr/libexec` and
> `/usr/lib`, with the usage line each one prints. It is for administrators and for anyone who scripts FreeLFS. The
> usage lines are copied from the sources in `src/`, and they are the reference when a program and this chapter
> disagree.

## In this chapter

- [How to read the tables](#how-to-read-the-tables)
- [Packages](#packages)
- [Snapshots](#snapshots)
- [Disks and USB sticks](#disks-and-usb-sticks)
- [Accounts and root actions](#accounts-and-root-actions)
- [Power and the lock screen](#power-and-the-lock-screen)
- [Display](#display)
- [Sound](#sound)
- [Network and time](#network-and-time)
- [Printing and Bluetooth](#printing-and-bluetooth)
- [Reports](#reports)
- [Session and desktop](#session-and-desktop)
- [Apps](#apps)
- [Settings and themes](#settings-and-themes)
- [Installer and boot](#installer-and-boot)
- [Shell and developer tools](#shell-and-developer-tools)
- [Programs run by the system](#programs-run-by-the-system)
- [Upstream tools](#upstream-tools)

## How to read the tables

- **Usage** is the first line the program prints for a bad or missing argument, or with `--help` where it has one. Options
  that the usage line does not show are in the program's header comment or its README in `/usr/share/doc/NAME/`.
- **Setuid** programs run as root for a person in group `seat`. They are installed as `root:seat` with mode 4750, and they
  ask for the person's password through flauth where the action needs it (see [15](15-users-security.md)).
- Programs that the desktop starts, such as `flcomp` and `flpanel`, do not need options. Their usage is only for tests and
  screenshots.

## Packages

The package manager is `flpkg` (`src/flpkg/main.c`). Its usage text, which lists every command:

```text
usage: flpkg [--root DIR] [--config FILE] COMMAND [ARGS]
  install PKG...      (-S)   install packages and their dependencies
  remove PKG...       (-R)   remove packages
  upgrade             (-Su)  upgrade all packages
  sync                (-Sy)  refresh the repo indexes
  search TEXT         (-Ss)  search the repos
  check-updates       [--offline] [--count]  list available upgrades (tab-separated)
  list                (-Q)   list installed packages
  info PKG|-f FILE    (-Qi)  show package details
  files PKG|-f FILE   (-Ql)  list a package's files
  owns PATH           (-Qo)  which package owns a file
  verify [PKG]        (-Qk)  check installed files
  build [DIR]                build the recipe in DIR
  build --local NAME         build recipes/NAME of ~/src/freelfs with your sources (see fldev)
  repo add REPO FILE...      add packages to a repo
  key generate PATH          create a signing key pair (PATH.key and PATH.pub)
  key introduce --key OLD.key --new NEW.pub DIR   rotation statement
  key list                   the trusted keys and their retirement dates
  fix-owners [--keep]        apply ownership a rootless build deferred (--keep: leave the database alone)
  snapshots                  list the btrfs snapshots taken before transactions
  history                    show past transactions
  version
```

| Command | Usage and options | What it does |
|---|---|---|
| `flpkg install` | `install [--nodeps] [--unsigned] [--asdeps] [--needed] [--overwrite GLOB] FILE.flpkg...`; `-y` and `--yes` skip the question | installs from the repos or from package files |
| `flpkg build` | `build [options] [DIR]`: `-o, --outdir DIR`, `-s, --sources DIR`, `--nocheck`, `--keep` | builds a recipe into a package |
| `flpkg check-updates` | `check-updates [--offline] [--count]` | lists upgrades; needs no root |
| `flpkg repo add` | `repo add [--key FILE] [--remove-old] [--valid-days N] [--serial N] DIR [FILE.flpkg...]` | adds packages to a repo and signs its index |
| `flpkg key introduce` | `key introduce --key OLD.key --new NEW.pub [--retire-days N] DIR` | writes a key rotation statement |
| `flpkg search` | `search TEXT...` | searches the synced indexes; every word must match |
| `flpkg fix-owners` | `fix-owners [--keep]` | applies owners and modes that a rootless build could not set |
| `flpkg snapshots`, `history` | (no options) | the snapshots before each transaction; past transactions |
| `flpkg version` | `version` | prints the version |
| `fldev` | `fldev setup`, `fldev build NAME`, `fldev install NAME`, `fldev where` | the developer mode: git and the toolchain, a clone of the tree in `~/src/freelfs`, a build and an install with a snapshot first (see [20](20-building-from-source.md)) |
| `flpkg-seat` | `flpkg-seat install\|remove NAME...`, `flpkg-seat upgrade` | the same package actions for group `seat`, after the password. Package files are not installed this way |
| `flstore` | `flstore [--updates]` | the Software Store; `--updates` opens its Updates tab |
| `flpackages` | `flpackages` | the Packages app: install and remove, reading with flpkg and changing through `flpkg-seat` |
| `flupdate-notify` | `flupdate-notify [--once]` | checks for updates in the background and shows a notice. `--once` checks now and exits. It refuses root |
| `recipe.sh` | `recipe.sh dump\|run RECIPE [FUNC [OUT]]` | runs the functions of a recipe; used by the build (`/usr/lib/flpkg/recipe.sh`) |

## Snapshots

`flsnap` keeps read-only snapshots of the root subvolume in `@snapshots`. Its usage text, in full:

```text
usage: flsnap create [--reason TEXT] [--packages FILE] [--auto]
       flsnap list [--machine] | show N | status
       flsnap delete N... | prune [--keep K]
       flsnap rollback [N]     make snapshot N (default: the one running) the current state
Snapshots of the root file system (btrfs @snapshots); keep= in /etc/flsnap.conf.
```

`delete`, `prune` and `rollback` ask for the password. `create`, `list`, `show` and `status` do not. A rollback takes
effect after a restart. The snapshots are described in [13](13-packages-flpkg.md) and [12](12-filesystem-layout.md).

| Program | Usage | What it does |
|---|---|---|
| `flsnap-notice` | (no options; runs at login) | tells the person when the desktop runs an earlier state |
| `hook-pre-transaction` | (run by flpkg, no options) | takes the snapshot before each package change. Installed as `10-flsnap` in flpkg's `pre-transaction.d` |

## Disks and USB sticks

| Command | Usage | What it does |
|---|---|---|
| `flmount` | `flmount list \| mount DEV \| unmount DEV \| remount DEV \| eject DEV \| fail-report` (and `--internal` for internal disks) | lists and mounts removable drives under `/drives/LABEL`, unmounts them, and ejects them safely. `remount` is what Files uses after an input or output error. `fail-report` is described under [Reports](#reports) |
| `flpersist` | `flpersist create SIZE [--btrfs] \| status` | creates the persistence file on the live stick, or shows whether it is `active`, `ready` or `none`. `create` asks for the password. The file is used from the next boot |
| `flmount --hotplug`, `--auto`, `--gone` | root, udev and rc only | mount a new partition and tell the person; mount all removable partitions at boot; detach the mounts of a drive that was pulled |

`flmount list` prints one tab-separated line per partition: device, label, file system, size in bytes, mount point and
class (`removable`, `boot` for the live stick, or `internal`). The boot stick cannot be unmounted, because the live
system runs from it. Usage of the other commands is in [7](07-files-drives-usb.md).

## Accounts and root actions

| Command | Usage | What it does |
|---|---|---|
| `flauth` | `flauth --class CLASS [--reason TEXT] [-- CMD ARGS...]` | asks for the person's password and, with a command, runs it afterwards. Classes: `pkg`, `time`, `splash`, `mount-internal` (a success counts for 2 minutes); `disk-write`, `persist-create`, `snap-rollback`, `snap-delete` (one time only) |
| `fllock` | `fllock`; `fllock --demo [--typed N] [--wrong\|--busy\|--stuck]` | the lock screen. `--demo` draws it for screenshots, with `FLUI_PPM=FILE` |
| `fllock-check` | reads one password line on stdin | checks the password for the lock screen. Exit 0: right; 1: wrong; 2: no password can unlock this account; 3: used wrongly or broken |
| `flauth-dialog` | (started by flauth) | the password window |
| `flgreet-ui` | `flgreet-ui` (runs inside the login screen's compositor) | the login screen. Prints the chosen user name to `$FLGREET_FD` |

## Power and the lock screen

| Command | Usage | What it does |
|---|---|---|
| `flpower` | `flpower off\|restart\|logout\|suspend\|saver on\|saver off` (setuid) | shuts down or restarts the machine, ends the desktop session, sleeps, or turns power saving on and off. `suspend [WHY]` and `sleep-now [WHY]` take one of `menu lid key idle battery desk cli`, for the log only |
| `flpower sleep-now` | (called by `suspend`, or from a lid or key event) | the sleep itself: runs `/etc/flpower/sleep.d` with `pre`, writes `mem` or `freeze` to `/sys/power/state`, runs them with `post`. Every step goes to `/var/log/flpower.log` |

Power settings and their effects are in [17](17-hardware-drivers.md), section "Power".

## Display

| Command | Usage | What it does |
|---|---|---|
| `fldisplay` | `fldisplay list \| set NAME [mode=WxH@HZ] [scale=S] [pos=X,Y] [enabled=0\|1] [primary=1] \| revert` | lists the outputs, changes one output's mode, scale, position or state, or restores the settings from before the last change |
| `fldisplay nightlight` | `fldisplay nightlight on\|off\|auto [temp=K] [from=HH:MM] [to=HH:MM]` | the warm night light |
| `flcomp` | `flcomp [--firstboot]`; environment: `FLCOMP_HEADLESS=WxH`, `FLCOMP_SCREENSHOT=F`, `FLCOMP_PANEL=CMD`, `FLCOMP_SESSION=CMD`, `FLCOMP_SETUP=CMD` | the Wayland compositor. The environment variables are for tests; `FLCOMP_SCREENSHOT` writes a picture on `SIGUSR1` |
| `flsettings --set-wallpaper` | `flsettings --set-wallpaper FILE.png\|FILE.jpg` | sets the wallpaper without opening a window |

The scale values are 1, 1.25, 1.5, 1.75 and 2 in `fldisplay`, and 100 to 200 percent in Settings.

## Sound

| Command | Usage | What it does |
|---|---|---|
| `flsound` | `flsound [--force] NAME`; `flsound --write NAME FILE.wav`; `flsound --list` | plays one of the five system sounds. `--force` plays it even when sounds are off. `--write` saves it as a 16-bit mono 48 kHz WAV file |
| `flmusic --ctl` | `flmusic --ctl play\|pause\|play-pause\|stop\|next\|previous\|status` | controls a running player over MPRIS. The media keys use it |

Sounds are made by the program, not stored as files; see [17](17-hardware-drivers.md), section "Sound".

## Network and time

| Command | Usage | What it does |
|---|---|---|
| `fl-sntp` | `fl-sntp [-1] [-q SERVER[:PORT]] [-c CONF] [-s STATUSFILE]` | the time client. The `ntp` service runs it as a daemon. `-1` asks once and sets the clock; `-q` asks one server and prints the offset, without changing the clock |
| `fltime-set` | `fltime-set zone NAME \| ntp on\|off \| sync \| time EPOCH` (setuid) | sets the time zone, switches automatic time on or off, synchronises now, or sets the clock while automatic time is off |
| `iwctl` | upstream (`iwctl --help`) | iwd's client for Wi-Fi |
| `flsettings --page wifi` | see the Settings table below | the Wi-Fi page |
| `resolvconf` | `resolvconf -a NAME < config \| resolvconf -d NAME` | iwd's DNS stand-in in `/usr/lib/iwd/bin`; it writes `/etc/resolv.conf` (see [16](16-networking.md)) |

## Printing and Bluetooth

| Command | Usage | What it does |
|---|---|---|
| `flsocketd` | `flsocketd [-m MODE] [-g GROUP] SOCKET -- COMMAND [ARGS...]` | starts a program on the first connection to a socket. Used for CUPS |
| `flcupsd` | (no options; started by flsocketd) | runs `cupsd` and avahi on demand and stops them when they are idle |
| `pdftopdf`, `pdftopwg` | (run by CUPS, no options) | convert PDF for the printer |
| `bluetoothctl`, `lp`, `lpstat`, `lpadmin`, `lpoptions`, `lpinfo`, `cancel` | upstream | the tools that Settings uses for Bluetooth and printers |

Settings runs these tools, one command at a time. Their options are in their own manuals (`man NAME`).

## Reports

| Command | Usage | What it does |
|---|---|---|
| `flreport` | `flreport [-o DIR] [-q]` | writes a report of logs, kernel messages, device lists, settings, mounts, the network and `memory.txt` to `~/freelfs-report-DATE.tar.gz`, and prints its path. `-o` picks another folder, `-q` is quiet. It runs as an ordinary user, and it keeps no passwords |
| `flmount fail-report` | `flmount fail-report` (the desktop could not start; its log arrives on stdin) | saves dmesg, the graphics devices and their drivers, and the log in `/var/log/flfail-*.txt`. A copy goes to `freelfs-reports/` on the live stick |
| `flinstall-report` | (run by the installer's helper when "Save report" is pressed) | writes `/var/log/flinstall-report-TIME.txt` with the install log, the hardware check, the disks and the end of dmesg |
| `flnotify --count` and `flnotify --center` | see the Session table | the notification history |

Settings > About > **Save a report** runs `flreport` for the person.

## Session and desktop

| Command | Usage | What it does |
|---|---|---|
| `flpanel` | `flpanel [--demo] [--menu] [--volume] [--workspaces] [--cards] [--center] [--battery] [--bluetooth] [--quick] [--preview]` | the panel. The options open a flyout or a demo window, for screenshots and tests |
| `flnotify` | `flnotify [-a APP] [-i ICON] [-u low\|normal\|critical] [-t MS] [-A KEY=LABEL]... [-r ID] [-T] [-w] SUMMARY [BODY]`; `flnotify --dnd on\|off\|toggle\|status`, `--clear`, `--center`, `--count` | shows a notification. `-w` waits until it closes. `--dnd` is do-not-disturb |
| `general-manager` | `general-manager [--tab processes\|performance\|startup\|users\|details] [--perf cpu\|memory\|disk\|network\|gpu] [--sort cpu\|memory\|disk\|name] [--expand APP\|all] [--select TEXT] [--search TEXT] [--cores] [--size WxH]` | the task manager. Memory is shown as proportional set size (PSS) |
| `flcrash` | `flcrash --status N [--secs N] [--crashes N] [--prog NAME] [--log FILE] [--report TEXT]`; `flcrash --demo [CODE] [--view log] [--size WxH]`; `flcrash --cant PATH...` | the "Something went wrong" screen, and the "You can't do that." screen for deleting vital folders (exit 0 to go ahead, 1 to stop). `FLCRASH_PPM=FILE` writes a picture |
| `flcrash-test` | `flcrash-test KIND` | makes your own flcomp fail on purpose. Kinds: `segv`, `abort`, `bus`, `ill`, `fpe`, `kill`, `hup`, `other`, `exit`, `startfail`, `noseat`, `nodisplay`, `loop` |
| `flportal` | `flportal [-v]` | the portal backend for Flatpak apps. D-Bus starts it; `-v` logs the requests |
| `flwelcome` | `flwelcome [--autostart]` | the welcome window. `--autostart` does nothing when the person has hidden it |
| `flsetup` | `flsetup` | chooses the keyboard layout and writes `/etc/keyboard.conf` |
| `desktop.sh` | (run by the login shell on tty1) | starts flcomp, and `flcrash` when it fails |
| `flcomp` session | `/usr/lib/flcomp/session` (started by flcomp) | the session services: D-Bus, PipeWire and WirePlumber, the update notice |

## Apps

Each app has a desktop entry with its name, and the usage here is the one the program prints.

| Command | Name in the menu | Usage |
|---|---|---|
| `flfiles` | Files | `flfiles [FOLDER]`. Ctrl+H shows hidden files |
| `fledit` | Text Editor | `fledit [FILE...]`. Ctrl+S saves, Ctrl+O opens, Ctrl+F finds, Ctrl+G goes to a line |
| `flterm` | Terminal | `flterm [-e COMMAND [ARGS...]]`. Without `-e` it starts the user's shell |
| `flview` | Images | `flview [--rotate N] [--zoom PERCENT] [--no-strip] [FILE\|FOLDER]`. Arrow keys go to the next and previous picture; `W` sets the wallpaper |
| `flpdf` | Documents | `flpdf [--page N] [--zoom PERCENT] [--find TEXT] [--no-contents] FILE`. Reads PDF, XPS, EPUB and CBZ |
| `flmusic` | Music | `flmusic [--tab albums\|artists\|songs] [--search TEXT] [FOLDER \| FILE...]` |
| `flvideo` | Videos | `flvideo [--start SECONDS] [--pause] [FILE]` |
| `flarchive` | Archives | `flarchive [ARCHIVE]`; `flarchive --extract-here ARCHIVE...`; `flarchive --compress FILE...`; `flarchive --new` |
| `snappel` | Snappel | `snappel [--full \| --region \| --window] [--delay SECONDS] [--edit]`. With no option it opens its window |
| `freebws` | Web Browser (FreeBWS) | options: `--sandbox-check` (tries the web-process sandbox and reports), `--adblock-update`, `--adblock-build`. See [27](27-freebws-internals.md) |
| `freebws-abpconv` | (no menu entry) | `abpconv [-n MAXRULES] OUTDIR LIST...`, converts ad-block lists for the browser |
| `dssl2css` | (no menu entry) | `dssl2css [options] FILE...` (`FILE -` reads standard input). Options include `-o FILE`, `--json`, `--tree`, `--features`, `--check`, `-q` and `--strict-engine` |
| `flstore` | Software Store | `flstore [--updates]` |
| `flpackages` | Packages | `flpackages` |
| `flsettings` | Settings | `flsettings [--page general\|display\|power\|wallpaper\|mouse\|keyboard\|workspaces\|datetime\|wifi\|bluetooth\|printers\|snapshots\|about]` |
| `fltheme` | Themes | `fltheme [--page presets\|colours\|fonts\|windows\|panel\|animations]`; `fltheme --hints \| --list \| --reset \| --apply NAME \| --save NAME` |

Apps that are not in the table are started from the menu only.

## Settings and themes

Settings has the pages General, Display, Power, Mouse & touchpad, Keyboard, Workspaces, Date & time, Wi-Fi, Bluetooth,
Printers, Snapshots and About. `flsettings --page NAME` opens one of them. Each page writes its own keys to
`~/.config/freelfs/desktop.conf` (see [8](08-settings-reference.md)).

`fltheme --hints` writes the colour scheme and UI font for GTK programs (`settings.ini` in `gtk-3.0` and `gtk-4.0`),
which Flatpak apps read.

## Installer and boot

| Command | Usage | What it does |
|---|---|---|
| `flinstall` | `flinstall` (no options) | the installer window. Its steps are in [3](03-installing.md) |
| `flinstall-helper` | `flinstall-helper [--dry-run] [--image FILE [--source DIR] [--kernel FILE] [--iwd DIR] [--workdir DIR] [--log FILE]]` (setuid) | the privileged half: partitions, formats, copies, writes the boot loader. It reads commands on stdin. `--dry-run` prints the plan only. `--image` works on a file, for tests |
| `flboot-install` | `flboot-install [--esp DIR] [--update]` | puts flboot on the EFI partition and writes `flboot.conf` if none exists. `--update` is what the trigger runs |
| `flsplash` | `flsplash [--handover \| --text \| --render MS W H FILE.ppm [flat\|legacy]]` | the boot screen. `--handover` gives the screen to the login; `--text` shows the text console; `--render` writes one picture of the boot screen |
| `flsplash-set` | `flsplash-set flat\|legacy` (setuid) | chooses the boot splash style |
| `flgreet` | (no options; started by init on tty1) | the login screen service. See [11](11-boot-process.md) |
| `flinitrd` | (no command line; kernel options) | the live system's start, in the initramfs. Kernel options: `flive.timeout=SECONDS`, `flive.iso=PATTERN`, `flive.debug` |
| `flboot` | (no command line; the firmware starts it) | the boot menu, `flboot.efi` in `/usr/lib/flboot/` |

The `flboot.conf` keys (`timeout`, `cmdline`, `default`, `entry`) are in [11](11-boot-process.md).

## Shell and developer tools

| Command | Usage | What it does |
|---|---|---|
| `flsh` | `flsh [-ilsc] [-euxfnvCa] [-o OPTION] [SCRIPT [ARG...] \| -c COMMAND [NAME [ARG...]]]`; `--login` and `--version` | the shell. Interactive shells read `/etc/flshrc` and `~/.config/flsh/flshrc`. The builtin `help` lists the builtins |
| `fldev` | see [Packages](#packages) | the developer mode |
| `flgaming` | `flgaming check`, `flgaming steam-install`, `flgaming steam-prepare`, `flgaming steam-library PATH` | checks the machine for games and prepares Steam for the person. `check` changes nothing |
| `fl-drawtest` | `fl-drawtest [-t SECONDS] [-o FILE.ppm]` | a drawing test of the display path |
| `libflui` | (a library: `flui.h`, `flpalette.h`, `fluserdir.h`, `flflat.h`) | the toolkit ([22](22-flui-toolkit.md)) |
| `libdssl` | (a library: `dssl.h`) | the DSSL style language used by the browser ([27](27-freebws-internals.md)) |
| `genart`, `genlockfont` | build tools, not installed | `genart [-f FONT.ttf] [-o FILE] [-w WALLPAPER] [-a RRGGBB] [-W]`; `genlockfont FONT.otf > lockfont.h`. They run in the source tree |

## Programs run by the system

These are not for typing. They are listed so that you know what runs and where.

| Program | Where | What it does |
|---|---|---|
| `rc`, `rc.sysinit`, `rc.shutdown`, `functions` | `/etc/rc.d/` | runlevel handling, the one-time boot setup, the clock and the shutdown ([14](14-services-init.md)) |
| `init.d/NAME` | `/etc/rc.d/init.d/` | one service, with `start`, `stop`, `restart` and `status`. The `bluetooth` script also takes `maybe-stop` |
| `zram` | `/etc/rc.d/zram` | the compressed swap; `start` and `stop` ([18](18-performance-ram.md)) |
| `flupdate-notify`, `flsnap-notice` | (session) | the update notice, and the notice on an earlier state (see [Snapshots](#snapshots)) |
| `fl-sntp` daemon | run by the `ntp` service | the time client |
| `resolvconf` | `/usr/lib/iwd/bin/` | iwd's DNS stand-in |
| `flpower` sleep hooks | `/etc/flpower/sleep.d/10-wifi`, `20-audio`, `30-bluetooth` | run around each sleep |
| `pdftopdf`, `pdftopwg` | CUPS filter directory | PDF conversion for printing |
| `flcupsd` | `/usr/libexec/flcupsd` | runs `cupsd` and avahi on demand |
| `flinstall-report` | `/usr/libexec/flinstall-report` | the installer's failure report |
| `flfail-report` | `/usr/libexec/flfail-report` | the report for a desktop that did not start |
| `flportal` | `/usr/libexec/flportal` | the portal backend, started by D-Bus |
| `flgreet-ui`, `flauth-dialog`, `fllock-check` | `/usr/libexec/` | helper programs of the login, password and lock screens |

## Upstream tools

FreeLFS ships upstream programs with their own manuals. Read them with `man NAME` or `NAME --help`. Each one is in the
package named after it, and `flpkg owns /usr/bin/NAME` shows which package installed a file.

| Area | Tools |
|---|---|
| Base | the GNU core utilities, `bash`, `sed`, `grep`, `tar`, util-linux (`mount`, `swapon`, `hwclock`), `kmod` (`modprobe`, `lsmod`), procps (`ps`, `free`, `pidof`), sysvinit, `ip` and `ss` (iproute2), `dhcpcd` |
| Disks | `mkfs.btrfs` and `btrfs` (btrfs-progs), `mkfs.vfat`, `mtools`, `squashfs-tools` (`sqfstar`, `sqfscat`) |
| Devices | `udevadm`, `udevd` |
| Wi-Fi and Bluetooth | `iwctl` (iwd), `bluetoothctl` (BlueZ) |
| Printing | `lp`, `lpstat`, `lpadmin`, `lpoptions`, `lpinfo`, `cancel`, `cupsd` (CUPS) |
| Sound | `pw-cat`, `pw-play` (PipeWire), `wpctl` (WirePlumber) |
| Apps and media | `flatpak`, `ffmpeg`, `ffprobe`, `mpv` |
| Containers | `podman`, `distrobox` |

## Known limits

- The usage lines in this chapter are the ones printed by the source in this tree. A program with no usage line in its
  source is marked as having none, or described by its header comment.
- `flpkg` has more options than the usage text lists. Read `flpkg help` and the header of `src/flpkg/main.c`, or the
  command reference in [13](13-packages-flpkg.md).
- The upstream tools are not checked against their versions here; use their own help.
- Not in this chapter: the programs of the build system (`build/` scripts, which are described in [20](20-building-from-source.md)) and the test drivers (see [25](25-testing.md)).

## See also

- [13. Packages: flpkg](13-packages-flpkg.md): the package manager in full.
- [14. Services and init](14-services-init.md): the rc scripts and the service list.
- [15. Users, login and security](15-users-security.md): group `seat`, flauth classes and the lock screen.
- [17. Hardware and drivers](17-hardware-drivers.md): the power, display and sound tools in context.
- [29. Glossary](29-glossary.md): every `fl*` name in one list.
