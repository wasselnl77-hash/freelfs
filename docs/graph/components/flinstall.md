---
tags: [component, system]
---
# flinstall

#component #system

Two programs, C17, MIT.

## Source files

- [[docs/graph/files/flinstall/common.h|src/flinstall/common.h]] -- 211 lines -- 10 fn
- [[docs/graph/files/flinstall/flauth-check.h|src/flinstall/flauth-check.h]] -- 248 lines -- 12 fn
- [[docs/graph/files/flinstall/flinstall.c|src/flinstall/flinstall.c]] -- 2307 lines -- 68 fn
- [[docs/graph/files/flinstall/helper.c|src/flinstall/helper.c]] -- 3309 lines -- 100 fn

## Uses

- component [[docs/graph/components/flsettings|flsettings]] (hdr:wifi.h)
- component [[docs/graph/components/flui|flui]] (hdr:flui.h, pkg)
- libraries: `dbus-1`

## Talks to

- CLI [[docs/graph/components/flauth|flauth]]: `flauth`

## Used by

- [[docs/graph/components/flstore|flstore]] (cli)

## Installed by

- [[docs/graph/packages/flinstall|pkg/flinstall]] (recipe `recipes/flinstall/recipe`)

## Docs

- [[docs/manual/03-installing|03-installing]]
- [[docs/manual/06-apps|06-apps]]
- [[docs/manual/10-architecture|10-architecture]]
- [[docs/manual/11-boot-process|11-boot-process]]
- [[docs/manual/12-filesystem-layout|12-filesystem-layout]]
- [[docs/manual/15-users-security|15-users-security]]
- [[docs/manual/16-networking|16-networking]]
- [[docs/manual/19-admin-reference|19-admin-reference]]
- [[docs/manual/25-testing|25-testing]]
- [[docs/manual/28-roadmap|28-roadmap]]
- [[docs/manual/29-glossary|29-glossary]]

## Recent changes

- `ed7a8e8` Alpha A4: installer keyboard list, hostname, auto-login, zram, hardware check, install log
- `b678625` Alpha A2c part 1: web copy buttons, solid box drawing in flterm, one set of capitalized home folders
- `b922267` Alpha A2: drag and drop, taskbar previews and pins, Snappel recording, dev mode, icon set
- `70b0798` Round 24: apt/pacman/dnf via Podman+Distrobox, real Nix, fastfetch
- `4b7a9cc` Round 23: security hardening

See also: [src/flinstall/README](../../../src/flinstall/README) · [03-installing](../../manual/03-installing.md) · [06-apps](../../manual/06-apps.md) · [10-architecture](../../manual/10-architecture.md) · [AGENT-MAP](../AGENT-MAP.md) · [INDEX](../INDEX.md)
