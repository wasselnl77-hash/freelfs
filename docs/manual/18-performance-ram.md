# 18. Performance and RAM: the budget, the measurements and how to keep the system small

> This chapter sets out the memory budget for 1 GB of RAM, the measurements that exist, where the memory goes at idle,
> and which settings change memory and CPU use. It is for administrators and for anyone who wants to send a useful
> memory report.

## In this chapter

- [The budget](#the-budget)
- [The measurements](#the-measurements)
- [Where the memory goes](#where-the-memory-goes)
- [Why the system is small](#why-the-system-is-small)
- [Services that start on demand](#services-that-start-on-demand)
- [The live system and RAM](#the-live-system-and-ram)
- [Settings that change memory and CPU](#settings-that-change-memory-and-cpu)
- [How to measure](#how-to-measure)
- [Known limits](#known-limits)

## The budget

The goal is a usable desktop on 1 GB of RAM, with room left for a browser and a few apps.

| Item | Figure | Source |
|---|---|---|
| Idle desktop, live system, 1 GB (`MemTotal` minus `MemAvailable`) | about 85 MB | QEMU; `docs/RAM-PROFILE.md` |
| Sum of the resident-share sizes (PSS) of the idle processes | about 62 MB in 26 processes | `docs/RAM-PROFILE.md` |
| The compositor, flcomp, at idle | about 12 MB PSS | `docs/RAM-PROFILE.md` |
| FreeBWS with one page open | 263 to 355 MB PSS in total | `docs/RAM-PROFILE.md` |

The browser is the largest user. FreeBWS is WebKit, which runs several processes, and a page takes most of its memory.

## The measurements

Every figure in the repository comes from QEMU runs of the live ISO, with KVM, two CPUs and no GPU. The run boots the
ISO, logs in as `tester`, waits 75 seconds, and then reads `/proc/meminfo` and the PSS of each process. The command is
`build/iso-test.py --mem 1G --profile`. The raw output is kept in `docs/RAM-PROFILE.md`.

| Measurement, 1 GB | Before the first trim | After the first trim |
|---|---|---|
| `MemTotal` minus `MemAvailable` | 110.4 MB | 84.7 MB |
| `free -m` used | 107 MB | 81 MB |
| Cached (squashfs and libraries read so far) | 395 MB | 193 MB |
| Shared memory (tmpfs) | 35 MB | 13 MB |
| Overlay upper layer in RAM | 22.6 MB | 0.6 MB |
| Sum of PSS, all processes | 83.4 MB (30 processes) | 61.6 MB (26 processes) |
| flcomp PSS | 33.4 MB | 11.6 MB |

A later run of the same tree after the animation work measured 84.3 MB. The first trim is described in the next section.

**4 GB:** the same tree used 120.6 MB after the trim, down from 269 MB before. The difference between the 1 GB and 4 GB
runs is kernel memory that grows with RAM (slab, page tables), not the overlay or the processes. The processes use the
same memory at both sizes.

**Not measured:** the real laptops. A real GPU driver and a real Wi-Fi driver add memory that QEMU cannot show.

## Where the memory goes

Largest processes at idle on the 1 GB run, after the first trim (PSS in kilobytes):

| PSS | Process | Note |
|---|---|---|
| 11 854 | wireplumber | session policy; includes its Lua scripting engine and shared libraries |
| 11 565 | flcomp | the compositor; most of its share is shared library pages |
| 9 955 | flpanel | the panel; about 4 MB of heap |
| 5 203 | udevd | device manager |
| 5 083 | pipewire | sound server |
| 2 607 | pipewire-pulse | PulseAudio layer |
| 2 434 and 981 | dhcpcd (two processes) | privilege separation |
| 1 604 | iwd | Wi-Fi |

Kernel memory: slab about 17 MB and page tables about 2 MB at 1 GB.

Before the first trim, flcomp was 33 MB, because it linked EGL, GBM and GLES. Those libraries pull in libgallium, LLVM
and SPIRV-Tools, which were mapped in every session. flcomp now loads them only when a program asks for a GPU buffer
(`src/flcomp/gl.c`).

## Why the system is small

- **No systemd.** The init is sysvinit with shell scripts (see [14](14-services-init.md)).
- **Compositor on the CPU.** flcomp composites in software, so programs that draw in shared memory need no GPU driver.
- **Lazy GPU path.** The first client that needs a GPU buffer makes flcomp load EGL through `dlopen`.
- **Own toolkit.** The panel, Settings, the apps and the installer use libflui, not GTK or Qt.
- **Read-only system image.** On the live system the squashfs is read-only and mostly sits in the page cache. The
  package database stays in the squashfs unless a change is pending: `flpkg fix-owners --keep` opens it read-only.
- **No Flathub on the live system.** The session does not add the remote, so the appstream data (about 110 MB unpacked)
  is not downloaded. The Store explains this and offers an explicit "Try one small app anyway" (`src/flstore/views.c`).
- **Fewer gettys on the live system.** tty3 to tty6 get no login prompt there.

Tried and not kept: `MALLOC_ARENA_MAX=2` for the session daemons. It made no measurable difference.

## Services that start on demand

| Service | When it runs | Idle cost |
|---|---|---|
| bluetoothd | only while a Bluetooth adapter is present (rc service `bluetooth`, udev rule) | nothing without an adapter |
| CUPS (`cupsd`) and avahi | only when a client connects to `/run/cups/cups.sock`; stopped again after a while without jobs or connections | `flsocketd` only, about 1.5 MB RSS |
| Flatpak apps | when the person starts them | their own size |

A service is disabled by putting `!` in front of its name in `SERVICES` in `/etc/rc.conf`. A disabled service is not
started at boot (`config/etc/rc.d/functions`, `enabled_services`).

## The live system and RAM

The live ISO runs from RAM. The root file system is an overlay whose upper layer is a tmpfs (`/run/live/rw`).
`/tmp`, `/run` and `/dev/shm` are also tmpfs mounts, each limited to half of RAM. Only the part that is written uses
memory.

| Item | 1 GB run | 4 GB run |
|---|---|---|
| Overlay upper layer, before the trim | 22.6 MB | 134.7 MB |
| Overlay upper layer, after the trim | 0.6 MB | not measured |
| Flathub appstream data, before the trim (after login with a network) | not there yet | 111.6 MB |
| flpkg database, copied up on the first write, before the trim | 14.2 MB | 14.2 MB |

Changes made for the live system (`docs/RAM-PROFILE.md`): flcomp loads EGL and GBM only on demand, the package database
stays read-only, the session adds no Flathub remote, and tty3 to tty6 get no login prompt.

A Flatpak app can take 1 to 2 GB on the live system, and such an app is stored in RAM. The Store reports "Not enough
free memory for this app" when there is no room (`src/flstore/flstore.c`).

**Persistence** (`flpersist`, see [12](12-filesystem-layout.md)) keeps `/home` in a file on the USB stick. The root
overlay stays in RAM, so persistence does not lower the memory the running system uses.

## Settings that change memory and CPU

The desktop settings are per person, in `~/.config/freelfs/desktop.conf`. The system settings are root's.

| Setting | Where | Effect |
|---|---|---|
| Services off | `SERVICES` in `/etc/rc.conf`, with a leading `!` | fewer daemons; Bluetooth or printing stops working |
| Animations | `animations=on`, `reduced` or `off`, and `animation_speed=` (0.1 to 4) in `desktop.conf` | `off` and `reduced` cost less CPU; none of them keeps memory |
| Power saving | `power_saver=1`, or the battery flyout | caps the frame rate at 30 per second and dims the backlight to 70 percent |
| Performance mode | `performance=auto`, `on` or `off` | `on` removes the frame cap; `auto` turns it on while a fullscreen window is on top |
| Lid lock | `lock_on_lid` in `desktop.conf` | locks the screen when the lid closes; no memory effect |
| Browser tabs | FreeBWS | a background tab is discarded (its web view is destroyed, its history kept) after a while or when memory runs low, and reloads when selected (`src/freebws/freebws.c`) |
| zram | `/etc/zram.conf`, with `ZRAM=0` to turn it off | see below |

### zram

`/etc/rc.d/zram` makes one compressed swap device in RAM when the system starts (`rc.sysinit` calls it):

- size: half of RAM, at most 8 GiB (`ZRAM_PERCENT=50`, `ZRAM_MAX_MIB=8192`, at least 64 MiB);
- compression: zstd (`ZRAM_ALGO=zstd`), or the kernel's default if zstd is missing;
- priority 100, so it is used before any disk swap;
- while it is on, `vm.swappiness = 100` and `vm.page-cluster = 0` (written to `/run/sysctl.d/30-zram.conf`).

It is on by default. The installer writes `ZRAM=0` to `/etc/zram.conf` when the option is unticked. Its effect has not
been measured on real hardware.

The installer formats swap only on a partition that you chose for swap. No swap file or partition is created by default.

### Commands that show the state

```sh
free -m                                                        # used, buff/cache and available
grep -E '^(MemTotal|MemAvailable|Cached|Shmem):' /proc/meminfo
grep VmRSS /proc/$(pidof flcomp)/status                        # resident memory of the compositor, one process only
```

## How to measure

- **`flreport`** writes `memory.txt` into its report. It holds the used memory, the PSS totals of the processes that
  the person may read, and the size of the overlay and its largest folders on the live system. Send it when a
  machine uses more memory than expected (`src/flreport/README`).
- **`free -m`** gives the overall picture.
- **PSS** (proportional set size) divides shared pages between the processes that use them. It is the right figure for
  adding up processes. `/proc/PID/smaps_rollup` has the `Pss:` line for one process.
- **RSS** (`VmRSS` in `/proc/PID/status`) counts shared pages in full in each process, so the sum of RSS values
  overstates the total. Use it for one process only.
- The project's own measurements use `build/iso-test.py --profile`, and `src/flcomp/tests/pss.sh` compares the compositor's memory.

## Known limits

- **Laptop numbers:** not measured. The real GPU and Wi-Fi drivers add memory that QEMU cannot show
  (`docs/RAM-PROFILE.md`).
- **Reported high use:** a report of about 350 MB used on the live system with 7 GB of RAM is partly explained (the
  Flathub data, and kernel memory that grows with RAM). It is not confirmed on that machine.
- **Trimming candidates, not done:** wireplumber's scripting engine and libraries (about 8 MB of shared pages), flpanel's
  heap, the five dhcpcd processes and udevd.
- **Browser memory with several tabs:** not measured.
- **Installed systems:** all measurements are from the live system. An installed system adds its own services, which
  have not been measured.

## See also

- [14. Services and init](14-services-init.md): the `SERVICES` list and the rc scripts.
- [12. Filesystem layout](12-filesystem-layout.md): persistence and the live file system.
- [17. Hardware and drivers](17-hardware-drivers.md): the power and display settings that change CPU use.
- [19. Command reference](19-admin-reference.md): `flreport` and the other tools.
