# 20. Building FreeLFS from source

> This chapter explains how the source tree becomes the root file system, the package repository, the disk image and the
> live ISO. Everything runs as a normal user, without root, on a Linux host. It is for contributors, for administrators who
> rebuild parts of the system, and for testers who need a test image.

## In this chapter

- [What the build produces](#what-the-build-produces)
- [Host requirements](#host-requirements)
- [Settings in build/config.sh](#settings-in-buildconfigsh)
- [The stages](#the-stages)
- [Building the packages](#building-the-packages)
- [Images and the live ISO](#images-and-the-live-iso)
- [Release and test images](#release-and-test-images)
- [Locks, stamps and pinned sources](#locks-stamps-and-pinned-sources)
- [Rootless builds](#rootless-builds)
- [Heavy packages and Google Colab](#heavy-packages-and-google-colab)
- [Repository signing and publishing](#repository-signing-and-publishing)
- [Translations](#translations)
- [Helper scripts](#helper-scripts)
- [Resuming and troubleshooting](#resuming-and-troubleshooting)

## What the build produces

All outputs go under the work directory, `~/freelfs-work` by default (`FLFS_WORK`).

| Output | Made by | What it is |
|---|---|---|
| `rootfs-x86_64/` | stages 01 to 41 | the target root, a plain directory owned by your user |
| `rootfs-x86_64/.bootstrap/pkg/out/*.flpkg` | `60-packages.sh` | one package file per recipe |
| `rootfs-x86_64/.bootstrap/pkg/root/` | `60-packages.sh` | the system installed from the packages; this is the root the images are made from |
| `freelfs-x86_64.img` | `50-image.sh` | a GPT disk image (EFI system partition and btrfs), 80 GB sparse by default |
| `freelfs-usb.img` | `52-usb.sh` | the same layout for a USB stick, 8 GB by default |
| `freelfs-live.iso` | `53-iso.sh` | the live ISO, a CD image that is also a GPT disk |
| `repo/x86_64/` | `70-repo.sh` | a static, signed package repository |

## Host requirements

`build/00-host-check.sh` prints `OK`, `WARN` or `FAIL` for each check. It exits 1 when a required tool fails. The required
tools follow the LFS host requirements, with these minimum versions:

| Tool | Minimum | Tool | Minimum |
|---|---|---|---|
| Bash | 3.2 | Make | 4.0 |
| Binutils (`ld`) | 2.13.1 | Patch | 2.5.4 |
| Bison (`yacc`) | 2.7 | Perl | 5.8.8 |
| Coreutils (`sort`) | 8.1 | Python 3 | 3.4 |
| Diffutils | 2.8.1 | Sed | 4.1.5 |
| Findutils | 4.2.31 | Tar | 1.22 |
| Gawk | 4.0.1 | Texinfo | 5.0 |
| GCC and G++ | 5.2 | Xz | 5.0.0 |
| Grep | 2.5.1 | Gzip | 1.3.12 |
| M4 | 1.4.10 | | |

The script also requires Linux 5.4 or newer, a working `devpts` (`/dev/pts` mounted and `/dev/ptmx` present), and a
`g++` that can compile and link a test program.

Optional tools give a `WARN` when missing: `qemu-system-x86_64`, `qemu-system-aarch64`, `zstd`, `mkfs.btrfs`, `mkfs.fat`,
`losetup`, `git`, `curl` and `sqlite3`. OVMF (the UEFI firmware for QEMU) is looked for in the usual distribution paths. QEMU tests need QEMU and OVMF.

The scripts also enforce these rules, which the host check does not test:

- Run as your normal user. Every stage refuses to run as root ("do not build as root").
- User namespaces must work. The chroot stages use `unshare --map-root-user` (section "Rootless builds").
- Plan for disk space. The sparse 80 GB image is cheap, but the build tree is large.
- Put `TMPDIR` on a disk with room if `/tmp` is a small tmpfs. The repository's notes recommend `~/freelfs-work/scratch/tmp`.

The host check prints a note when the machine has less than 16 GB of RAM, because large builds need extra swap then.

## Settings in build/config.sh

`build/config.sh` is sourced by every stage and never run by itself. Override any value from the environment, for example
`FLFS_ARCH=x86_64 ./build/50-image.sh`.

| Variable | Default | Meaning |
|---|---|---|
| `FLFS_VERSION` | `0.1-dev` | version string in `/etc/os-release` |
| `FLFS_ROUND` | set in the file | build label written into `/etc/os-release` and shown in Settings > About, the welcome window and the crash screen |
| `FLFS_STAGE` | `pre-alpha` | release stage name, same places |
| `FLFS_ARCH` | `x86_64` | target architecture. The target triple becomes `ARCH-freelfs-linux-gnu`. Only x86_64 is built. |
| `FLFS_WORK` | `~/freelfs-work` | work area on the host |
| `FLFS_CACHE` | `$FLFS_WORK/cache/sources` | downloaded upstream sources |
| `FLFS` | `$FLFS_WORK/rootfs-$FLFS_ARCH` | the target root |
| `FLFS_JOBS` | see below | general job count; sets `MAKEFLAGS`, `NINJAJOBS` and `TESTSUITEFLAGS`. Setting it forces one count for every package. |
| `FLFS_JOBS_HEAVY` | RAM in GB minus 4, at least 1, at most the CPU count | jobs for recipes marked `jobs=heavy` |
| `FLFS_JOBS_LIGHT` | (RAM in MB, plus half the zram size, minus 2048) divided by 400, at least 1, at most the CPU count; at most 6 below 12 GB RAM | jobs for all other packages, the kernel included |
| `FLFS_CHECK` | `core` | package test suites in the base stages: `none`, `core` (glibc, binutils, gmp, mpfr, mpc) or `all` |
| `FLFS_IMAGE_ROOT` | `$FLFS/.bootstrap/pkg/root` | the root that `50-image.sh` turns into an image |
| `FLFS_IMG` | `$FLFS_WORK/freelfs-$FLFS_ARCH.img` | the disk image file |
| `FLFS_IMG_SIZE` | `80G` | image size (sparse file) |
| `SOURCE_DATE_EPOCH` | `1767225600` (2026-01-01) | fixed build time for reproducible output |

The job formulas assume about 1 GB of memory per heavy job and about 400 MB per light job. Check the numbers for your host with
`./build/jobs-test.sh [PACKAGE...]`, which prints the counts without building anything. Set `FLFS_JOBS_HEAVY` or
`FLFS_JOBS_LIGHT` when the host changes. Lower them when a link step runs out of memory.

`config.sh` also sets `LC_ALL=POSIX` and exports `FLFS`, `FLFS_TGT` and `FLFS_ARCH`.

## The stages

`build/all.sh` runs these stages in order: `00-host-check`, `01-prepare`, `02-fetch`, `11-cross-toolchain`, `12-temp-tools`,
`20-chroot-tools`, `30-base-toolchain`, `31-base-system`, `32-base-extra`, `40-system-config`, `41-kernel`, `60-packages`, and
then `50-image`. Run the other stages by hand as needed.

| Stage | Runs in | What it does |
|---|---|---|
| `00-host-check.sh` | host | checks the host (section "Host requirements"). Writes nothing. |
| `01-prepare.sh` | host | creates the directory layout of the target root and the `bin`, `lib` and `sbin` links into `usr`. |
| `02-fetch.sh` | host | downloads every source in `sources.lock` into the cache and checks its SHA256. Refuses a mismatch. |
| `11-cross-toolchain.sh` | host, clean environment | the cross binutils and GCC, then the Linux headers, glibc and libstdc++ in the target root. |
| `12-temp-tools.sh` | host, then the target | the temporary tools, cross-compiled, and binutils and GCC that run on the target. |
| `20-chroot-tools.sh` | chroot | the essential files and directories, then the last temporary tools (gettext, bison, perl, zlib, Python, texinfo, util-linux). Drops the cross toolchain. |
| `30-base-toolchain.sh` | chroot | the final glibc, compression libraries and toolchain, with the test suites set by `FLFS_CHECK`. |
| `31-base-system.sh` | chroot | the rest of the base system. There is no systemd: udev is built from the systemd source on its own, with sysklogd and sysvinit. There is no GRUB: the boot loader is flboot. |
| `32-base-extra.sh` | chroot | btrfs-progs (with lzo, for the root file system) and dhcpcd. |
| `40-system-config.sh` | chroot | strips the base system and installs FreeLFS's own configuration from `config/etc`: inittab, `rc.conf`, the `rc` boot scripts, `fstab` and the profile. |
| `41-kernel.sh` | chroot | builds the `linux` kernel from its source in `sources.lock`, from the architecture's defconfig merged with `config/kernel/freelfs.config`. It checks that every setting of the fragment survived `olddefconfig`, then installs the kernel to `/boot` and the modules to `/usr/lib/modules`. |
| `60-packages.sh` | chroot | builds every recipe into a package and installs the `base` and `desktop` groups into a root. See below. |
| `50-image.sh` | host | makes the disk image from that root. |
| `51-qemu.sh` | host | boots an image or an ISO in QEMU with UEFI firmware. |
| `52-usb.sh` | host | makes the USB-stick image file. It never writes to a device. |
| `53-iso.sh` | chroot, through the host | makes the live ISO. |
| `61-repro-check.sh` | chroot | builds every recipe a second time and compares the packages (section "Building the packages"). |
| `70-repo.sh` | host | turns the packages into a signed, static repository. |

The chroot stages run through `build/chroot.sh`. The host stages run as your user, some of them in a clean environment
(`env -i`, see "Rootless builds").

A typical first run on a host that has the tools:

```sh
./build/00-host-check.sh          # must end with "Host check passed."
./build/all.sh                    # long: hours on the first run
./build/51-qemu.sh                # boot the image in QEMU
```

Every stage is resumable. Section "Locks, stamps and pinned sources" explains how.

## Building the packages

`build/60-packages.sh` is the stage that makes FreeLFS a distribution. Its steps are stamped, so each one runs once:

1. `p.0-flpkg` builds `src/flpkg` from a copy in `$WORK/flpkg-src`. After a change to `src/flpkg`, delete the stamp `p.0-flpkg`.
2. `p.1-setup` makes the bootstrap signing key (`flpkg key generate`) and writes `flpkg.conf` in the build root: the build
   directory, the cache, the job counts and the local repository.
3. `pkg-NAME` runs `flpkg build --nocheck` for each recipe. Recipes in group `desktop`, `live` or `buildtool`, and named
   `deferred` recipes, are installed into the build root at once, so later packages can build against them.
4. `p.9-repo` adds the packages to a local signed repository.
5. `p.9-root` syncs and installs the groups `base` and `desktop`, and the package `nix` (it has no group; it is on demand).
6. `p.9-firstboot` does what the installer will do later, for the development image: shadow files, a UTC time zone, empty
   `subuid` and `subgid` files, and the repository key. The root account is locked unless `FLFS_DEV_ROOT=1` (section "Release and
   test images").

Which recipes are built:

- With no arguments: every directory in `recipes/` except those in group `deferred`.
- With names (`./build/60-packages.sh flui flcomp`): only those, then the repository and root steps. Their stamps are removed
  first, and the names are ordered by `depends` and `makedepends` with `tsort`.
- `FLFS_PKG_ONLY=1` builds the named recipes and stops before the repository, root and firstboot steps.

Two rules to know:

- `60-packages.sh` always passes `--nocheck`. The `check()` function of a recipe does not run in this stage. Run the test
  suites yourself (chapter 25).
- A recipe that changed on disk is not rebuilt by a run with no arguments while its stamp exists. Name it on the command line
  (this removes its stamp), or delete `pkg-NAME` from the stamps folder. A release bump alone does not rebuild a package.

Group sizes in the tree, counted from the recipes: `base` 100 recipes, `desktop` 188, `live` 5 (the live ISO tools),
`buildtool` 7, `lts` 1 (`linux-lts`), `deferred` 2 (`libclc`, `spirv-llvm-translator`), and 3 recipes with no group
(`flpackages`, `nix`, `plouk`). See chapter 21 for what a group means.

The output goes to `$WORK/out/*.flpkg`, the repository to `$WORK/repo` and the installed root to `$WORK/root`. The image is made
from that root:

```sh
FLFS_IMAGE_ROOT=$FLFS/.bootstrap/pkg/root ./build/50-image.sh
```

`build/61-repro-check.sh` builds every recipe a second time into another directory and compares the packages. It lists the
files whose contents differ. The repository does not record a full result for all recipes.

## Images and the live ISO

### The disk image: `50-image.sh`

Makes `FLFS_IMG` (default `~/freelfs-work/freelfs-x86_64.img`), a GPT disk:

- Partition 1: EFI system partition, FAT32, label `ESP`. It holds flboot as `EFI/BOOT/BOOTX64.EFI`, the kernels from `/boot`
  and `flboot/flboot.conf`. It is mounted at `/boot`.
- Partition 2: btrfs, label `freelfs`, with the subvolumes `@` (the default, mounted at `/`), `@home` (mounted at `/home`) and
  `@snapshots`.

The partition and file system IDs are fixed, so the same root always gives the same image, and `flboot.conf` can name the root
by PARTUUID. The image is a development image, not an installed system: the installer makes new IDs.

No root is needed. The tools (`sfdisk`, `mkfs.fat`, `mtools`, `mkfs.btrfs`) run from the FreeLFS root through its own dynamic
loader. The btrfs file system is filled from bind mounts in a throwaway mount namespace, so the files are stored as owned by
root. The stage refuses to run on a host whose `uname -m` differs from `FLFS_ARCH`.

### Booting an image: `51-qemu.sh`

Boots the image the way a PC does: OVMF starts flboot from the ESP, and flboot starts the kernel. KVM is used when `/dev/kvm`
is usable.

```sh
./build/51-qemu.sh                 # graphical window and serial console in this terminal
./build/51-qemu.sh --serial        # serial console only
./build/51-qemu.sh --iso FILE      # boot a live ISO as a CD, with no disk
./build/51-qemu.sh --stick FILE    # boot a USB stick image from an xHCI controller
./build/51-qemu.sh -- QEMU-ARGS    # extra arguments for QEMU
```

The settings are `FLFS_VM_MEM` (default `2G`), `FLFS_VM_CPUS` (default 2), `FLFS_VM_SERIAL` (default `mon:stdio`),
`FLFS_VM_VGA` (default `-vga std`), `FLFS_VM_NIC` and `FLFS_VM_VARS` (the firmware variable file). In serial mode, Ctrl-A X quits.

### The USB-stick image: `52-usb.sh`

The same layout as `50-image.sh`, 8 GB by default, with a user `tester` and an empty password. The keyboard is not preset, so
the first boot asks for it. The script writes only `$FLFS_WORK/freelfs-usb.img` and prints a `dd` command with a placeholder
device for you to run yourself. It never writes to a block device.

### The live ISO: `53-iso.sh`

Makes `$FLFS_WORK/freelfs-live.iso`, rootless:

- `live/root.sfs`: a squashfs of the installed root, compressed with zstd at level 15 (`--level N` changes it), with the user
  `tester`, an empty password and a live `fstab` that mounts no `@home`, `@snapshots` or ESP. A live session never mounts or
  writes the host's disks.
- `EFI/BOOT/BOOTX64.EFI` (flboot), an El Torito UEFI boot image, and a FAT ESP image (flboot, kernel, `initrd.img`,
  `flboot.conf`) that is also GPT partition 2. The same file boots as a CD, can be written to a stick with `dd`, or can be a
  file on a Ventoy stick. `src/flinitrd` finds the ISO again on the stick.
- `--cmdline "OPTIONS"` adds kernel options to the end of the command line.

The ISO needs the `live` packages in the build root:

```sh
./build/gentle.sh ./build/60-packages.sh linux squashfs-tools libburn libisofs libisoburn flinitrd
./build/gentle.sh ./build/53-iso.sh
```

## Release and test images

There are two kinds of ISO, and they must not be mixed up:

- **The release ISO** has the root account locked (the shadow hash is `!`). Nobody logs in as root. A release build refuses a
  root with an empty hash: `check_root_locked` in `build/lib.sh` stops with "a release image must have root locked".
- **The test (twin) ISO** has an empty root password and a serial console. The serial test drivers (chapter 25) need both.
  Build it only with `FLFS_DEV_ROOT=1` and the console option:

```sh
FLFS_DEV_ROOT=1 ./build/60-packages.sh        # or: build/root-lock.sh --dev
./build/50-image.sh                           # (only when the image is needed)
FLFS_DEV_ROOT=1 ./build/53-iso.sh --cmdline "console=ttyS0,115200"
```

`build/root-lock.sh --dev` needs `FLFS_DEV_ROOT=1` as well, and it also keeps the test build repository key in the image. A twin
build leaves the root unlocked in the image root. Run `build/root-lock.sh` (without options) before the next release build, or
the release build stops. The build also writes its ISO to a fixed name (`freelfs-live.iso`), so copy a twin away before the next
build overwrites it.

Test images also say so in `/etc/issue`. A release image has no such line.

## Locks, stamps and pinned sources

The word "lock" means four different things in the tree:

**`sources.lock`: pinned upstream sources.** One line per source: `SHA256  FILE  URL`. It is generated from `sources.list` by
`build/update-lock.sh`, which downloads each URL into the cache, hashes it and writes the lock through a temporary file. The
options `-m` (md5sums) and `-s` (sha256sums) cross-check each hash against upstream lists; a mismatch stops the update. To add a
source, add its URL to `sources.list`, run `./build/update-lock.sh`, and review the diff.

**Recipe checksums.** Each recipe lists one `sha256` per `source`. `flpkg` refuses a recipe whose checksums are not 64 lowercase
hex characters or whose count differs from the `source` count. `SKIP` is not allowed (chapter 21).

**`config/ownership.list`: owners the rootless build cannot set.** The chroot maps only one user ID, so `chown` to another user
fails there. A build step that needs such an owner calls `need_owner PATH UID GID MODE`, which fails unless the line is in the
list. The image step applies the listed owners. Package recipes do not use this file; they use `owner=()` (chapter 21).

**Stamps: resumable steps.** Each finished step writes an empty file to `$FLFS/.bootstrap/stamps`. The next run prints "already
done" and skips the step. Examples are `9.3-etc`, `10.3-kernel`, `p.9-repo`, and one stamp per package, `pkg-NAME`. To run a step
again, delete its stamp. Deleting a stamp does not undo the work: the step runs again on top of what is already there. Each step
writes a log to `$FLFS_WORK/logs/STEP.log`. A failed step prints the last 25 lines and the log path.

**The rootfs lock: one writer at a time.** Two runs that change the same target root at once corrupt it. The build stages do not
take a lock by themselves. The convention in this tree is that every run that changes the root or uses QEMU takes the lock:

```sh
flock ~/freelfs-work/.rootfs.lock ./build/gentle.sh ./build/60-packages.sh flui
```

The test suites and the Colab import script take this lock the same way. Do not wrap `build/colab/import-from-colab.sh` in
`flock` yourself: the script takes the lock itself, so the wrapper would wait for itself.

## Rootless builds

Nothing in the build needs sudo or root.

- Stages `01`, `02`, `11` and `12` run as your user. They re-execute themselves through `clean_env`, in `env -i` with a minimal
  `PATH` and `CONFIG_SITE` set to the target's `config.site`. Host settings cannot leak into the build.
- The chroot stages (`20` to `41`, `60`, `61`) run through `chroot_env`, which calls `build/chroot.sh`. That starts
  `unshare --map-root-user --mount --pid --fork --kill-child`. Inside, your user appears as root. The mounts (`/dev`, `/proc`,
  `/sys`, a tmpfs on `/run`, the project tree and the logs) exist only in that namespace and disappear with it.
- Inside the namespace, `TAR_OPTIONS=--no-same-owner` is set, because tar cannot restore owners it cannot give.
- The limit is the single user ID. Files cannot get other owners, which is what `config/ownership.list` records.

The image and the ISO use the same idea: bind mounts in a throwaway namespace, and the FreeLFS tools (`mkfs.btrfs --rootdir`,
`mkfs.fat`, `mtools`, the squashfs tools) run through their own loader.

Packages are built the same way. `flpkg build` runs each recipe in a clean environment with `PATH=/usr/bin:/usr/sbin`,
`LC_ALL=POSIX`, the job counts, `SOURCE_DATE_EPOCH` and `TAR_OPTIONS` set (chapter 21, section "The build environment").

## Heavy packages and Google Colab

Some packages need more memory to link than the 7 GB host has. LLVM with clang, and the Intel drivers of Mesa, are the main
examples. Recipes that are C++ giants are marked `jobs=heavy`, and the job count for them is set by memory (section "Settings").

Never run two heavy builds at once (`docs/AGENT-RULES.md`).

For these packages the tree has a Colab kit in `build/colab/`. `build/colab/README.md` describes the steps: `make-bundle.sh` packs the build
system and a repository snapshot into a bundle, a notebook runs the build on a Google Colab runtime and saves each result, and
`import-from-colab.sh` takes the downloaded output into the local build system.

`build/60-packages.sh` has `FLFS_PKG_ONLY=1` for this work. It builds the named recipes and stops before the repository, root and
firstboot steps. With no names, it only builds `flpkg` and writes its configuration.

## Repository signing and publishing

`build/70-repo.sh` turns the packages in `$FLFS/.bootstrap/pkg/out` into a static repository in `$FLFS_WORK/repo/x86_64`:

- Every package gets a signature (`NAME.flpkg.sig`, minisign format). The index `index.zst` is rebuilt with the newest version of
  every package and signed too.
- The signing key lives outside the source tree: `~/freelfs-work/repo-key/freelfs.key` (mode 0600 in a 0700 directory). The
  script refuses a key path inside the tree. Only the public key goes into the tree, as `config/flpkg/keys/freelfs-repo.pub`.
  The recipe `flpkg` installs every key in `config/flpkg/keys` to `/etc/flpkg/keys`, so installed systems trust the repository.
- The signed index carries a valid-until date and a serial number. `FLFS_REPO_VALID_DAYS` sets the validity (14 days by default).
  `flpkg` refuses an expired index and an older one than it accepted before. Run `70-repo.sh` again before the date it prints;
  it re-signs even when no package changed.
- Key rotation: `FLFS_REPO_INTRODUCE` names a new key. The script signs a rotation statement with the current key, and clients
  trust both keys until `FLFS_REPO_RETIRE_DAYS` has passed (60 days by default). `docs/SECURITY.md` describes the procedure.

Losing the private key means installed systems refuse the repository until they get a new public key. `build/backup.sh` does
not back up the key, on purpose: store a copy yourself, outside the tree.

`build/70-publish-repo.sh` stages the repository for GitHub Releases. It writes hard links into `$FLFS_WORK/publish/` and prints an
upload plan. It uploads nothing. The repository is one release per architecture (tag `repo-x86_64`), with every package and the
index as assets. The index is uploaded last, so a client never sees an index that points at missing files. The script refuses to
continue if a secret key is in the staging folder. Clients fetch `index.zst` and the packages with `curl`, and check the signatures.

## Translations

The programs of the desktop read their text from catalogs in `/usr/share/locale-fl/LANG/PROGRAM.cat`. The source texts are
marked in the code with `_()`, `N_()` and `fl_trn()` (chapter 22). The catalogs are built from `po/PROGRAM/*.po`:

- `build/i18n-extract.py` updates `po/PROGRAM/template.pot` from the source, and merges new strings into the existing `.po` files.
  `--init LANG` makes the missing `.po` files, and `--check` fails when the templates are out of date.
- `build/i18n-compile.py OUTDIR [PODIR] [--app NAME]` writes the `.cat` files. The recipes of the programs run it inside their
  `package()` step, so each package carries its own catalogs. Example: `recipes/flpanel/recipe` calls it with `--app flpanel`.
- `build/i18n-check.py [LANG] [--full] [--list LANG]` checks the catalogs. It fails on a translation whose printf placeholders do
  not match the English text, a wrong number of plural forms, or a duplicate entry. `--full` also fails when a language is not
  fully translated.

`docs/TRANSLATING.md` describes the procedure for translators.

## Helper scripts

| Script | Purpose |
|---|---|
| `build/gentle.sh COMMAND...` | runs a command with the lowest CPU and disk priority, keeps the host from sleeping while it runs, and sets a memory limit (`FLFS_MEM_HIGH`, default RAM minus 4 GB). It uses `systemd-run` and `systemd-inhibit` on the host, and needs no sudo. |
| `build/chroot.sh [CMD...]` | opens a shell, or runs CMD, inside the target root (section "Rootless builds"). |
| `build/backup.sh save NAME` / `restore NAME` | saves or restores the target root, without sources and scratch space, to `$FLFS_WORK/backups/NAME.tar.zst`. |
| `build/update-lock.sh` | regenerates `sources.lock` (section "Locks, stamps and pinned sources"). |
| `build/jobs-test.sh [PACKAGE...]` | prints the job counts for this host and each recipe, without building. |
| `build/test-report.sh` | lists the package test suites that failed. A failing suite does not stop the build. |
| `build/root-lock.sh [--dev]` | locks the root of the build root, or with `--dev` and `FLFS_DEV_ROOT=1` unlocks it for a test image. |
| `build/cve-check.py` | checks the versions of all recipes against public vulnerability data. `--md FILE` writes a report. |
| `build/cve-kernel.py` | triages the kernel vulnerability candidates against the kernel config. |
| `build/i18n-*.py` | translation tools (section "Translations"). |

The test helpers (`build/m*.sh`, `build/m*-all.sh`, `build/live-run.py` and the others) are described in chapter 25.

## Resuming and troubleshooting

- A failed step stops the stage. Read its log in `$FLFS_WORK/logs/`, fix the cause and run the same stage again. Finished steps
  are skipped (section "Locks, stamps and pinned sources").
- To rebuild one package, run `./build/60-packages.sh NAME`. Its stamp is removed, and the repository and root are rebuilt.
- If the link step runs out of memory, lower `FLFS_JOBS_HEAVY` (or `FLFS_JOBS_LIGHT` for ordinary packages). If the build is slow
  and memory is free, raise them.
- A kernel or package that builds but fails its tests shows up in `build/test-report.sh`, not as a build failure, because
  `FLFS_CHECK` only logs the failures.
- Keep the desktop usable during long builds: `./build/gentle.sh ./build/60-packages.sh`.

## Known limits

- Only x86_64 is built. The aarch64 port has not started, so `FLFS_ARCH=aarch64` is not expected to work.
- The repository does not record how long a full build takes. Plan for hours on the first run. Later runs reuse stamps and the
  source cache. Each stage prints its own duration.
- The reproducibility check (`61-repro-check.sh`) is not recorded as passing for all recipes.
- The header of `41-kernel.sh` still calls the kernel an LTS kernel. The `linux` recipe builds the newest stable 7.x series, and
  the `linux-lts` recipe builds the 6.18 LTS series (chapter 21).

## See also

- [13. Packages and flpkg](13-packages-flpkg.md) for installing and repository use
- [21. Recipes](21-recipes.md) for how a package is described
- [25. Testing](25-testing.md) for the QEMU suites and what they prove
- [10. Architecture](10-architecture.md) for how the parts fit together
- [../AGENT-RULES.md](../AGENT-RULES.md) for the rules that apply to every tool and agent that builds or tests
