---
tags: [component, app]
---
# flmusic

#component #app

flmusic [--tab albums|artists|songs] [--search TEXT] [FOLDER | FILE...] flmusic --ctl play|pause|play-pause|stop|next|previous|status

## Source files

- [[docs/graph/files/flmusic/flmusic.c|src/flmusic/flmusic.c]] -- 1637 lines -- 72 fn
- [[docs/graph/files/flmusic/mpris.c|src/flmusic/mpris.c]] -- 539 lines -- 16 fn
- [[docs/graph/files/flmusic/mpris.h|src/flmusic/mpris.h]] -- 58 lines

## Uses

- component [[docs/graph/components/flui|flui]] (hdr:flui.h, hdr:fluserdir.h, pkg)
- libraries: `dbus-1`, `gstreamer-1.0`, `gstreamer-pbutils-1.0`

## Talks to

- D-Bus: `org.mpris.MediaPlayer2`

## Used by

- nothing in the repo

## Installed by

- [[docs/graph/packages/flmusic|pkg/flmusic]] (recipe `recipes/flmusic/recipe`)

## Docs

- [[docs/manual/05-keyboard-shortcuts|05-keyboard-shortcuts]]
- [[docs/manual/06-apps|06-apps]]
- [[docs/manual/10-architecture|10-architecture]]
- [[docs/manual/17-hardware-drivers|17-hardware-drivers]]
- [[docs/manual/19-admin-reference|19-admin-reference]]
- [[docs/manual/29-glossary|29-glossary]]

## Recent changes

- `9916bae` A5b: ten more languages; Hardware app translated and polished
- `80663f0` Alpha A5a: translation system and German
- `b678625` Alpha A2c part 1: web copy buttons, solid box drawing in flterm, one set of capitalized home folders
- `b922267` Alpha A2: drag and drop, taskbar previews and pins, Snappel recording, dev mode, icon set
- `d3131d5` Round 19: eject/cwd fix, app icons, server-side decorations, stride fix

See also: [src/flmusic/README](../../../src/flmusic/README) · [05-keyboard-shortcuts](../../manual/05-keyboard-shortcuts.md) · [06-apps](../../manual/06-apps.md) · [10-architecture](../../manual/10-architecture.md) · [AGENT-MAP](../AGENT-MAP.md) · [INDEX](../INDEX.md)
