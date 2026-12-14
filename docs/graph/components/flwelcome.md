---
tags: [component, app]
---
# flwelcome

#component #app

Opens at login (XDG autostart, /etc/xdg/autostart/flwelcome.desktop, run by the session script): the mascot Captain Captain, "Thanks for trying FreeLFS!", the version from /etc/os-release, how much RAM FreeLFS is using right now (from...

## Source files

- [[docs/graph/files/flwelcome/flwelcome.c|src/flwelcome/flwelcome.c]] -- 439 lines -- 15 fn

## Uses

- component [[docs/graph/components/flui|flui]] (hdr:flui.h, pkg)
- libraries: `libpng`

## Talks to

- none found

## Used by

- nothing in the repo

## Installed by

- [[docs/graph/packages/flwelcome|pkg/flwelcome]] (recipe `recipes/flwelcome/recipe`)

## Docs

- [[docs/manual/06-apps|06-apps]]
- [[docs/manual/19-admin-reference|19-admin-reference]]
- [[docs/manual/22-flui-toolkit|22-flui-toolkit]]
- [[docs/manual/24-writing-an-app|24-writing-an-app]]
- [[docs/manual/29-glossary|29-glossary]]

## Recent changes

- `9916bae` A5b: ten more languages; Hardware app translated and polished
- `80663f0` Alpha A5a: translation system and German
- `d0d0ff7` Alpha A1b: full-featured flterm, Claude Code/opencode installers, new welcome window

See also: [src/flwelcome/README](../../../src/flwelcome/README) · [06-apps](../../manual/06-apps.md) · [19-admin-reference](../../manual/19-admin-reference.md) · [22-flui-toolkit](../../manual/22-flui-toolkit.md) · [AGENT-MAP](../AGENT-MAP.md) · [INDEX](../INDEX.md)
