---
tags: [component, system]
---
# flinitrd

#component #system

flinitrd -- init of the FreeLFS live initramfs (src/flinitrd)

## Source files

- [[docs/graph/files/flinitrd/flinitrd.c|src/flinitrd/flinitrd.c]] -- 904 lines -- 32 fn

## Uses

- libraries: none

## Talks to

- none found

## Used by

- nothing in the repo

## Installed by

- [[docs/graph/packages/flinitrd|pkg/flinitrd]] (recipe `recipes/flinitrd/recipe`)

## Docs

- [[docs/manual/02-getting-started|02-getting-started]]
- [[docs/manual/07-files-drives-usb|07-files-drives-usb]]
- [[docs/manual/10-architecture|10-architecture]]
- [[docs/manual/11-boot-process|11-boot-process]]
- [[docs/manual/12-filesystem-layout|12-filesystem-layout]]
- [[docs/manual/13-packages-flpkg|13-packages-flpkg]]
- [[docs/manual/19-admin-reference|19-admin-reference]]
- [[docs/manual/20-building-from-source|20-building-from-source]]
- [[docs/manual/21-recipes|21-recipes]]
- [[docs/manual/28-roadmap|28-roadmap]]
- [[docs/manual/29-glossary|29-glossary]]

## Recent changes

- `ed88ef4` Alpha A2.1: boot the right ISO when a stick holds several FreeLFS ISOs
- `e62d37c` Round 21: boot stick ownership, Load into RAM, FreeBWS GPU freeze fix, flboot entries
- `ebb6a28` Round 16: laptop-test fixes, security, USB drives, persistence, desktop QoL
- `071cf4c` FreeLFS: import current tree (M10 + hardware fixes + XWayland, ISO 49c5df24)

See also: [src/flinitrd/README](../../../src/flinitrd/README) · [02-getting-started](../../manual/02-getting-started.md) · [07-files-drives-usb](../../manual/07-files-drives-usb.md) · [10-architecture](../../manual/10-architecture.md) · [AGENT-MAP](../AGENT-MAP.md) · [INDEX](../INDEX.md)
