# 11. Boot process: from firmware to the desktop

> This chapter follows a boot from the UEFI firmware through the boot menu, the kernel, the init system and the boot
> screen to the login screen and the desktop, and then a shutdown. It is for administrators and for anyone who debugs
> a boot. The live ISO differs from an installed system in one stage, which the chapter marks.

## In this chapter

- [Kernel policy](#kernel-policy)
- [The boot chain](#the-boot-chain)
- [flboot and the boot menu](#flboot-and-the-boot-menu)
- [The live ISO: flinitrd](#the-live-iso-flinitrd)
- [Init and the boot scripts](#init-and-the-boot-scripts)
- [The boot screen: flsplash](#the-boot-screen-flsplash)
- [The login screen: flgreet](#the-login-screen-flgreet)
- [The desktop starts: flcomp](#the-desktop-starts-flcomp)
- [Shutdown and restart](#shutdown-and-restart)
- [Kernel options](#kernel-options)
- [Earlier states (snapshots)](#earlier-states-snapshots)

## Kernel policy

- **The newest stable kernel.** The package `linux` follows the newest stable release of kernel.org. The recipe
  (`recipes/linux/recipe`) names the version: 7.3.4 at the time of writing. Nothing is backported.
- **One configuration.** `config/kernel/freelfs.config` is a fragment that the build applies with `make olddefconfig`
  (`build/41-kernel.sh`). `olddefconfig` drops a setting silently when its dependencies are off, so the build checks
  that every setting of the fragment is in the final `.config`, and fails when one is not.
- **An LTS fallback.** The package `linux-lts` is the newest 6.18 LTS kernel (6.18.63). It uses the same configuration
  with the local version suffix `-freelfs-lts`. It is optional: the live ISO and the default installed system do not
  have it. Install it with `flpkg install linux-lts`. flboot then lists it after the other kernels.

## The boot chain

| Stage | Program or file | What happens |
|---|---|---|
| 1 | UEFI firmware | Starts `EFI/BOOT/BOOTX64.EFI` on the EFI system partition (ESP), the default path that every UEFI firmware tries. |
| 2 | `flboot` | Reads `\flboot\flboot.conf`, lists the kernels, shows the menu and starts the chosen kernel. |
| 3 | Linux kernel | Starts through its EFI stub. Mounts the root file system (on an installed system) or runs `/init` from `initrd.img` (live ISO). |
| 4 | `flinitrd` (live ISO only) | Finds `root.sfs` on the ISO or the stick, mounts it with an overlay in RAM, then starts `/sbin/init` on the result. |
| 5 | sysvinit (PID 1) | Reads `/etc/inittab`. Runs `rc.sysinit` once, then `rc 3`. |
| 6 | `rc.sysinit` | Mounts the kernel file systems, starts udev, checks and mounts the disks, sets the hostname and the clock, and runs the first-boot keyboard choice. |
| 7 | `rc 3` | Starts the services listed in `SERVICES` of `/etc/rc.conf`, in order. |
| 8 | `flgreet` on tty1 | Shows the login screen. Other terminals (tty2 to tty6) start `agetty`. |
| 9 | `desktop.sh` and `flcomp` | After a login, the shell starts the desktop on tty1 for ordinary users. |

`flsplash` runs from the start of stage 6 until the login screen takes over. The boot text is hidden behind it (see
[the boot screen](#the-boot-screen-flsplash)).

## flboot and the boot menu

`flboot` is FreeLFS's own UEFI boot loader. Its source is `src/flboot`. `flboot-install` copies it to
`EFI/BOOT/BOOTX64.EFI` on the ESP. flpkg runs `flboot-install` again whenever the flboot package changes, so no UEFI
boot variable has to be written.

### The menu

The menu lists, from top to bottom:

1. Every kernel on the ESP (`/boot/vmlinuz-*`), newest first.
2. The LTS kernel, if installed, as "FreeLFS (LTS kernel VERSION)". It comes after the others, whatever its version.
3. The entries of `flboot.conf` (the live ISO has two extra entries: Load into RAM and verbose).
4. "Safe graphics": the newest kernel with `nomodeset nouveau.modeset=0` added. No GPU driver takes the screen, and the
   firmware framebuffer shows the desktop. The entry is left out when an entry of `flboot.conf` already has `nomodeset`.
5. "Start an earlier state", only when snapshots exist. See [earlier states](#earlier-states-snapshots).
6. "Other drives and systems", when the firmware or the disk has more to start: the firmware's own boot options, and
   other FAT volumes that hold `\EFI\BOOT\BOOTX64.EFI` or Windows' `bootmgfw.efi`.
7. "Firmware setup (BIOS)", when the firmware supports it. The entry sets the OS indication and resets, so the computer
   opens its setup screen even when fast boot hides the key.

Keys: Up and Down (or `k` and `j`) choose, Enter starts, Esc goes back from a second screen. Any other key stops the
countdown and leaves the menu open. With a timeout of 0 the default starts at once. A menu with timeout 0 opens when a
key is pressed in the first second.

### flboot.conf

`\flboot\flboot.conf` is a text file on the ESP, one setting per line. `#` starts a comment.

| Line | Meaning |
|---|---|
| `timeout SECONDS` | The countdown. `0` starts the default at once; `-1` waits for a key. |
| `cmdline OPTIONS...` | The kernel command line for every kernel found. |
| `default TEXT` | A kernel version or an entry title to preselect. |
| `entry TITLE\|PATH\|OPTIONS` | An extra entry. `PATH` is a file on the ESP with `\` separators. |

The installer writes `timeout 5` and a `cmdline` with `root=PARTUUID=...`, `rootwait`, `ro`, `quiet`, `panic=30` and the
console colours. If the microcode package is installed, the line starts with `initrd=\ucode.img`. The live ISO's file
is written by `build/53-iso.sh` and starts with `initrd=\initrd.img`.

flboot starts a kernel by passing the command line as load options to the kernel's EFI stub. An installed system has no
initramfs, so `root=` must name the root partition directly with `PARTUUID=`. On the live ISO, `initrd=` names
`initrd.img` on the same volume, so flboot sets the kernel's device handle to that volume.

## The live ISO: flinitrd

On the live ISO, the kernel starts `flinitrd` as `/init` of the initramfs `initrd.img`. The source is `src/flinitrd`, a
static C program. It has no busybox.

1. **Wait for disks.** `flinitrd` waits up to `flive.timeout` seconds (default 20) for disks to appear.
2. **Find the system.** It looks for two kinds of medium:
   - a whole disk or partition that is ISO 9660 and has `/live/root.sfs`: a CD, or the ISO written to a stick with `dd`;
   - a partition (exFAT, FAT, ext4 or ISO 9660) that holds a file named `freelfs-live*.iso`, at the top level or up to
     three folders down: a Ventoy stick.
3. **Choose the right ISO.** Every ISO has a build id. The id is stored in `live/build-id` on the ISO, in `/build-id` of
   its initramfs, and on the command line as `flive.id=`. `flinitrd` lists the matching ISOs, tries the newest first, and
   uses only one whose id equals its own. Without an id it takes the newest ISO that works. Every choice goes to the log
   ("found N ISOs", "skipping an ISO").
4. **Mount read-only.** Each device is set read-only in the kernel before it is mounted. `root.sfs` is loop-mounted as
   squashfs. A tmpfs overlay in RAM makes it writable for the session.
5. **Load into RAM (optional).** `flive.toram=1` copies `root.sfs` into a tmpfs and releases the stick, so the stick can
   be removed. Automatic loading happens when the machine has at least the image size plus 4 GiB of RAM and the stick has no
   persistence image. A forced load needs the image size plus 1 GiB.
6. **Persistence (optional).** A file `freelfs-persist.img` at the top of the stick, or beside the ISO, is mounted as
   `/home` when it holds ext4 or btrfs. A live session then keeps the files of its user.
7. **Switch root.** `flinitrd` moves to the new root and starts `/sbin/init`.

If nothing is found, `flinitrd` says so, lists the disks it sees, and shows a prompt: `r` and Enter look again, `l`
lists the disks, `p` powers off, `b` reboots. The boot options are `flive.timeout=N`, `flive.iso=PATTERN`,
`flive.debug`, `flive.toram=0|1` and `flive.id=ID`.

## Init and the boot scripts

### inittab

`/etc/inittab` (from `config/etc/inittab`) defines the runlevels and the terminals. The default runlevel is 3.

- `si::sysinit:/etc/rc.d/rc.sysinit` runs the boot script once.
- `l0` to `l6` run `/etc/rc.d/rc N` for each runlevel. Runlevel 0 halts, 6 reboots.
- `tty1` runs `/usr/sbin/flgreet` when that program is installed. Without it, tty1 runs `agetty`. Flgreet also falls
  back to `agetty` by itself when the desktop cannot start.
- `tty2` to `tty6` run `agetty`. The serial console `S0` runs `/etc/rc.d/serial-getty`, which does nothing when the
  machine has no serial port.

### rc.sysinit, step by step

`rc.sysinit` runs in this order. Each step prints a status line (BUSY, then DONE or FAIL). A failed step is written to
`/run/flsplash.log` and the boot goes on.

1. Mount `/proc` and `/run`, then start `flsplash`.
2. Mount the kernel file systems: `/sys`, `/dev` (if the kernel did not), `/dev/pts`, `/dev/shm`, `/sys/fs/cgroup`.
3. Load the modules in `MODULES` of `rc.conf` (none by default).
4. Start udev and wait for the devices (`udevadm settle`).
5. Check the file systems with `fsck -A -T -a`. If fsck changed the root file system, the machine reboots. If the errors need
   a person, a root shell (`sulogin`) starts.
6. Remount `/` read-write, mount the local file systems, and turn on swap.
7. Start zram (compressed swap in RAM, `/etc/rc.d/zram`). It is not fatal.
8. On the live system with a persistence image, copy the live user's skeleton home into the empty `/home`.
9. Apply the ownership list (`/usr/share/freelfs/ownership.list`, or `flpkg fix-owners`), so files get their intended owners.
10. Mount removable drives that are already plugged in (`flmount --auto`).
11. Set the hostname from `/etc/hostname` and the clock. The kernel sets the clock from the RTC when the RTC is in UTC.
12. On the first boot (no `/etc/keyboard.conf`), run `flcomp --firstboot`, which shows the keyboard choice on the screen.
    Without a usable screen the layout stays `us`.
13. Set up the console keymap and font if `KEYMAP` or `CONSOLEFONT` is set in `rc.conf`.
14. Apply the kernel settings in `sysctl.d` and `/etc/sysctl.conf`, bring up the loopback interface, and set up the login
    records.

### rc.conf and the services

`/etc/rc.conf` holds the system settings. The services that `rc 3` starts are listed in `SERVICES`, in this order:

```bash
SERVICES=(firewall syslog dbus network seatd iwd bluetooth cups nix ntp)
```

Each name is a script in `/etc/rc.d/init.d/`. Put `!` in front of a name to turn it off. The services stop in reverse
order when the system goes down. The full list of settings is in [docs/CONFIG.md](../CONFIG.md#7-etcrcconf-and-the-boot-services).

## The boot screen: flsplash

`flsplash` (`src/flsplash`) is the boot screen. It starts as the first step of `rc.sysinit` and draws straight into a KMS
dumb buffer, or into `/dev/fb0` when there is no DRM device. It does not use a compositor or libdrm.

- **Minimum time.** The splash holds at least 3 seconds from its first picture. It is never ended before that.
- **Two styles.** `/etc/freelfs/splash.conf` sets `splash=flat` (the default, and what any other value means) or
  `splash=legacy`. The flat style shows the F logo in the accent green and a spinning arc, with "FreeLFS" at the bottom.
  The legacy style is a longer 3D animation of about 3.8 seconds.
- **Handover.** `flsplash --handover` ends the animation, fades out in 300 ms, releases the screen and returns. `flgreet`
  and the first-boot step of `rc.sysinit` call it before they draw. The splash exits 6 seconds after the release.
- **Text.** Esc shows the boot text at once. `flsplash --text` does the same. A failing boot step does not end the splash;
  it is written to `/run/flsplash.log`.
- **Turn it off.** The kernel option `nosplash` disables the splash.
- **Stale screen.** If no screen shows up within 4 seconds, the boot stays in text. When nobody takes the screen within
  3 minutes, the boot also stays in text.

The splash's files in `/run` are `flsplash.pid`, `.done`, `.released`, `.style` and `.log`.

## The login screen: flgreet

`flgreet` (`src/flgreet`) runs on tty1 as root. It takes the terminal as its controlling terminal and starts a private
`flcomp --firstboot` whose program is `flgreet-ui` (set with `FLCOMP_SETUP`). `flgreet-ui` is the card on the screen,
with the account list, a password field, **Log in** and **Shut down**. A second click on **Shut down** within 4 seconds
confirms it.

The steps after a login:

1. `flgreet-ui` checks the password with `crypt_r` against `/etc/shadow`. An empty hash logs in without a password. A hash
   that starts with `!` or `*` is locked. A wrong password waits one second. The password is never printed or logged, and
   its buffer is wiped after use.
2. `flgreet` reads the user name from a pipe. It accepts only a name in `/etc/passwd` with a user id from 1000 to 59999.
3. It creates `/run/user/UID` (mode 0700, owned by the user) for the session's runtime files.
4. It runs `login -f NAME`. When that session ends, init starts `flgreet` again.

**Automatic login.** The file `/etc/flgreet.conf` with the line `autologin=NAME` logs that user in without the password
question. The installer writes it when "Log in automatically" is ticked. The file must belong to root and must not be
writable by others. The automatic login happens for the first login of each boot only (`/run/flgreet-autologin-done`).
After a logout, the screen asks again. The lock screen still asks for the password.

**Fallback.** When `flcomp` cannot start (no usable display, a crash, or no `flgreet-ui`), `flgreet` runs `/sbin/agetty`
on tty1. A broken desktop therefore never locks out the console. Ctrl+Alt+F2 to F6 give plain text logins at any time.

## The desktop starts: flcomp

After the login, the shell reads `/etc/profile`, which runs every script in `/etc/profile.d/`. The script
`desktop.sh` (installed from `src/flcomp/desktop.sh`) starts `flcomp` on tty1 for an ordinary user. It does not replace
the shell with `flcomp` (no `exec`), so a failed start leaves the user in a shell.

- **Starting.** `flcomp` opens the seat through seatd and the displays through DRM/KMS. It starts `flpanel` and restarts it
  up to five times if it dies. It runs `/usr/lib/flcomp/session`, which starts the session services.
- **Session services.** The session script starts the D-Bus session bus, PipeWire, WirePlumber, `pipewire-pulse`,
  `flupdate-notify` (a notice, never an install) and, five seconds after login, `flsnap-notice`. It also runs the
  autostart entries from `~/.config/autostart` and `/etc/xdg/autostart`.
- **Ending.** Ctrl+Alt+Backspace or **Log out** in the panel makes `flcomp` exit with status 0. The session then ends
  and the login screen comes back.
- **No usable display.** When no output can be lit, `flcomp` says "no usable display" and exits with status 1. The
  `desktop.sh` script then runs `flmount fail-report`, which saves the kernel log, the graphics devices and drivers, and
  `flcomp`'s log to `/var/log/flfail-*.txt`. A copy goes to `freelfs-reports/` on the live stick. The shell then tells the
  user about the log, and that **Safe graphics** in the boot menu starts the system on the firmware's framebuffer.
- **Crash screen.** When `flcomp` ends with a non-zero status, `desktop.sh` runs `flcrash`, the "Something went wrong"
  screen. Enter starts the desktop again; Esc leaves to the shell. In the status, a crash signal is 128 plus the signal
  number. When the desktop exited within 15 seconds, the report is saved as above.
- **Logs.** `flcomp`'s messages go to `$XDG_RUNTIME_DIR/flcomp.log`, the previous run to `flcomp.log.1`, and a copy of
  the last 3000 lines to `~/.local/state/freelfs/log/flcomp.log`. `flreport` collects these.

## Shutdown and restart

`rc 0` (power off) and `rc 6` (restart) run this sequence:

1. `rc` writes `/run/flshutdown`. The desktop script sees the file and shows no crash screen.
2. `rc` starts a watchdog. After 15 seconds the shutdown is forced, whatever is stuck (`force_power` in
   `/etc/rc.d/functions`).
3. `rc` stops `flgreet` and `flcomp` with SIGTERM. After a short wait it kills `flcomp` with SIGKILL. The text console
   comes back.
4. `rc` stops the services in reverse order, each with a time limit.
5. `rc.shutdown` saves the hardware clock, ends the remaining processes with `killall5` (TERM, then KILL), turns off swap,
   unmounts the file systems, makes `/` read-only, runs `sync`, and then calls `halt -d -f -p` or `reboot -d -f`. Every
   step has a time limit.
6. If the halt or reboot call returns, `force_power` sends the sync, the unmount and the kernel's own power-off or reboot,
   with sysrq as the last resort.

From the desktop, the panel's **Shut down** runs `flpower off` in the background. `flpower restart` does the same for a
restart. `flpower` tells init first (`telinit`), then uses `poweroff` or `reboot`, then the kernel. It writes each step to
`/var/log/flpower.log`.

## Kernel options

These options are read at boot. The first group is set by the installer or the image build.

| Option | Where it is set | Effect |
|---|---|---|
| `root=PARTUUID=...` | installed system | The root partition. |
| `rootwait` | installed system | Wait until the root partition appears. |
| `ro` | installed system, live ISO | Mount `/` read-only first; `rc.sysinit` makes it writable. |
| `quiet` | installed system, live ISO | Fewer kernel messages on the console. |
| `panic=30` | all images | Reboot 30 seconds after a kernel panic. |
| `console=tty0`, `console=ttyS0,115200` | installer, image build | The screen, and the serial line in test images. |
| `vt.default_red`, `vt.default_grn`, `vt.default_blu` | installer, image build | The console colours of the FreeLFS palette. |
| `initrd=\ucode.img` | when microcode is installed | Early CPU microcode loading. |
| `initrd=\initrd.img` | live ISO | The `flinitrd` initramfs. |
| `rootflags=subvol=@snapshots/N` | snapshot entries | Start snapshot N, read-only. |
| `nomodeset` | Safe graphics entry | No GPU driver takes the screen. |
| `nosplash` | any | No boot splash. |
| `flive.timeout=N`, `flive.iso=PATTERN`, `flive.id=ID`, `flive.toram=0\|1`, `flive.debug`, `flive.nopersist` | live ISO | Options of `flinitrd`, described above. |

## Earlier states (snapshots)

`flpkg` takes a btrfs snapshot of `/` before each package change. `flsnap` keeps them in `@snapshots` and writes a list to
`/boot/flboot/snapshots`. flboot reads that list for the menu entry **Start an earlier state**.

- The notice on the screen says that the state is read-only and that nothing done in it is kept. Then flboot starts the
  newest kernel with `rootflags=subvol=@snapshots/N`.
- `/tmp`, `/run` and the home folders in `@home` still work in that state.
- To keep the earlier state, choose **Make this the current state** in the notice, in Settings > Snapshots, or run
  `flsnap rollback`. The rollback swaps `@` for a writable copy of the snapshot. The state that was left becomes a
  snapshot itself.

The commands and the retention setting are in [chapter 13](13-packages-flpkg.md) and [chapter 19](19-admin-reference.md).

## Known limits

- **Old snapshots and newer kernels.** A snapshot keeps its own `/usr/lib/modules`. If a kernel update lies between the
  snapshot and now, the snapshot's kernel has no matching modules for the GPU, Wi-Fi and sound drivers. The file systems and
  disk drivers are built into the kernel, so the system still starts with a plain framebuffer. The LTS kernel is the
  fallback if it was installed at the time. See `docs/SECURITY.md`, section 0.
- **Shutdown.** The shutdown steps are time-limited, but on some hardware the power-off does not finish. See
  [chapter 9](09-troubleshooting.md) and [docs/TROUBLESHOOTING.md](../TROUBLESHOOTING.md#9-shutdown-and-restart-do-not-finish).
- **Secure Boot.** Neither `flboot` nor the kernel is signed. Secure Boot must be off. See [chapter 15](15-users-security.md).

## See also

- [10. Architecture](10-architecture.md): the components and how they talk.
- [12. Filesystem layout](12-filesystem-layout.md): the partitions, subvolumes and folders that the boot uses.
- [14. Services and init](14-services-init.md): `rc.conf`, the services and the udev rules.
- [docs/CONFIG.md](../CONFIG.md): every setting file, with its keys.
