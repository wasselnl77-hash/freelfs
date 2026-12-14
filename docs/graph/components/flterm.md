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

- [[docs/manual/05-keyboard-shortcuts|05-keyboard-shortcuts]]
- [[docs/manual/06-apps|06-apps]]
- [[docs/manual/10-architecture|10-architecture]]
- [[docs/manual/19-admin-reference|19-admin-reference]]
- [[docs/manual/22-flui-toolkit|22-flui-toolkit]]
- [[docs/manual/29-glossary|29-glossary]]

## Recent changes

- `9916bae` A5b: ten more languages; Hardware app translated and polished
- `80663f0` Alpha A5a: translation system and German
- `56ca731` Alpha A3.1: terminal drag-scroll, blinking caret, charger notice, flsh tilde
- `e708042` Alpha A2c part 2: polished Files, Settings, Themes, General Manager; centred windows with title-bar icons
- `b678625` Alpha A2c part 1: web copy buttons, solid box drawing in flterm, one set of capitalized home folders

See also: [src/flterm/README](../../../src/flterm/README) · [05-keyboard-shortcuts](../../manual/05-keyboard-shortcuts.md) · [06-apps](../../manual/06-apps.md) · [10-architecture](../../manual/10-architecture.md) · [AGENT-MAP](../AGENT-MAP.md) · [INDEX](../INDEX.md)
