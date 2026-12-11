---
tags: [component, app]
---
# flstore

#component #app

One window: Explore (home with featured apps, recently updated apps, eight categories, search, FreeLFS packages), Installed and Updates. It replaces the Packages app (src/flpackages), which stays only as the provider of flpkg-seat and...

## Source files

- [[docs/graph/files/flstore/flstore.c|src/flstore/flstore.c]] -- 2480 lines -- 106 fn
- [[docs/graph/files/flstore/flstore.h|src/flstore/flstore.h]] -- 223 lines
- [[docs/graph/files/flstore/img.c|src/flstore/img.c]] -- 312 lines -- 9 fn
- [[docs/graph/files/flstore/index.c|src/flstore/index.c]] -- 690 lines -- 22 fn
- [[docs/graph/files/flstore/store.h|src/flstore/store.h]] -- 67 lines
- [[docs/graph/files/flstore/views.c|src/flstore/views.c]] -- 1137 lines -- 36 fn

## Uses

- component [[docs/graph/components/flui|flui]] (hdr:flui.h, pkg)
- libraries: `libjpeg`, `libpng`, `libwebp`, `libxml-2.0`, `zlib`

## Talks to

- CLI [[docs/graph/components/flinstall|flinstall]]: `flinstall`

## Used by

- nothing in the repo

## Installed by

- [[docs/graph/packages/flstore|pkg/flstore]] (recipe `recipes/flstore/recipe`)

## Docs

- [[docs/manual/04-the-desktop|04-the-desktop]]
- [[docs/manual/06-apps|06-apps]]
- [[docs/manual/10-architecture|10-architecture]]
- [[docs/manual/13-packages-flpkg|13-packages-flpkg]]
- [[docs/manual/19-admin-reference|19-admin-reference]]
- [[docs/manual/25-testing|25-testing]]
- [[docs/manual/28-roadmap|28-roadmap]]
- [[docs/manual/29-glossary|29-glossary]]

## Recent changes

- `69b7b0a` Alpha A2b part 3: oversized windows fit the screen, Store sizes, search and icons for repo packages
- `b922267` Alpha A2: drag and drop, taskbar previews and pins, Snappel recording, dev mode, icon set
- `e50d5d9` Alpha A1: clipboard, PATH, exFAT saves, Store errors, Firefox maximize
- `70b0798` Round 24: apt/pacman/dnf via Podman+Distrobox, real Nix, fastfetch
- `b469866` Round 22: flpkg one command for every source, signed online repo, fixes, new docs

See also: [src/flstore/README](../../../src/flstore/README) · [04-the-desktop](../../manual/04-the-desktop.md) · [06-apps](../../manual/06-apps.md) · [10-architecture](../../manual/10-architecture.md) · [AGENT-MAP](../AGENT-MAP.md) · [INDEX](../INDEX.md)
