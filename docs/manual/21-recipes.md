# 21. Recipes: how packages are described and built

> A recipe is a bash file that says where a package's source comes from, how to build it and what goes into the package.
> This chapter lists every field and function that `flpkg` reads, and shows two real recipes. It is for contributors who add or
> change a package, and for administrators who want to know why a package looks the way it does.

## In this chapter

- [Where recipes live and what flpkg does with one](#where-recipes-live-and-what-flpkg-does-with-one)
- [The fields](#the-fields)
- [Functions](#functions)
- [The build environment](#the-build-environment)
- [Build styles](#build-styles)
- [Options](#options)
- [Owners, system users and groups](#owners-system-users-and-groups)
- [Dependencies, provides, conflicts and replaces](#dependencies-provides-conflicts-and-replaces)
- [Groups](#groups)
- [Versions and releases](#versions-and-releases)
- [Example 1: a plain library, zlib](#example-1-a-plain-library-zlib)
- [Example 2: a program from this tree, flview](#example-2-a-program-from-this-tree-flview)
- [Writing a new package](#writing-a-new-package)
- [Checks that flpkg makes](#checks-that-flpkg-makes)

## Where recipes live and what flpkg does with one

Each package has a directory `recipes/NAME/` with a file `recipe` and any local files it needs, such as patches. A plain file
name in `source=()` refers to a file in that directory. A name with a `/` is refused. The tree has about 300 recipes.

`flpkg build` runs one recipe (`src/flpkg/build.c`):

```sh
flpkg build [-o DIR] [-s DIR] [--nocheck] [--keep] RECIPE_DIR
```

- `-o DIR` (`--outdir`) is where the package file goes. `-s DIR` (`--sources`) is a directory to look for source files first; it
  can be repeated. `--nocheck` skips `check()`. `--keep` keeps the work directory.
- `flpkg build --local NAME` builds `recipes/NAME` with the sources of a checkout in `~/src/freelfs` (the developer mode; see `fldev`).

The steps, in order:

1. Runs `src/flpkg/recipe.sh dump RECIPE`. It sources the recipe in a clean shell and prints its variables and functions. The
   build itself has not started.
2. Checks the fields (`validate()`). Section "Checks that flpkg makes" lists them.
3. Finds each source: first in the `-s` directories and in the cache (`/var/cache/flpkg/sources` by default). A missing URL is
   downloaded with `curl -fL --retry 3` into a `.part` file that is renamed into place only when complete. The SHA256 must match.
   `NAME::URL` in `source=()` saves the download under the name `NAME`. A `file://` URL is used in place.
4. Unpacks the archives (`.tar`, with `.gz`, `.xz`, `.bz2`, `.zst`, `.lz` or their short forms) into `$srcdir`. Other files are
   copied there.
5. Runs `prepare()`, `build()` and `check()` in order (`check()` is skipped with `--nocheck`).
6. For each package name, runs `package()` or `package_NAME()` into `$pkgdir`, then cleans the package root (section "Options").
7. Refuses an empty package and the forbidden paths, unless `!pathcheck` is set. The forbidden paths are `bin`, `lib`, `sbin`,
   `usr/local`, `var/run`, `var/lock`, `run`, `tmp`, `dev`, `proc`, `sys`, `home`, `root`, `mnt`, `media` and `lost+found`.
8. Writes `NAME-VERSION-RELEASE-ARCH.flpkg` to the output directory and prints its SHA256.

## The fields

`src/flpkg/recipe.sh` lists the fields that `flpkg` reads. A scalar holds one value. An array is a bash array.

| Field | Kind | Meaning |
|---|---|---|
| `pkgname` | array | the package name or names. Several names make a split recipe. |
| `pkgbase` | scalar | the base name of a split recipe. Default: the first `pkgname`. |
| `version` | scalar | upstream version. No `-`, `:`, `/` or spaces. |
| `release` | scalar | the package revision, a whole number (section "Versions and releases"). |
| `summary` | scalar | one line, shown in the package manager. Required. |
| `url` | scalar | project home page. Information only. |
| `license` | array | licence names, for example `(MIT)` or `(GPL-2.0-only)`. |
| `arch` | array | `(x86_64)` for compiled packages, `(any)` for architecture-independent ones. 35 recipes use `any`. |
| `groups` | array | the groups the package belongs to (section "Groups"). Empty `()` is allowed. |
| `source` | array | URLs, or plain file names of files in the recipe directory (patches). `()` when the source is this tree. |
| `sha256` | array | one lowercase SHA256 per `source`, in the same order. `SKIP` is not allowed. |
| `worksrc` | scalar | the directory the archive unpacks to, when it is not `$pkgbase-$version`. |
| `jobs` | scalar | `heavy` or `light` (the default). Chooses the job count (chapter 20, "Settings"). |
| `depends` | array | run-time dependencies. Version constraints are allowed. |
| `makedepends` | array | needed only to build. Used for build order. |
| `checkdepends` | array | read into the recipe, but `flpkg build` does not use it. |
| `provides` | array | names this package also satisfies, for example `bash` provides `sh`. |
| `conflicts` | array | stored with the package and shown by `flpkg info`. |
| `replaces` | array | stored with the package. |
| `sysusers` | array | system users to add (section "Owners, system users and groups"). |
| `sysgroups` | array | system groups to add. |
| `owner` | array | owner and mode of files in the package. |
| `options` | array | build options (section "Options"). |
| `build_style` | scalar | `autotools`, `meson`, `cmake` or `python` (section "Build styles"). |
| `configure_args` | array | extra options for the configure, meson or cmake step. |
| `pyname` | scalar | for `build_style=python`: the Python module to install, when it is not `pkgbase`. |

Recipes may define their own variables. `recipes/mupdf/recipe` keeps its make options in `_opts`, and `recipes/freebws/recipe` has
`dssl=`, the version of the style library it bundles. `flpkg` gives no meaning to those.

## Functions

| Function | When it runs | Typical content |
|---|---|---|
| `prepare()` | first, optional | patches, `sed` edits, copying files |
| `build()` | after `prepare` | configure and compile |
| `check()` | after `build`, unless `--nocheck` | the test suite |
| `package()` | once per package | `make DESTDIR="$pkgdir" install`, and removal of unwanted files |
| `package_NAME()` | for a split recipe, once per name | the same, for one package of the split |

A recipe must have a `package()` function, or a `package_NAME()` for each name. A split package function may override `summary`,
`depends`, `provides`, `conflicts`, `replaces`, `groups`, `owner` and `sysusers` for its own package. The recipe is read again
after it runs.

## The build environment

Each function runs with `set -e -o pipefail`, in a clean environment. These variables are set:

- `srcdir`: where the sources are unpacked. Functions start in `$srcdir/$worksrc`, or in `$srcdir` when that does not exist.
- `pkgdir`: the package root to install into. Set in `package()` only.
- `startdir`: the recipe's own directory. Use it to reach files of the tree, as `flview` does.
- `pkgname`: the package name inside `package_NAME()`.
- `CARCH` (`x86_64`), `HOME` (the work directory), `TERM`, `LC_ALL=POSIX`, and `PATH=/usr/bin:/usr/sbin`.
- `MAKEFLAGS`, `NINJAJOBS` and `TESTSUITEFLAGS`, from the job count of the recipe.
- `SOURCE_DATE_EPOCH`, so that archives are reproducible (chapter 20, "Settings").
- `TAR_OPTIONS=--no-same-owner`, so that the rootless build does not try to restore owners.
- `CFLAGS`, `CXXFLAGS` and `LDFLAGS`, from the `cflags`, `cxxflags` and `ldflags` keys of `/etc/flpkg.conf`. They are empty by default,
  so upstream defaults apply.

`srcdir`, `pkgdir`, `startdir`, `worksrc` and `pkgname` are not exported. A program that a recipe runs does not see them, so a
configure script cannot take `$srcdir` for its own.

## Build styles

A `build_style` supplies the functions a recipe leaves out:

- `autotools`: `./configure --prefix=/usr` with `configure_args`, then `make`. `check()` is `make check`. `package()` is
  `make DESTDIR="$pkgdir" install`.
- `meson`: `meson setup build --prefix=/usr --buildtype=release`, then `ninja -C build`. `check()` is `ninja -C build test`.
- `cmake`: `cmake -S . -B build -G Ninja` with the install prefix `/usr` and a Release build, then `ninja -C build`.
- `python`: `pip3 wheel` in the source tree, then `pip3 install --root="$pkgdir" --no-deps --no-index` from `dist/`, for the module
  `${pyname:-$pkgbase}`.

In the tree, 108 recipes use `autotools`, 49 use `meson`, 16 use `cmake` and 10 use `python`. The others write their own functions.
A recipe that writes `build()` or `package()` itself keeps its own version, and the style fills in only what is missing.

## Options

`options` is a list. An entry with `!` in front turns a default off.

| Option | Default | Effect of `!option` |
|---|---|---|
| `strip` | on | keep the debug symbols |
| `purge_la` | on | keep libtool `.la` files |
| `purge_infodir` | on | keep `/usr/share/info/dir` |
| `pathcheck` | on | allow the forbidden paths (only the base file system may own `/bin` and the like; `base-files` uses this) |

After `package()`, flpkg cleans the package root. Static archives and ELF relocatable objects are stripped with
`--strip-debug`. Other ELF files are stripped with `--strip-unneeded`. Libtool `.la` files are removed, and so is
`/usr/share/info/dir`. Ten recipes use `options=(!strip)`, for example `linux`, `linux-firmware`, `microcode` and `flboot`.

## Owners, system users and groups

Four fields change files and accounts on the installed system:

- `owner=("PATH UID GID MODE")` sets the owner and mode of a file in the package. flpkg reads it with
  `sscanf("%4095s %u %u %o")`. Without it, files are owned by `0:0`. Examples: `owner=("/usr/bin/flauth 0 98 4750")` in
  `recipes/flauth/recipe` (a setuid helper of group `seat`), and `/var/spool/cups` with mode `0710` in the `cups` recipe.
- `sysusers=("NAME UID GID HOME SHELL 'COMMENT'")` adds a system user to `/etc/passwd`, `/etc/group`, `/etc/gshadow` and `/etc/shadow`
  when those files exist. Example from `recipes/avahi/recipe`: `"avahi 84 84 /run/avahi-daemon /usr/bin/false 'Avahi mDNS daemon'"`.
- `sysgroups=("NAME GID")` adds a system group. Example: `"avahi 84"`.
- The owners are recorded in the package when it is made. If a file cannot get its owner when it is installed (the rootless image
  and the live system cannot set arbitrary owners), flpkg records it as pending. `flpkg fix-owners` applies it later. On the live
  system the form `fix-owners --keep` is used, so that the database is left alone.

The group `seat` (GID 98) is created by `base-files`. Setuid helpers that need it take it through `owner=`.

## Dependencies, provides, conflicts and replaces

- `depends`, `makedepends` and `checkdepends` take names with an optional constraint: `name`, `name>=1.2`, `name<=1.2`, `name=1.2-3`,
  `name>1`, `name<2`. The solver (`src/flpkg/solve.c`) uses them when it installs packages.
- `provides` lets one name satisfy another. The solver accepts a package that provides the name a dependency asks for.
- `conflicts` and `replaces` are stored with the package and shown by `flpkg info`. The code this chapter was checked against does
  not use them when it installs. Do not rely on them for safety.
- Build order: `build/60-packages.sh` sorts the recipes it builds with `tsort`, using `depends` and `makedepends`, but only among the
  names it was given. A build dependency must be built before the recipe that needs it, in the same run or an earlier one.
- Packages in groups `desktop`, `live` and `buildtool`, and named `deferred` packages, are installed into the build root as soon as
  they are built (`--nodeps`), so that later packages can compile against them (chapter 20, "Building the packages").

## Groups

The `groups` field decides which set of packages a recipe belongs to.

| Group | Recipes | Meaning |
|---|---|---|
| `base` | 100 | the base system. Installed with `flpkg install base` and in every image. |
| `desktop` | 188 | the desktop and its apps. Installed in every image. |
| `live` | 5 | tools for the live ISO (`flinitrd`, `libburn`, `libisofs`, `libisoburn`, `squashfs-tools`). Built and installed into the build root, not into the image. |
| `buildtool` | 7 | libraries and tools that other packages are built with, for example `boost` and `go`. Installed into the build root when built. |
| `lts` | 1 | `linux-lts`, the long-term-support kernel. Not in the default image. |
| `deferred` | 2 | `libclc` and `spirv-llvm-translator`. Skipped by `build/60-packages.sh` unless named on its command line. |

Three recipes have no group: `flpackages`, `nix` and `plouk`. Nothing installs them by default. The root step of the build installs
`nix`, and `flpackages` ships the setuid helper `flpkg-seat` that the Software Store uses. A recipe may list more than one group, for example
`groups=(base desktop)`.

Counts are from the recipe files at the time of writing. The exact group of every recipe is in its own `recipe` file.

## Versions and releases

- `version` is the upstream version. It must not contain `-`. An upstream name that does not fit the pattern goes into `worksrc`.
  Example: `btrfs-progs` unpacks to `btrfs-progs-v$version`.
- `release` is the package revision, a whole number. Raise it when the recipe or the package changes but the upstream version does not.
  Installed systems then see a newer package.
- The file name is `version-release-arch`, for example `zlib-1.3.2-1-x86_64.flpkg`.
- Versions are compared segment by segment (`src/flpkg/version.c`), after an optional `epoch:`.
- A new upstream version changes `version`, `source` and `sha256`. If the source is also in `sources.list`, run
  `./build/update-lock.sh` (chapter 20).
- The package stage does not rebuild a package because its `release` changed. Name the recipe on the command line
  (`./build/60-packages.sh NAME`), which removes its stamp and rebuilds it (chapter 20, "Building the packages").

## Example 1: a plain library, zlib

This is the recipe `recipes/zlib/recipe`:

```sh
pkgname=zlib
version=1.3.2
release=1
summary="Compression library implementing the deflate method"
url=https://zlib.net/
license=(Zlib)
arch=(x86_64)
groups=(base)
depends=(glibc)
source=(https://zlib.net/fossils/zlib-$version.tar.gz)
sha256=(bb329a0a2cd0274d05519d61c667c062e06990d72e125ee2dfa8de64f0119d16)

build() {
	./configure --prefix=/usr
	make
}

check() {
	make check
}

package() {
	make DESTDIR="$pkgdir" install
	rm -f "$pkgdir/usr/lib/libz.a"
}
```

- `groups=(base)`: the package is part of the base system and is in every image.
- `source=(URL)` and `sha256=(...)`: the archive is downloaded once and checked on every build.
- `build()`, `check()` and `package()` are written out. The recipe does not use `build_style`. `build_style=autotools` would supply
  the same three functions. Keep them written out when the project needs something else.
- `check()` runs only when `flpkg build` is called without `--nocheck`. The package stage always passes `--nocheck`.
- The static library is removed in `package()`. flpkg cleans the rest.

## Example 2: a program from this tree, flview

Programs written in this repository are built from `src/NAME`, not from a download. The recipe copies the tree, builds it there
and installs it. This is `recipes/flview/recipe`:

```sh
pkgname=flview
version=0.1
release=11
summary="FreeLFS image viewer: folder browsing, zoom, rotate, trash, wallpaper"
license=(MIT)
arch=(x86_64)
groups=(desktop)
depends=(glibc flui wayland libpng libjpeg-turbo libwebp)
makedepends=(flui libpng libjpeg-turbo libwebp)
source=()
sha256=()

build() {
	cp -r "$startdir/../../src/flview" "$srcdir/flview"
	cd "$srcdir/flview"
	make clean
	make
}

package() {
	cd "$srcdir/flview"
	make DESTDIR="$pkgdir" install
}
```

Points to notice:

- `source=()` and `sha256=()` are empty because there is nothing to download. The arrays must still be present.
- `$startdir/../../src/flview` is the program's directory in the tree, two levels above the recipe directory.
- `makedepends` names what the build needs. `depends` names what the program needs to run. `flui`, the toolkit, appears in both.
- The program's own Makefile does the installing. Its `install` target puts the binary, the `.desktop` file and the README under
  `$DESTDIR`. Chapter 24 describes this Makefile pattern.
- The recipe has no `check()`. The program's Makefile has a `check` target, which you run by hand (chapter 25).

Translations work the same way. A recipe that ships translated strings runs `build/i18n-compile.py` inside `package()`, with the
tree's `po/` folder, so that the catalogs land in `/usr/share/locale-fl`. `recipes/flpanel/recipe` does this with `--app flpanel`.

A split recipe, for contrast: `recipes/gcc/recipe` has `pkgname=(gcc gcc-libs)` and `pkgbase=gcc`, and two functions,
`package_gcc()` and `package_gcc-libs()`, each with its own `depends`, `summary` or `groups` when needed.

## Writing a new package

1. **Choose a name.** It must pass `valid_name()` in `build.c`: letters, digits and `+-._@`, not starting with `-` or `.`. Use
   the upstream name in lower case, or a `fl` name for a FreeLFS program.
2. **Find the source.** Take an HTTPS URL, preferably the project's own release archive. Download it once and compute the hash
   with `sha256sum FILE`. Use an upstream checksum list when one exists.
3. **Copy a similar recipe** into `recipes/NAME/` and change the fields. Find one with the same build system, for example
   `grep -l "build_style=meson" recipes/*/recipe`.
4. **Fill the fields** (section "The fields"). Set `groups`: it decides whether the image gets the package. Use `base` only for what
   the base system needs. Leave `groups` empty to build a package that no image takes.
5. **List the dependencies.** `makedepends` for build tools and libraries, `depends` for what the program needs when it runs. A
   missing dependency usually shows as a failed build in the clean environment.
6. **Write functions** only where the build style does not do the job.
7. **Add a new URL to the lock.** Add it to `sources.list` and run `./build/update-lock.sh`. The recipe checksum and the lock must agree.
8. **Build the package alone**, the same way the image build does:

   ```sh
   flpkg build --nocheck --sources ~/freelfs-work/cache/sources -o ~/freelfs-work/out recipes/NAME
   ```

9. **Add it to the image** with `./build/60-packages.sh NAME` (chapter 20). That rebuilds the package in the build root, the
   repository and the root. Check the result with `flpkg --root ROOT list`.
10. **Bump `release`** when you change a recipe that already exists, and say why in the commit message.

Checklist: a valid name, a `summary`, one `sha256` per source, `arch` set, `groups` decided, dependencies listed, `package()`
installs into `$pkgdir` and nothing into the forbidden paths, and every setuid or setgid file has an `owner=` line.

## Checks that flpkg makes

- A wrong checksum stops the build, and both sums are printed.
- A `package()` that installs nothing stops the build: `package NAME is empty`.
- A forbidden path stops the build, unless `!pathcheck` is set.
- A missing `package()` (or `package_NAME()`) stops the build during validation.
- A `jobs` value other than `heavy` or `light` is refused.
- A `source` without a `sha256` (or the other way round) is refused, and so is a checksum that is not 64 lowercase hex digits.
- A recipe for another architecture is refused, unless `arch` contains `any`.
- A download is renamed into place only when it is complete.

The test suite of `flpkg` itself runs with `make check` in `src/flpkg`. It covers the build, transactions, the repository and
trust (chapter 25).

## Known limits

- `conflicts` and `replaces` are recorded but not enforced by the installer (section "Dependencies, provides, conflicts and replaces").
- `checkdepends` is read but not used by `flpkg build`. Test dependencies must be installed by hand.

## See also

- [13. Packages and flpkg](13-packages-flpkg.md) for installing and managing packages
- [20. Building from source](20-building-from-source.md) for the build stages and the package stage
- [22. The flui toolkit](22-flui-toolkit.md) for the libraries the desktop programs use
- [24. Writing an app](24-writing-an-app.md) for the Makefile pattern of a program in the tree
- [25. Testing](25-testing.md) for the tests of packages and programs
