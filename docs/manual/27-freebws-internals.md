# 27. FreeBWS internals

> How the Web Browser (FreeBWS) is built: the processes, how a page reaches the screen, the ad blocker, the sandbox, the settings
> file and the known limits. For developers and testers who work on the browser or want to know why it behaves as it does.

## In this chapter
- [What FreeBWS is](#what-freebws-is)
- [Architecture](#architecture)
- [How a page reaches the screen](#how-a-page-reaches-the-screen)
- [Tabs and discarding](#tabs-and-discarding)
- [The ad blocker](#the-ad-blocker)
- [The web process sandbox](#the-web-process-sandbox)
- [Settings and environment](#settings-and-environment)
- [Known limits](#known-limits)

## What FreeBWS is

The Web Browser (FreeBWS) is the browser that comes with FreeLFS. Its program is `freebws`, and its source is in `src/freebws`.
It uses WPE WebKit (the `wpewebkit`, `libwpe` and `wpebackend-fdo` packages) to draw pages. Its window, toolbar and tabs are
drawn with libflui ([chapter 22](22-flui-toolkit.md)). The browser is light, so it can run on a computer with 1 GB of RAM.
Firefox from Flatpak is the better choice for everyday browsing.

The source is about 7,400 lines of C in `src/freebws`:

| File | What it holds |
|---|---|
| `freebws.c` | the main program: window, toolbar, tabs, WebKit setup, the watchdogs, the sandbox probe, the menus, the command line |
| `adblock.c` | the browser side of the ad blocker: loads the compiled rules, adds cosmetic CSS and scripts per site, updates the lists |
| `abp.c` | converts ABP filter lists (EasyList and similar) to WebKit content rules, cosmetic rules and scriptlets |
| `abpconv.c` | a command line tool around `abp.c` (`freebws-abpconv`) |
| `pages.c` | the internal `freebws://` pages and their message bridge |
| `downloads.c` | the download list and its panel |
| `bookmarks.c` | bookmarks, folders, and the import of an HTML export |
| `tabstrip.c` | the tab row |
| `popup.c`, `shm.c` | a small popup surface, and the copy of a frame into a shared memory buffer |
| `config.c` | the settings file and the directories |
| `data/` | the internal pages, the test pages, the scripts and the filter lists |
| `src/libdssl` | the native DSSL style library ([section 6](#dssl-native-styles)) |

The recipe is `recipes/freebws`, in the `desktop` group. The Makefile in `src/freebws` uses pkg-config for `flui`,
`wayland-client`, `wpe-webkit-2.0`, `wpebackend-fdo-1.0`, `glib-2.0`, `dssl`, `libsoup-3.0`, `egl` and `gbm`.

## Architecture

```
 freebws (UI process, one per window)                       flcomp
 +-------------------------------------------------+        +----------------+
 | libflui window: tab row, toolbar, progress      |        | the screen     |
 | the page: a wl_subsurface of that window  <-----+--------+ (shm or dmabuf |
 | WebKit: one WebKitWebContext, one network       |  wl_   | buffers)       |
 | process, one WebKitWebView per tab              |  subsurface +----------------+
 | wpebackend-fdo: a private Wayland display       |
 +-----|--------------------------------------------+
       | IPC
 +-----v----------------------------+   +-----------------------------+
 | web process (per site or tab),   |   | network process             |
 | in the bubblewrap sandbox        |   | not sandboxed by WebKit:    |
 | ([section 9](#the-web-process-sandbox)) |   | cache, cookies, downloads   |
 +----------------------------------+   +-----------------------------+
```

- The **UI process** is `freebws`. Its main loop is GLib's. libflui runs inside it as a GSource (`fl_app_prepare` and
  `fl_app_dispatch`), so WebKit's signals and the toolkit's input run on one thread.
- Each tab is a `WebKitWebView`. All tabs share one `WebKitWebContext` and one network process.
- The **web processes** render the pages. Each runs in WebKit's bubblewrap sandbox when that works on the machine.
- The **network process** is not sandboxed by WebKit. It writes the cache, the cookies and the downloads.
- WebKit draws each page into a private Wayland display that `wpebackend-fdo` runs inside `freebws`. `freebws` takes each finished
  frame and passes it to `flcomp` ([section 3](#how-a-page-reaches-the-screen)).

## How a page reaches the screen

The active tab's frames are passed on in one of two ways:

- **shm.** The pixels are copied into a `wl_shm` buffer of the window's subsurface. This is the path without a GPU (llvmpipe).
- **dmabuf.** The GPU buffer's file descriptors are passed to `flcomp` through `zwp_linux_dmabuf_v1`. There is no copy in
  `freebws`. `flcomp` reads the buffer ([chapter 23](23-compositor-protocols.md)).

`freebws` chooses dmabuf when `flcomp` announces tiled modifiers and has written `$XDG_RUNTIME_DIR/flcomp-dmabuf-planes`. Otherwise it
chooses shm. You can force one with `buffers=shm|dmabuf` in the config or `FREEBWS_BUFFERS=shm|dmabuf`. `FREEBWS_RENDER_NODE` picks
the render node (for example `/dev/dri/renderD129`).

In dmabuf mode, `wpebackend-fdo` gets an EGL display of its own, on GBM over `/dev/dri/renderD*`. Only then does the web process
find `zwp_linux_dmabuf_v1` and draw with the GPU.

**Watchdogs.** Two watchdogs protect the user from a frozen page:

- A **frame watchdog** runs once a second on the dmabuf path. If a page has been loading for 8 seconds and shows no new frame for
  5 seconds, `freebws` writes `buffers=shm` to the config and starts again on the CPU path, with the same page. A page that is at
  rest is not a fault. If the GPU path delivers no frame at all in 12 seconds, the same fallback runs.
- A **hang watchdog** ends the web process of a tab that loads and shows no progress for 30 seconds. The tab then reloads once,
  and at most twice in all. It is on by default only when the tabs share one web process, that is on machines under 3 GB of RAM.
  `FREEBWS_HANGKILL=1` or `0` decides it.

Only the active tab's frames are shown. In shm mode the last frame of a tab is kept, so the tab shows something while its page repaints
after a switch.

Testing on the GPU path: the README records a run on a Radeon 610M (radeonsi, DCC buffers) in a headless `flcomp`, and a run in QEMU
with virgl (`virtio-vga-gl`). Those runs are not a test on a real laptop.

## Tabs and discarding

- **Limit.** Up to 24 tabs (`MAX_TABS` in `freebws.c`). At 24, the oldest background tab that is not loading is closed. It stays in the
  reopen list (Ctrl+Shift+T). If there is no such tab, a notice says so.
- **Popups.** `target=_blank` and `window.open` open a tab in front, related to the page that opened it. So `window.opener` and
  `postMessage` work for sign-in popups. Ctrl+click and middle-click open a link in the background. `window.close()` closes the popup
  and selects the page that opened it.
- **Discarding.** A background tab that has not been looked at for 30 minutes is discarded. So is the oldest background tab when less than
  a fifth of the memory is free (at most 384 MB). A discarded tab loses its web view and keeps its back and forward list. Selecting it
  loads the page again, and the scroll position and form input are lost. A loading tab, a tab that plays audio, and the opener of an open
  popup are never discarded. `FREEBWS_DISCARD_IDLE` (seconds, `0` turns it off) and `FREEBWS_DISCARD_MB` change the limits.
- **Throttling.** WebKit sees background tabs as hidden and throttles them.
- **Tab row** (`tabstrip.c`). A spinner marks a loading tab. A dimmer title marks a discarded one. The active or hovered tab shows a close
  button.

## The ad blocker

The ad blocker is on by default. It blocks requests, hides page elements, and runs small scripts on some sites.

- **Lists.** EasyList, EasyPrivacy and the uBlock filters. A snapshot is in `/usr/share/freebws/lists`, with the licences in a
  `LICENSES` file there. A newer copy is downloaded weekly into `~/.local/share/freebws/adblock/lists`.
  `freebws --adblock-update` downloads it now.
- **Conversion (`abp.c`).** ABP filter syntax becomes three things:
  - network rules: WebKit content rules, compiled by WebKit's content rule list store in chunks;
  - cosmetic rules: CSS selectors, kept in a generic list (for all sites) and a per-site list;
  - scriptlets: small JavaScript for some sites, including an advertisement remover for YouTube.

  The file `adblock/state` records which lists the compiled rules came from. A changed list triggers a rebuild.
- **First start.** The rules are built in a child process. This takes about 10 seconds and uses about 400 MB for a moment. Pages wait
  for it. The navigation waits behind a gate for up to 120 seconds (`GATE_TIMEOUT_S` in `adblock.c`). After that, pages load without the
  filters until they are ready.
- **Each navigation.** `adblock.c` builds the style sheet and the script for the page's host and swaps them in. A host's sheet is cached.
- **The shield button** shows how many items were blocked and a switch for the current site. The sites where the blocker is off are listed in
  `adblock_off` ([section 12](#settings-and-environment)).
- **Built-in allows.** The challenge host of Cloudflare (`challenges.cloudflare.com`) is never blocked, whatever the lists say
  (`BUILTIN_ALLOW` in `adblock.c`). The browser does not bypass CAPTCHAs.

For testing, `FREEBWS_ADB_SKIP=net,css,js,yt` leaves one part out, so you can find what breaks a site. `FREEBWS_ADB_LOG=1` logs what the
blocker does.

## DSSL: native styles

DSSL is a style language from EHS-Studio (MIT), an alternative to CSS. `src/libdssl` is a small C11 library, with a command line tool,
`dssl2css`.

A page with DSSL tags (`<link rel="stylesheet/dssl">`, `<link rel="stylesheet" type="text/dssl">`, `<style type="text/dssl">`, or a
`text/dssl` script) is styled natively when possible. `libdssl` turns the sheet into CSS in the browser process. The page then gets
`<style data-dssl-native>` elements and a `dssl-ready` event. The `<html>` element gets `data-dssl-mode`, which is `native` or `engine`.

A sheet that needs the engine (for example `texture`, `aura`, `@signal` or `seen`; see `src/libdssl/dssl.h`), a page that scripts `DSSL.`
itself, or a style CSP that blocks inline styles, sends the whole page to the bundled JavaScript engine (`freebws-dssl://engine/`). The engine
never loads from the network. `stderr` gets a `freebws: dssl: ...` line for each page. `FREEBWS_DSSL=engine` always uses the engine.

## Pages and the bridge

The internal pages are files in `/usr/share/freebws`: `freebws://start`, `freebws://settings`, `freebws://bookmarks`,
`freebws://downloads`, and `freebws://res/` for their resources. The error page is `freebws://error/`. Web pages cannot open these pages.

The pages talk to the browser through a bridge (`pages.c`). A user script in the script world `freebws-ui` listens for DOM events and
sends a message to the handler `fbui`. The reply comes back as an event. The bridge works only on `freebws://` pages and only in the top
frame. The page's own scripts run in the main world and cannot reach the handler.

## Downloads, bookmarks, dark mode, search

- **Downloads** are saved to `~/Downloads` (`downloads_dir`). The toolbar button shows a progress ring. Its panel offers cancel, retry, open
  and show in folder. `freebws://downloads` (Ctrl+J) shows the list. The WPE API cannot pause or resume a download. A response becomes a
  download when its type is not supported or it carries `Content-Disposition: attachment`.
- **Bookmarks.** Ctrl+D adds or removes the current page. The bookmarks bar is under the address bar (Ctrl+Shift+B). `freebws://bookmarks`
  (Ctrl+Shift+O) edits, moves and deletes bookmarks, and imports an HTML export from Firefox or Chromium. They are stored in
  `~/.local/share/freebws/bookmarks.json`.
- **Dark mode** (`dark`, `dark_on`, `dark_off`). Light pages are turned dark with a filter. Pages that are dark already are left alone.
  The menu has a **Dark mode on this site** entry. It applies to web pages only.
- **Search.** Brave Search is the default. DuckDuckGo, Google, Startpage, Bing and Ecosia are offered on `freebws://settings`. The
  address bar and the start page use the chosen engine.
- **Address bar.** Ctrl+L, F6 and Alt+D select it. Without a scheme, an address gets `https://` when it looks like a host (it has a dot
  and no spaces). IP addresses and `localhost` get `http://`. Anything else is a search. Escape puts the page's address back.
- **Errors.** Offline, no such server, connection refused, a TLS problem (continue anyway), a block by the ad blocker (open anyway), and a
  crashed tab each have a page. Enter retries.

## The web process sandbox

WPE WebKit is built with bubblewrap support (`ENABLE_BUBBLEWRAP_SANDBOX`). Every web process runs in `bwrap` with its own user, mount, pid
and uts namespaces, a seccomp filter, and a private `/tmp` and runtime directory. The IPC namespace is not separate, because WebKit shares
it for WPE. The web process sees `/usr`, `/etc`, `/lib*`, `/dev/dri` and `/dev/udmabuf` (for the GPU), the fonts, the GStreamer data, and the
paths added with `webkit_web_context_add_path_to_sandbox` (here `/usr/share/freebws`). The session bus is reached through
`xdg-dbus-proxy`.

WebKit aborts the browser when `bwrap` cannot run. So `freebws` runs a probe first (`sandbox_probe` in `freebws.c`):

| `sandbox` (or `FREEBWS_SANDBOX`) | When `bwrap` works | When it does not work |
|---|---|---|
| `auto` (default) | sandbox on | the web processes run **without** a sandbox, with a warning on stderr and a note on the Settings page |
| `on` | sandbox on | FreeBWS exits and says why |
| `off` | sandbox off, with a warning | sandbox off, with a warning |

With `off`, FreeBWS sets `WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS=1`. `freebws --sandbox-check` prints the verdict and exits with `0` when
the sandbox works.

The probe binds the directories WebKit needs, one by one: `/usr/lib`, `/usr/bin`, `/lib`, `/lib64` and `/bin`, plus the directory of the
program's own executable. The probe never binds `/usr` as a whole. The system directories of FreeLFS are in `/usr`, with `/sysflfs` as a link
to them ([chapter 12](12-filesystem-layout.md)).

The probe runs `freebws --sandbox-child`, which exits at once. So an "on" verdict shows that `bwrap` works, but not that a web process gets
its fonts, the time zone and shared memory inside the sandbox. To compare, run the same page with `FREEBWS_SANDBOX=off`.

## Portal and screenshots

`flportal` ([chapter 19](19-admin-reference.md)) is the backend of the desktop portal for Flatpak apps. It answers the file chooser, the
"open with" choice, notifications, the colour scheme and accent, and screenshots. The screenshot method runs `snappel` when it is installed
([chapter 23](23-compositor-protocols.md)). The impl interfaces answer only the portal front end, not any other program on the session bus.

## Memory

The design goal is under 500 MB for three normal tabs on a 1 GB machine (`docs/M8-BROWSER.md`). The measurements in that document were made
in QEMU at 1 GB and 2 GB. Three tabs came to 568 MB as the sum of the resident sizes, which that document reports as above the goal.

Settings that affect memory: the cache model `DOCUMENT_VIEWER` (no page cache, so Back reloads the page), a process that keeps its web process
across origins, the CPU renderer (Skia) unless a GPU is announced, discarding of background tabs, and memory-pressure settings
(`FREEBWS_MP=limit_mb,conservative,strict,kill,poll_s`). The ad blocker's first start uses about 400 MB for a moment.

## Settings and environment

The settings file is `~/.config/freebws/config` (`XDG_CONFIG_HOME` is respected). It has one `key=value` pair per line. These are the keys the code reads:

| Key | Values (default) | Meaning |
|---|---|---|
| `search` | an engine name (`Brave Search`) | the engine for the address bar and the start page |
| `downloads_dir` | a path (`~/Downloads`) | where downloads go |
| `adblock` | `0` or `1` (`1`) | the ad blocker |
| `adblock_off` | comma-separated hosts | sites where the blocker is off |
| `bookmarks_bar` | `0` or `1` (`1`) | the bookmarks bar |
| `dark` | `0` or `1` (`0`) | dark mode for all web pages |
| `dark_on`, `dark_off` | comma-separated hosts | dark mode per site |
| `buffers` | `auto` (default), `shm`, `dmabuf` | frame transfer ([section 3](#how-a-page-reaches-the-screen)) |
| `sandbox` | `auto` (default), `on`, `off` | the web process sandbox ([section 9](#the-web-process-sandbox)) |
| `cookies` | `always` (default), `no-third-party` | WebKit's cookie accept policy |
| `useragent` | a string | replaces the default user agent |

The environment variables are for testing. The most useful ones:

- Sandbox and frames: `FREEBWS_SANDBOX`, `FREEBWS_SANDBOX_RO`, `FREEBWS_BUFFERS`, `FREEBWS_RENDER_NODE`.
- Memory: `FREEBWS_MP`, `FREEBWS_CACHE` (`viewer`, `document` or `browser`), `FREEBWS_SHARE=1` (all tabs in one web process),
  `FREEBWS_DISCARD_IDLE`, `FREEBWS_DISCARD_MB`, `FREEBWS_HANGKILL`.
- Popups: `FREEBWS_POPUP_UNRELATE=1` stops relating popups to their opener.
- Ad blocker: `FREEBWS_ADB_SKIP`, `FREEBWS_ADB_LOG`, `FREEBWS_ADB_UPDATE`.
- Logs: `FREEBWS_DEBUG=1` adds every load event, redirect and progress change to the log. `FREEBWS_POLICY_LOG` logs the response policy.
  `FREEBWS_EVAL=js` runs a script in each page after 3 seconds and logs the result. For example, `FREEBWS_EVAL=navigator.userAgent`
  logs the user agent of every page.
- Folders: `FREEBWS_HOME=DIR` puts the config, data and cache under `DIR`. `FREEBWS_DATADIR=DIR` replaces `/usr/share/freebws`.
- Features: `FREEBWS_FEATURES=Name=0|1,...` replaces the default WebKit feature list.

The data is in `~/.local/share/freebws` (bookmarks, the ad blocker's lists and build). The cache and the log are in `~/.cache/freebws`.
The log holds the starts, the watchdog actions, the web process ends and the popups. It is cut at 256 KB.

The command line:

```text
freebws [URL]                  start (default: freebws://start)
freebws --adblock-update       download the newer filter lists now
freebws --adblock-build        build the rules (normally started by the browser)
freebws --sandbox-check        print whether the sandbox works here (exit 0: yes)
freebws --sandbox-child        what the sandbox probe runs inside bwrap (not for people)
```

## Known limits

**Not there yet** (the README lists these):

- Find in page, history, zoom and a private window (the menus and the README confirm this).
- The dmabuf path with several tabs is not tested without a GPU.

**Open, not verified on a real laptop:**

- **Google sign-in.** The popup and the opener parts were changed, and a fix for a freeze at the end of a sign-in was made. The cause of the
  freeze was in `wpebackend-fdo` 1.16.1: its `get_surface_feedback` request did not create an object, so closing a view ended the web process's
  whole Wayland connection. Release 2 of the recipe carries a patch for this (`recipes/wpebackend-fdo`). The fault was reproduced in a VM with a
  virtual GPU and a test sign-in flow, and the fix made that flow pass. A real Google account on a real GPU is not tested.
- **Cloudflare's check.** The browser's user agent is the Safari form, because a Chrome string on the WebKit engine is what the check detects.
  Whether the check now passes on real sites is not verified.
- **The cookie policy.** `cookies=always` is the default. `cookies=no-third-party` broke sign-in frames in an earlier test, and it has not been
  checked against a real sign-in.
- **The sandbox probe** does not start a web process (see [section 9](#the-web-process-sandbox)).

The README and `docs/M8-BROWSER.md` have the measurements and the earlier test results.

## How to help

- **Reproduce a bug on a real site.** Write the address, what you did, what you expected and what happened. Then run `FREEBWS_SANDBOX=off`
  with the same page, or `FREEBWS_EVAL=navigator.userAgent`, to tell the causes apart. Attach `~/.cache/freebws/log` and the report from
  `flreport` ([chapter 26](26-contributing.md)).
- **Sign-in tests** are the most useful. They show whether the user agent, the opener and the cookies work for each provider.
- **Filter lists.** A site that breaks because of the blocker can be checked with `FREEBWS_ADB_SKIP=net,css,js,yt`. Report the list name and
  the rule, if you can see them.
- **Test pages.** `tabs-test.html`, `dssl-test.html`, `dssl-native-test.html` and `adblock-test.html` are in `/usr/share/freebws`. The test suites
  `build/m8-freebws.sh` and `build/m12-sandbox.sh` run them ([chapter 25](25-testing.md)).
- **Work on a gap.** Each item in "Not there yet" is a piece of work in `freebws.c` or `pages.c`.

## See also
- [Chapter 22: The flui toolkit](22-flui-toolkit.md), for the window and the main loop that FreeBWS uses.
- [Chapter 23: Compositor and protocols](23-compositor-protocols.md), for the dmabuf and shm paths in `flcomp`.
- [Chapter 25: Testing](25-testing.md), for the browser test suites and what QEMU cannot prove.
- [Chapter 8: Settings reference](08-settings-reference.md), for the browser settings a user sees.
- [docs/SECURITY.md](../SECURITY.md), for the sandbox and the security model.
