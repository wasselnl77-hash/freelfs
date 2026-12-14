---
tags: [component, system]
---
# flinstall

#component #system

Two programs, C17, MIT.

## Source files

- [[docs/graph/files/flinstall/common.h|src/flinstall/common.h]] -- 211 lines -- 10 fn
- [[docs/graph/files/flinstall/flauth-check.h|src/flinstall/flauth-check.h]] -- 249 lines -- 12 fn
- [[docs/graph/files/flinstall/flinstall.c|src/flinstall/flinstall.c]] -- 2421 lines -- 71 fn
- [[docs/graph/files/flinstall/helper.c|src/flinstall/helper.c]] -- 3312 lines -- 100 fn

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
- [[docs/manual/09-troubleshooting|09-troubleshooting]]
- [[docs/manual/10-architecture|10-architecture]]
- [[docs/manual/12-filesystem-layout|12-filesystem-layout]]
- [[docs/manual/15-users-security|15-users-security]]
- [[docs/manual/16-networking|16-networking]]
- [[docs/manual/19-admin-reference|19-admin-reference]]
- [[docs/manual/25-testing|25-testing]]
- [[docs/manual/29-glossary|29-glossary]]

## Recent changes

- `9916bae` A5b: ten more languages; Hardware app translated and polished
- `7912239` Hardware app (flhw), flboot "extra" options, Czech plurals, fonts-noto-world
- `08af4b2` Installer: three root choices; only translated languages are offered
- `00cd080` Fix bugs from the outside test report; manual chapters 13-19
- `80663f0` Alpha A5a: translation system and German

See also: [src/flinstall/README](../../../src/flinstall/README) · [03-installing](../../manual/03-installing.md) · [06-apps](../../manual/06-apps.md) · [09-troubleshooting](../../manual/09-troubleshooting.md) · [AGENT-MAP](../AGENT-MAP.md) · [INDEX](../INDEX.md)
