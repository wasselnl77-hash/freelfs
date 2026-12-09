---
tags: [round]
---
# Round 24

#round

Commit `70b0798`: Round 24: apt/pacman/dnf via Podman+Distrobox, real Nix, fastfetch

169 files changed.

## Components touched

- [[docs/graph/components/flgreet|flgreet]]: 2 files, +5 -1
  - [[docs/graph/files/flgreet/flgreet-ui.c|src/flgreet/flgreet-ui.c]] (+3 -0)
  - [[docs/graph/files/flgreet/flgreet.c|src/flgreet/flgreet.c]] (+2 -1)
- [[docs/graph/components/flinstall|flinstall]]: 1 file, +6 -0
  - [[docs/graph/files/flinstall/helper.c|src/flinstall/helper.c]] (+6 -0)
- [[docs/graph/components/flpkg|flpkg]]: 4 files, +186 -28
  - `src/flpkg/Makefile` (+1 -0)
  - [[docs/graph/files/flpkg/main.c|src/flpkg/main.c]] (+4 -2)
  - `src/flpkg/sources-nix.sh` (+118 -0)
  - `src/flpkg/sources.sh` (+63 -26)
- [[docs/graph/components/flstore|flstore]]: 3 files, +94 -11
  - [[docs/graph/files/flstore/flstore.c|src/flstore/flstore.c]] (+65 -5)
  - [[docs/graph/files/flstore/flstore.h|src/flstore/flstore.h]] (+8 -4)
  - [[docs/graph/files/flstore/views.c|src/flstore/views.c]] (+21 -2)

## Packages touched

- [[docs/graph/packages/blake3|pkg/blake3]]: `recipes/blake3/recipe`
- [[docs/graph/packages/boost|pkg/boost]]: `recipes/boost/recipe`
- [[docs/graph/packages/conmon|pkg/conmon]]: `recipes/conmon/recipe`
- [[docs/graph/packages/crun|pkg/crun]]: `recipes/crun/recipe`
- [[docs/graph/packages/distrobox|pkg/distrobox]]: `recipes/distrobox/recipe`
- [[docs/graph/packages/fastfetch|pkg/fastfetch]]: `recipes/fastfetch/recipe`
- [[docs/graph/packages/flgreet|pkg/flgreet]]: `recipes/flgreet/recipe`
- [[docs/graph/packages/flpkg|pkg/flpkg]]: `recipes/flpkg/recipe`
- [[docs/graph/packages/fuse-overlayfs|pkg/fuse-overlayfs]]: `recipes/fuse-overlayfs/recipe`
- [[docs/graph/packages/go|pkg/go]]: `recipes/go/recipe`
- [[docs/graph/packages/initscripts|pkg/initscripts]]: `recipes/initscripts/recipe`
- [[docs/graph/packages/json-c|pkg/json-c]]: `recipes/json-c/recipe`
- [[docs/graph/packages/libgit2|pkg/libgit2]]: `recipes/libgit2/recipe`
- [[docs/graph/packages/libsodium|pkg/libsodium]]: `recipes/libsodium/recipe`
- [[docs/graph/packages/netavark|pkg/netavark]]: `recipes/netavark/recipe`
- [[docs/graph/packages/nix|pkg/nix]]: `recipes/nix/nix-daemon-ondemand`, `recipes/nix/nix.conf`, `recipes/nix/recipe`
- [[docs/graph/packages/nlohmann_json|pkg/nlohmann_json]]: `recipes/nlohmann_json/recipe`
- [[docs/graph/packages/passt|pkg/passt]]: `recipes/passt/recipe`
- [[docs/graph/packages/podman|pkg/podman]]: `recipes/podman/containers.conf`, `recipes/podman/policy.json`, `recipes/podman/recipe`, `recipes/podman/registries.conf`, `recipes/podman/storage.conf`
- [[docs/graph/packages/shadow|pkg/shadow]]: `recipes/shadow/recipe`
- [[docs/graph/packages/toml11|pkg/toml11]]: `recipes/toml11/recipe`

## Other files

- `.gitignore` (+1 -0)
- `build/52-usb.sh` (+9 -0)
- `build/53-iso.sh` (+5 -0)
- `build/60-packages.sh` (+2 -2)
- `build/fetchlogo.py` (+111 -0)
- `build/img2text.py` (+186 -0)
- `build/m22/flpkg-sources.sh` (+1 -1)
- `build/m23-real.py` (+1 -1)
- `build/m23-static.sh` (+2 -2)
- `build/m23/sys.cmds` (+2 -2)
- `build/m24a/m24a.cmds` (+59 -0)
- `build/m24a/part2.cmds` (+13 -0)
- `build/m24b-all.sh` (+29 -0)
- `build/m24b/live.cmds` (+22 -0)
- `build/m24b/nix-backend.sh` (+68 -0)
- `config/etc/rc.conf` (+1 -1)
- `config/etc/rc.d/init.d/nix` (+35 -0)
- `config/etc/rc.d/rc.sysinit` (+5 -0)
- `config/fastfetch/config.jsonc` (+44 -0)
- `config/fastfetch/freelfs-blocks.txt` (+9 -0)
- `config/fastfetch/freelfs-braille.txt` (+13 -0)
- `docs/COMMANDS.md` (+8 -7)
- `docs/ROADMAP-NEXT.md` (+2 -0)
- `docs/SECURITY.md` (+13 -2)
- `docs/TROUBLESHOOTING.md` (+42 -8)
- `docs/flpkg.md` (+37 -2)
- `docs/graph/.generated` (+18 -1)
- `docs/graph/INDEX.md` (+6 -5)
- `docs/graph/components/flauth.md` (+1 -0)
- `docs/graph/components/flgreet.md` (+3 -2)
- `docs/graph/components/flinstall.md` (+2 -2)
- `docs/graph/components/fllock.md` (+1 -0)
- `docs/graph/components/flmount.md` (+1 -0)
- `docs/graph/components/flpackages.md` (+1 -0)
- `docs/graph/components/flpkg.md` (+1 -1)
- `docs/graph/components/flsettings.md` (+1 -1)
- `docs/graph/components/flsnap.md` (+1 -0)
- `docs/graph/components/flsplash.md` (+1 -0)
- `docs/graph/components/flstore.md` (+3 -3)
- `docs/graph/components/fltheme.md` (+1 -0)
- `docs/graph/components/fltime.md` (+1 -0)
- `docs/graph/files/flgreet/flgreet-ui.c.md` (+1 -1)
- `docs/graph/files/flgreet/flgreet.c.md` (+1 -1)
- `docs/graph/files/flinstall/helper.c.md` (+1 -1)
- `docs/graph/files/flpkg/main.c.md` (+1 -1)
- `docs/graph/files/flstore/flstore.c.md` (+2 -2)
- `docs/graph/files/flstore/flstore.h.md` (+1 -1)
- `docs/graph/files/flstore/views.c.md` (+1 -1)
- `docs/graph/groups/buildtool.md` (+18 -0)
- `docs/graph/groups/containers.md` (+0 -12)
- `docs/graph/groups/desktop.md` (+10 -1)
- `docs/graph/groups/ungrouped.md` (+2 -1)
- `docs/graph/packages/blake3.md` (+17 -0)
- `docs/graph/packages/boost.md` (+17 -0)
- `docs/graph/packages/conmon.md` (+17 -0)
- `docs/graph/packages/crun.md` (+17 -0)
- `docs/graph/packages/distrobox.md` (+3 -3)
- `docs/graph/packages/fastfetch.md` (+17 -0)
- `docs/graph/packages/flgreet.md` (+1 -1)
- `docs/graph/packages/flpkg.md` (+1 -1)
- `docs/graph/packages/fuse-overlayfs.md` (+17 -0)
- `docs/graph/packages/go.md` (+17 -0)
- `docs/graph/packages/initscripts.md` (+1 -1)
- `docs/graph/packages/json-c.md` (+17 -0)
- `docs/graph/packages/libgit2.md` (+17 -0)
- `docs/graph/packages/libsodium.md` (+17 -0)
- `docs/graph/packages/netavark.md` (+17 -0)
- `docs/graph/packages/nix.md` (+17 -0)
- `docs/graph/packages/nlohmann_json.md` (+17 -0)
- `docs/graph/packages/passt.md` (+17 -0)
- `docs/graph/packages/podman.md` (+17 -0)
- `docs/graph/packages/shadow.md` (+1 -1)
- `docs/graph/packages/toml11.md` (+17 -0)
- `docs/graph/rounds/round-22.md` (+1 -1)
- `docs/graph/rounds/round-23.md` (+230 -0)
- `docs/m7/m10-accent-blue-settings-1G.png` (+- --)
- `docs/m7/m10-archive-1G.png` (+- --)
- `docs/m7/m10-desktop-1G.png` (+- --)
- `docs/m7/m10-desktop-wallpaper-1G.png` (+- --)
- `docs/m7/m10-end-1G.png` (+- --)
- `docs/m7/m10-files-open-png-1G.png` (+- --)
- `docs/m7/m10-files-open-txt-1G.png` (+- --)
- `docs/m7/m10-flboot-ask-1G.png` (+- --)
- `docs/m7/m10-fledit-1G.png` (+- --)
- `docs/m7/m10-gm-performance-1G.png` (+- --)
- `docs/m7/m10-gm-processes-1G.png` (+- --)
- `docs/m7/m10-gm-startup-1G.png` (+- --)
- `docs/m7/m10-image-1G.png` (+- --)
- `docs/m7/m10-image-wallpaper-1G.png` (+- --)
- `docs/m7/m10-install-installed-1-login.png` (+- --)
- `docs/m7/m10-install-installed-2-desktop.png` (+- --)
- `docs/m7/m10-install-installed-3-end.png` (+- --)
- `docs/m7/m10-install-installed-failure.png` (+- --)
- `docs/m7/m10-install-live-1-login.png` (+- --)
- `docs/m7/m10-install-live-10-installing.png` (+- --)
- `docs/m7/m10-install-live-11-done.png` (+- --)
- `docs/m7/m10-install-live-2-menu.png` (+- --)
- `docs/m7/m10-install-live-3-language.png` (+- --)
- `docs/m7/m10-install-live-4-keyboard.png` (+- --)
- `docs/m7/m10-install-live-5-wifi.png` (+- --)
- `docs/m7/m10-install-live-6-disk.png` (+- --)
- `docs/m7/m10-install-live-7-account.png` (+- --)
- `docs/m7/m10-install-live-8-timezone.png` (+- --)
- `docs/m7/m10-install-live-9-summary.png` (+- --)
- `docs/m7/m10-music-1G.png` (+- --)
- `docs/m7/m10-music-mp3-1G.png` (+- --)
- `docs/m7/m10-overview-1G.png` (+- --)
- `docs/m7/m10-pdf-1G.png` (+- --)
- `docs/m7/m10-print-1G.png` (+- --)
- `docs/m7/m10-snap-desktop-1G.png` (+- --)
- `docs/m7/m10-snap-gm-1G.png` (+- --)
- `docs/m7/m10-store-1G.png` (+- --)
- `docs/m7/m10-store-updates-1G.png` (+- --)
- `docs/m7/m10-terminal-home-1G.png` (+- --)
- `docs/m7/m10-themes-dark-1G.png` (+- --)
- `docs/m7/m10-themes-light-1G.png` (+- --)
- `docs/m7/m10-themes-reset-1G.png` (+- --)
- `docs/m7/m10-themes-slide-mid-1G.png` (+- --)
- `docs/m7/m10-themes-top-compact-1G.png` (+- --)
- `docs/m7/m10-video-1G.png` (+- --)
- `docs/m7/m10-ws1-back-1G.png` (+- --)
- `docs/m7/m10-ws1-files-1G.png` (+- --)
- `docs/m7/m10-ws2-empty-1G.png` (+- --)
- `docs/m7/m11-x11-desktop-1G.png` (+- --)
- `docs/m7/m11-x11-xclient-1G.png` (+- --)
- `docs/m7/m11-x11-xclient-snapped-1G.png` (+- --)
- `docs/m7/m12-sandbox-download-1G-default.png` (+- --)
- `docs/m7/m12-sandbox-https-1G-default.png` (+- --)
- `docs/m7/m12-sandbox-start-1G-default.png` (+- --)
- `docs/manual/13-packages-flpkg.md` (+12 -0)
- `sources.list` (+20 -0)
- `sources.lock` (+16 -0)

See also: [INDEX](../INDEX.md) · [Round 23](round-23.md)
