# 24. Writing an app: a step-by-step tutorial

> This chapter walks through a new FreeLFS desktop program, called `flhello` here, from an empty directory to a
> package in the image. Each step names the real file that does the same thing, so that you can compare. It is for
> developers who write a program on libflui. Read [chapter 22](22-flui-toolkit.md) first for the API.

## In this chapter
- [The two models to read](#the-two-models-to-read)
- [Step 1: the directory](#step-1-the-directory)
- [Step 2: the Makefile](#step-2-the-makefile)
- [Step 3: the program's main()](#step-3-the-programs-main)
- [Step 4: the draw callback](#step-4-the-draw-callback)
- [Step 5: strings and translation](#step-5-strings-and-translation)
- [Step 6: the menu entry](#step-6-the-menu-entry)
- [Step 7: settings](#settings)
- [Step 8: errors](#step-8-errors)
- [Step 9: the recipe](#step-9-the-recipe)
- [Step 10: build and install into the image](#step-10-build-and-install-into-the-image)
- [Step 11: a headless test](#step-11-a-headless-test)
- [Checklist](#checklist)

## The two models to read

Two programs in the tree are small and complete. Read them next to this chapter:

- `src/flview` is an image viewer with a headless test (`tests/run.sh`). Its Makefile has the `check` target that
  this chapter uses.
- `src/flwelcome` is a window with a translated catalog (`po/flwelcome/`), a `.desktop` file with German names, a
  picture, and a recipe that compiles the catalog during packaging.

`flhello` is an example that is not in the tree. Its excerpts use only the functions declared in `src/flui/flui.h`.
They have not been compiled for this manual; compile them with the flags of step 2 and fix any warning before you
rely on them.

## Step 1: the directory

Each program lives in its own directory `src/NAME/`, next to the others. The binary, the directory, the recipe and
the app id use the same name, which starts with `fl`.

```text
src/flhello/
    flhello.c           the program
    flhello.desktop     the menu entry
    Makefile            build, check and install
    README              what it is, its keys and settings; installed with the program
    tests/run.sh        the headless test (step 11), only when there is one
```

Only add the files a program needs. A program with no strings has no `po/` folder; a program with no test has no
`tests/` folder.

## Step 2: the Makefile

The Makefile of `src/flview` and `src/flwelcome` is the pattern. For `flhello`:

```make
# flhello -- an example window on libflui
# SPDX-License-Identifier: Apache-2.0

CC ?= cc
CFLAGS ?= -O2 -g
CFLAGS += -std=c17 -D_GNU_SOURCE -Wall -Wextra -Wno-unused-parameter
PKGS = flui
PREFIX ?= /usr
DESTDIR ?=

flhello: flhello.c
	$(CC) $(CFLAGS) $$(pkg-config --cflags $(PKGS)) $(LDFLAGS) -o $@ $< $$(pkg-config --libs $(PKGS))

# headless: draws the first frame to a PPM with no compositor (tests/run.sh)
check: flhello
	./tests/run.sh

install: flhello
	install -Dm755 flhello $(DESTDIR)$(PREFIX)/bin/flhello
	install -Dm644 flhello.desktop $(DESTDIR)$(PREFIX)/share/applications/flhello.desktop
	install -Dm644 README $(DESTDIR)$(PREFIX)/share/doc/flhello/README

clean:
	rm -f flhello

.PHONY: check install clean
```

- `CFLAGS +=` keeps the project's warnings on. Every program in `src/` uses `-std=c17 -D_GNU_SOURCE`.
- `pkg-config` finds `flui.h` and `libflui`. Against an uninstalled tree, point `PKG_CONFIG_PATH` at `src/flui`,
  where `make` writes `flui.pc`.
- `make install` honours `DESTDIR`. The recipe passes it (step 9).
- Add libraries the program uses to `PKGS` (for example `libpng` for `flwelcome`, or `libjpeg` and `libwebp` for
  `flview`). They must also appear in the recipe's `makedepends` and `depends`.

## Step 3: the program's main()

The order in `main()` matters. The app is created first, because fonts and timers belong to it. The windows come
next, then the loop runs until the window closes.

```c
#include <stdio.h>
#include <string.h>
#include <flui.h>

enum { ID_COUNT = 1, ID_SHOW, ID_CLOSE };

/* the state of the window: passed to draw() through fl_win_opts.ud */
struct hello {
	fl_app *app;
	fl_font *title;
	int clicks;
	int show_count;       /* from desktop.conf, see the Settings section */
};

static void draw(fl_ui *ui, void *ud);

int main(void)
{
	struct hello h = {0};

	fl_app *app = fl_app_new(NULL, NULL);
	if (!app) {
		fprintf(stderr, "flhello: cannot connect to a Wayland compositor\n");
		return 1;
	}
	h.app = app;
	h.title = fl_font_ui(600, 20);
	h.show_count = fl_conf_int("flhello_show_count", 0);

	fl_win_opts o = {
		.title = _("Hello"), .app_id = "flhello",
		.w = 420, .h = 240, .min_w = 320, .min_h = 200,
		.decorated = 1, .resizable = 1,
		.draw = draw, .ud = &h,
	};
	if (!fl_win_new(app, &o)) {
		fprintf(stderr, "flhello: cannot open the window\n");
		fl_app_free(app);
		return 1;
	}
	fl_app_watch_conf(app, NULL, NULL);   /* live theme, accent and look */
	fl_app_run(app);

	fl_font_close(h.title);
	fl_app_free(app);
	return 0;
}
```

Points to keep:

- `.app_id` is what the panel uses to match the window to its menu entry and icon. Use the program's name.
- `fl_app_watch_conf()` lets the window follow a change made in Settings. Without it, the window keeps the theme of
  the start.
- The font is closed after `fl_app_run()` returns, and the app is freed last.
- `.ud` is passed to `draw()`. The struct holds the state of the window, so `draw()` does not need globals.

## Step 4: the draw callback

`draw()` runs many times, once per input event and per redraw. It reads the state, draws, and reports what the
person did. It does no file or network I/O. The IDs come from the enumeration in step 3.

```c
static void draw(fl_ui *ui, void *ud)
{
	struct hello *h = ud;
	fl_rect c = fl_win_content(ui->win);
	char line[64];

	fl_fill_rect(&ui->cv, c, fl_th.bg);
	fl_label(ui, fl_r(c.x + 24, c.y + 16, c.w - 48, 28), _("Hello from libflui"),
	         h->title, fl_th.strong, FL_LEFT);

	if (fl_button(ui, ID_COUNT, fl_r(c.x + 24, c.y + 64, 160, 32), _("Press me"), FL_BTN_ACCENT))
		h->clicks++;
	if (h->show_count) {
		snprintf(line, sizeof line, _("Pressed %d times"), h->clicks);
		fl_label(ui, fl_r(c.x + 200, c.y + 64, c.w - 224, 32), line, NULL, fl_th.text, FL_LEFT);
	}

	if (fl_switch(ui, ID_SHOW, fl_r(c.x + 24, c.y + 112, 40, 22), &h->show_count))
		fl_conf_set("flhello_show_count", h->show_count ? "1" : "0");
	fl_label(ui, fl_r(c.x + 76, c.y + 112, c.w - 100, 22), _("Show the count"), NULL, fl_th.text, FL_LEFT);

	if (fl_button(ui, ID_CLOSE, fl_r(c.x + c.w - 124, c.y + c.h - 48, 100, 32), _("Close"), FL_BTN_OUTLINE))
		fl_app_quit(h->app);
}
```

What to notice:

- **Colours and sizes come from the theme**, `fl_th` and `fl_font_ui()`. Do not use literal colours, so that the dark and
  light schemes and the accent work.
- **Actions happen in the pass where they were reported.** `fl_button()` returns 1 once per click, so `clicks++`
  runs once.
- **Layout uses `fl_win_content()`**, so the program works with and without decoration.
- **`fl_switch()` changes the variable itself.** It returns 1 only in the pass where the state changed.
- A real program also keeps a `fl_win *` in its state and redraws with `fl_win_redraw()` when a timer or a file
  descriptor changes something.

## Step 5: strings and translation

Every visible string is marked. The English text is the key, so an untranslated program still works.

```c
_("Press me")                                   /* returns the translation, or the English */
N_("Press me")                                  /* marks a string in a static table; translate it where shown */
snprintf(b, sizeof b, fl_trn("%d file", "%d files", n), n);   /* plural forms */
_C("date format", "%a, %d %b %Y")               /* the same English text, told apart by a context */
```

Use `N_()` in a static table of labels, and `fl_tr()` when the label is drawn. Use `_C()` when the same English word
means two things (a verb and a noun). Do not put a translatable text in a `snprintf` format without `fl_trn()` or
`_()` around it.

The translation tools find the strings. A program needs nothing else to be picked up:

1. Run `python3 -I build/i18n-extract.py`. It scans every `src/*/` directory that has strings and writes
   `po/flhello/template.pot`. The template is generated; do not edit it.
2. Create the first translation with `python3 -I build/i18n-extract.py --init de`. This writes `po/flhello/de.po` for
   every program that has a template, with empty entries. Translate the entries.
3. Check it with `python3 -I build/i18n-check.py de`. The checker must report zero errors.
4. Put the `.desktop` names in the translated keys (step 6).
5. In the recipe, compile the catalog during `package()` (step 9).

Put a comment for the translator directly above the string when the English is ambiguous:
`/* TR: "Sleep" is the verb, a button */`. The tool copies it into the template.

The catalogs are read by the program's binary name, so `flhello` reads `/usr/share/locale-fl/LANG/flhello.cat`.
[docs/TRANSLATING.md](../TRANSLATING.md) has the whole workflow and the list of languages.

## Step 6: the menu entry

The `.desktop` file tells the start menu how to show and start the program. This is `src/flwelcome/flwelcome.desktop`
with the names changed:

```ini
[Desktop Entry]
Type=Application
Name=Hello
Name[de]=Hallo
GenericName=Example
GenericName[de]=Beispiel
Comment=An example window on libflui
Comment[de]=Ein Beispielfenster auf libflui
Icon=flhello
Exec=flhello
TryExec=flhello
Terminal=false
Categories=Utility;
```

What the panel reads (`src/flpanel/menu.c`):

| Key | Use |
|---|---|
| `Type` | must be `Application`. |
| `Name`, `Name[xx]` | the name in the menu and in search. The translated key is used for the desktop language. Without `Name`, the entry is skipped. |
| `Comment`, `Comment[xx]` | the small text under the name. |
| `Exec` | the command. `%f` is the file given when the program is opened from Files. |
| `TryExec` | a program that must exist for the entry to show. |
| `Icon` | the name of the icon: `flhello` finds `flhello.png` in the icon folders or in `/usr/share/pixmaps`. |
| `Categories` | the menu group. `Network`, `WebBrowser` and `Email` go to Internet; `Office` and `TextEditor` to Office; `System`, `Utility`, `TerminalEmulator`, `FileManager` and `PackageManager` to System; `Settings` to Settings. |
| `Terminal` | `true` makes the program start in a terminal. |
| `NoDisplay`, `Hidden` | `true` hides the entry. |
| `MimeType` | the types the program opens. Files uses them for "Open with". |
| `X-FreeLFS-Glyph` | one character on the menu tile. Without it, the tile shows the first letter of `Name`. |
| `X-FreeLFS-Desktop-Icon` | `true` puts the program on the desktop. |

The panel does not read `GenericName`. The programs in the tree still set it, and the translated keys are kept with it.

The icon: the panel reads PNG files only. It looks in the user's icon folder, the Flatpak exports, `/usr/share/icons`
and then `/usr/share/pixmaps`. The FreeLFS icons are in `docs/brand/icons`, packaged as `freelfs-icons`. A program
with its own icon installs a PNG as `/usr/share/pixmaps/flhello.png`, as `flwelcome` does. A program without an icon
shows its glyph.

## Settings

The settings of all programs live in one file, `~/.config/freelfs/desktop.conf`. A program reads its own keys with the
`fl_conf_*` functions and writes them back with `fl_conf_set()` (the window in step 4 writes `flhello_show_count`):

```c
int show = fl_conf_int("flhello_show_count", 0);      /* default 0 when missing */
const char *theme = fl_conf_get("theme", "dark");      /* a key the toolkit reads */
fl_conf_set("flhello_show_count", show ? "1" : "0");
```

Rules that keep the file consistent:

- **Name the key with the program's name** (`flhello_...`), so that no two programs use one key by accident.
- **Document the key** in [docs/CONFIG.md](../CONFIG.md): the owner, the values, the default and the file that reads it.
- **Take the default when the key is missing.** The file is written by several programs and may not have the key yet.
- **Watch for changes.** `fl_app_watch_conf()` in `main()` makes the program follow a change from another program. A
  program that reads its settings only at start should say so in its README.
- **Write only what changed.** `fl_conf_set()` rewrites the file. For several keys at once, use `fl_conf_set_many()`.

## Step 8: errors

A program reports an error in two places:

- **Before the window exists**, it writes a message to stderr and returns a non-zero status. Step 3 does that when
  there is no compositor.
- **Inside the window**, it shows the error in a status line and keeps the window open. A failed load never ends the
  program. `flview` does this with its status line, and clears it with a timer.

```c
static char status[160];

static void say(const char *msg)
{
	snprintf(status, sizeof status, "%s", msg);
	fl_timer_arm(status_timer, 5000, 0);   /* cleared after five seconds */
}
```

Never pass file contents or user text as a `printf` format. Copy them into a buffer first, as `flview` does.

### Launching other programs

A program that starts another one (for example "Open with") should use a helper like `spawn_desktop()` in
`src/flfiles/flfiles.c`. It forks, calls `setsid()`, closes the file descriptors it does not need, and calls
`execvp()`. A pipe with `O_CLOEXEC` reports to the parent whether `execvp()` failed, so the parent can show the reason.
Do not run `system()` with a file name in it.

## Step 9: the recipe

A recipe packages the program for the image. The recipe of `src/flwelcome` is the model:

```sh
pkgname=flhello
version=0.1
release=1
summary="An example window on libflui"
license=(Apache-2.0)
arch=(x86_64)
groups=(desktop)
depends=(glibc flui wayland)
makedepends=(flui)
source=()
sha256=()

build() {
	cp -r "$startdir/../../src/flhello" "$srcdir/flhello"
	cd "$srcdir/flhello"
	make clean
	make
}

package() {
	cd "$srcdir/flhello"
	make DESTDIR="$pkgdir" install
	# the translations (po/flhello/*.po): /usr/share/locale-fl/LANG/flhello.cat
	python3 -I "$startdir/../../build/i18n-compile.py" "$pkgdir/usr/share/locale-fl" "$startdir/../../po" --app flhello
}
```

Notes:

- The recipe copies the source directory and builds it there, so the build never writes into the tree.
- `groups=(desktop)` puts the package into the desktop part of the image. Chapter 21 lists the groups.
- `depends` lists the libraries the program needs at run time, and `makedepends` those it needs to build. Both must
  name packages that exist (see [chapter 21](21-recipes.md)).
- `build/i18n-compile.py` writes the compiled catalogs for the program's own strings. For a program with no `po/`
  folder, delete that line.
- The `source=()` and `sha256=()` lines are empty because the source is in the tree.

## Step 10: build and install into the image

Build the program alone, with the rootfs lock (see [chapter 20](20-building-from-source.md), which explains the
lock):

```sh
flock ~/freelfs-work/.rootfs.lock ./build/gentle.sh ./build/60-packages.sh flhello
```

With a name, `build/60-packages.sh` rebuilds that package, the repository and the root. Without a name, it builds every
recipe in `recipes/`. A package of the group `desktop` is also installed into the build system, so that later
packages can build on it. The repository is then signed, and the root is made from the `base` and `desktop` groups.
The image is built after that (chapter 20).

Before the package is in the image, check the program on the host:

```sh
cd src/flhello
make
make check
```

## Step 11: a headless test

A program that draws can be tested without a compositor. With `FLUI_PPM` set, `fl_app_new()` does not connect, and
`fl_app_run()` writes the first frame of each window to a PPM file and returns. `FLUI_PPM_DELAY` lets timers run
first. `src/flview/tests/run.sh` does this, and checks the result:

```sh
#!/bin/sh
set -eu
here=$(cd "$(dirname "$0")" && pwd)
bin=${1:-$here/../flhello}
tmp=$(mktemp -d)
trap 'rm -r "$tmp"' EXIT
export HOME=$tmp/home XDG_CONFIG_HOME=$tmp/home/.config
mkdir -p "$HOME"

FLUI_PPM="$tmp/a.ppm" FLUI_PPM_DELAY=300 "$bin"
head -c 2 "$tmp/a.ppm" | grep -q P6          # a PPM picture was written
echo "flhello: ok"
```

- Set `HOME` and `XDG_CONFIG_HOME` to a temporary folder, so that the test does not read or write the person's
  `desktop.conf`.
- The test is only as good as its checks. Add one that can fail: draw a second frame with a key press (flview uses
  `FLVIEW_KEYS`) and check the result it must leave, such as a setting written to `desktop.conf`. A test that only
  checks for the `P6` header passes even if the program draws nothing useful.
- To look at the picture, open it with any PPM viewer or convert it on the host. Look at it yourself before you
  accept it.

Run the test with `make check` from the program's directory.

## Checklist

Before you send a program for the image:

1. The program builds with no warning (`-Wall -Wextra`).
2. `make check` passes, and the test can fail.
3. Every visible string is marked with `_()`, `N_()`, `fl_trn()` or `_C()`. The template is current
   (`build/i18n-extract.py --check`).
4. The `.desktop` file has `Name`, `Comment`, `Exec`, `Icon`, `Categories`, and a German `Name[de]` and
   `Comment[de]` if the program is translated.
5. Its settings are named with its own prefix and documented in [docs/CONFIG.md](../CONFIG.md).
6. Colours and sizes come from `fl_th` and `fl_font_ui()`, not literal values.
7. The recipe builds from a copy of the tree, with `depends` and `makedepends` filled in.
8. A window that cannot be opened reports why on stderr, and an error that happens later appears in the window.

## See also
- [22. The FLUI toolkit](22-flui-toolkit.md): the API this chapter uses.
- [21. Recipes](21-recipes.md): the recipe format and the groups.
- [20. Building from source](20-building-from-source.md): the build scripts and the rootfs lock.
- [23. Compositor and protocols](23-compositor-protocols.md): what the window and the menu get from the compositor.
- [docs/TRANSLATING.md](../TRANSLATING.md): translation in full.
- [docs/CONFIG.md](../CONFIG.md): every `desktop.conf` key.
