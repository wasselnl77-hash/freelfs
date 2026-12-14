# FreeLFS: the full context (everything a new Claude session needs)

CLAUDE.md is the short version that loads automatically. **This file is the long version.** Read it
when you start working on FreeLFS without the old chats: on the build laptop, or on FreeLFS itself
after `fldev setup` (then the tree is in `~/src/freelfs`). It is public, like the whole repo, so it
holds no secrets, emails, tokens or network details.

Last full update: 2026-12-10 (after A2.1 (preview-20261210-a2.1) and the first Colab build C1). Keep it current together with CLAUDE.md.

---

## 1. What FreeLFS is

- **An independent Linux distribution built from scratch.** No parent distro. Every package is
  built from source by our own recipes. Most of our own code is C.
- **Repo:** https://github.com/wasselnl77-hash/freelfs (public, branch `main`, MIT for our code).
- **Website:** https://wasselnl77-hash.github.io/freelfs/ (the `site/` folder; plain, "more HTML
  than CSS"). Deploy: `git subtree split --prefix site`, push that commit to branch `gh-pages`.
- **Stage:** PRE-ALPHA. The README warning must stay strong ("Do not use this for anything real").
- **Release model:** rolling release (chosen 2026-11-12). Kernel = newest kernel.org stable 7.x,
  `linux-lts` 6.18.y as fallback boot entry. No backports; btrfs snapshots plus flboot's "Start an
  earlier state" are the safety net. Run `build/cve-check.py` regularly.
- **Tagline:** "Scratch, from scratch."
- **The desktop as a whole is called flde** ("the best light desktop", not a KDE clone).
- **RAM:** about 90–92 MiB idle in a 1 GB QEMU live session (target ≤ 90). The user values this a
  lot ("low-RAM-maxx"), but never at the cost of visuals.
- **The person behind it:** a solo developer (the user). Claude writes most of the code; this is
  said openly (e.g. in videos). The user tests every round on real laptops.

## 2. The people and how they want things done

### The user's rules (always)
1. **Never shorten or remove visuals** (boot splash ≥ 3 s, animations, fades, effects) without
   asking. Ask before ANY UX change (use a question with options).
2. **Report stalls at once:** a sleeping PC, a dead agent, a hit usage limit, a frozen build.
3. **Be honest:** QEMU passing is NOT proof. Always say what is untested on real hardware; list
   unrun/failing tests plainly.
4. **The coordinator personally looks at every UI screenshot** an agent produces before a round is
   accepted (rule since 2026-12-09, after oversized taskbar previews slipped through). Check size,
   spacing, alignment, overlap, empty space, cut-off text, consistency. Agents list every
   screenshot path in their report. Convert `.ppm` to `.png` (ImageMagick `magick`) and view.
5. **Usage is limited (Claude Pro plan).** Keep agent usage low (see section 6).
6. **Releases:** committing and pushing each finished round is pre-authorized. A new GitHub
   release or a repo upload needs the user's explicit OK each time (a standing OK exists for the
   A1b and A2 previews, see section 9).
7. **TikTok edits:** minimal, no promo text ("link in bio" etc.), no elements the user didn't
   describe, and wait until the whole idea is described before starting.
8. **Never bypass CAPTCHAs.**

### Communication
- The user writes casually in English (sometimes German words: "Druck" = Print key). Answer in
  plain English, short sentences, tables for comparisons, bold for the key bits, honest verdicts.
- The user likes being asked for decisions with clear options and a recommendation.

### Hardware
- **Build host:** an HP 255 G10 laptop (Ryzen 5 7520U, Radeon 610M, 7 GB RAM usable, Realtek
  rtw89 Wi-Fi RTL8852BE), openSUSE host. Only ONE VM at a time; QEMU at most 2 GB (1 GB for RAM
  tests). The laptop froze twice on 2026-12-09 under memory pressure: check `free -m` first, wrap
  test clients in `timeout` and `ulimit -v 2000000`, never run two heavy things at once.
- **Test laptops:** the HP above (AMD) and an Acer (Intel Ice Lake, Atheros QCA9377 / ath10k).
- **Coming build PC (in a few months):** Ryzen 7 5700X, Radeon RX 6600 XT, 16 GB DDR4. Heavy builds
  wait for it: Rust (NVK, native Tauri apps), KDE, WebKitGTK, 32-bit Legacy. It also becomes a
  third test machine. (A NucBox plan was cancelled.) clang/LLVM + Intel Mesa no longer wait: they
  were built on Google Colab on 2026-12-10 (see "Colab heavy builds" in section 4).
- **Google Colab (the user's Google AI Plus plan):** 50 compute units (CU) a month. The Colab
  account is the user's AI Plus Google account; the Drive folder `freelfs-colab` belongs to the
  user's OTHER Google account and is shared to it (lesson: ASK which account before any upload).
- **USB stick:** a Ventoy stick (exFAT, label "Ventoy"). ISOs are copied there with a
  `TODO-test-*.txt` list; the user's reports come back in `report-N/` folders (latest: report-6
  for r24; report-7 is for A2). On FreeLFS the stick is at `/drives/Ventoy`.

## 3. Components (our own code, all in `src/`)

The code map with every file, dependency and "talks-to" is `docs/graph/AGENT-MAP.md`, generated by
`python3 -I build/gen-graph.py` (re-run after every round; `docs/graph/` is also the user's Obsidian
vault). Short version:

| Component | What it is |
|---|---|
| flboot | own UEFI boot loader; boot entries incl. "Safe graphics", "Start an earlier state" (snapshots), Load into RAM |
| flinitrd | initramfs; live boot (squashfs root, tmpfs overlay, `flive.toram`) |
| flsplash | boot splash (flat F logo default, legacy 3D option in Themes; ≥ 3 s) |
| flsh | own shell (highlighting, completion); PATH includes ~/.local/bin, ~/.nix-profile/bin, ~/.opencode/bin |
| flcomp | Wayland compositor, composites on the CPU (works without 3D); XWayland; animations, workspaces, overview; own protocols fl_shell and fl_screencopy; drag and drop (A2); clipboard history (hold Ctrl+V > 450 ms) |
| flpanel | panel/taskbar, start menu, desktop icons, tray, notifications, taskbar previews (A2), pinned apps (A2, `panel_pinned=`), icons (PNG only: no SVG renderer in the system) |
| flui | immediate-mode toolkit used by all our apps; `FLUI_PPM=out.ppm` renders a window to a file without a compositor (tests); clipboard and DnD API |
| flgreet | login screen |
| flpkg | package manager: signed repo (minisign, index valid 14 days), btrfs snapshots, ONE command for every source (`flpkg install X`: FreeLFS repo → Flathub → Nix → Distrobox apt/pacman/dnf; `--from=`), `flpkg build --local` (A2) |
| fldev | dev mode script (in src/flpkg): `fldev setup` (git + toolchain + clone to ~/src/freelfs), `fldev build NAME`, `fldev install NAME` (snapshot first), `fldev where` |
| flauth | password prompt for root actions (`--class`, one-shot destructive, 120 s same-caller stamp); live tester has no password only on /run/live |
| flportal | xdg-desktop-portal (file chooser, settings incl. org.gnome.desktop.wm.preferences, screenshot) |
| flmount | USB drives (skips system/Nix build users when picking the owner) |
| flterm | terminal (A1b: 24-bit colour, mouse 1000/1002/1003/1006, bracketed paste, kitty keyboard flag 1, modifyOtherKeys, synchronized output, OSC 8/52/7, tabs, search, zoom, 10k scrollback; `make check` = 172 checks) |
| flwelcome | welcome window: "Thanks for trying FreeLFS!", Captain Captain, buttons, "Show at every login" |
| Apps | Files (flfiles), Settings (flsettings), Store (flstore), fledit, flview, flvideo, flmusic, flpdf, flarchive, flgm (General Manager), Themes (fltheme), snappel (screenshots + recording, A2), flinstall (installer), flhw (Hardware, A5c), flreport (log collector), flcrash, fllock, flsound, fltime, flupdate, flsnap, flsocketd, fldisplay, flsetup (first-boot keyboard) |
| FreeBWS | own browser on WPE WebKit (sandboxed web processes via bubblewrap). Community project; Firefox (Flatpak) is the recommended full browser, FreeBWS is the light one for 1 GB PCs |

No systemd: sysvinit, rc scripts, seatd, udev. Podman 5.8 rootless + Distrobox, Nix 2.35.6
(nix-daemon on demand via flsocketd, /var/nix), fastfetch with the FreeLFS braille logo.

## 4. The build system

- Work dir: `~/freelfs-work/` (rootfs `rootfs-x86_64`, ISOs `freelfs-live-*.iso`, scratch, repo,
  publish, tools). Not in git.
- Scripts in `build/` (numbered stages): 00-host-check, 01-prepare, 02-fetch, 11-cross-toolchain,
  12-temp-tools, 20-chroot-tools, 30/31/32 base system, 40-system-config, 41-kernel, **50-image**,
  51-qemu, 52-usb, **53-iso**, **60-packages** (builds recipes into packages and installs `base
  desktop nix` groups into the image), 61-repro-check, **70-repo** (sign the repo), **70-publish-repo**
  (stage the upload plan), all.sh, backup.sh, gentle.sh (low priority wrapper), config.sh (job
  classes), lib.sh.
- **Recipes:** `recipes/NAME/recipe` (about 300). Bash-like: pkgname, version, release, arch,
  depends, makedepends, source, sha256, build_style, configure_args, package(). Bump `release=` when
  a package's content changes. Packages in `groups=(desktop)` land in the live image.
- **Job classes:** light packages 6 jobs on the 7 GB laptop, heavy (llvm, gcc, mesa, wpewebkit, icu,
  spirv) 3. Overrides FLFS_JOBS_LIGHT / FLFS_JOBS_HEAVY. `build/jobs-test.sh` prints them.
- **Locks:** every build/ISO/QEMU run takes `flock ~/freelfs-work/.rootfs.lock`. Only the agent
  named "rootfs owner" in its brief may run 60-packages, 50-image, 53-iso or QEMU tests.
- **Release ISO vs serial twin:** the release ISO has root locked; the "twin" (`FLFS_DEV_ROOT=1`) is
  the same image with a root login on the serial console for tests. Never publish a twin.
  A twin needs BOTH `FLFS_DEV_ROOT=1` for 60-packages, 50-image and 53-iso AND
  `53-iso.sh --cmdline "console=ttyS0,115200"` (without it the console stays on tty0, the serial
  port shows nothing after flboot and live-run.py times out after 300 s although the system boots).
  Build the release ISO FIRST; after a twin build the image root is in dev state, so rerun
  60-packages + 50-image without FLFS_DEV_ROOT before the next release ISO.
- **Host tools missing:** no xorriso/unsquashfs/mtools/PIL on the host. Look into an ISO with
  `7z l` / `7z e` (also works on root.sfs and on `[BOOT]/Boot-NoEmul.img`, the ESP); convert
  screendumps with `magick x.ppm x.png`.

### Colab heavy builds (kit C1, `build/colab/`)
- Files: make-bundle.sh (packs the chroot build system + sources + recipes into
  `~/freelfs-work/colab/freelfs-builder-DATE.tar.zst`, 693 MB for C1), FreeLFS-heavy-build.ipynb
  (opened straight from GitHub in Colab), colab-chroot.sh, colab-build.sh, chroot-restore.sh,
  configure-check.sh, import-from-colab.sh, README.md.
- Notebook flow: cell 1 settings → machine info → mount Drive (the user clicks "Connect to Google
  Drive" + Allow: an OAuth grant, never the coordinator; if the popup is slow the mount times out
  with "mount failed": just rerun the cell) → unpack + sha256 → capability check (only
  `mount -t proc` fails on Colab; there is a bind-mount fallback) → chroot check → smoke test
  (spirv-headers) → the real build (background, nohup/setsid; packages go to
  `MyDrive/freelfs-colab/out-DATE/` one by one, so a disconnect loses only the current one) →
  watch → summary → DISCONNECT (the last cell; so NEVER "Run all"; use Runtime > "Run before" on the
  real-build cell, then run that cell).
- Colab quirks: `%%bash` output only appears when the cell ends (the watch cell runs MAX_MIN=50
  minutes, then rerun it); the Colab terminal does not take typed text from the browser tool;
  Ctrl+F8 sometimes doesn't register (use the Runtime menu); a "not authored by Google" warning is
  normal for our notebook.
- Runtime choice: the G4 (RTX PRO 6000, 48 cores, ~176 GB, ~10 CU/h) was "not available" twice on
  2026-12-10 (Colab handed out an A100, then a T4; both disconnected at once). The coordinator may
  switch to G4 without asking (user, 2026-12-10). Compiling needs no GPU: the **CPU High-RAM**
  runtime (8 cores, 51 GB, a fraction of a CU per hour) did the whole C1 build. On a small runtime
  set `JOBS_REAL` to the core count and `ALLOW_SMALL=1` in cell 1 (in the browser only).
- C1 result (2026-12-10, CPU High-RAM, 8 jobs): llvm 22.1.8-2 with clang 1h49m (139 MB package),
  spirv-llvm-translator 3m, libclc 34s, mesa 26.1.7-5 (iris, crocus, anv, hasvk) 13m; 2h05m total.
- Import on the host: the user downloads `out-DATE` from Drive as a zip (~170 MB) to ~/Downloads;
  unzip into `~/freelfs-work/colab/import-DATE/`; `sha256sum -c SHA256SUMS`; then
  `build/colab/import-from-colab.sh DIR` (try `--dry-run` first). The script takes the rootfs lock
  ITSELF: never wrap it in `flock` (that deadlocks; happened once). Then 60-packages, 50-image,
  53-iso (these do need the outer flock).
- Later Colab sessions (ideas): Rust (+librsvg, NVK, Firefox), GTK + WebKitGTK (+ native Plouk,
  Wine), a full rebuild, Plasma, Legacy, LibreOffice.
- **Host-side compiles** (for agents that are not rootfs owner): `gcc --sysroot=$HOME/freelfs-work/
  rootfs-x86_64 ...`, run via the rootfs ld.so like the `check` targets in src/*/Makefile.
- **On FreeLFS itself:** `fldev setup` gives git, gcc, make, pkg-config and the flui headers. Our C
  programs build in seconds; heavy packages wait for the big PC.

## 5. Testing

- QEMU suites: `build/live-run.py` drives a live session through the real UI as the live user
  (`@realtype`, `@wheel`, `@keydown`, FIFO command files, `@desktop`), plus `build/m*-all.sh`
  suites: m10–m24 historic, **m25** (A1: clip, clipbws, path, fledit-stick, fledit-fail, store,
  firefox), **m26** (A1b: term, installers, welcome), **m27** (A2: host, snappel, dnd, pins, desktop,
  ram, preview, dev). Results land in `~/freelfs-work/scratch/mNN/table.txt` plus screenshots.
- Tests must use the real UI and must be able to FAIL (a 2026-11-14 audit found many that couldn't).
- Known harness problems: `m10-features` can't run since r23 (vm-run.py logs in as root on ttyS0,
  which is locked) → fix planned in A2b. m22 host-flpkg-native has 2 "layout change" failures also
  on clean HEAD. The m21 negative control needs an r20 twin. m26 installers needs 4 GB + network.
- `flreport -o DIR` on a real machine collects logs (flcomp, flportal, Store change log, dmesg…).
- **QEMU ≠ hardware:** M10 passed QEMU but failed on the laptop (2026-11-11). GPU (amdgpu/i915),
  Wi-Fi, audio, backlight and real USB paths only show up on real machines.

## 6. How Claude works on FreeLFS (coordinator + agents)

- The **main session is the coordinator:** plans rounds, briefs agents, verifies results and
  screenshots, commits and pushes. **Agents never commit.**
- Agent rules for every brief: `docs/AGENT-RULES.md` (no sudo, never read the token folder, never
  touch the host's real ~/.config/~/.local, no block devices, no /run/media, don't kill processes
  you didn't start, only the rootfs owner builds/tests, job classes).
- **Model use (Pro plan):** one **Sonnet** at a time for hard bugs, builds and integration (the user
  allowed two at once once, for A1b + A2, with strict file ownership and one VM at a time).
  **Haiku** for light work with STRICT briefs: numbered steps, exact file ownership, definition of
  done, "never hand back while a build or test is running", "stop after 3 failures with the same
  error", fixed PASS/FAIL/NOT RUN report table. Haiku did well on small tasks (fastfetch, icons
  integration, welcome app, docs refresh) and poorly on big vague ones (Nix); its research can be
  stale or shallow (the Raye Linux comparison used old facts).
- Put the relevant AGENT-MAP lines into each brief so agents explore less.
- Usage limits hit often: when an agent dies at a limit, resume it with a message (same session) or
  start a new one with a precise "last state" brief (new session). Tell the user right away.
- Keep the PC awake during rounds (request keep-awake).
- **Pushing:** use a temporary GIT_ASKPASS script that reads the GitHub token file inside the
  command; never print the token, never store it in git config or a remote URL. Commits use the
  repo's local noreply author. Commit messages end with the Co-Authored-By line given by the harness.
- **Publishing a release:** GitHub API with curl (no `gh` CLI on the host): create the release
  (prerelease for previews, `make_latest:false`), upload the ISO + `.sha256` to uploads.github.com.
  Release notes: what's new, known issues, "tested in QEMU only" where true, "Log in as tester with
  no password (live only). Root is locked."
- **Repo upload:** `build/70-repo.sh` (re-sign; key lives outside the tree), then
  `build/70-publish-repo.sh` (stages `~/freelfs-work/publish/`, writes `.upload` and `.delete`
  lists), then upload packages first, `index.zst` + `.sig` last, then delete stale assets. The
  signed index is valid 14 days: **re-sign before ~2026-12-23** (last signed 2026-12-09).
- **USB stick:** `udisksctl mount -b /dev/sdX1`, `cp` the ISO, `sync`, `cmp`, write the TODO list,
  `udisksctl unmount`. Never write raw block devices.

## 7. History (rounds)

| Round | What |
|---|---|
| M8–M10 | base system, desktop, first apps; M10 failed on the real laptop |
| 12 | RAM trim, live Store, desktop icons |
| 13 | compositor animations, Themes app, light scheme |
| 14 | security updates, kernel 7.3.4 rolling, WebKit sandbox |
| 15 | folder layout (/usr real, homes in /home), hardware build |
| 16 | laptop-test fixes, USB drives, persistence |
| 17 | Bluetooth, printing, display settings, night light |
| 18 | shutdown hardening, honest tests, manual (29 chapters), website |
| 19 | eject fix, Papirus app icons, server-side decorations |
| 20 | Wi-Fi drivers, NVIDIA phase 1 (nouveau, simpledrm, Safe graphics), flat splash |
| 21 | boot stick ownership, Load into RAM, FreeBWS GPU freeze fix (wpebackend-fdo patch) |
| 22 | flpkg one command for every source, signed online repo |
| 23 | security hardening (flauth, root lock, nftables, sysctl, setuid trim) → release prealpha-20261118b |
| 24 | Podman + Distrobox (apt/pacman/dnf), real Nix, fastfetch |
| A1 | r24c laptop bugs: clipboard (FreeBWS bridge), flterm copy, PATH, exFAT saves (nixbld1 owner bug), Store errors, Firefox maximize |
| A1b | full flterm, Claude Code/opencode installers (+ POSIX `which`), flwelcome → released `preview-20261209-a1b` + repo re-signed |
| A2 | drag and drop, taskbar previews, pinned apps, Snappel Print bar + recording, dev mode, icon set, docs refresh → `preview-20261210-a2` |
| A2.1 | hotfix: with several freelfs-live*.iso on one Ventoy stick flinitrd took the FIRST (old) one; now a build id (sha256 prefix of root.sfs: live/build-id, initramfs /build-id, `flive.id=`), newest-mtime fallback, candidates logged, test m28 → `preview-20261210-a2.1` (A2 release marked superseded) |
| C1 | Colab kit + the first Colab build (LLVM/clang 22.1.8, Intel Mesa 26.1.7-5), imported; ISO `freelfs-live-c1.iso` (1.12 GB) + twin; QEMU PASS (clang compiles and runs, drivers present, desktop OK). Not released; on the stick with TODO-test-c1.txt (report-8); real Intel 3D untested |
| A2c–A5a.1 | see CLAUDE.md State: copy buttons, flterm TUIs, look polish (A2c); start-menu pins/desktop shortcuts, Plouk (A2b); sleep/lid/battery, VM graphics (A3, A3.1); installer keyboard/hostname/zram/hardware check (A4); translation system + German (A5a); outside-test fixes, root choices (A5a.1) |
| A5b/A5c | 9 more languages (es fr pt_BR it nl pl cs sv tr, AI-drafted), the Hardware app flhw + setuid helper flhw-set (advanced kernel/driver options, password each time, undo), flboot `extra` options, fonts-noto-world; suite m39 PASS; ISO freelfs-live-a5b.iso not released |

Real-hardware results so far: r20 on the Acer "everything works" (Wi-Fi, splash); r21 on the HP:
FreeBWS works (Google login, claude.ai), USB boot stick and Load into RAM work. r24 on the HP:
fastfetch, root lock, USB, Wi-Fi, shutdown, FreeBWS OK; clipboard/PATH/fledit/Store broken → A1.
A1b/A2 are not yet laptop-tested (A2.1 + TODO-test-a2.txt are on the stick; report-7 expected).

## 8. Open bugs and items

- Not reproduced in QEMU, need laptop logs: curl sometimes taking "https" as a host (German
  keyboard?); the Firefox "+" upload file picker (flportal now logs more).
- Idle RAM 92 MiB (target 90).
- Start-menu descriptions cut without an ellipsis.
- Desktop hover/selection is rounded → back to sharp corners (A2b, user decision).
- An old Intel HD 2500 (Ivy Bridge) PC from a TikTok tester showed no GUI; no logs received.
- Bluetooth firmware for the Realtek RTL8852BE (rtl_bt/rtl8852bu_config.bin) missing.
- No CJK or colour-emoji font. flterm: kitty keyboard flag 1 only, no reflow on resize, no sixel.
- Clipboard history is text only (images = a wish).
- No hicolor `index.theme` in freelfs-icons (GTK apps won't find our icons; ours do).
- Intel 3D (iris/anv from the C1 build) is untested on real hardware: needs the Acer. No GL/Vulkan
  info tools are packaged (glxinfo/eglinfo from mesa-demos, vulkaninfo from vulkan-tools): wanted
  so a tester can see which driver runs.
- The package repo index expires ~2026-12-23 (signed 2026-12-09): re-sign + upload before.

## 9. Decisions (keep these)

- **Release stages:** pre-alpha (now) → alpha (after A7) → beta (features frozen, fixes and polish)
  → **1.0 "stable"** (daily use; stays rolling). 1.0 needs: 5–10 real machines (AMD, Intel, NVIDIA;
  Wi-Fi, sound, suspend, battery), weeks of daily use without data loss, safe updates, a reliable
  installer incl. dual boot, Secure Boot, no known serious bugs, complete docs. Alpha in weeks, 1.0
  in months.
- **Standing release OKs:** the A1b, A2 and A2.1 previews (prerelease, release ISO only) and
  re-signing + uploading the repo with them. Everything else (incl. a C1 ISO) needs a new OK.
- **clang stays in the ISO** (user, 2026-12-10): llvm ships clang in one package, +~100 MB; no split.
- **"FreeLFS Office" / "FreeLFS Work"** (user idea, 2026-12-10): a separate edition with the office
  stuff (LibreOffice …) so the main ISO isn't bloated. Name not decided yet.
- **Editions after 1.0:** FreeLFS (64-bit, rolling), **FreeLFS Plasma** (KDE, new PC),
  **FreeLFS Legacy** (i686, smaller package set without Flathub/Nix/Distrobox, almost frozen,
  security patches only). For the alpha only a 32-bit UEFI boot loader (bootia32.efi) for Bay
  Trail-style devices.
- **Hackable flde (A6):** Lua scripting (`~/.config/flde/init.lua`: `flde.panel`, `flde.keys`,
  `flde.rules`, hooks) plus `flpkg source NAME`. Our own language: "maybe someday".
- **Package availability:** "nobody should ever complain there's nothing to install": one
  `flpkg install X` across all sources; none may cost idle RAM. Running joke: "fladd nix".
- **App names:** the real name big ("FreeBWS"), what it is small ("Web browser").
- **Security choices:** live ISO root locked; tester's empty password only on /run/live; installer
  offers "same password for root" (default) or a separate root password (min 8 chars); nftables
  firewall; docs/SECURITY.md.
- **NVIDIA phases:** 1 nouveau/simpledrm/Safe graphics (done), 2 Mesa nouveau/NVK (needs Rust),
  3 an optional NVIDIA driver package.
- **Donations:** Buy Me a Coffee link on the site/README; they pay for Claude, a domain, motivation.
- **Plouk** (the user's own music player, github.com/wasselnl77-hash/plouk, MIT, Tauri = Rust +
  WebKitGTK, ~350 MB idle): optional flpkg package, NOT preinstalled, in the Store. First repackage
  the official AppImage (extracted, no FUSE), keep its ORIGINAL icon; a native build waits for the
  new PC (we have no GTK3/WebKitGTK).

## 10. Branding

- **Mascot: Captain Captain**, a chubby green pigeon pirate: black tricorn hat with gold trim and a
  skull, red feather, eyepatch, a stolen green RAM stick in the beak. Made by the user with ChatGPT.
  Files in `docs/brand/`: the colour sheet, `captain-captain/*.png` (standing, waving, walking,
  sleeping, back, angry, hugging, flying, icon, napoleon, napoleon-meme(-dark)), `lineart/*.png`
  (7 light-grey outline poses for the splash).
- **Mascot use (user's pick only):** welcome app, website, GitHub (README/repo image), empty states.
  Not in error dialogs, installer or boot splash unless the user asks.
- **Planned boot splash:** a random line-art pose in the centre instead of the F, "FreeLFS" in clean
  text below, tiny "flde-0.1" at the bottom; gentle fade-in; ≥ 3 s. The Napoleon pose ("there's
  nothing we can do..") is also a meme asset.
- **Icon set** (`docs/brand/icons/`, package `freelfs-icons`): flat, FreeLFS greens (#3fae5a,
  #2e8a47, #8fd6a0, #24733a), dark greys (#1d2125, #272c33, #343a43, #3a4048), light #d8dce0, amber
  #e2b13c, red #d64545. 17 icons: flde (F + gear), flpkg (green box with tape and a ↻ badge),
  flstore (green bag with F), flterm, flfiles (green folder, Dolphin-like), flsettings (gear),
  freebws (white two-tone feather with notches and speed lines on a green circle; NOT a globe),
  snappel, flgm, fledit, fltheme, flinstall (light-grey drive + green arrow), flmusic, flvideo,
  flview, flpdf, flarchive. SVG sources; PNGs 16–256 incl. 28 and 40; render with librsvg. Dark
  icons need a visible body on dark backgrounds. Taskbar 28 px, start menu 40 px, desktop 48 px,
  desktop icons have NO tile behind them.
- **Look:** palette in docs/AGENT-RULES.md ("Look"): bg 1d2125, panel 272c33, raised 343a43, line
  3a4048, text d8dce0, accent green. Sharp corners are the rule (flui has no rounded fill).
- **Welcome window** (professional, openSUSE-like): "Thanks for trying FreeLFS!", "An independent
  Linux distribution, built from scratch.", version, RAM line, buttons (Getting started, Settings,
  Software Store, Manual and help, Report a bug, Website, Source code). The old playful greeting
  ("Hello! Your free RAM is calling for you!" + joke list) is retired from the app.
- **TikTok:** the user edits videos themselves now. Assets in ~/freelfs-work/videos/ (host only).
  The format that worked: a motion graphic synced to a trending sound, "other OSes struggling" →
  the F slams in at the drop → ~88 MB idle. Voices (Kokoro TTS): am_puck narrator, af_nicole for
  rare meme lines.

## 11. The alpha plan (next steps)

- **A2b (small):** "Add to desktop" / "Pin to taskbar" in the start menu's right-click menu; drag
  apps from the start menu to desktop/taskbar; app shortcuts on the desktop (icon, name, launch,
  "Remove from desktop"); sharp corners for desktop hover/selection; m10 harness fix for the locked
  root serial login; start-menu ellipsis; Plouk package.
- **A3:** suspend/resume, battery and lid; VirtualBox/VMware graphics; the old Intel case; Bluetooth
  firmware; (32-bit UEFI loader here or A7).
- **A4:** installer: world map, many keyboard layouts + test field, hostname, auto-login, zram and
  swappiness, hardware check, install log/report. (docs/PLAN-installer.md)
- **A5:** translations (the 12 installer languages, Haiku) and the new Hardware app.
- **A6:** Themes 2.0 (Flat/Glass/Rounded, user theme files), a camera app, hackable flde (Lua),
  `flpkg source NAME`.
- **A7:** live-stick self-update, Secure Boot via MOK enrollment (an MS-signed shim is not
  feasible), security leftovers, then the **ALPHA RELEASE** (re-sign repo, publish ISO, website).

## 12. Working on FreeLFS from FreeLFS (Claude Code running on the system itself)

- Setup: `curl -fsSL https://claude.ai/install.sh | bash`, `fldev setup`, `cd ~/src/freelfs`,
  `claude`, then "read CLAUDE.md and docs/CONTEXT-FULL.md".
- Paths differ from the build laptop: there is no `~/freelfs-work` (no rootfs, no QEMU, no ISO
  builds). Build single components with `fldev build NAME` and install with `fldev install NAME`
  (a snapshot is taken first; if something breaks, pick "Start an earlier state" in the boot menu).
- Screenshots on the real machine: `snappel --full --output FILE` (then view the PNG). Logs:
  `flreport`, `~/.local/state/freelfs/log/`.
- On the live stick everything is in RAM: work is lost at reboot unless pushed somewhere or saved
  to the stick (`/drives/Ventoy`). Committing/pushing from FreeLFS needs the user's own GitHub
  login; never ask for tokens or passwords: the user enters them.
- Root actions go through flauth: the user types the password.
- The big value here: debugging real-hardware bugs (GPU, Wi-Fi, file picker, suspend) where they
  actually happen, and testing fixes immediately.
