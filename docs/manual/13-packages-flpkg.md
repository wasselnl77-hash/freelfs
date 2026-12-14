# 13. Packages with flpkg

> This chapter covers the package manager `flpkg`: its commands and options, the sources front end that adds Flathub,
> Nix and containers, recipes and building, the signed repository, transactions, btrfs snapshots, the update notice and
> the Software Store. It is for administrators and for people who build packages.

## In this chapter
- [The program and its files](#the-program-and-its-files)
- [Commands](#commands)
- [Sources: FreeLFS, Flathub, Nix and containers](#sources-freelfs-flathub-nix-and-containers)
- [Recipes and building](#recipes-and-building)
- [Groups](#groups)
- [Repositories and signatures](#repositories-and-signatures)
- [Transactions](#transactions)
- [Snapshots before a change](#snapshots-before-a-change)
- [Update notice](#update-notice)
- [The Software Store](#the-software-store)
- [Known limits](#known-limits)

## The program and its files

`flpkg` is written in C (`src/flpkg`). It uses SQLite for its database, zstd for packages and OpenSSL's libcrypto for
signatures. Its recipe (`recipes/flpkg/recipe`) is in group `base`. It builds packages from recipes, installs and removes
them as atomic transactions, resolves dependencies and keeps the database.

| Path | What it is |
|---|---|
| `/usr/bin/flpkg` | the program |
| `/usr/bin/flpkg-seat` | the setuid helper the desktop uses for changes (see [15](15-users-security.md)) |
| `/usr/lib/flpkg/sources.sh` | the sources front end that `flpkg` runs for people (see below) |
| `/usr/lib/flpkg/recipe.sh` | reads recipes for `flpkg`; not run by hand |
| `/usr/lib/flpkg/triggers` | the post-transaction triggers |
| `/etc/flpkg.conf` | settings (see [Repositories and signatures](#repositories-and-signatures)) |
| `/etc/flpkg/keys/` | trusted signing keys (`*.pub`) |
| `/var/lib/flpkg/db.sqlite` | the database of installed packages and the transaction history |
| `/var/lib/flpkg/journal` | the plan of a transaction in progress |
| `/var/cache/flpkg/` | downloaded packages and indexes |
| `/usr/libexec/flpkg/pre-transaction.d/` | hooks run before each transaction; `10-flsnap` takes the snapshot |

`flpkg` changes the system only as root. Reads (`list`, `info`, `files`, `owns`, `check-updates`) need no root.

## Commands

`flpkg help` prints the summary. The full list, from `src/flpkg/main.c`:

| Command | Alias | What it does |
|---|---|---|
| `install PKG...` | `-S`, `-U` for files | install packages and their dependencies, or `FILE.flpkg` files |
| `remove PKG...` | `-R` | remove packages |
| `upgrade` | `-Su` | upgrade all packages that have a newer version in the repositories |
| `sync` | `-Sy` | refresh the repository indexes (a root command: it writes the cache) |
| `search TEXT...` | `-Ss` | search the repositories |
| `check-updates [--offline] [--count]` | none | list the upgrades as tab-separated lines; needs no root |
| `list` | `-Q` | list installed packages |
| `info PKG` or `info -f FILE` | `-Qi` | show a package; `info --repo PKG` (alias `-Si`) shows a repository package |
| `files PKG` or `files -f FILE` | `-Ql` | list the files of a package |
| `owns PATH...` | `-Qo` | name the package that owns a file |
| `verify [PKG]` | `-Qk` | check installed files against the database |
| `build [DIR]` | none | build the recipe in DIR into a package (see [Recipes and building](#recipes-and-building)) |
| `build --local NAME` | none | build `recipes/NAME` of `~/src/freelfs` from your own sources (developer mode, see below) |
| `repo add REPO FILE...` | none | add packages to a repository directory and sign its index |
| `key generate PATH` | none | create a signing key pair `PATH.key` and `PATH.pub` |
| `key introduce --key OLD.key --new NEW.pub DIR` | none | write a key rotation statement |
| `key list` | none | the trusted keys and their retirement dates |
| `fix-owners [--keep]` | none | apply ownership that a rootless build could not set; `--keep` leaves the database alone (used on the live system at boot) |
| `snapshots` | none | list the btrfs snapshots (runs `flsnap list`) |
| `history` | none | list past transactions |
| `version` | none | print the version |

Global options come before the command: `--root DIR` (work on another root, for example a chroot), `--config FILE`
(another `flpkg.conf`), and `-v` or `--verbose`.

The pacman-style aliases map to the commands above: `-S` and `-U` to `install`, `-Sy` to `sync`, `-Su` to `upgrade`,
`-Syu` to `upgrade --sync`, `-Ss` to `search`, `-Si` to `info --repo`, `-R` to `remove`, `-Rs` to `remove --recursive`,
`-Rc` to `remove --cascade`, `-Q` to `list`, `-Qi` to `info`, `-Ql` to `files`, `-Qo` to `owns` and `-Qk` to `verify`.

### Options

| Command | Options |
|---|---|
| `install` | `--nodeps`, `--yes` (`-y`), `--asdeps` (mark as a dependency), `--needed` (skip packages that are already at this version), `--overwrite GLOB`, `--unsigned` (accept a `.flpkg` file without a valid signature) |
| `remove` | `--cascade` (also remove what depends on the target), `--recursive` (also remove dependencies nothing else needs), `--nodeps`, `--yes` (`-y`) |
| `upgrade` | `--sync` (refresh the indexes first), `--yes` (`-y`), `--nodeps` |
| `check-updates` | `--offline` (use the last synced indexes), `--count` (print only the number). Exit 0 means checked, 1 an error (no network, bad signature), 2 bad usage |
| `list` | `--explicit` (only what you asked for), `--deps` (only dependencies) |
| `fix-owners` | `--keep` |
| `repo add` | `--key FILE`, `--remove-old`, `--valid-days N`, `--serial N` |
| `build` | `-o DIR` (where to write the package), `-s DIR` (look for sources here first; repeatable), `--nocheck` (skip `check()`), `--keep` (keep the work directory) |

`upgrade` shows the plan and asks for confirmation unless `--yes` is given. `install` checks the signature of a `.flpkg`
file you name on the command line, unless `--unsigned` is given.

## Sources: FreeLFS, Flathub, Nix and containers

When a person types `install`, `remove`, `upgrade`, `search` or `list`, `flpkg` runs `/usr/lib/flpkg/sources.sh` first.
The script offers one command for several sources. The native `flpkg` stays the engine for the FreeLFS repository.

| Source | Name for `--from=` | What it is |
|---|---|---|
| FreeLFS repository | `freelfs` | the native `flpkg` database and repository |
| Flathub | `flatpak` | Flatpak apps, installed per user with `flatpak --user` (no root) |
| Nix | `nix` | nixpkgs, when the `nix` package is installed and its service runs |
| Ubuntu | `apt` | an Ubuntu 24.04 container |
| Arch Linux | `pacman` | an Arch container |
| Fedora | `dnf` | a Fedora 45 container |

The order is FreeLFS, Flathub, Nix, Ubuntu, Arch, Fedora. Without `--from=`, `flpkg` searches all sources that exist
and asks you to choose when more than one has the name. `--from=SOURCE` limits the command to one source.

```sh
flpkg search text editor
flpkg install fledit
flpkg install --from=flatpak org.mozilla.firefox
flpkg install --from=apt htop
flpkg remove --from=flatpak org.mozilla.firefox
flpkg upgrade
```

The rules that decide which code runs (`src/flpkg/main.c`):

- A person without root gets the front end for every command in the list above.
- Root with `-y`, `--nodeps`, `--unsigned` or a `.flpkg` file gets the native program directly. The desktop's helper
  and the build scripts use this path.
- `--explicit`, `--deps` and `--repo` always get the native program.
- `search` and `list` print the plain FreeLFS output when the output goes to a pipe. Tools such as the Store read that
  output. `--all` shows every source.
- `FLPKG_NO_SOURCES=1` turns the front end off.

The front end records which source installed which package in `$XDG_STATE_HOME/flpkg/sources.list` (by default
`~/.local/state/flpkg/sources.list`). FreeLFS packages need no entry: they are in the flpkg database.

### Flathub

The first Flathub install adds the remote for the person: `flatpak remote-add --user --if-not-exists flathub`. The desktop
session also adds it at the first login with a network connection (`flathub_setup` in `src/flcomp/session`). It is not added
on the live system, whose disk is memory.

### Nix

Nix is the client; `nix-daemon` does the work. The `nix` rc service starts it on demand when a client connects to its
socket, and it stops after 60 seconds without one (see [14](14-services-init.md)). The front end searches nixpkgs through the
flake registry and installs with `nix profile install nixpkgs#ATTR`. On the live system `/nix` is in memory, so the first
install shows the size that Nix predicts and asks first.

### Containers (apt, pacman, dnf)

These sources need the package `distrobox` and its `podman` dependency (rootless, no daemon). The first use of a source
creates a container from the image named in `sources.sh` (`docker.io/library/ubuntu:24.04`, `archlinux:latest` or
`fedora:45`), after asking and showing the download and disk size. The front end installs the package inside the container
and exports it to the start menu and `~/.local/bin`. `flpkg remove` removes it again, and `flpkg upgrade` updates the
containers as well. Nothing runs in the background.

On the live system the container lives in memory and is lost at shutdown. Give the live system at least 2 GB of RAM for a
container. If a container step fails, see [09 troubleshooting](09-troubleshooting.md).

### Developer mode: fldev

`fldev` (`src/flpkg/fldev`) is a shell script for working on the FreeLFS tree from an installed system:

- `fldev setup` installs `git` and the toolchain packages that are missing, through `flpkg`. It clones the repository to
  `~/src/freelfs` (a shallow clone; `FLDEV_SHALLOW=0` clones the full history).
- `fldev build NAME` builds `recipes/NAME` of that tree. The recipes copy `../../src/NAME`, so the package is made from your
  sources, into `~/src/freelfs/out`. `flpkg build --local NAME` does the same.
- `fldev install NAME` installs the package it made. As root, `flpkg` first takes a btrfs snapshot (see
  [Snapshots before a change](#snapshots-before-a-change)). As a person it runs the same step through `su`. A package file
  is never installed through `flpkg-seat`, which accepts repository names only.

Example:

```sh
cd ~/src/freelfs
fldev build snappel
fldev install snappel
```

## Recipes and building

A recipe is `recipes/NAME/recipe`, a bash file of variables and functions. Patches and other files sit next to it. The tree
has 304 recipe folders. The start of `recipes/flpkg/recipe`:

```sh
pkgname=flpkg
version=0.1
release=17
summary="The FreeLFS package manager"
license=(MIT)
arch=(x86_64)
groups=(base)
depends=(glibc sqlite zstd openssl bash tar)
source=()
sha256=()

build() {
	cp -r "$startdir/../../src/flpkg" "$srcdir/flpkg"
	cd "$srcdir/flpkg"
	make clean
	make
}
```

The fields that `src/flpkg/recipe.sh` reads:

| Field | Meaning |
|---|---|
| `pkgname` | the package name; an array, so one recipe can make several packages |
| `version`, `release` | the version and the build number |
| `summary`, `url`, `license`, `arch`, `groups` | description and metadata; `groups` is one of the groups below |
| `depends`, `makedepends`, `checkdepends` | run time, build time and test-time dependencies |
| `provides`, `conflicts`, `replaces` | package relations |
| `source`, `sha256` | source files and their checksums, one checksum per source |
| `sysusers`, `sysgroups` | accounts and groups the package creates; they are added and never removed |
| `owner` | `"PATH UID GID MODE"` for ownership and mode, used for setuid helpers |
| `options` | `!strip`, `!purge_la`, `!purge_infodir`, `!pathcheck` switch build steps off |
| `build_style` | `autotools`, `meson`, `cmake` or `python`: standard functions for the build when the recipe leaves them out |

The functions are `prepare()`, `build()`, `check()` (skipped with `--nocheck`) and `package()`, or `package_NAME()` for each
name of a split recipe. Version limits in `depends` take the forms `name`, `name>=1.2`, `name<=1.2`, `name=1.2-3`, `name>1`
and `name<2`.

```sh
flpkg build recipes/flpkg
flpkg build -o ~/repo recipes/flpkg
```

A package is a zstd-compressed tar archive with its metadata and a file list, named `NAME-VERSION-RELEASE-ARCH.flpkg`.
The build is reproducible: `SOURCE_DATE_EPOCH`, sorted entries, and fixed owners and times. `build/61-repro-check.sh` builds
again and compares the results byte for byte.

The build scripts that drive `flpkg` run in the build tree, not on an installed system:

| Script | What it does |
|---|---|
| `build/60-packages.sh` | builds every recipe except those in group `deferred` into the target root's repository |
| `build/61-repro-check.sh` | builds again and compares |
| `build/70-repo.sh` | makes the signed repository directory and the signing key |
| `build/70-publish-repo.sh` | stages the repository for a release upload and prints the steps |
| `build/gentle.sh` | runs a command at low CPU and I/O priority |

## Groups

Each recipe names one group in `groups=(...)`. Counted from `recipes/*/recipe` today:

| Group | Recipes | Meaning |
|---|---|---|
| `base` | 100 | the base system: the toolchain libraries, `flpkg`, `flboot`, `flsnap`, the boot scripts, `dhcpcd`, `btrfs-progs` and more |
| `desktop` | 188 | the desktop and its apps, Mesa, PipeWire, BlueZ, CUPS, iwd, Flatpak, the browser and the Store |
| `live` | 5 | tools for the live ISO: `flinitrd`, squashfs and the ISO writing tools |
| `lts` | 1 | `linux-lts`, built but not installed by default (`flpkg install linux-lts`) |
| `deferred` | 2 | `libclc` and `spirv-llvm-translator`, skipped by `build/60-packages.sh` until a larger build machine is used |

`flpkg install base` installs the whole `base` group. The `llvm` recipe is in group `desktop` and builds the core libraries;
clang is built separately (see [17](17-hardware-drivers.md)).

## Repositories and signatures

`/etc/flpkg.conf` is written by the `flpkg` recipe:

```text
repo freelfs https://github.com/wasselnl77-hash/freelfs/releases/download/repo-x86_64
keys = /etc/flpkg/keys          # trusted *.pub signing keys
signatures = required           # required, optional or never
backup_config = no              # yes: keep a changed /etc file as FILE.flpkg-save
snapshots = 1                   # 0: no btrfs snapshot before a transaction
```

- The `repo` line is written only when `config/flpkg/repo-url` exists at build time. The released images use the
  FreeLFS repository above, which is hosted as release assets on GitHub. The URL is the place the packages are read from.
- Repositories are searched in the order given. A repository is a directory, a `file://` path or an `http(s)://` URL. It holds
  the packages, their signatures, and `index.zst` with `index.zst.sig`.
- The index is signed with Ed25519 in the minisign format. The signed comment carries `serial:N` and `valid-until:TIME`.
  `flpkg sync` and `check-updates` refuse an expired index. They also refuse an index with a lower serial than the last one
  accepted (kept in `/var/lib/flpkg/index-serial.REPO`), which stops an old index from being replayed. An index with the same
  serial is accepted again.
- The default validity is 14 days (`FLFS_REPO_VALID_DAYS` in `build/70-repo.sh`). The index must be signed again before it
  expires. Run `build/70-repo.sh` on the machine that holds the key, then publish the result.
- Keys rotate with `flpkg key introduce`. The statement `rotate.pub` and its signature are published with the index. Clients
  trust both keys from their next sync, and only the new key after the retirement date. `flpkg key list` shows the trusted
  keys and their retirement dates. `docs/SECURITY.md`, section 1, describes key custody and the rotation steps.
- A `.flpkg` file given on the command line is checked against its signature unless `--unsigned` is given.

## Transactions

`install`, `upgrade` and `remove` are each one transaction (`src/flpkg/txn.c`):

1. **Resolve.** Each dependency must be installed in the same transaction or be in a repository.
2. **Check.** Dependencies and file conflicts with other packages and with untracked files are checked. A failed check stops
   the transaction before anything changes.
3. **Snapshot.** The pre-transaction hooks run (see [Snapshots before a change](#snapshots-before-a-change)).
4. **Plan and stage.** Each new file is written under a hidden temporary name, and each replaced or removed file gets a hidden
   backup name. The plan goes to `/var/lib/flpkg/journal` and is synced before anything changes. The new files are checked
   against the manifest (size and sha256).
5. **Commit.** Replaced files are renamed to their backup names, and the new files are renamed into place.
6. **Record.** The database is updated in one SQLite transaction. That is the point of no return.
7. **Clean up.** Backups and the journal are removed, and the triggers run.

Any failure before step 6 undoes the change. After a crash or power loss, the next `flpkg` command finishes or rolls back from
the journal.

Users and groups declared in `sysusers` and `sysgroups` are added to the account files before the files are committed. They
are never removed. Config files under `/etc` are replaced by the new version. With `backup_config = yes`, a file the user
changed is first saved as `FILE.flpkg-save`.

Triggers run once per transaction, and only when a matching path changed. Each runs only if its command exists (`/usr/lib/flpkg/triggers`):

| Changed paths | Command |
|---|---|
| `usr/lib/*.so*`, `etc/ld.so.conf*` | `ldconfig` |
| `usr/lib/modules/*` | `depmod` for each installed kernel |
| `usr/lib/udev/hwdb.d/*`, `etc/udev/hwdb.d/*` | `udev-hwdb update` |
| `usr/share/info/*` | rebuild the info `dir` file |
| `usr/share/fonts/*` | `fc-cache -s` |
| `usr/share/icons/*` | `gtk-update-icon-cache` for each icon theme |
| `usr/share/mime/*` | `update-mime-database` |
| `usr/share/glib-2.0/schemas/*` | `glib-compile-schemas` |
| `usr/share/applications/*` | `update-desktop-database` |
| `usr/lib/flboot/*` | `flboot-install --update`, so the boot loader on the ESP follows the package (see [11](11-boot-process.md)) |

## Snapshots before a change

- Before a transaction commits, `flpkg` runs every executable in `/usr/libexec/flpkg/pre-transaction.d/` in name order. The
  hook `10-flsnap` runs `flsnap create --auto --reason "flpkg: SUMMARY" --packages FILE`, unless `snapshots = 0`. A failing
  hook only prints a warning, and the transaction goes on.
- `flsnap` keeps the newest 8 snapshots (`keep = 8` in `/etc/flsnap.conf`, range 1 to 99). It updates the boot menu's list
  after each change. The snapshot the system runs from is never removed.
- `flsnap rollback [N]` makes snapshot N the current state. The state that is left becomes a snapshot too. Rollback, delete,
  `rm` and `prune` ask for the password (see [15](15-users-security.md)).
- Snapshots are read-only subvolumes in `/.snapshots`. The paths, the boot menu entry and the going-back steps are in
  [12](12-filesystem-layout.md) and [11](11-boot-process.md).

A snapshot holds the root file system only. The kernel and its modules in `/lib/modules` are not in it, and the kernel is on
the EFI partition. A snapshot booted with a newer kernel can lack that kernel's modules. If that happens, choose the matching
older kernel entry in the boot menu. This case is not tested.

Commands: `flpkg snapshots` lists them, and `flsnap list`, `show N`, `status`, `create`, `delete N`, `prune` and `rollback`
are described in [19](19-admin-reference.md).

## Update notice

`flupdate-notify` (`src/flupdate`) is a small shell program that the desktop session starts. It never installs or syncs
anything.

- It checks five minutes after login (`FLUPDATE_FIRST`, default 300 s), then every 24 hours (`FLUPDATE_INTERVAL`, default
  86400 s). If a check fails, it retries after an hour (`FLUPDATE_RETRY`, default 3600 s).
- A check runs `flpkg check-updates` for the FreeLFS repository and `flatpak remote-ls --updates --user` for Flathub. It runs as
  the person and refuses to run as root.
- If either source has updates, it posts one notification, "N updates available". The next check replaces it. Clicking the
  notification or its "Open Store" button runs `flstore --updates`.
- `flupdate-notify --once` checks now and exits.

To apply updates by hand, as root:

```sh
flpkg sync
flpkg check-updates
flpkg upgrade --sync
```

`flpkg sync` is a root command: it writes the cache. `check-updates` needs no root, and `--offline` uses the indexes of the
last sync.

## The Software Store

`flstore` (`src/flstore`) is the Software Store. It replaces the Packages app (`src/flpackages`), which is hidden from the
menu and stays only because `flpkg-seat` is built from it. The Store has one window with three tabs:

- **Explore**: featured apps, recently updated apps, eight categories, search, and FreeLFS packages. The source filter lets you
  show All, FreeLFS, Flathub or Nix results.
- **Installed**: the installed apps and packages from both sources.
- **Updates**: the updates from both sources. Its **Update all** button updates everything listed.

How it reaches each source:

- **Flathub** through `flatpak --user`: install, update, remove, open, and **Remove unused runtimes**. The catalog is Flathub's
  appstream data, which the Store downloads and caches.
- **FreeLFS packages** through the flpkg database. Reads run as the person: `flpkg list` and `flpkg search ""`. Changes go
  through `flpkg-seat install` and `flpkg-seat remove`, after the password. `flpkg-seat` takes repository names only.
  **Check now** also runs `flpkg sync`. If that fails because it needs root, the Store reads the index again.
- Icons for FreeLFS packages: before a package is installed, the Store reads `icon-NAME.png` from the repository's
  URL. After the install, it reads the icon from the hicolor icon theme.

On the live system the Store does not download the Flathub catalog. Its Explore page offers **Install FreeLFS** (the
installer) and, as a second choice, **Try one small app anyway**, which loads the catalog. The page shows the free memory first,
because the catalog takes about 100 MB.

Portals: Flatpak apps reach the desktop through `xdg-desktop-portal`, and the FreeLFS backend `flportal` answers the file picker,
notification, screenshot, settings and app chooser requests. Flatpak apps are not yet tested end to end with the file picker
and the document portal.

## Known limits

- The repository is hosted on GitHub Releases. The index must be signed again before its 14-day validity ends. Nothing signs
  it automatically.
- `flpkg sync` is a root command, so the Store's **Check now** cannot refresh the index as a person.
- Flatpak apps have not been tested end to end on a real machine (file picker, document portal).
- The Store's install and update paths are tested in QEMU. They are not yet verified on a real laptop.
- A snapshot does not hold the kernel. See [Snapshots before a change](#snapshots-before-a-change).
- Containers need memory on the live system and downloads on the first use. Their behaviour depends on the network.

## See also
- [11. Boot process](11-boot-process.md): the boot menu and snapshot entries.
- [12. Filesystem layout](12-filesystem-layout.md): the subvolumes and `/.snapshots`.
- [14. Services and init](14-services-init.md): the `nix` and `cups` services and how to start them.
- [15. Users, login and security](15-users-security.md): the password prompt for `flpkg-seat` and `flsnap`.
- [docs/flpkg.md](../flpkg.md) and [docs/SECURITY.md](../SECURITY.md): design notes for the package format and the trust model.
