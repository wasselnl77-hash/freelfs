---
tags: [component, app]
---
# flsetup

#component #app

Started by `flcomp --firstboot` when /etc/keyboard.conf is missing. Every layout and variant of the system's xkb rules (a search field and a list, from /usr/share/X11/xkb/rules/evdev.lst), a preview of the keys (read from the layout...

## Source files

- [[docs/graph/files/flsetup/flsetup.c|src/flsetup/flsetup.c]] -- 120 lines -- 4 fn

## Uses

- component [[docs/graph/components/flui|flui]] (hdr:flui.h, pkg)
- libraries: none

## Talks to

- none found

## Used by

- nothing in the repo

## Installed by

- [[docs/graph/packages/flsetup|pkg/flsetup]] (recipe `recipes/flsetup/recipe`)

## Docs

- [[docs/manual/03-installing|03-installing]]
- [[docs/manual/06-apps|06-apps]]
- [[docs/manual/10-architecture|10-architecture]]
- [[docs/manual/11-boot-process|11-boot-process]]
- [[docs/manual/19-admin-reference|19-admin-reference]]
- [[docs/manual/22-flui-toolkit|22-flui-toolkit]]
- [[docs/manual/23-compositor-protocols|23-compositor-protocols]]
- [[docs/manual/29-glossary|29-glossary]]

## Recent changes

- `ed7a8e8` Alpha A4: installer keyboard list, hostname, auto-login, zram, hardware check, install log
- `071cf4c` FreeLFS: import current tree (M10 + hardware fixes + XWayland, ISO 49c5df24)

See also: [src/flsetup/README](../../../src/flsetup/README) · [03-installing](../../manual/03-installing.md) · [06-apps](../../manual/06-apps.md) · [10-architecture](../../manual/10-architecture.md) · [AGENT-MAP](../AGENT-MAP.md) · [INDEX](../INDEX.md)
