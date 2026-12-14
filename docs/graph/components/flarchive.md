---
tags: [component, app]
---
# flarchive

#component #app

flarchive [ARCHIVE] browse an archive flarchive --extract-here ARCHIVE... extract next to the archive, show progress, close when done flarchive --compress PATH... the new-archive page with these files and folders in it flarchive --new...

## Source files

- [[docs/graph/files/flarchive/flarchive.c|src/flarchive/flarchive.c]] -- 2070 lines -- 66 fn

## Uses

- component [[docs/graph/components/flui|flui]] (hdr:flui.h, pkg)
- libraries: `libarchive`

## Talks to

- CLI [[docs/graph/components/flfiles|flfiles]]: `flfiles`

## Used by

- [[docs/graph/components/flfiles|flfiles]] (cli)

## Installed by

- [[docs/graph/packages/flarchive|pkg/flarchive]] (recipe `recipes/flarchive/recipe`)

## Docs

- [[docs/manual/05-keyboard-shortcuts|05-keyboard-shortcuts]]
- [[docs/manual/06-apps|06-apps]]
- [[docs/manual/10-architecture|10-architecture]]
- [[docs/manual/19-admin-reference|19-admin-reference]]
- [[docs/manual/29-glossary|29-glossary]]

## Recent changes

- `9916bae` A5b: ten more languages; Hardware app translated and polished
- `80663f0` Alpha A5a: translation system and German
- `b922267` Alpha A2: drag and drop, taskbar previews and pins, Snappel recording, dev mode, icon set
- `d3131d5` Round 19: eject/cwd fix, app icons, server-side decorations, stride fix
- `ebb6a28` Round 16: laptop-test fixes, security, USB drives, persistence, desktop QoL

See also: [src/flarchive/README](../../../src/flarchive/README) · [05-keyboard-shortcuts](../../manual/05-keyboard-shortcuts.md) · [06-apps](../../manual/06-apps.md) · [10-architecture](../../manual/10-architecture.md) · [AGENT-MAP](../AGENT-MAP.md) · [INDEX](../INDEX.md)
