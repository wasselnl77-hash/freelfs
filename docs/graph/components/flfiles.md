---
tags: [component, app]
---
# flfiles

#component #app

flfiles [FOLDER]

## Source files

- [[docs/graph/files/flfiles/flfiles.c|src/flfiles/flfiles.c]] -- 4435 lines -- 153 fn

## Uses

- component [[docs/graph/components/flui|flui]] (hdr:flflat.h, hdr:flui.h, hdr:fluserdir.h, pkg)
- libraries: none

## Talks to

- CLI [[docs/graph/components/flarchive|flarchive]]: `flarchive`
- CLI [[docs/graph/components/flcrash|flcrash]]: `flcrash`
- CLI [[docs/graph/components/fledit|fledit]]: `fledit`
- CLI [[docs/graph/components/flmount|flmount]]: `flmount`
- CLI [[docs/graph/components/flterm|flterm]]: `flterm`

## Used by

- [[docs/graph/components/flarchive|flarchive]] (cli)

## Installed by

- [[docs/graph/packages/flfiles|pkg/flfiles]] (recipe `recipes/flfiles/recipe`)

## Docs

- [[docs/manual/01-introduction|01-introduction]]
- [[docs/manual/04-the-desktop|04-the-desktop]]
- [[docs/manual/05-keyboard-shortcuts|05-keyboard-shortcuts]]
- [[docs/manual/06-apps|06-apps]]
- [[docs/manual/10-architecture|10-architecture]]
- [[docs/manual/19-admin-reference|19-admin-reference]]
- [[docs/manual/22-flui-toolkit|22-flui-toolkit]]
- [[docs/manual/23-compositor-protocols|23-compositor-protocols]]
- [[docs/manual/24-writing-an-app|24-writing-an-app]]
- [[docs/manual/25-testing|25-testing]]
- [[docs/manual/28-roadmap|28-roadmap]]
- [[docs/manual/29-glossary|29-glossary]]

## Recent changes

- `ec089ae` Alpha A2b part 1: desktop shortcuts, pin and add from the start menu, sharp desktop corners, matching sidebar icons
- `e708042` Alpha A2c part 2: polished Files, Settings, Themes, General Manager; centred windows with title-bar icons
- `b678625` Alpha A2c part 1: web copy buttons, solid box drawing in flterm, one set of capitalized home folders
- `b922267` Alpha A2: drag and drop, taskbar previews and pins, Snappel recording, dev mode, icon set
- `b469866` Round 22: flpkg one command for every source, signed online repo, fixes, new docs

See also: [src/flfiles/README](../../../src/flfiles/README) · [01-introduction](../../manual/01-introduction.md) · [04-the-desktop](../../manual/04-the-desktop.md) · [05-keyboard-shortcuts](../../manual/05-keyboard-shortcuts.md) · [AGENT-MAP](../AGENT-MAP.md) · [INDEX](../INDEX.md)
