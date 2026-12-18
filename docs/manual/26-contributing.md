# 26. Contributing

> How to report a problem so that it can be fixed, how to take part in the project, and the rules for code, commits and
> licensing. For people who want to send a change, a report, a translation or a piece of documentation.

## In this chapter
- [Ways to take part](#ways-to-take-part)
- [Reporting a problem](#reporting-a-problem)
- [Getting the code](#getting-the-code)
- [Before you send a change](#before-you-send-a-change)
- [Code style](#code-style)
- [Commit messages](#commit-messages)
- [Licence](#licence)
- [Security reports](#security-reports)

## Ways to take part

FreeLFS is pre-alpha. Things break, and the tree changes without notice. The help that is most useful right now, roughly from
the easiest to the hardest:

| What | How |
|---|---|
| Test on a real computer | Run the live ISO on a spare machine (never a disk you need), and report what happens. Hardware that has not been tried yet is the most useful. See [chapter 17](17-hardware-drivers.md). |
| Report a bug | Open an issue with a `flreport` file attached. See [Reporting a problem](#reporting-a-problem). |
| Translate | Add a language to the desktop. See [docs/TRANSLATING.md](../TRANSLATING.md). German is complete; the other languages of the installer are open. |
| Write documentation | The manual is in `docs/manual/`. Each chapter is a Markdown file that follows `docs/manual/STYLE.md`. |
| Fix a bug | Build the system ([chapter 20](20-building-from-source.md)), change the code, run the tests ([chapter 25](25-testing.md)), and send the change. |
| Improve FreeBWS | FreeBWS is a community project inside the main repository. See [FreeBWS](#freebws-help-wanted) below and [chapter 27](27-freebws-internals.md). |

The project is at `github.com/wasselnl77-hash/freelfs`. The issue tracker is on the same page. The web pages are in `site/`
(`index.html`, `download.html`, `testers.html` and `docs.html`).

To apply as a contributor, open an issue titled "Contributor application". The download and testers pages link to a prefilled
form: `github.com/wasselnl77-hash/freelfs/issues/new?title=Contributor%20application`. Say what you want to work on (code,
testing, translations or documentation) and what you can do. The repository does not describe how applications are reviewed.

## Reporting a problem

A report that says "it does not work" cannot be acted on. A report that says what you did, what happened and what you expected
can. Use these steps:

1. Collect a report of the machine. Open the Terminal and run `flreport`, or use **Settings > About > Save a report**. In the
   installer, a failed install shows **Save report**. The report is a `.tar.gz` file in your home folder (`~/freelfs-report-*.tar.gz`),
   and the command prints its path. It takes about ten seconds.
2. On the live system, the home folder is in RAM. Copy the report to a USB stick in Files before you shut down.
3. Open an issue at `github.com/wasselnl77-hash/freelfs/issues/new`. A GitHub account is needed.
4. Attach the report file. Include the hardware (model, graphics chip, Wi-Fi chip, memory), the steps you took, what happened,
   and what you expected. Say whether the same thing happens in a virtual machine, if you know.
5. Name the image you used, for example `freelfs-live-a5a.iso`, from the release page.

`flreport` collects the summary of the machine, the logs, the hardware list, the network state and the configuration files.
It does not collect passwords, Wi-Fi keys, browser history or bookmarks. The report does contain network names, device IDs and
MAC addresses, so look at it before you post it. Chapter 9 explains the report's contents and the logs.

Useful details for a report:

- A program started from the menu writes its own messages to `~/.local/state/freelfs/log/NAME.log`. Quote the error text.
- The desktop writes `flcomp.log` in `$XDG_RUNTIME_DIR` (the current session) and `flcomp.log.1` (the one before it).
- For a FreeBWS problem, the browser writes `~/.cache/freebws/log`. Attach it next to the report.

## Getting the code

```sh
git clone https://github.com/wasselnl77-hash/freelfs.git
cd freelfs
```

The development branch is `main`. Build the system as [chapter 20](20-building-from-source.md) describes. It runs as a normal user,
and a first build takes hours.

When you work on one program, build only that program in its own folder. Read the program's `README` first:

```sh
cd src/flview
make
make check
```

On an installed FreeLFS, the developer mode sets up the same tools for you. `fldev setup` installs git and the toolchain packages
that are missing. `fldev build NAME` builds one component from the clone in `~/src/freelfs`. See
[chapter 13](13-packages-flpkg.md) for the developer mode.

Build output is not committed. The `.gitignore` file lists object files, binaries, Python caches and PPM pictures, and the signing
keys. Check `git status` before each commit.

## Before you send a change

- The code builds without warnings. The Makefiles use `-std=c17 -D_GNU_SOURCE -Wall -Wextra`. Some programs add more flags, for
  example `-Wshadow` in `flcomp`.
- The program's headless test passes: `make check` in its folder ([chapter 25](25-testing.md)).
- If the change touches the session, the image or the installer, run the QEMU suite that covers it. A pass in QEMU is not a pass
  on real hardware ([chapter 25](25-testing.md), the section on what QEMU cannot prove). Say which tests you ran and which hardware
  you did not test.
- A visual change comes with a screenshot that you have looked at. The project keeps screenshots under `docs/` (for example
  `docs/m7/`).
- A recipe change raises its `release=` value, and the recipe still builds on its own (`flpkg build --nocheck NAME`, see
  [chapter 21](21-recipes.md)).
- The documentation is updated with the change. A new key in `desktop.conf` goes into the program's `README` and
  [chapter 23](23-compositor-protocols.md) when it touches the compositor.
- Nothing from your own `~/.config` or a token file is in the change.

## Code style

The tree has a style. Read a file of the program you change and follow it.

### C

- **Tabs** for indentation, 8 columns wide. Continuation lines use tabs too.
- **Braces.** A function's opening brace goes on its own line. The brace of a control statement stays on the same line. A single
  statement under `if` or `for` may have no braces.
- **Header.** Every source file starts with a comment that names the file, says what it does, and carries the licence line:

  ```c
  /* flview -- the FreeLFS image viewer ("Images")
   * SPDX-License-Identifier: Apache-2.0
   *
   * What the file does, in a few lines.
   */
  ```

  Most source files carry this line. A new file needs it too.
- **Names.** Lower case with underscores. The public API of libflui uses the `fl_` prefix (`fl_button`, `fl_win_new`). Enumerators
  are upper case. Everything that is not public is `static`.
- **Public functions of libflui** are declared in `flui.h` with a comment on what they return ([chapter 22](22-flui-toolkit.md)).
- **Errors.** Return `0` for success and `-1` (or a `NULL` pointer) for failure, and set `errno`. A program puts its own name in front
  of a message: `flview: cannot connect to a Wayland compositor`.
- **Bounded strings.** Use `snprintf` with `sizeof` for buffers. Do not use `sprintf` or `strcpy` on a buffer whose size you did not
  check. Check the length of file contents before you draw or print them.
- **Comments** explain why, not what the next line does. A long rationale goes in the header or in the program's `README`.
- **Portability.** The code is C17 on Linux with glibc. Keep it free of x86-only assumptions, because other architectures are a
  later goal ([chapter 28](28-roadmap.md)).
- **Memory.** The 1 GB target is part of the design ([chapter 18](18-performance-ram.md) and `docs/RAM-PROFILE.md`). Do not add an idle
  cost (a timer that wakes every second, a large copy in memory) without a reason written in the code.

### Shell, Python and recipes

- **Shell scripts in `build/`** start with `#!/bin/bash` and `set -euo pipefail`. Shared functions are in `build/lib.sh`, and
  settings in `build/config.sh`. A stage writes a stamp when a step is done, so a stage can resume ([chapter 20](20-building-from-source.md)).
  Quote every variable.
- **Python in `build/` and the tests** uses `#!/usr/bin/env python3`. Tools that generate files run as `python3 -I`, the isolated mode,
  so a file in the working folder cannot replace a module.
- **Recipes** in `recipes/` follow an existing recipe. Keep the field order of the others. A recipe has one `summary` line, one
  `license` line and a checksum for every source ([chapter 21](21-recipes.md)).
- **Documentation** uses plain English and short sentences. Say what is verified and what is not. Mark a planned thing as planned.
- **Look and feel.** The desktop is flat: square corners, no gradients, no shadows, and no emoji in the interface. The colours come from the
  tokens of libflui (`flpalette.h`), not from literal values ([chapter 22](22-flui-toolkit.md)). The palette and rules are in
  `docs/AGENT-RULES.md`.

## Commit messages

Look at `git log` before you write one. The tree uses two forms:

- A subject line that names the area and the change, for example `Workspaces UI: Settings > Workspaces page, pager right-click menu`
  or `README: pre-alpha warning`.
- A blank line, then a short body. The body says what changed in each part, what is known to be missing, which tests ran, and which
  hardware was not tested. Write it for the reviewer.

Keep the subject short. An optional `Co-Authored-By:` line is fine on a commit that an AI assistant helped write.

## Licence

- FreeLFS's own code is under the **Apache License 2.0** (the `LICENSE` file). The `NOTICE` file credits FreeLFS
  ("Copyright 2026 wasselnl77-hash and the FreeLFS contributors"): anyone who redistributes FreeLFS or a work based on it must
  keep it and mark the files they changed. Releases up to preview-20261214-a5b were MIT and stay available under MIT.
  Each source file carries `SPDX-License-Identifier: Apache-2.0`. Put that line in every new file.
- A contribution is made under the same licence. The repository has no separate contributor licence agreement.
- Third-party software keeps its own licence. Each recipe names it in the `license=` field (for example `Zlib`, `GPL-2.0-only`
  or `BSD-3-Clause`). Keep those fields correct when you change a recipe.
- Data that comes from elsewhere says where it comes from. The world map (`src/flui/worldmap_data.c`) is generated from Natural Earth data.
  The DSSL support (`src/libdssl`) follows the MIT-licensed DSSL project (see `src/libdssl/README`).
- Do not copy code from a project whose licence does not let you ship it. Ask in the issue tracker first.

## Security reports

`docs/SECURITY.md` describes what is protected and how known vulnerabilities are tracked. The tools are `build/cve-check.py`
and `build/cve-kernel.py`, with the reports `docs/CVE-REPORT.md` and `docs/CVE-KERNEL.md`. The repository does not name a
private channel for reporting a vulnerability.

Until one is named, do not post exploit details in a public issue. Open an issue that says a security problem needs a
private contact, and wait for a reply.

## FreeBWS (help wanted)

FreeBWS (`src/freebws`, the browser on WPE WebKit) is a community project inside the main repository. Firefox (Flatpak) is the
recommended browser for everyday use. FreeBWS is the light browser for computers with 1 GB of RAM.

Useful help on FreeBWS:

- **Reproduce a bug on a real site.** Write the address, what you did, what you expected and what happened. Attach the browser log
  and `flreport`.
- **Test a sign-in.** The Google sign-in and Cloudflare's check are not yet verified on real hardware ([chapter 27](27-freebws-internals.md),
  Known limits).
- **Work on a listed gap.** Find in page, history, zoom and a private window are not there yet ([chapter 27](27-freebws-internals.md)).

The architecture and the known bugs are in [chapter 27](27-freebws-internals.md). A separate `docs/CONTRIBUTING-freebws.md` is planned
but does not exist yet. The labels "help wanted" and "good first issue" for FreeBWS issues are planned.

## Translations

The desktop, its programs and the installer can show text in the languages the installer offers. German is complete. The other
languages are open. [docs/TRANSLATING.md](../TRANSLATING.md) describes the catalogue files, the tools
(`build/i18n-extract.py`, `build/i18n-check.py`, `build/i18n-compile.py`) and the steps for a new language. Translators need no
programming knowledge for the `.po` files, but they do need to test the result on the desktop.

## See also
- [Chapter 20: Building from source](20-building-from-source.md), for the build the patches are tested against.
- [Chapter 25: Testing](25-testing.md), for the tests and what QEMU cannot prove.
- [Chapter 24: Writing an app](24-writing-an-app.md), for a new program.
- [docs/AGENT-RULES.md](../AGENT-RULES.md), the rules that the project's automated agents follow.
- [docs/SECURITY.md](../SECURITY.md), for security tracking.
