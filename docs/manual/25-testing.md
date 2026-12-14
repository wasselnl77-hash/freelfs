# 25. Testing: headless tests, QEMU suites and what they do not prove

> FreeLFS has three test layers: headless `make check` targets in the programs, test suites inside the package build, and QEMU runs
> of the real image or live ISO, driven through the serial console and the screen. This chapter explains each layer, the command
> language of the QEMU driver, the suites in `build/`, and what a QEMU pass does not show. It is for contributors who change code
> and for testers who want to check a build.

## In this chapter

- [The three layers](#the-three-layers)
- [Requirements for QEMU tests](#requirements-for-qemu-tests)
- [Headless tests in the programs](#headless-tests-in-the-programs)
- [Test suites inside the package build](#test-suites-inside-the-package-build)
- [The QEMU drivers](#the-qemu-drivers)
- [The .cmds command language](#the-cmds-command-language)
- [The suites in build/](#the-suites-in-build)
- [Writing a test that can fail](#writing-a-test-that-can-fail)
- [The outsider test](#the-outsider-test)
- [What QEMU cannot prove](#what-qemu-cannot-prove)
- [Rules for test runs](#rules-for-test-runs)

## The three layers

| Layer | What runs | Needs | Proves | Does not prove |
|---|---|---|---|---|
| Headless `make check` in a program | the program alone, with `FLUI_PPM` or `FLCOMP_HEADLESS` and a test client | the program's build dependencies | the program's logic and its first frame | the session, the image, real input |
| Package suites (`check()` of a recipe, `run_check` in the base stages) | the upstream test suites | the build | the package builds and its own tests pass | FreeLFS as a whole |
| QEMU runs of the image or the live ISO | the whole system: boot, login, desktop, apps, sticks, power off | QEMU, OVMF, a built image or ISO | the system boots, and the listed paths work in a virtual machine | real GPUs, real Wi-Fi, real disks, real power buttons |

Test the first layer for every program you change, and the QEMU suite for the paths you change. The package suites run only when
the build asks for them (section "Test suites inside the package build").

## Requirements for QEMU tests

- `qemu-system-x86_64` and OVMF firmware. QEMU tests need both. `build/00-host-check.sh` reports them as optional.
- `/dev/kvm` is used when it is usable. Without it, the tests run much more slowly (chapter 20, "Booting an image").
- A built image (`./build/50-image.sh`) for `boot-test.py` and the older suites.
- A **serial twin** of the live ISO for the suites that use `live-run.py`. A twin is a test build: an empty root password and the
  console on the serial port (chapter 20, "Release and test images"):

  ```sh
  FLFS_DEV_ROOT=1 ./build/53-iso.sh --cmdline "console=ttyS0,115200"
  cp ~/freelfs-work/freelfs-live.iso ~/freelfs-work/scratch/twin.iso
  ```

  The image root must be a test root for this (chapter 20, "Release and test images").

  Copy it away before the next ISO build overwrites it. The normal ISO has no serial login, and its root is locked.
- Sample files for the media tests. `build/m10-samples.py` makes a disk image with a PNG, a PDF, WAV, FLAC, M4A, MP3, MP4 and a zip
  file. `build/mk-mp3.py` writes the MP3 by hand, because the FreeLFS ffmpeg has an MP3 decoder but no encoder. The image is
  attached to the guest as a read-only second disk.
- A scratch directory. The suites write their logs and pictures to `$FLFS_WORK/logs` or to the directory in `OUT` (for example
  `~/freelfs-work/scratch/m37`). A suite that boots the image uses a throwaway copy of it, so the test accounts and wrappers stay
  out of the real image.

## Headless tests in the programs

Each of the 33 Makefiles in `src/` that has a `check` target runs headless: no display, no session. Run them with `make check` in the
program's directory, for example `make -C src/flcomp check`. Examples:

- `flcomp`: `make check` starts the compositor with `FLCOMP_HEADLESS=640x400`, connects test clients, sends fake pointer and key
  events through a FIFO, and checks the pixels of a screenshot (`tests/run.sh`). Further targets cover animation, keys, lock, the
  workspaces, drag and drop, and performance (`check-anim`, `check-keys`, `check-lock`, `check-ws`, `check-dnd`, `check-perf`).
  `check-x` needs Xwayland.
- `flpkg`: `make check` runs `tests/test-core`, `test-build.sh`, `test-txn.sh`, `test-repo.sh`, `test-trust.sh` and `test-hook.sh`.
  The transaction test stops flpkg at each stage of an install.
- `flinstall`: `make check` builds `flinstall-helper` and runs `tests/image-test.sh` on sparse files: hostname, keyboard, auto-login,
  zram settings, the install log and the refusals.
- `flpackages`: `make check` runs `tests/seat.sh` after building `flpkg-seat`.
- `flpanel`: `make check` runs `tests/power.sh`, `tests/notify.sh` and `tests/pager.sh`. The icon lookup test is a separate target:
  `make -C src/flpanel icons-test` builds `tests/icons_test.c` against the root's sysroot and runs it on a fake icon tree.
- `libflui` (the toolkit, chapter 22) has no check of its own in most places. Its `check` target runs `test-scroll`, a test of the
  scrolling code.

The screenshots that these tests write are PPM files. Look at them as well. The rules in `docs/AGENT-RULES.md` ask for screenshots of
each app, and a test that passes on a blank window has not shown much.

## Test suites inside the package build

Two mechanisms run upstream test suites while the packages are made:

- A recipe's `check()` runs when `flpkg build` runs without `--nocheck`. The package stage (`60-packages.sh`) always passes
  `--nocheck`, so these suites do not run there (chapter 21).
- The base stages (`30-base-toolchain.sh`, `31-base-system.sh`, `32-base-extra.sh` and others) call `run_check LEVEL CMD` from
  `build/lib.sh`. The level comes from `FLFS_CHECK` (chapter 20): `none` skips them, `core` runs the critical ones (glibc, binutils, gmp,
  mpfr, mpc), and `all` runs every one. A failing suite is logged and does not stop the build, because some tests cannot pass in a
  single-user namespace. Run `./build/test-report.sh` to list the failures from the logs.

## The QEMU drivers

| Script | Purpose |
|---|---|
| `build/live-run.py [--iso FILE \| --disk FILE \| --stick FILE] [--mem 1G] CMDFILE [-- QEMU-ARGS]` | the main driver. It boots the live ISO, a disk or a stick, logs in as root on the serial console, runs a `.cmds` file, and prints a verdict. Used by most suites. |
| `build/iso-test.py --iso FILE` or `--disk FILE` | boots the ISO (or a disk with the ISO as a file), answers the first-boot keyboard question, checks that `rc.sysinit` printed no `[FAIL]`, logs in as `tester` on the screen and takes screendumps. |
| `build/boot-test.py` | boots the image headless, runs checks on the serial console and powers off. |
| `build/vm-run.py CMDFILE [QEMU-ARGS]` | the older driver for the image. It runs the commands of a file on the serial console. |
| `build/51-qemu.sh` | starts QEMU for the image or an ISO (chapter 20). The drivers call it. |

QEMU's monitor and QMP sockets are unix sockets in a temporary directory. The console transcript goes to
`$FLFS_WORK/logs/live-run.log`. The driver exits 1 when any check fails and 0 when the run reached its end and every check passed.

`live-run.py` options: `--stick` boots a USB stick image from an xHCI controller, `--bootkeys` sends keys to the boot menu, `--keep`
leaves QEMU running at the end, and `--rootpw` types a root password at the serial login for an installed system.

## The .cmds command language

A `.cmds` file has one command per line. A `#` line is a comment. A line that starts with `@` is a driver command. Any other line is a
shell command typed on the serial console as root, and the driver waits for the prompt after it.

| Command | Meaning |
|---|---|
| `@wait SECONDS` | sleep |
| `@keys A B C` | QEMU key names, one after the other (for example `ret`, `ctrl-alt-t`, `meta_l`) |
| `@key NAME [HOLD_MS]` | one QEMU key, optionally held down for a time |
| `@keydown NAME` / `@keyup NAME` | hold or release one key (QEMU qcode names, for example `shift`, `ctrl`) |
| `@type TEXT` | types letters, digits and punctuation. The keys are mapped for the German (QWERTZ) layout, which is the live session's default. |
| `@realtype [early\|late\|held] TEXT` | like `@type`, but with separate key-down and key-up events through QMP, so that Shift is released early, late or held |
| `@mon TEXT` | any QEMU monitor command, for example `screendump` or `device_add` |
| `@monwait SECS TEXT :: EXPECT` | runs the monitor command every 2 seconds for up to SECS seconds. Fails unless the reply contains EXPECT. |
| `@mouse X Y` | absolute pointer position, in pixels of a 1280 x 800 screen (needs `-device usb-tablet`) |
| `@click [left\|right\|middle]` | a click at the pointer |
| `@dclick` | two clicks 60 ms apart on one connection, a double click (flui counts a double click within 400 ms) |
| `@drag X1 Y1 X2 Y2 [SHOT]` | press, move, and release. The screendump, if given, is taken while the button is still down. |
| `@wheel up\|down [N]` | the mouse wheel, N notches |
| `@desktop [welcome]` | waits for the login screen, presses Enter (the live account `tester` has no password), and waits for the panel. The welcome window is closed again unless `welcome` is given. |
| `@greeter` | waits for the login screen (`flgreet-ui`). Presses nothing. Fails if it never comes up. |
| `@shot FILE` | a screendump. **Fails** when the file is missing, not a PPM, empty, or one colour. |
| `@shotdiff BASE NEW MIN [X1 Y1 X2 Y2]` | fails unless at least MIN pixels differ between two screendumps (a window appeared) |
| `@shotsame BASE NEW MAX [X1 Y1 X2 Y2]` | fails when more than MAX pixels differ (leftovers, stale frames) |
| `@shotpix FILE RRGGBB MIN` | fails unless at least MIN pixels have exactly that colour |
| `@shotcolors FILE MIN` | fails unless the picture has at least MIN different colours |
| `@ok TEXT :: CMD` | runs CMD in the guest as root. The step **fails** unless CMD exits 0. TEXT is the name of the check in the log. |
| `@waitok SECS TEXT :: CMD` | like `@ok`, tried once a second for up to SECS seconds |
| `@put LOCAL REMOTE` | copies a file into the guest through the serial console (base64 and gzip), mode 755 |
| `@poweroffwait SECS` | waits up to SECS for QEMU to exit. Fails if QEMU is still running, if the power-off took more than 20 seconds, or if the console did not print `Powering off`. |

How a verdict is checked: `@ok` sends the command as `( CMD ) >/tmp/ok.out 2>&1; echo OK$?T$((6*7))`. The driver accepts only the
output `OK0T42`. The `T42` is computed by the shell, so the echo of the typed command cannot contain the token and match by accident.

A short example, `build/m18/panel-shutdown.cmds`, condensed:

```text
@desktop
@ok the panel runs as tester :: pgrep -u tester -x flpanel
@key meta_l
@wait 2
@mouse 448 731
@click
@wait 2
@shot @OUT@/ps-1-dialog.ppm
@key ret
@poweroffwait 40
```

The file logs in, checks that the panel runs, opens the start menu with Super, clicks Shut down by its coordinates, takes a picture
of the confirmation window, confirms with Enter, and waits up to 40 seconds for the machine to power off. `@OUT@` is replaced with the
suite's output directory before the run.

Fixed coordinates depend on the screen and on the windows. Where a suite can, it takes a screendump and checks the picture instead.

## The suites in build/

Each suite is a shell script `build/mN-*.sh` or `build/mN-all.sh`. Its `.cmds` and helper files are in `build/mN/` or next to the
script. The newer suites are the ones to read first.

| Suite | Tests |
|---|---|
| `m9-features.sh` | notifications, the lock screen, Settings > Date and time with the world map, `fl-sntp`, setuid helpers |
| `m10-features.sh` | workspaces and the overview, Snappel, General Manager, the media apps, Software Store, flsnap on the btrfs root |
| `m16-features.sh` | the live twin: a USB disk plugged in and mounted, clipboard history, window menu, a persistent `/home` over a reboot, flauth password checks |
| `m17-features.sh` | two displays, night light, the Display, Bluetooth, Printers and Wallpaper pages |
| `m18-honest.sh` | the login screen's Shut down, a service that hangs (the 15-second watchdog must still power off), Files opening a PNG and an MP4 |
| `m19-features.sh` | ejecting a stick in Files, the apps that open after it, icons in the start menu |
| `m20-features.sh` | Ventoy-style stick eject, replug, FreeBWS watchdog, rubber-band selection on the desktop, Wi-Fi modules, the `nomodeset` twin |
| `m21-all.sh` | runs the m21 suites in a row, one table: booting from a virtual Ventoy stick, flboot in OVMF, FreeBWS sign-in flows |
| `m22-all.sh`, `m23-all.sh`, `m24b-all.sh`, `m24c-all.sh` | groups of tests that run on top of the older suites. `m23-all.sh` holds the security tests (`m23-static.sh` reads a release ISO without booting it). `m24b-all.sh` tests the Nix backend of flpkg. |
| `m25-all.sh` | the clipboard, paths and terminal, the Software Store with Flathub and Nix (real network), Firefox from Flathub |
| `m26-all.sh` | the terminal, the Claude Code and opencode installers, the welcome window |
| `m27-all.sh` | drag and drop, taskbar previews, dev mode, Snappel |
| `m28-all.sh` | several ISOs on one stick: the system booted must be the twin under test, identified by its build id |
| `m29-all.sh`, `m30-all.sh` | copy buttons, full-screen programs in the terminal, home folders, General Manager; the look of the apps |
| `m31-all.sh` | start menu right-click, desktop shortcuts, drag from the start menu |
| `m34-all.sh` | sleep and wake (S3 emulation, with `system_wakeup`), lock before sleep, the lid, the power button, idle and battery sleep |
| `m35-all.sh` | VM graphics drivers, Safe graphics, a failed start leaves a report |
| `m36-all.sh` | terminal drag-scroll, the blinking caret, the charger notice, tilde in redirections |
| `m37-all.sh` | the installer (section below) |
| `m38-all.sh` | the translation system and German (section below) |

### The pattern: m37 and m38

The newest suites share one layout. Read `build/m37-all.sh` and `build/m38-all.sh` as examples.

1. **Host part.** Tests that need no VM: unit tests of the helpers, programs built from the tree and run with `FLUI_PPM` or a made-up
   `/sys` tree, rendered pictures checked by eye and by tests. `m38` checks the translation templates and the German catalog
   (`build/i18n-extract.py --check`, `build/i18n-check.py de --full`), and runs the toolkit's translation test.
2. **VM part.** Command files (`.run` files, written by `mkcmds.py` into the output directory) that run in QEMU as the live user,
   through the real desktop: the installer is clicked through to a blank virtual disk, or the translated Settings page is opened with
   the mouse. Each VM run takes the root lock (`flock ~/freelfs-work/.rootfs.lock`) and runs one VM at a time.
3. **Picture part.** `pix.py` reads the screendumps and checks colours, regions and differences.
4. **Negative control.** `NEG=OLD.iso` runs the same VM commands on the previous twin ISO. The VM part and the picture part must FAIL
   there, with a count of failures that is high enough to prove the checks can see the difference. The result is a row of its own.

Every suite prints a table with one row per step: `PASS`, `FAIL` or `NOT RUN`. A step that cannot run (for example because no twin
was given) is `NOT RUN`, never `PASS`. Options that most suites accept:

- `OUT=DIR` chooses the output directory, and the table is `DIR/table.txt`.
- `STEPS="host vm"` runs only the named steps.
- `NEG=OLD.iso` adds the negative control.

For `m37`, the steps are `host`, `hw` (a 6 GB disk, the amber and red hardware rows), `install` (the whole installer on a blank 16 GiB
disk: French keyboard through the search, time zone on the map, hostname, auto-login and zram), `installed` (the installed disk booted
alone and checked), `fail` (an install made to fail on purpose, with the report saved to the stick), and `pix`. Its control is the
previous twin: the hardware check must not appear there.

For `m38`, the steps are `host`, `vm` (Settings switched to Deutsch with the mouse, then the desktop in German) and `pix`. The host
part also plants three errors in a copy of the catalogs and requires the checker to report them.

### Running a suite

```sh
flock ~/freelfs-work/.rootfs.lock build/m38-all.sh ~/freelfs-work/scratch/twin.iso
```

The VM steps take the root lock themselves, so do not wrap a whole suite in `flock` as well. The host steps need no lock.

## Writing a test that can fail

A test that passes whatever happens proves nothing. Write new tests with these rules:

1. **Use the real UI.** Click the button where it is, and press the keys a person presses. Do not start a program from a shell and
   call the test done. Do not set `WAYLAND_DISPLAY` by hand. `m18/panel-shutdown.cmds` copies the session environment from the
   panel's process, so that programs get what they get in a real session.
2. **Do not power off from a shell.** `poweroff` typed as root bypasses the panel, `flpower` and the login screen. Use the UI, and
   check the result with `@poweroffwait`.
3. **Make the verdict a computed token.** The console echoes every command, so a marker written in the command always matches. Use
   `@ok` and `@waitok`, which accept only the computed value.
4. **Check the picture.** A screendump that exists is not a window. Use `@shot` (fails on blank frames), `@shotcolors` (fails on flat
   frames), or check a region's colours with `@shotpix`.
5. **Make a missing thing fail.** A wait for a process must fail when the process never appears. `@greeter`, `@desktop` and `@waitok`
   do this. A `pkill` that finds nothing is not a success.
6. **Give every wait a limit, and make the limit a failure.** `@poweroffwait` does not kill QEMU when it times out. It fails the run.
7. **Keep a deliberately wrong check.** Before you trust a new check, change its expected value and see it fail. A check that has never
   failed has not been tested. The negative controls of the newest suites do this on purpose.
8. **Do not write to the host.** Test runs use a scratch directory and `XDG_*` variables that point into it (section "Rules for test runs").

## The outsider test

The suites check what their author thought of. Before a round of work is called done, someone should test the system the way an
outsider would, end to end, and write down what they found. The steps:

1. **Install** to a virtual disk with the installer, the way a new user does (`m37`'s `install` step does this in a script).
2. **Reboot** the installed disk alone and log in (`m37`'s `installed` step). Check the hostname, the keyboard and the time zone.
3. **Install a Flatpak app** from the Software Store (`m25-all.sh`, the `store` and `firefox` steps). This needs a real network,
   so the suite is NOT RUN on an offline host.
4. **Use the text console**: log in on the serial console, run a few commands, and check the output with `@ok`.
5. **Check the security defaults** of a release ISO: root locked, no serial port in `/etc/securetty`, the setuid list as documented.
   `build/m23-static.sh ISO` reads the files of the ISO without booting it (it needs `7z`).

The repository's own process asks for this test after each round. An outside tester once found bugs that the suites had missed, which
is why it is a separate step and not part of a suite.

## What QEMU cannot prove

QEMU passing is not proof on real hardware. The repository is explicit about this, and so should every contributor:

- QEMU has no real GPU drivers. The guest's graphics come from `-vga std`, `virtio-gpu` or `virtio-vga-gl`, not from the amdgpu, i915 or
  xe driver of the real machine.
- There is no real Wi-Fi chip, no Bluetooth adapter, no battery, no lid switch, no real backlight and no real power button.
- Suspend uses S3 emulation (`m34` starts the guest with `PIIX4_PM.disable_s3=0` and wakes it through the monitor). A real machine's
  resume is not proven by this.
- Secure Boot is not tested by these suites.
- Touchpads, USB ports and disks of real machines behave differently from the virtual ones.
- A suite that passes on one VM says nothing about another machine with other firmware.

The real-hardware checklist, and the status of each machine, is in `docs/HARDWARE.md`. Record the hardware (model, GPU, Wi-Fi), the
kernel version (`uname -r`), the hash of the image and the logs. `src/flreport` collects a report of the machine for a bug report.

## Rules for test runs

From `docs/AGENT-RULES.md`. They apply to any tool or person who runs tests on a project machine:

- Never use sudo, and never enter a password. Everything is rootless.
- Point `XDG_CONFIG_HOME`, `XDG_DATA_HOME` and `HOME` at a scratch directory for a test. Never write to your real `~/.config`,
  `~/.local` or dotfiles.
- Never write to a block device, and never touch `/run/media`. The USB images are files. `build/52-usb.sh` prints the `dd` command, and
  you run it yourself.
- Do not kill processes you did not start.
- Take `~/freelfs-work/.rootfs.lock` for every run that changes the root or starts QEMU (section "Locks, stamps and pinned sources" in
  chapter 20). Run one VM at a time. Give QEMU a memory limit (`ulimit -v`, `--mem`) and check the free memory first.
- Long runs go through `build/gentle.sh`. On a 7 GB host, never more than four compile jobs of your own.
- Never wait with `while pgrep -f PATTERN`. The loop matches its own command line and never ends. Wait on a process ID
  (`while kill -0 $PID 2>/dev/null; do sleep 5; done`), use `pgrep -x NAME`, or run the job in the background.
- Do not read or search credential files. Tests need no credentials.

## Known limits

- The suites need a serial twin ISO, a built image and a stick or disk in several places. A suite without its input prints `NOT RUN`.
- Suites that use the network (the Flathub and Nix steps) are `NOT RUN` on an offline host.
- The older suites use fixed mouse coordinates. A change of screen size or window placement can break them.
- Some suites ran on an earlier layout of the desktop. Check the coordinates and the pictures of a suite when you change the UI it
  tests.

## See also

- [20. Building from source](20-building-from-source.md) for the build, the images and the twin ISO
- [21. Recipes](21-recipes.md) for the `check()` function of a package
- [22. The flui toolkit](22-flui-toolkit.md) for the toolkit's PPM screenshots
- [26. Contributing](26-contributing.md) for how a change is reviewed
- [../HARDWARE.md](../HARDWARE.md) for the status of each real machine
