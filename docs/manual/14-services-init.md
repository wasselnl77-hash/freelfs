# 14. Services and init

> This chapter covers the init system: sysvinit with FreeLFS's own shell scripts, `/etc/inittab`, `/etc/rc.conf`, the
> `rc.d` scripts and each system service, the udev rules, and how to start, stop and enable a service. There is no systemd.
> It is for administrators and for people who add services.

## In this chapter
- [Init and runlevels](#init-and-runlevels)
- [/etc/rc.conf](#etcrcconf)
- [The rc scripts](#the-rc-scripts)
- [The services](#the-services)
- [Services started by the session](#services-started-by-the-session)
- [udev rules](#udev-rules)
- [Starting, stopping and enabling a service](#starting-stopping-and-enabling-a-service)
- [Adding a service](#adding-a-service)
- [Known limits](#known-limits)

## Init and runlevels

FreeLFS uses sysvinit (`init` is PID 1). The boot scripts are shell scripts in `/etc/rc.d/`. They come from `config/etc/` and
are installed by the `initscripts` recipe (`recipes/initscripts/recipe`, group `base`). The boot sequence as a whole is in
[11](11-boot-process.md).

`/etc/inittab` (`config/etc/inittab`):

| Line | What it does |
|---|---|
| `id:3:initdefault:` | the default runlevel is 3: multi-user, with the text consoles |
| `si::sysinit:/etc/rc.d/rc.sysinit` | one-time system setup, first |
| `l0` to `l6` | `/etc/rc.d/rc 0` to `/etc/rc.d/rc 6` on each runlevel change |
| `ca:12345:ctrlaltdel:` | Ctrl+Alt+Delete reboots |
| `su:S06:once:/sbin/sulogin` and `s1:1:respawn:/sbin/sulogin` | root shell in single-user mode |
| `1:2345:respawn:` on tty1 | `flgreet`, the graphical login (see [15](15-users-security.md)); if it is missing, the splash in text mode and `agetty` |
| `2` to `6` at `2345` | `agetty` on tty2 to tty6 |
| `S0:2345:respawn:` | `/etc/rc.d/serial-getty` on ttyS0, only when a real serial port exists |

Runlevel 5 is named in the file for a later graphical target. Today the desktop starts from tty1, not from runlevel 5.

## /etc/rc.conf

`/etc/rc.conf` is sourced by `rc`, `rc.sysinit`, `rc.shutdown`, the `network` and `firewall` services, and `functions`.
The shipped file (`config/etc/rc.conf`) sets these keys:

| Key | Default | Meaning |
|---|---|---|
| `HARDWARECLOCK` | `UTC` | `UTC` or `localtime`; read at boot and written at shutdown |
| `KEYMAP` | empty | console keymap for `loadkeys`. Empty means the layout in `/etc/keyboard.conf` |
| `CONSOLEFONT` | empty | console font for `setfont` on tty1 to tty6. Empty keeps the kernel font |
| `MODULES` | `()` | kernel modules to load at boot, in order (`modprobe -a`) |
| `SERVICES` | `(firewall syslog dbus network seatd iwd bluetooth cups nix ntp)` | services to start, in this order. They stop in reverse order. A name with `!` in front is disabled |
| `FIREWALL` | `1` | `0` turns the `firewall` service off |
| `NETWORK` | `()` | interfaces for the `network` service: `"eth0 dhcp"` or `"eth0 static 192.168.1.10/24 192.168.1.1"`. Empty means DHCP on every interface |

A laptop with no Bluetooth and a fixed address on the wired port:

```sh
SERVICES=(firewall syslog dbus network seatd iwd !bluetooth cups nix ntp)
NETWORK=("eth0 static 192.168.1.10/24 192.168.1.1")
```

The `!name` entries stay in the list, so they are easy to switch on again. An installed system keeps its own copy of
`/etc/rc.conf`. If that copy has no `firewall` entry, add it by hand.

`/etc/rc.local`, when it exists and is executable, runs at the end of `rc 2` to `rc 5`. The image does not ship it.

## The rc scripts

| File | Run by | What it does |
|---|---|---|
| `/etc/rc.d/functions` | sourced by all scripts | status lines (`stat_busy`, `stat_done`, `stat_fail`), `step`, `daemon_service`, `pid_alive`, `pid_stop`, `enabled_services`, `say`, `text_console`, `force_power`, `shutdown_watchdog` |
| `/etc/rc.d/rc.sysinit` | init, `si` | one-time setup: kernel file systems, udev, `fsck`, root remount, mounts, swap, zram, the ownership step, hostname, clock, keyboard, sysctl, login records |
| `/etc/rc.d/rc` | init, runlevels 0 to 6 | starts the enabled services in order on 2 to 5; on 0 and 6 stops the desktop and the services, then hands over to `rc.shutdown` |
| `/etc/rc.d/rc.shutdown` | `rc 0` and `rc 6` | saves the clock, stops the remaining processes, unmounts, then powers off or reboots |
| `/etc/rc.d/zram` | `rc.sysinit`, after the disk swap | compressed swap in memory (see below) |
| `/etc/rc.d/serial-getty` | inittab, line `S0` | starts `agetty` on ttyS0 only when a serial port is present, otherwise it sleeps |
| `/etc/rc.d/init.d/NAME` | `rc`, and by hand | one script per service: `start`, `stop`, `restart`, `status` |

The shutdown order on runlevel 0 or 6 (`config/etc/rc.d/rc`):

1. Write `/run/flshutdown`, so the desktop knows it is a shutdown.
2. Start a watchdog that forces the shutdown after 15 seconds.
3. Stop `flgreet` and `flcomp`.
4. Stop the enabled services in reverse order, each with an 8-second limit.
5. Run `rc.shutdown`, which saves the clock and stops what is left, then halts or reboots.

### zram

`/etc/rc.d/zram` makes one zram device as swap. Its size is half the RAM, at most 8 GiB, and at least 64 MiB. It uses zstd
compression, or the kernel's default when zstd is missing, and has priority 100, so it is used before any disk swap. While zram
is on, `vm.swappiness` is 100 and `vm.page-cluster` is 0. The script writes them to `/run/sysctl.d/30-zram.conf`, which
`rc.sysinit` applies with `sysctl --system`. The settings can be changed in `/etc/zram.conf`:

| Key | Default | Meaning |
|---|---|---|
| `ZRAM` | `1` | `0` turns zram off (the installer writes this when "Use zram" is unticked) |
| `ZRAM_PERCENT` | `50` | size in percent of the RAM |
| `ZRAM_MAX_MIB` | `8192` | upper limit in MiB |
| `ZRAM_ALGO` | `zstd` | compression algorithm |

The script logs to `/run/zram.log`.

## The services

Each script is in `config/etc/rc.d/init.d/`. Pid files are in `/run`.

| Service | What it starts | Pid file and log | Notes |
|---|---|---|---|
| `firewall` | loads `/etc/nftables.conf` with `nft -f` | none | first in `SERVICES`, so no interface is up without it. Inbound traffic is dropped unless it answers something this computer started. Outbound is not filtered. `firewall status` lists the rules |
| `syslog` | `syslogd -m 0` | `/run/syslogd.pid` | the system logger |
| `dbus` | `dbus-uuidgen --ensure`, then `dbus-daemon --system` | `/run/dbus/pid` | the system bus. Used by Wi-Fi and Bluetooth |
| `network` | `dhcpcd -q -b` on every interface, or the `NETWORK` entries | none; `status` shows `ip -brief addr` | wired interfaces. `dhcpcd` leaves Wi-Fi interfaces to `iwd` (see [16](16-networking.md)) |
| `seatd` | `seatd -g seat` | `/run/seatd.pid` | gives the desktop access to the screen, GPU and input devices for members of group `seat` |
| `iwd` | `iwd`, with `/usr/lib/iwd/bin` first in `PATH` | `/run/iwd.pid`, log `/var/log/iwd.log` | Wi-Fi. Needs `dbus`. Its DNS helper writes `/etc/resolv.conf` |
| `bluetooth` | `bluetoothd` only when `/sys/class/bluetooth/hci*` exists; otherwise it reports "not started" and exits 0 | `/run/bluetoothd.pid`, log `/var/log/bluetooth.log` | udev calls `start` when an adapter appears and `maybe-stop` when it goes away. It also starts a default pairing agent |
| `cups` | `flsocketd` on `/run/cups/cups.sock`, which starts `/usr/libexec/flcupsd` | `/run/flsocketd-cups.pid` | printing on demand: `cupsd` and `avahi-daemon` start at the first connection and exit after 60 s without a job |
| `nix` | `flsocketd` on `/var/nix/daemon-socket/socket`, which starts `nix-daemon-ondemand` | `/run/flsocketd-nix.pid` | Nix on demand. Does nothing when the `nix` package is not installed. The daemon stops after 60 s without a client |
| `ntp` | `fl-sntp`, unless `NTP=0` in `/etc/fltime.conf` | `/run/ntp.pid` | sets the clock from pool.ntp.org, or from `SERVERS=` in `/etc/fltime.conf`. Settings > Date & time changes it through `fltime-set` |

`udev` is not in `SERVICES`. `rc.sysinit` starts `udevd` before anything that needs devices, then waits with `udevadm settle`.

## Services started by the session

Some programs are not in `SERVICES`. They are started by the desktop session script `src/flcomp/session` after a person logs in:

| Program | Notes |
|---|---|
| D-Bus session bus (`dbus-daemon --session`) | at the fixed address `$XDG_RUNTIME_DIR/bus`, so programs started later find it |
| `pipewire`, `wireplumber`, `pipewire-pulse` | sound. `pipewire` starts first, then the policy and the PulseAudio socket |
| `flupdate-notify` | the update notice (see [13](13-packages-flpkg.md)) |
| `flsnap-notice` | five seconds after login. It only acts when the system runs from an earlier state (see [11](11-boot-process.md)) |
| Flathub setup | at the first session with a network connection. Not on the live system |
| Autostart entries | `~/.config/autostart` and `/etc/xdg/autostart` |

The boot scripts also start `flsplash` (the boot screen), `flmount --auto` (removable drives under `/drives`) and
`flpkg fix-owners --keep` on the live system (see [11](11-boot-process.md)).

## udev rules

`udev` 261.2 is built from the systemd source with `logind=false` and `vconsole=false` (`recipes/udev/recipe`). The standard
rules are in `/usr/lib/udev/rules.d/`. The hardware database is compiled by the `udev-hwdb` trigger (see
[13](13-packages-flpkg.md)). FreeLFS adds these rules:

| File | Installed from | What it does |
|---|---|---|
| `90-flmount.rules` | `src/flmount/` | a partition or disk with a file system appears: `flmount --hotplug /dev/NAME`. It is removed: `flmount --gone` (see [07](07-files-drives-usb.md)) |
| `90-flsettings-backlight.rules` | `src/flsettings/` | group `seat` may write a backlight's `brightness` file, so the Display page can change it |
| `90-flbluetooth.rules` | `config/bluez/` | a Bluetooth adapter appears: `/etc/rc.d/init.d/bluetooth start`; it goes away: `maybe-stop` |
| `71-freelfs-gaming.rules` | `recipes/gaming-config/` | game controllers, their hidraw nodes, `/dev/uinput`, `/dev/uhid` and `/dev/ntsync` belong to group `seat`, mode `0660` |

The rules run after the standard ones. Group `seat` is what lets a person at the machine use the controllers and the virtual
input devices without root, because FreeLFS has no logind and no per-seat ACLs.

## Starting, stopping and enabling a service

Run these as root.

| Task | Command |
|---|---|
| Show the enabled services | `grep ^SERVICES /etc/rc.conf` |
| Enable at the next boot | add the name to `SERVICES` in `/etc/rc.conf` |
| Disable at the next boot | put `!` in front of the name in `SERVICES` |
| Start now | `/etc/rc.d/init.d/NAME start` |
| Stop now | `/etc/rc.d/init.d/NAME stop` |
| Restart | `/etc/rc.d/init.d/NAME restart` |
| Status | `/etc/rc.d/init.d/NAME status`; it returns 3 when a daemon is stopped |
| Network addresses | `/etc/rc.d/init.d/network status` |

The `SERVICES` list is read at boot and at shutdown, so a change takes effect at the next boot unless you also start or stop the
service by hand.

Two rules:

- `rc 0` and `rc 6` stop only the enabled services (`enabled_services` skips names that start with `!`). A service that is
  running but disabled is not stopped at shutdown. Stop it by hand first.
- The order in `SERVICES` is the start order. Put a service after the one it needs: `dbus` before `iwd`, and `seatd` before the
  desktop.

## Adding a service

A daemon that writes its own pid file needs one short script that uses `daemon_service` from `functions`:

```sh
#!/bin/bash
# /etc/rc.d/init.d/mydaemon -- start, stop, restart and status
. /etc/rc.d/functions

start_mydaemon() {
	setsid /usr/sbin/mydaemon < /dev/null > /var/log/mydaemon.log 2>&1 &
	echo $! > /run/mydaemon.pid
	sleep 0.2
	pid_alive /run/mydaemon.pid
}

daemon_service "$1" "My daemon" /run/mydaemon.pid start_mydaemon
```

Make the file executable (mode 755) and add `mydaemon` to `SERVICES`. To ship it, put the file in `config/etc/rc.d/init.d/`
in the source tree. The `initscripts` recipe installs everything there.

For an on-demand service, like `cups` and `nix`, put `flsocketd` in front of the daemon. `flsocketd` owns the socket and
starts the daemon at the first connection (see `src/flsocketd/flsocketd.c`).

## Known limits

- A running service that is disabled in `SERVICES` is not stopped by `rc 0` or `rc 6`.
- The runlevel 5 target is named in `inittab` and not used. The desktop starts from tty1.
- The `MODULES` list is empty by default. The kernel's built-in drivers cover the boot. See [17](17-hardware-drivers.md).
- An installed system keeps the `/etc/rc.conf` it was installed with, so new defaults such as the `firewall` entry must be added
  by hand on an older system.
- `docs/CONFIG.md` section 7 still shows the older default `SERVICES` list. The list above is the one in `config/etc/rc.conf`.
- Shutdown on real hardware has not been verified on every machine. See [docs/TROUBLESHOOTING.md](../TROUBLESHOOTING.md) for the current state.

## See also
- [11. Boot process](11-boot-process.md): the boot sequence that calls these scripts.
- [15. Users, login and security](15-users-security.md): the login screen, `seat`, and the firewall's place in the security model.
- [16. Networking](16-networking.md): `network`, `iwd` and DNS in detail.
- [docs/CONFIG.md](../CONFIG.md): every configuration file, section 7 for `rc.conf`.
- [docs/TROUBLESHOOTING.md](../TROUBLESHOOTING.md): what to check when a service does not start.
