---
tags: [component, system]
---
# flsnap

#component #system

flsnap keeps read-only snapshots of @ (the root subvolume) in @snapshots, which FreeLFS mounts at /.snapshots (build/50-image.sh, config/etc/fstab).

## Source files

- [[docs/graph/files/flsnap/flauth-check.h|src/flsnap/flauth-check.h]] -- 249 lines -- 12 fn
- [[docs/graph/files/flsnap/flsnap.c|src/flsnap/flsnap.c]] -- 940 lines -- 38 fn

## Uses

- libraries: none

## Talks to

- none found

## Used by

- nothing in the repo

## Installed by

- [[docs/graph/packages/flsnap|pkg/flsnap]] (recipe `recipes/flsnap/recipe`)

## Docs

- [[docs/manual/06-apps|06-apps]]
- [[docs/manual/08-settings-reference|08-settings-reference]]
- [[docs/manual/10-architecture|10-architecture]]
- [[docs/manual/11-boot-process|11-boot-process]]
- [[docs/manual/12-filesystem-layout|12-filesystem-layout]]
- [[docs/manual/13-packages-flpkg|13-packages-flpkg]]
- [[docs/manual/15-users-security|15-users-security]]
- [[docs/manual/19-admin-reference|19-admin-reference]]
- [[docs/manual/25-testing|25-testing]]
- [[docs/manual/29-glossary|29-glossary]]

## Recent changes

- `7912239` Hardware app (flhw), flboot "extra" options, Czech plurals, fonts-noto-world
- `00cd080` Fix bugs from the outside test report; manual chapters 13-19
- `4b7a9cc` Round 23: security hardening
- `1e1c899` Round 18: shutdown hardening, visible launch errors, honest tests, manual, website
- `ebb6a28` Round 16: laptop-test fixes, security, USB drives, persistence, desktop QoL

See also: [src/flsnap/README](../../../src/flsnap/README) · [06-apps](../../manual/06-apps.md) · [08-settings-reference](../../manual/08-settings-reference.md) · [10-architecture](../../manual/10-architecture.md) · [AGENT-MAP](../AGENT-MAP.md) · [INDEX](../INDEX.md)
