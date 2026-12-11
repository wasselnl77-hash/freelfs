---
tags: [component, app]
---
# flterm

#component #app

flterm [-e COMMAND [ARGS...]] runs flsh, or the command

## Source files

- [[docs/graph/files/flterm/boxdraw.c|src/flterm/boxdraw.c]] -- 278 lines -- 8 fn
- [[docs/graph/files/flterm/boxdraw.h|src/flterm/boxdraw.h]] -- 14 lines
- [[docs/graph/files/flterm/flterm.h|src/flterm/flterm.h]] -- 123 lines
- [[docs/graph/files/flterm/keys.c|src/flterm/keys.c]] -- 312 lines -- 7 fn
- [[docs/graph/files/flterm/main.c|src/flterm/main.c]] -- 1390 lines -- 51 fn
- [[docs/graph/files/flterm/term.c|src/flterm/term.c]] -- 1475 lines -- 52 fn
- [[docs/graph/files/flterm/test-box.c|src/flterm/test-box.c]] -- 208 lines -- 6 fn
- [[docs/graph/files/flterm/test-term.c|src/flterm/test-term.c]] -- 535 lines -- 12 fn

## Uses

- component [[docs/graph/components/flui|flui]] (hdr:flui.h, pkg)
- libraries: none

## Talks to

- CLI [[docs/graph/components/flsh|flsh]]: `flsh`
- CLI [[docs/graph/components/freebws|freebws]]: `freebws`

## Used by

- [[docs/graph/components/flfiles|flfiles]] (cli)
- [[docs/graph/components/flpanel|flpanel]] (cli)

## Installed by

- [[docs/graph/packages/flterm|pkg/flterm]] (recipe `recipes/flterm/recipe`)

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
- [[docs/manual/28-roadmap|28-roadmap]]
- [[docs/manual/29-glossary|29-glossary]]

## Recent changes

- `56ca731` Alpha A3.1: terminal drag-scroll, blinking caret, charger notice, flsh tilde
- `e708042` Alpha A2c part 2: polished Files, Settings, Themes, General Manager; centred windows with title-bar icons
- `b678625` Alpha A2c part 1: web copy buttons, solid box drawing in flterm, one set of capitalized home folders
- `b922267` Alpha A2: drag and drop, taskbar previews and pins, Snappel recording, dev mode, icon set
- `d0d0ff7` Alpha A1b: full-featured flterm, Claude Code/opencode installers, new welcome window

See also: [src/flterm/README](../../../src/flterm/README) · [01-introduction](../../manual/01-introduction.md) · [04-the-desktop](../../manual/04-the-desktop.md) · [05-keyboard-shortcuts](../../manual/05-keyboard-shortcuts.md) · [AGENT-MAP](../AGENT-MAP.md) · [INDEX](../INDEX.md)
