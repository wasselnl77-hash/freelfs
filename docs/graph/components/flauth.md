---
tags: [component, app]
---
# flauth

#component #app

the password prompt for root actions (setuid helper + flui dialog)

## Source files

- [[docs/graph/files/flauth/flauth-check.h|src/flauth/flauth-check.h]] -- 249 lines -- 12 fn
- [[docs/graph/files/flauth/flauth-dialog.c|src/flauth/flauth-dialog.c]] -- 146 lines -- 4 fn
- [[docs/graph/files/flauth/flauth.c|src/flauth/flauth.c]] -- 291 lines -- 8 fn

## Uses

- component [[docs/graph/components/flui|flui]] (hdr:flui.h, pkg)
- libraries: `xkbcommon`

## Talks to

- none found

## Used by

- [[docs/graph/components/flinstall|flinstall]] (cli)

## Installed by

- [[docs/graph/packages/flauth|pkg/flauth]] (recipe `recipes/flauth/recipe`)

## Docs

- [[docs/manual/06-apps|06-apps]]
- [[docs/manual/10-architecture|10-architecture]]
- [[docs/manual/12-filesystem-layout|12-filesystem-layout]]
- [[docs/manual/15-users-security|15-users-security]]
- [[docs/manual/16-networking|16-networking]]
- [[docs/manual/19-admin-reference|19-admin-reference]]
- [[docs/manual/21-recipes|21-recipes]]
- [[docs/manual/25-testing|25-testing]]
- [[docs/manual/29-glossary|29-glossary]]

## Recent changes

- `7912239` Hardware app (flhw), flboot "extra" options, Czech plurals, fonts-noto-world
- `4b7a9cc` Round 23: security hardening
- `ebb6a28` Round 16: laptop-test fixes, security, USB drives, persistence, desktop QoL

See also: [06-apps](../../manual/06-apps.md) · [10-architecture](../../manual/10-architecture.md) · [12-filesystem-layout](../../manual/12-filesystem-layout.md) · [AGENT-MAP](../AGENT-MAP.md) · [INDEX](../INDEX.md)
