# 12. Filesystem layout: disks, subvolumes and folders

> This chapter describes how a FreeLFS disk is laid out: the partitions, the btrfs subvolumes, the folders of the system,
> the home folders, the snapshots and the files that hold the settings and logs. It is for administrators, for people who
> debug an install, and for contributors who need to know where a file lives.

## In this chapter

- [Partitions](#partitions)
- [Btrfs subvolumes](#btrfs-subvolumes)
- [Folders of the system](#folders-of-the-system)
- [Home folders](#home-folders)
- [Configuration files](#configuration-files)
- [State and runtime files](#state-and-runtime-files)
- [Logs](#logs)
- [Snapshots on disk](#snapshots-on-disk)
- [The live system](#the-live-system)
- [Known limits](#known-limits)

## Partitions

An installed FreeLFS disk uses a GPT partition table with two partitions FreeLFS needs, and any others you add:

| Partition | Type | File system and label | Mounted at | Size |
|---|---|---|---|---|
| EFI system partition (ESP) | EFI System | FAT32, label `ESP` | `/boot` | 512 MiB, made by the installer |
| System | Linux root (x86-64) | btrfs, label `freelfs` | `/` (subvolume `@`), `/home`, `/.snapshots` | the rest of the disk |
| Optional | swap, or data | any the installer offers | as set in the installer | as chosen |

The installer checks that the disk has a GPT partition table and at least 6 GiB of free space for the system partition.
The boot partition must be at least 200 MiB. `flinstall-helper` (the privileged part of the installer) writes the table
with `sfdisk` and makes the file systems. The installer window itself is described in [chapter 3](03-installing.md).

The ESP holds the boot loader and the kernels:

```text
EFI/BOOT/BOOTX64.EFI      flboot, the boot loader that the firmware starts
vmlinuz-VERSION           the kernels (newest first in the menu)
initramfs and microcode   ucode.img, when installed
flboot/flboot.conf        the boot menu settings
flboot/snapshots          the list of snapshots for "Start an earlier state" (written by flsnap)
```

`build/50-image.sh` creates the same layout for the disk image, with fixed ids so that a built image is reproducible.
The installer creates new ids for every disk.

## Btrfs subvolumes

The system partition is one btrfs file system with three subvolumes. Snapshots are cheap copies of a subvolume, so the
layout lets `flsnap` and `flpkg` keep earlier states of `/` without a second copy of the home folders.

| Subvolume | Mount point | Holds | Mount options |
|---|---|---|---|
| `@` | `/` | The system. It is the default subvolume, so a plain mount of the partition gives `/`. | `defaults,noatime,compress=zstd:1` |
| `@home` | `/home` | Every user's home folder. Not part of a snapshot of `/`. | `...,subvol=@home,nofail` |
| `@snapshots` | `/.snapshots` | The read-only snapshots of `@`, as `N` with its `N.info` file. | `...,subvol=@snapshots,nofail` |

The mounts come from `/etc/fstab`. The shipped file names the partitions by label (`LABEL=freelfs`), and the installer
writes its own `/etc/fstab` with UUIDs, so that a second FreeLFS disk does not clash. The installed `fstab` also mounts
`/boot` (the ESP) by its PARTUUID, with `umask=0022`. The `nofail` option lets the system start when a mount is missing.

The file system holds `@`, `@home` and `@snapshots` as siblings at the top level. `flsnap` mounts that top level when it
makes or rolls back a snapshot ([chapter 13](13-packages-flpkg.md) describes the package side).

## Folders of the system

| Folder | What it is |
|---|---|
| `/usr/bin`, `/usr/sbin`, `/usr/libexec` | Programs. Setuid helpers (`flpower`, `flmount`, `flsnap`, `fltime-set`, `flpkg-seat`, `flsplash-set`, `flauth`) are in `/usr/bin`. Most of them run as root for the group `seat`; `flauth` asks for a password. `flinstall-helper` is in `/usr/libexec`. |
| `/usr/lib` | Libraries. `libflui` lives here, with its header in `/usr/include`. `/usr/lib/flboot/flboot.efi` is the boot loader, and `/usr/lib/flcomp/session` is the desktop's session script. |
| `/usr/share` | Data. Translations are in `/usr/share/locale-fl/LANG/NAME.cat` (the file that `libflui` reads; the source texts are in `po/`, see [docs/TRANSLATING.md](../TRANSLATING.md)). The ownership list is `/usr/share/freelfs/ownership.list`. |
| `/etc` | Settings that belong to the whole machine. See [configuration files](#configuration-files). |
| `/boot` | The ESP. The kernels and `flboot.conf` are here. |
| `/var` | Data that changes: logs, the package database, the package cache, spool files. |
| `/var/lib/flpkg` | The package database `db.sqlite`, the journal and the lock, the repository index serials (`index-serial.REPO`) and the trusted keys (`keys/`). |
| `/var/cache/flpkg` | Downloaded package files. |
| `/run` | A tmpfs made at boot. Lost at every restart. It holds the PID files and sockets of the services and the splash. |
| `/tmp` | A tmpfs, `nosuid,nodev`, mode 1777. Lost at every restart. |
| `/drives` | The removable drives that `flmount` mounts (USB sticks, data disks). |
| `/.snapshots` | The snapshots of `/`. Read-only. |
| `/root` | The root user's home folder. |

## Home folders

Each user has a home folder under `/home`, which is the `@home` subvolume. A new account gets these folders on first use:

- `Desktop`
- `Documents`
- `Downloads`
- `Music`
- `Pictures`
- `Videos`

The apps find these folders through `src/flui/fluserdir.h`. It looks in this order:

1. The folder that `user-dirs.dirs` names (`XDG_DESKTOP_DIR` and the others, in `~/.config/user-dirs.dirs`), if that folder exists
   and is not the home folder itself.
2. `~/Name` with a capital letter, if it exists.
3. `~/name` in lower case, which older FreeLFS accounts have. Nothing is renamed, so an older home keeps working.
4. Otherwise the capitalized folder, which the program creates.

Per-user settings are in `~/.config/`. The desktop's settings are in `~/.config/freelfs/desktop.conf`. Autostart entries
are in `~/.config/autostart/`. The state of the desktop is in `~/.local/state/freelfs/`, and the logs of the desktop
programs are in `~/.local/state/freelfs/log/`.

## Configuration files

Settings that belong to the whole machine are in `/etc`. The table lists the files the FreeLFS programs read. The keys of each
file are in [docs/CONFIG.md](../CONFIG.md).

| File | Read by | Written by |
|---|---|---|
| `/etc/rc.conf` | the boot scripts and the services | edited by hand |
| `/etc/fstab` | `mount`, the boot scripts | the installer |
| `/etc/inittab` | `init` | edited by hand (rarely) |
| `/etc/hostname`, `/etc/hosts` | the boot scripts, name lookup | the installer, by hand |
| `/etc/os-release` | every tool that shows the system's name and version | the build |
| `/etc/keyboard.conf` | `flcomp`, the boot scripts (`LAYOUT=`) | `flsetup` on the first boot, Settings |
| `/etc/freelfs/language` | the translation system (`libflui`) | the installer |
| `/etc/freelfs/splash.conf` | `flsplash` (`splash=flat` or `legacy`) | `flsplash-set`, from Themes |
| `/etc/freelfs/desktop.conf` | `flgreet` (the look of the login screen), when it exists | optional; the per-user file is `~/.config/freelfs/desktop.conf` |
| `/etc/flgreet.conf` | `flgreet` (`autologin=NAME`) | the installer |
| `/etc/flpkg.conf`, `/etc/flpkg/keys/` | `flpkg` (repositories, signing keys) | by hand |
| `/etc/flsnap.conf` | `flsnap` (`keep`) | by hand |
| `/etc/fltime.conf` | the `ntp` service | `fltime-set`, from Settings |
| `/etc/zram.conf` | the zram script | by hand |
| `/etc/sysctl.conf`, `/etc/sysctl.d/` | `sysctl` at boot | by hand |
| `/etc/profile`, `/etc/profile.d/*.sh` | every login shell | the packages |

The `flboot.conf` file of the boot menu is on the ESP, not in `/etc`: see [chapter 11](11-boot-process.md#flboot-and-the-boot-menu).

## State and runtime files

Files that the system writes and keeps between boots are under `/var/lib`. Files that exist for one boot are under `/run`:

| Path | What it is |
|---|---|
| `/var/lib/flpkg/db.sqlite` | The list of installed packages and their files. |
| `/var/lib/freelfs/ownership.done` | A stamp: the ownership list was applied. |
| `/boot/flboot/snapshots` | The snapshot list for flboot's menu (on the ESP). |
| `/run/user/UID` | The runtime folder of a logged-in user, made at login (mode 0700). |
| `/run/flshutdown` | Present during a shutdown. The desktop uses it to skip the crash screen. |
| `/run/flsplash.pid`, `/run/flsplash.log` | The boot screen's PID and its log for the current boot. |
| `/run/live/*` | The live system's mounts: the ISO, `root.sfs`, the stick and the persistence image. |

## Logs

| Log | Written by | What it holds |
|---|---|---|
| `/var/log/dmesg.log` | `rc.sysinit` | The kernel log of this boot (readable by group `adm`). |
| `/var/log/wtmp`, `/var/log/lastlog`, `/var/log/btmp`, `/var/log/faillog` | `rc.sysinit`, login | Login records and failed logins. |
| `/var/log/iwd.log`, `/var/log/bluetooth.log` | the `iwd` and `bluetooth` services | Wi-Fi and Bluetooth messages. |
| `/var/log/flpower.log` | `flpower` | Each step of a suspend, a shutdown or a restart. |
| `/var/log/flinstall.log` | the installer | The installation steps. The installer also saves a report, `/var/log/flinstall-report-*.txt`, and copies it to `freelfs-reports/` on the Ventoy stick when one is found. |
| `/var/log/flfail-*.txt` | `flmount fail-report`, after the desktop failed to start | The kernel log, the graphics devices and drivers, and the desktop's log. A copy goes to `freelfs-reports/` on the live stick. |
| `~/.local/state/freelfs/log/flcomp.log` | `desktop.sh` | The last 3000 lines of the desktop's log. |
| `$XDG_RUNTIME_DIR/flcomp.log` | `desktop.sh` | The desktop's log of this session, and of the run before (`flcomp.log.1`). Lost at a restart. |

`flreport` collects these logs for a bug report. See [chapter 9](09-troubleshooting.md).

## Snapshots on disk

`flsnap` keeps each snapshot as a read-only copy of `@`, in `@snapshots` (mounted at `/.snapshots`):

- `/.snapshots/N` is the snapshot, and `/.snapshots/N.info` holds its date, the reason and the list of installed packages.
- `keep` in `/etc/flsnap.conf` says how many to keep (1 to 99, default 8). The oldest go first.
- Every snapshot is on the same btrfs file system as the system, so it uses space only for what changed since it was taken.

The live system turns snapshots off in `/etc/flpkg.conf`. An installed system has them on.

## The live system

On the live ISO the root file system is an overlay: `root.sfs` (squashfs, read-only) under a tmpfs in RAM. Everything written
to `/` or to the home folder during a session is kept in RAM and lost at shutdown, unless a persistence image is in use.
In that case the persistence image is mounted as `/home`. See [chapter 7](07-files-drives-usb.md) for the user's view and
[chapter 11](11-boot-process.md#the-live-iso-flinitrd) for how the image is found.

## Known limits

- **Fixed ids in test images.** The disk image from `build/50-image.sh` uses fixed partition and file-system ids. An
  installed disk gets new ones.
- **Snapshot space.** Snapshots share the disk with the system. The only limit on them is the `keep` setting.
- **Secure Boot.** The ESP holds unsigned files. See [chapter 15](15-users-security.md).

## See also

- [11. Boot process](11-boot-process.md): how the ESP, the kernels and the subvolumes are used at boot.
- [13. Packages with flpkg](13-packages-flpkg.md): snapshots before each change, and rollback.
- [14. Services and init](14-services-init.md): the boot scripts and the services that use these folders.
- [docs/CONFIG.md](../CONFIG.md): every setting file and key.
