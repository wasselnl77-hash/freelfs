---
tags: [component, app]
---
# snappel

#component #app

Takes pictures of the screen through flcomp's fl_screencopy protocol, lets you annotate them, and saves them to ~/pictures/screenshots (snappel-YYYY-MM-DD-HHMMSS.png) or the clipboard.

## Source files

- [[docs/graph/files/snappel/cap.c|src/snappel/cap.c]] -- 301 lines -- 20 fn
- [[docs/graph/files/snappel/cap.h|src/snappel/cap.h]] -- 29 lines
- [[docs/graph/files/snappel/fl-screencopy-client-protocol.h|src/snappel/fl-screencopy-client-protocol.h]] -- 366 lines (generated)
- [[docs/graph/files/snappel/fl-screencopy-protocol.c|src/snappel/fl-screencopy-protocol.c]] -- 78 lines (generated)
- [[docs/graph/files/snappel/img.c|src/snappel/img.c]] -- 314 lines -- 19 fn
- [[docs/graph/files/snappel/img.h|src/snappel/img.h]] -- 35 lines
- [[docs/graph/files/snappel/rec.c|src/snappel/rec.c]] -- 540 lines -- 21 fn
- [[docs/graph/files/snappel/rec.h|src/snappel/rec.h]] -- 49 lines
- [[docs/graph/files/snappel/snappel.c|src/snappel/snappel.c]] -- 1604 lines -- 62 fn

## Uses

- component [[docs/graph/components/flui|flui]] (hdr:flui.h, hdr:fluserdir.h, pkg)
- libraries: `libpng`, `wayland-client`

## Talks to

- CLI [[docs/graph/components/flpanel|flpanel]]: `flnotify`
- Wayland: `fl_screencopy_frame`, `fl_screencopy_manager`, `wl_data_device_manager`, `wl_seat`, `wl_shm`

## Used by

- [[docs/graph/components/flcomp|flcomp]] (cli)
- [[docs/graph/components/flpanel|flpanel]] (hdr)

## Installed by

- [[docs/graph/packages/snappel|pkg/snappel]] (recipe `recipes/snappel/recipe`)

## Docs

- [[docs/manual/05-keyboard-shortcuts|05-keyboard-shortcuts]]
- [[docs/manual/06-apps|06-apps]]
- [[docs/manual/10-architecture|10-architecture]]
- [[docs/manual/13-packages-flpkg|13-packages-flpkg]]
- [[docs/manual/19-admin-reference|19-admin-reference]]
- [[docs/manual/23-compositor-protocols|23-compositor-protocols]]
- [[docs/manual/25-testing|25-testing]]
- [[docs/manual/27-freebws-internals|27-freebws-internals]]
- [[docs/manual/29-glossary|29-glossary]]

## Recent changes

- `b678625` Alpha A2c part 1: web copy buttons, solid box drawing in flterm, one set of capitalized home folders
- `b922267` Alpha A2: drag and drop, taskbar previews and pins, Snappel recording, dev mode, icon set
- `b469866` Round 22: flpkg one command for every source, signed online repo, fixes, new docs
- `d3131d5` Round 19: eject/cwd fix, app icons, server-side decorations, stride fix
- `071cf4c` FreeLFS: import current tree (M10 + hardware fixes + XWayland, ISO 49c5df24)

See also: [src/snappel/README](../../../src/snappel/README) · [05-keyboard-shortcuts](../../manual/05-keyboard-shortcuts.md) · [06-apps](../../manual/06-apps.md) · [10-architecture](../../manual/10-architecture.md) · [AGENT-MAP](../AGENT-MAP.md) · [INDEX](../INDEX.md)
