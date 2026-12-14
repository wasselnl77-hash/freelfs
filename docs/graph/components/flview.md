---
tags: [component, app]
---
# flview

#component #app

flview [--rotate N] [--zoom PERCENT] [--no-strip] [FILE|FOLDER]

## Source files

- [[docs/graph/files/flview/flview.c|src/flview/flview.c]] -- 1704 lines -- 53 fn

## Uses

- component [[docs/graph/components/flui|flui]] (hdr:flui.h, hdr:fluserdir.h, pkg)
- libraries: `libjpeg`, `libpng`, `libwebp`, `libwebpdemux`

## Talks to

- CLI [[docs/graph/components/flsettings|flsettings]]: `flsettings`

## Used by

- nothing in the repo

## Installed by

- [[docs/graph/packages/flview|pkg/flview]] (recipe `recipes/flview/recipe`)

## Docs

- [[docs/manual/05-keyboard-shortcuts|05-keyboard-shortcuts]]
- [[docs/manual/06-apps|06-apps]]
- [[docs/manual/10-architecture|10-architecture]]
- [[docs/manual/19-admin-reference|19-admin-reference]]
- [[docs/manual/21-recipes|21-recipes]]
- [[docs/manual/22-flui-toolkit|22-flui-toolkit]]
- [[docs/manual/24-writing-an-app|24-writing-an-app]]
- [[docs/manual/26-contributing|26-contributing]]
- [[docs/manual/29-glossary|29-glossary]]

## Recent changes

- `9916bae` A5b: ten more languages; Hardware app translated and polished
- `bf75b65` Manual rewrite, chapters 1-5; Images: Ctrl+W closes again
- `80663f0` Alpha A5a: translation system and German
- `b678625` Alpha A2c part 1: web copy buttons, solid box drawing in flterm, one set of capitalized home folders
- `b922267` Alpha A2: drag and drop, taskbar previews and pins, Snappel recording, dev mode, icon set

See also: [src/flview/README](../../../src/flview/README) · [05-keyboard-shortcuts](../../manual/05-keyboard-shortcuts.md) · [06-apps](../../manual/06-apps.md) · [10-architecture](../../manual/10-architecture.md) · [AGENT-MAP](../AGENT-MAP.md) · [INDEX](../INDEX.md)
