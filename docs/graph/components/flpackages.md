---
tags: [component, system]
---
# flpackages

#component #system

A window like flfiles: Installed and Available tabs, a search field, the package list, details with Install and Remove, a log strip with flpkg's output while a change runs, and a status bar.

## Source files

- [[docs/graph/files/flpackages/flauth-check.h|src/flpackages/flauth-check.h]] -- 249 lines -- 12 fn
- [[docs/graph/files/flpackages/flpackages.c|src/flpackages/flpackages.c]] -- 1812 lines -- 68 fn
- [[docs/graph/files/flpackages/flpkg-seat.c|src/flpackages/flpkg-seat.c]] -- 134 lines -- 2 fn

## Uses

- component [[docs/graph/components/flui|flui]] (hdr:flui.h, pkg)
- libraries: none

## Talks to

- none found

## Used by

- nothing in the repo

## Installed by

- [[docs/graph/packages/flpackages|pkg/flpackages]] (recipe `recipes/flpackages/recipe`)

## Docs

- [[docs/manual/10-architecture|10-architecture]]
- [[docs/manual/13-packages-flpkg|13-packages-flpkg]]
- [[docs/manual/15-users-security|15-users-security]]
- [[docs/manual/19-admin-reference|19-admin-reference]]
- [[docs/manual/20-building-from-source|20-building-from-source]]
- [[docs/manual/21-recipes|21-recipes]]
- [[docs/manual/25-testing|25-testing]]
- [[docs/manual/29-glossary|29-glossary]]

## Recent changes

- `9916bae` A5b: ten more languages; Hardware app translated and polished
- `7912239` Hardware app (flhw), flboot "extra" options, Czech plurals, fonts-noto-world
- `80663f0` Alpha A5a: translation system and German
- `b922267` Alpha A2: drag and drop, taskbar previews and pins, Snappel recording, dev mode, icon set
- `4b7a9cc` Round 23: security hardening

See also: [src/flpackages/README](../../../src/flpackages/README) · [10-architecture](../../manual/10-architecture.md) · [13-packages-flpkg](../../manual/13-packages-flpkg.md) · [15-users-security](../../manual/15-users-security.md) · [AGENT-MAP](../AGENT-MAP.md) · [INDEX](../INDEX.md)
