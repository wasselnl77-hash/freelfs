# Colab heavy-build kit (round C1: Intel 3D graphics)

Builds the packages the 7 GB laptop cannot link on a Google Colab G4 runtime (RTX PRO 6000, 48 CPUs,
about 176 GB RAM), then brings them back:

* **llvm** release 2 (now with clang), **spirv-llvm-translator**, **libclc**, **mesa** release 5 with the
  Intel drivers iris, crocus, anv and hasvk.

G4 time is the scarce thing (about 5 hours a month, about 10 compute units per hour, 50 units), so
everything is prepared and tested on the laptop and on the free CPU runtime first.

All times below are **estimates**, except where it says "measured". The first real run is the measurement.

## Files

| File | Where it runs | What it does |
| --- | --- | --- |
| `make-bundle.sh` | laptop | packs the M2 build system + a repo snapshot into `~/freelfs-work/colab/freelfs-builder-DATE.tar.zst` (+ `.sha256`), refuses if a key would go in |
| `FreeLFS-heavy-build.ipynb` | Colab | the notebook you run cell by cell |
| `colab-chroot.sh` | Colab (root) | capability check, mounts, `chroot` (same as `build/chroot.sh` but real root); proot fallback |
| `colab-build.sh` | Colab (root) | builds recipes one by one, copies each result to Drive at once, resumes after a disconnect |
| `chroot-restore.sh` | inside the chroot | installs a package restored from Drive and stamps it |
| `configure-check.sh` | inside the chroot | configure-only run of a recipe (no compiling), optional check |
| `import-from-colab.sh` | laptop | takes the downloaded `out-DATE` folder into the build system |

Changes elsewhere: `build/60-packages.sh` got `FLFS_PKG_ONLY=1` (build the named recipes and stop
before the repo, root and firstboot steps; with no names it only builds flpkg), and its installs into
the build system now include group `deferred` recipes when they are named (spirv-llvm-translator and
libclc stay out of images and out of a plain full run, but mesa needs them installed while it builds).
`build/chroot.sh` passes `FLFS_PKG_ONLY` through. The recipes: llvm r2 (clang), spirv-llvm-translator r2,
libclc r2, mesa r5.

## Step by step

### 1. Make the bundle (laptop, once; about 30 to 45 minutes)

```
./build/gentle.sh ./build/colab/make-bundle.sh
```

Needs the build lock free (it waits up to 15 minutes), `zstd`, `sqlite3`. Result:
`~/freelfs-work/colab/freelfs-builder-DATE.tar.zst` and `.sha256`, printed with size and sha256.
It contains the build system without its package output, the sources of just these recipes, and a snapshot
of `recipes/ build/ config/ src/flpkg`. The release signing key (`~/freelfs-work/repo-key`) is never
included; the script checks the finished archive and deletes it if a key-like file or a copy of a release
key file is inside. Make a new bundle whenever a recipe or a build script changes.

### 2. Upload to Google Drive (once; about 10 to 30 minutes, depends on your upload speed)

Create the folder `freelfs-colab` in My Drive (top level) and upload the `.tar.zst` and the `.sha256` file
into it. Also upload `FreeLFS-heavy-build.ipynb` (or open it from GitHub/the file in Colab: File >
Upload notebook). Drive needs the bundle size free (about 1 to 1.5 GB).

### 3. CPU smoke test (free, about 20 to 30 minutes)

Open the notebook in Colab, **Runtime > Change runtime type > CPU**, then run cells 1 to 7 one at a time.
Cell 5 (capability check) is the important one: it says whether Colab allows `mount` and `chroot`.
Cell 7 builds `spirv-headers` end to end and checks the Drive copy and the resume logic. Optional: remove the
`#` in cell 6 to configure-check the llvm recipe (1 to 3 minutes).
Do not go on to the G4 if cell 5 says FAILED, or if cell 7 fails; read "Risks" below.

### 4. G4 build (about 1.5 to 2.5 hours of G4 time, about 15 to 25 compute units)

1. Runtime > Change runtime type > **G4 GPU**. (New machine, empty disk.)
2. Run cells 1 to 6 again (cell 4 copies and unpacks the bundle: about 10 minutes; this is G4 time).
   Skip cell 7.
3. Cell 8 starts the real build in the background, cell 9 watches it (run it repeatedly; it does not
   stop the build). Each package is copied to `MyDrive/freelfs-colab/out-DATE/` the moment it is done.
4. Cell 10 lists what is on Drive. **Cell 11 disconnects.** Do this at once.

Rough G4 times (48 jobs, estimates):

| Step | Estimate |
| --- | --- |
| copy + unpack the bundle, setup (unpack measured on the laptop: 8 s; Colab's disk will be slower) | 5 to 12 min |
| llvm with clang (compile 25 to 45 min, links 10 to 20 min, install + package 5 to 10 min) | 40 to 75 min |
| spirv-llvm-translator (measured on the laptop with 2 jobs: 2 min 49 s) | 1 to 4 min |
| libclc | 3 to 10 min |
| mesa with 4 Intel drivers | 15 to 35 min |
| **Total** | **about 65 to 135 min** (about 11 to 23 units) |

If the runtime disconnects: reconnect (G4 again), cells 1 to 6, then cell 8 again. Packages already on Drive are
restored (not rebuilt); only the one that was running starts over.

If one package fails: the log is on Drive (`pkg-NAME.log`, `run-NAME.out`). The earlier packages are safe on
Drive. Fix the recipe on the laptop, make a new bundle (step 1), upload it, and run only what is left
(change `RECIPES` in cell 1, for example to `mesa`, and clear nothing: restored packages come from Drive).
For a quick fix you can also edit the recipe inside the running Colab (`/content/freelfs/repo/recipes/NAME/recipe`)
and run cell 8 again, then copy the same edit back to the laptop.

### 5. Download and import (laptop)

Download the folder `freelfs-colab/out-DATE` from Drive (right click > Download; Drive zips it) and unzip it.

```
./build/colab/import-from-colab.sh ~/Downloads/out-DATE            # --dry-run first if you like
```

It checks `SHA256SUMS`, asks flpkg to read every package, copies them into the chroot's
`/.bootstrap/pkg/out`, installs them in dependency order, writes the stamps, and prints the next commands:

```
flock ~/freelfs-work/.rootfs.lock ./build/gentle.sh ./build/60-packages.sh   # repo + image root (the p.9 steps)
flock ~/freelfs-work/.rootfs.lock ./build/gentle.sh ./build/50-image.sh
flock ~/freelfs-work/.rootfs.lock ./build/gentle.sh ./build/53-iso.sh
```

(For a QEMU test twin: `FLFS_DEV_ROOT=1` on all three; never publish a twin.) Then test on an Intel machine
(`vulkaninfo --summary`, `glxinfo -B`; docs/HARDWARE.md). The image gets bigger: the llvm package now contains
clang (the `libclang*.a` archives are removed, `libclang-cpp.so` stays).

## Risks and honest unknowns

* **Colab may forbid `mount`/`chroot`.** Colab is a sandboxed container; as far as known it gives the notebook
  root and allows these, but that was not verified here. Cell 5 tests it for free on the CPU runtime. The
  fallback is proot (`COLAB_MODE=proot`): needs no mounts, but is a ptrace tracer, so typically 2 to 5 times
  slower, and does not work at all if ptrace is blocked. The proot path is untested.
* **Disk:** the unpacked system is about 3 GB (measured 2.6 GB rootfs + sources); llvm with clang needs roughly 30 GB for its build tree. The G4 has about 250 GB.
* **What was and was not checked on the laptop** (inside the unpacked bundle, rootless):
  `FLFS_PKG_ONLY` build of spirv-headers, the Drive copy, the skip and the restore logic, import-from-colab (also
  with a damaged package: refused), a full **build of spirv-llvm-translator** (it found a real recipe bug: it needs
  the newer SPIRV-Headers commit from its own `spirv-headers-tag.conf`, now a second source of the recipe), the
  **CMake configure of llvm with clang** (OK, no compiling), and mesa's **Meson configure** with the Intel drivers
  up to the point where clang is missing (the option names, intel-rt and the translator are accepted; the
  translator's `LLVMSPIRVLib` version 22.1 satisfies mesa's range).
  **Never compiled here (RAM):** llvm with clang itself, libclc (needs the new clang) and mesa with the Intel
  drivers. A first-try failure in libclc or mesa is possible. It costs little: llvm is already saved on Drive,
  and libclc and mesa take minutes.
* **Colab limits:** the session can end earlier than the quota (idle timeout, 12 to 24 hour limit); that is why
  results are copied after every package and the build runs in the background.
* **Compute unit rate** of the G4 (about 10 per hour) is what you told us; check the number Colab shows.
* The bundle contains a copy of the build system's own bootstrap signing key (needed by the chroot, only
  used for the throw-away build repo). It is not the release key.
