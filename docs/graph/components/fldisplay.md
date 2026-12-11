---
tags: [component, app]
---
# fldisplay

#component #app

list and change display outputs through flcomp (fl_shell 9)

## Source files

- [[docs/graph/files/fldisplay/fl-shell-client-protocol.c|src/fldisplay/fl-shell-client-protocol.c]] -- 105 lines (generated)
- [[docs/graph/files/fldisplay/fl-shell-client-protocol.h|src/fldisplay/fl-shell-client-protocol.h]] -- 867 lines (generated)
- [[docs/graph/files/fldisplay/fldisplay.c|src/fldisplay/fldisplay.c]] -- 285 lines -- 13 fn

## Uses

- libraries: `wayland-client`

## Talks to

- Wayland: `fl_shell`

## Used by

- [[docs/graph/components/flpanel|flpanel]] (cli)
- [[docs/graph/components/flsettings|flsettings]] (cli)

## Installed by

- [[docs/graph/packages/fldisplay|pkg/fldisplay]] (recipe `recipes/fldisplay/recipe`)

## Docs

- [[docs/manual/06-apps|06-apps]]
- [[docs/manual/10-architecture|10-architecture]]
- [[docs/manual/12-filesystem-layout|12-filesystem-layout]]
- [[docs/manual/15-users-security|15-users-security]]
- [[docs/manual/17-hardware-drivers|17-hardware-drivers]]
- [[docs/manual/19-admin-reference|19-admin-reference]]
- [[docs/manual/23-compositor-protocols|23-compositor-protocols]]
- [[docs/manual/25-testing|25-testing]]
- [[docs/manual/29-glossary|29-glossary]]

## Recent changes

- `98173e1` Alpha A3 part 1: sleep, lid, power button, battery actions, menus at the pointer
- `b922267` Alpha A2: drag and drop, taskbar previews and pins, Snappel recording, dev mode, icon set
- `18b0ace` Round 17: Bluetooth, printing, display settings, night light, desktop QoL

See also: [06-apps](../../manual/06-apps.md) · [10-architecture](../../manual/10-architecture.md) · [12-filesystem-layout](../../manual/12-filesystem-layout.md) · [AGENT-MAP](../AGENT-MAP.md) · [INDEX](../INDEX.md)
