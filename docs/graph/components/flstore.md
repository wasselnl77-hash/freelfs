---
tags: [component, app]
---
# flstore

#component #app

One window: Explore (home with featured apps, recently updated apps, eight categories, search, FreeLFS packages), Installed and Updates. It replaces the Packages app (src/flpackages), which stays only as the provider of flpkg-seat and...

## Source files

- [[docs/graph/files/flstore/flstore.c|src/flstore/flstore.c]] -- 2487 lines -- 107 fn
- [[docs/graph/files/flstore/flstore.h|src/flstore/flstore.h]] -- 223 lines
- [[docs/graph/files/flstore/img.c|src/flstore/img.c]] -- 312 lines -- 9 fn
- [[docs/graph/files/flstore/index.c|src/flstore/index.c]] -- 690 lines -- 22 fn
- [[docs/graph/files/flstore/store.h|src/flstore/store.h]] -- 67 lines
- [[docs/graph/files/flstore/views.c|src/flstore/views.c]] -- 1141 lines -- 36 fn

## Uses

- component [[docs/graph/components/flui|flui]] (hdr:flui.h, pkg)
- libraries: `libjpeg`, `libpng`, `libwebp`, `libxml-2.0`, `zlib`

## Talks to

- CLI [[docs/graph/components/flinstall|flinstall]]: `flinstall`

## Used by

- nothing in the repo

## Installed by

- [[docs/graph/packages/flstore|pkg/flstore]] (recipe `recipes/flstore/recipe`)

## Docs

- [[docs/manual/06-apps|06-apps]]
- [[docs/manual/10-architecture|10-architecture]]
- [[docs/manual/13-packages-flpkg|13-packages-flpkg]]
- [[docs/manual/18-performance-ram|18-performance-ram]]
- [[docs/manual/19-admin-reference|19-admin-reference]]
- [[docs/manual/29-glossary|29-glossary]]

## Recent changes

- `9916bae` A5b: ten more languages; Hardware app translated and polished
- `80663f0` Alpha A5a: translation system and German
- `cc2624a` Repo Store icons as flat icon-NAME.png assets; m32-run.sh fills in @HERE@
- `69b7b0a` Alpha A2b part 3: oversized windows fit the screen, Store sizes, search and icons for repo packages
- `b922267` Alpha A2: drag and drop, taskbar previews and pins, Snappel recording, dev mode, icon set

See also: [src/flstore/README](../../../src/flstore/README) · [06-apps](../../manual/06-apps.md) · [10-architecture](../../manual/10-architecture.md) · [13-packages-flpkg](../../manual/13-packages-flpkg.md) · [AGENT-MAP](../AGENT-MAP.md) · [INDEX](../INDEX.md)
