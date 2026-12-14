---
tags: [component, app]
---
# fllock

#component #app

A big clock, the date, your name and a password field on a plain screen. Super+L, the panel's Lock button and closing the lid lock the screen.

## Source files

- [[docs/graph/files/fllock/fl-shell-client-protocol.h|src/fllock/fl-shell-client-protocol.h]] -- 867 lines (generated)
- [[docs/graph/files/fllock/fl-shell-protocol.c|src/fllock/fl-shell-protocol.c]] -- 105 lines (generated)
- [[docs/graph/files/fllock/fllock-check.c|src/fllock/fllock-check.c]] -- 135 lines -- 3 fn
- [[docs/graph/files/fllock/fllock.c|src/fllock/fllock.c]] -- 415 lines -- 10 fn

## Uses

- component [[docs/graph/components/flui|flui]] (hdr:flui.h, pkg)
- libraries: `wayland-client`

## Talks to

- Wayland: `fl_shell`

## Used by

- nothing in the repo

## Installed by

- [[docs/graph/packages/fllock|pkg/fllock]] (recipe `recipes/fllock/recipe`)

## Docs

- [[docs/manual/10-architecture|10-architecture]]
- [[docs/manual/15-users-security|15-users-security]]
- [[docs/manual/19-admin-reference|19-admin-reference]]
- [[docs/manual/23-compositor-protocols|23-compositor-protocols]]
- [[docs/manual/29-glossary|29-glossary]]

## Recent changes

- `80663f0` Alpha A5a: translation system and German
- `98173e1` Alpha A3 part 1: sleep, lid, power button, battery actions, menus at the pointer
- `b922267` Alpha A2: drag and drop, taskbar previews and pins, Snappel recording, dev mode, icon set
- `4b7a9cc` Round 23: security hardening
- `6a1e3de` Round 12: RAM trim, live store, desktop icons, small fixes, security ops

See also: [src/fllock/README](../../../src/fllock/README) · [10-architecture](../../manual/10-architecture.md) · [15-users-security](../../manual/15-users-security.md) · [19-admin-reference](../../manual/19-admin-reference.md) · [AGENT-MAP](../AGENT-MAP.md) · [INDEX](../INDEX.md)
