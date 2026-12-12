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

- [[docs/manual/01-introduction|01-introduction]]
- [[docs/manual/29-glossary|29-glossary]]

## Recent changes

- `d0d0ff7` Alpha A1b: full-featured flterm, Claude Code/opencode installers, new welcome window

See also: [src/flwelcome/README](../../../src/flwelcome/README) · [01-introduction](../../manual/01-introduction.md) · [29-glossary](../../manual/29-glossary.md) · [AGENT-MAP](../AGENT-MAP.md) · [INDEX](../INDEX.md)
