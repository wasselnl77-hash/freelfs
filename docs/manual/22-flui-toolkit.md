# 22. The FLUI toolkit (libflui)

> libflui is the C toolkit under every FreeLFS desktop program. This chapter describes its model (immediate mode),
> its public API in `src/flui/flui.h`, and the parts a program needs: windows, drawing, text, the theme and
> `desktop.conf`, widgets, input, timers and translation. It is for developers who write or change a program.

## In this chapter
- [The model: immediate mode](#the-model-immediate-mode)
- [The application and its loop](#the-application-and-its-loop)
- [Windows](#windows)
- [Drawing and text](#drawing-and-text)
- [Theme, look and desktop.conf](#theme-look-and-desktopconf)
- [Widgets](#widgets)
- [Input, timers and the clipboard](#input-timers-and-the-clipboard)
- [Headless tests](#headless-tests)
- [Translation](#translation)
- [Header-only helpers](#header-only-helpers)

## What libflui is

libflui is a shared library, `libflui.so.0`, written in C17. Its public header is `src/flui/flui.h`, and
`flui.pc` gives the pkg-config name `flui`. It draws every widget on the CPU into `wl_shm` buffers. It has no
dependency on GTK, Qt or any other toolkit.

| Source file | What it holds |
|---|---|
| `gfx.c` | the canvas: rectangles, anti-aliased paths with an own scanline rasteriser, SVG path data, the built-in icons |
| `text.c` | fontconfig, FreeType and HarfBuzz: fonts, glyph cache, fallback fonts, text layout |
| `conf.c` | theme tokens, the look settings, the accent colour, `desktop.conf` and its inotify watch |
| `ui.c` | the widgets: label, button, icon button, text field, switch, scrollbar, list, grid helper, title bar |
| `icons.c` | the app icon of a Wayland app id, taken from its `.desktop` file |
| `kbd.c`, `worldmap.c`, `worldmap_data.c` | keyboard layouts and the xkb picker; time zones and the world map |
| `i18n.c` | the translation catalogs (`_()`, `fl_trn()`, `fl_strftime()`) |
| `wl.c` | the Wayland client: windows, buffers, pointer, keyboard, clipboard, drag and drop, the poll loop |
| `flpalette.h` | the colour tokens of both schemes, header only; shared with `flcomp` |
| `fluserdir.h`, `flflat.h` | header-only helpers (see [Header-only helpers](#header-only-helpers)) |
| `internal.h` | private declarations, not installed |

Programs built on libflui include `flpanel`, `flterm`, `flsetup`, `flsettings`, `flfiles`, `fledit`, `flview` and
`flgreet-ui`. The library is compiled with `-fvisibility=hidden`. Only functions marked `FL_API` are exported.

## The model: immediate mode

A window has one draw callback. Each input event (a key, a pointer move, a click, a timer, a Wayland event) runs
the callback once. Inside it, each widget call both draws the widget and reports what the user did in this pass:

```c
if (fl_button(ui, ID_OK, rect, _("Continue"), FL_BTN_ACCENT))
	go_on();
```

The consequences shape how a program is written:

- **Widgets are not objects.** There is nothing to create or destroy for a button. State that must survive from
  one pass to the next (focus, the caret, a scroll position) lives in `fl_ui` or in a struct the program owns,
  such as `fl_list_state` or `fl_tzsearch`.
- **Widgets are identified by an ID.** The program chooses a `uint32_t` for each widget, usually from an
  enumeration (`enum { ID_OK = 1, ID_CANCEL };`). The same widget keeps the same ID in every pass. The ID is how
  the toolkit knows that a press and the release belong to the same widget, and which widget has focus.
- **Idle means no work.** The loop blocks in `poll(2)` until something happens. A pass redraws the whole window
  into a free buffer. The windows are small, so a full redraw is the simple choice.
- **A pass can be dry.** When the compositor still holds both buffers, the pass runs without drawing: input is
  handled, `ui->cv.px` is NULL, and the picture follows when a buffer comes back. Drawing code must therefore
  check nothing itself; the canvas functions do nothing on a dry pass.
- **Callbacks run many times per second.** Keep them free of file and network I/O. Do such work in a timer or a
  descriptor callback and then call `fl_win_redraw()`.

## The application and its loop

`fl_app` is the connection to the compositor and the event loop.

| Function | Use |
|---|---|
| `fl_app *fl_app_new(fl_global_cb cb, void *ud)` | connects to the Wayland display. It returns NULL when there is no compositor, unless `FLUI_PPM` is set (see [Headless tests](#headless-tests)). `cb`, if not NULL, sees every `wl_registry` global, for binding private protocols. It loads `desktop.conf` at once. |
| `void fl_app_run(fl_app *a)` | runs until `fl_app_quit()` is called. |
| `void fl_app_quit(fl_app *a)` | makes `fl_app_run()` return. The default close action of a window calls it. |
| `void fl_app_free(fl_app *a)` | releases the app. Call it after `fl_app_run()` returns. |
| `int fl_app_watch_conf(fl_app *a, void (*cb)(void *ud), void *ud)` | follows `desktop.conf`: the theme, the look and the accent are applied, the windows redraw, and then `cb` runs (it may be NULL). |
| `int fl_app_mods(fl_app *a)` | the `FL_MOD_*` modifiers held right now. `ui->mods` is only as fresh as the last key press. |
| `void fl_app_output_size(fl_app *a, int *w, int *h)` | the output size; 1280 x 800 when unknown. |
| `void fl_app_set_layout(fl_app *a, const char *xkb_layout)` | uses another xkb layout (`"de"`, `"fr:azerty"`) for this app's keys. The setup program uses it for its test field. |
| `struct wl_display *fl_app_display(fl_app *a)` | the display, for code that talks to Wayland itself. |

A complete `main()` has this shape. The order matters: fonts and timers need the app, and windows need the fonts.

```c
int main(void)
{
	fl_app *app = fl_app_new(NULL, NULL);
	if (!app) {
		fprintf(stderr, "prog: cannot connect to a Wayland compositor\n");
		return 1;
	}
	fl_font *title = fl_font_ui(600, 24);
	fl_win_opts o = {
		.title = _("Welcome to FreeLFS"), .app_id = "flwelcome", .w = 560, .h = 360,
		.resizable = 0, .font_px = 14, .draw = draw, .ud = &s,
	};
	if (!fl_win_new(app, &o)) {
		fl_app_free(app);
		return 1;
	}
	fl_app_watch_conf(app, NULL, NULL);
	fl_app_run(app);
	fl_font_close(title);
	fl_app_free(app);
	return 0;
}
```

The excerpt follows `src/flwelcome/flwelcome.c` (its `main()` also reads its state and a timer). A program that
cannot reach a compositor should say so on stderr and exit with status 1, as above.

## Windows

`fl_win_new(app, &opts)` creates a window from a `fl_win_opts` struct. Fields that are not set are zero.

| Field | Meaning |
|---|---|
| `title`, `app_id` | the window title, and the Wayland app id. The panel and the icon lookup use the app id. |
| `w`, `h` | the initial size. For raw windows, the fixed size. |
| `min_w`, `min_h` | the minimum size. |
| `decorated` | 1: libflui draws the border, the title bar and its buttons (client-side). 0: no decoration. |
| `raw` | 1: a bare `wl_surface` whose role the caller assigns. The panel, the desktop and the notifications are raw windows (see [chapter 23](23-compositor-protocols.md)). |
| `fullscreen` | starts fullscreen. |
| `resizable` | 1 by default for toplevels. |
| `font_px` | the UI font size; 13 by default. |
| `draw` | the draw callback `void draw(fl_ui *ui, void *ud)`. Required for normal windows. |
| `close` | called when the close button is pressed. The default is `fl_app_quit()`. |
| `key` | raw key callback. Return 1 to stop the widgets from seeing the key. |
| `pointer` | raw pointer callback (`FL_PTR_MOVE`, `FL_PTR_DOWN`, `FL_PTR_UP`, `FL_PTR_WHEEL`). |
| `resized`, `focus` | the content size changed; the focus was gained or lost. |
| `ud` | the program's data pointer, passed back to every callback. |

Other window functions: `fl_win_destroy`, `fl_win_redraw`, `fl_win_redraw_all`, `fl_win_set_title`,
`fl_win_resize` (raw windows), `fl_win_content` (the rectangle inside the decorations, where widgets go),
`fl_win_surface`, `fl_win_ui`, `fl_win_active`, `fl_win_minimize`, `fl_win_maximize` (the work area below the
panel, not fullscreen), `fl_win_set_dialog` (a fixed-size window with only a close button; call it right after
`fl_win_new`), and `fl_win_map` and `fl_win_hide` (raw windows).

The `fl_ui` passed to the callback is the state of the window for this pass:

| Member | Meaning |
|---|---|
| `cv` | the canvas to draw on (`fl_canvas`: `px`, `w`, `h`, `stride`, `clip`). |
| `win` | the window; `fl_win_content(ui->win)` gives the area for widgets. |
| `mx`, `my`, `mouse_in` | the pointer position, and whether it is over the window. |
| `press`, `release`, `btn_held`, `clicks`, `wheel` | the pointer events of this pass (`FL_BTN_L`, `FL_BTN_R`, `FL_BTN_M` bits). `clicks` counts double and triple clicks. |
| `key`, `mods`, `text` | the keysym pressed or repeated in this pass (0 if none), the modifiers, and what it types as UTF-8. |
| `focus`, `active` | the IDs of the focused and the pressed widget. |
| `cursor` | set to `FL_CURSOR_IBEAM` by a text field. Reset at each pass. |
| `f_reg`, `f_med`, `f_semi` | the window's UI fonts, weights 400, 500 and 600. |

### Drag and drop

`fl_drag_start(win, label, mime, data, len, actions, end, ud)` starts a drag from the press that is held now. The
program decides when the pointer has moved far enough. `mime` is usually `text/uri-list`, and `label` is drawn at
the pointer. `end(ud, action)` runs when the drag is over, with `FL_DND_COPY`, `FL_DND_MOVE` or `FL_DND_NONE`
(cancelled or refused).

A window becomes a drop target with `fl_win_set_drop(win, cb, ud)`. The callback gets `FL_DROP_ENTER`,
`FL_DROP_MOVE` (it returns the action it would take, or `FL_DND_NONE` to refuse), `FL_DROP_LEAVE`, and
`FL_DROP_DROP` with the data. `fl_dragging(app)` tells whether a drag started in this program is running. Files
(`src/flfiles`) uses both sides.

## Drawing and text

`fl_canvas` holds ARGB8888 pixels. Colours are `fl_color` values, `0xAARRGGBB` with straight alpha. `FL_HEX(0x1d2125)`
makes an opaque colour from an RGB value.

| Function | What it does |
|---|---|
| `fl_fill_rect(cv, r, c)` | fills a rectangle; alpha is blended. |
| `fl_stroke_rect(cv, r, thick, c)` | a border inside `r`, `thick` pixels wide. |
| `fl_clip(cv, r)` | intersects the clip rectangle. |
| `fl_mix(a, b, t255)` | the colour `t255 / 255` of the way from `a` to `b`. |
| `fl_r`, `fl_inset`, `fl_in`, `fl_intersect` | rectangle helpers. |
| `fl_cut_left`, `fl_cut_right`, `fl_cut_top`, `fl_cut_bottom` | take a slice off a rectangle and return it; the rest stays in `*r`. Use them for layouts. |

Anti-aliased paths: `fl_path_new`, `fl_path_free`, `fl_path_move`, `fl_path_line`, `fl_path_quad`, `fl_path_cubic`,
`fl_path_close`, `fl_path_svg(p, "M0 0 L10 10 Z", sx, sy, ox, oy)` (SVG path data with `M L H V C S Q A Z`, absolute
and relative), `fl_path_fill` and `fl_path_stroke`.

Work with the canvas only inside the draw callback, and never keep `ui->cv.px` across passes.

### Icons

`fl_icon_draw(cv, icon, x, y, size, colour)` draws a built-in icon into a square. The members of `fl_icon` have the
`FL_ICON_` prefix, for example `FL_ICON_FOLDER`, `FL_ICON_TERMINAL`, `FL_ICON_CLOSE` and `FL_ICON_VIEW_LIST`. New
members go before `FL_ICON_COUNT`.

- `fl_icon_battery(cv, x, y, size, colour, pct)` draws the battery with a fill level.
- `fl_icon_for_app(app_id)` returns a built-in icon for an app id: an id containing `terminal` gets the terminal
  icon, `settings` the settings icon, `files` the folder, `edit` the document. Other ids get `FL_ICON_WINDOW`.
- `fl_icon_app_draw(cv, app_id, x, y, size)` draws the theme icon of the app's `.desktop` file (its `Icon=` key,
  a PNG, 16 to 48 px). It returns 0 and draws nothing when the app has no icon. The result is cached.
- `fl_icon_button(ui, id, rect, icon, size, colour)` is a button with an icon.

libflui does not decode image files. Programs that show pictures (`src/flview`) read PNG, JPEG and WebP with
libpng, libjpeg-turbo and libwebp themselves.

### Text

| Function | Purpose |
|---|---|
| `fl_font_ui(weight, px)` | the UI font: `fl_lk.ui_font` (IBM Plex Sans by default) at `px * font_size / 13`. |
| `fl_font_mono(weight, px)` | IBM Plex Mono. The UI font setting does not change it. |
| `fl_font_open(family, weight, italic, px)` | any family fontconfig knows. |
| `fl_font_family_exists(family)` | 1 when fontconfig has that family, not a substitute. For pickers. |
| `fl_font_close(f)` | releases a font. |
| `fl_font_ascent`, `fl_font_height`, `fl_font_cell` | metrics. `fl_font_cell` is the advance of "0", for monospace. |
| `fl_text_width(f, s, len)` | the width in pixels. `len < 0` means NUL terminated. |
| `fl_text(cv, f, x, y, colour, s, len)` | draws text. `y` is the top of the line box. |
| `fl_text_ex(...)` | the same, with letter spacing in 1/64 px. |
| `fl_text_in(cv, f, r, align, pad, colour, s)` | vertically centred in `r`, aligned `FL_LEFT`, `FL_CENTER` or `FL_RIGHT`, clipped to `r`. |
| `fl_glyph(cv, f, x, y, colour, codepoint)` | one code point in a terminal cell; returns the advance. |
| `fl_text_fit(f, s, w, out, cap)` | the longest prefix of `s` that fits in `w` pixels, ending with "...". |

Weights are 400, 500, 600 and 700. Sizes may be fractional. Text is shaped with HarfBuzz, rasterised with FreeType
and cached per glyph. Fallback fonts cover characters that the main font lacks.

## Theme, look and desktop.conf

### Colour tokens

`fl_th` is the live theme, an `extern FL_API fl_theme`. Widgets read it on every draw, so a change applies to the
next pass. Its fields are `bg`, `panel`, `raised`, `line`, `text`, `strong`, `dim`, `accent`, `on_accent`,
`select`, `term_bg`, `err` and `dark`. `fl_theme_set(dark)` applies a scheme.

The values come from `flpalette.h`. In the dark scheme, the background is `1d2125`, the panel `272c33`, the raised
surfaces `343a43`, the lines `3a4048`, and the body text `d8dce0` (`strong` is one step brighter, `dim` is `8a9199`).
The accent defaults to green, `3f9b63`. Six accents exist in `fl_accents`: green, teal, blue, amber, orange and rose.
`fl_accent_find(id)` returns an index, and `fl_accent_current(dark)` returns the configured colour. The light scheme is
also defined in `flpalette.h`; `make check` in `src/fltheme` checks its contrast.

Use the tokens, not literal colours, so that the schemes and the accent keep working. Corners are square everywhere;
there is no radius token. The project's rules for the look (flat, no gradients, no shadows) are in
`docs/AGENT-RULES.md`.

### The look

`fl_lk` (`extern FL_API fl_look`) holds the settings that are not colours: `ui_font`, `font_px`, `buttons_left`,
`title_h`, `panel_h`, `panel_top`, `panel_icon`, `anim` (0 off, 1 fades only, 2 on) and `anim_speed`. The keys and
their defaults are documented in `flui.h`.

### desktop.conf

The file is `$FLUI_CONF`, or `~/.config/freelfs/desktop.conf`. Its format is `key=value`, one key per line. The
keys that libflui reads are `theme`, `accent`, `font`, `font_size`, `buttons`, `titlebar`, `panel_position`,
`panel_height`, `panel_icon_size`, `animations` and `animation_speed`. Each program reads its own keys as well.
[docs/CONFIG.md](../CONFIG.md) lists all of them and their owners.

| Function | Purpose |
|---|---|
| `const char *fl_conf_path(void)` | the path in use. |
| `void fl_conf_load(void)` | reads the file and applies `theme` and the look. `fl_app_new()` calls it. |
| `const char *fl_conf_get(key, def)` | the value, or `def` when the key is missing. The pointer is valid until the next write. |
| `int fl_conf_int(key, def)` | the value as an integer. |
| `int fl_conf_set(key, val)` | writes one key. Returns 0 or -1. |
| `int fl_conf_set_many(pairs, n)` | writes several keys in one write: `{key, value, key, value, ...}`. A NULL value removes the key. |
| `int fl_conf_unset(key)` | removes a key. |

The file is watched with inotify. A change made by another program (for example in Settings) reaches every app
that called `fl_app_watch_conf()`, which applies it and redraws. `fl_conf_set()` does the same for the writing
program at once.

The following excerpt reads one of a program's own keys and writes it back. It is the pattern used for settings
(see [chapter 24](24-writing-an-app.md#settings)):

```c
int stored = fl_conf_int("flhello_count", 0);   /* default 0 when the key is missing */
...
fl_conf_set("flhello_count", "5");
```

## Widgets

Every widget takes a `fl_ui *ui`, an ID and a rectangle, and returns what happened in this pass.

| Widget | Call | Returns |
|---|---|---|
| primitive | `fl_widget(ui, id, r, flags)` | state bits `FL_HOVER`, `FL_DOWN`, `FL_CLICK`, `FL_FOCUS`, `FL_RCLICK`. Flags: `FL_FOCUSABLE` (takes Tab focus), `FL_NO_FOCUS_RING`. Every other widget is built on it. |
| label | `fl_label(ui, r, s, font, colour, align)` | nothing. Text in `r`, vertically centred. A NULL font means `ui->f_reg`. |
| button | `fl_button(ui, id, r, label, style)` | 1 when clicked, or when Enter or Space is pressed on the focused button. Styles: `FL_BTN_PLAIN`, `FL_BTN_OUTLINE`, `FL_BTN_ACCENT`. |
| icon button | `fl_icon_button(ui, id, r, icon, size, colour)` | 1 when clicked. |
| text field | `fl_textfield(ui, id, r, buf, cap, placeholder, font)` | `FL_EDIT_CHANGED` (1) when the text changed, `FL_EDIT_ENTER` (2) on Enter. Edits `buf` in place (UTF-8, with caret and selection). |
| switch | `fl_switch(ui, id, r, &on)` | 1 when toggled; `on` is changed. |
| scrollbar | `fl_scrollbar(ui, id, r, &off, content, view)` | nothing; `off` is the offset in pixels. |
| list | `fl_list(ui, id, r, count, item_h, &state, draw, ud)` | the index activated by a click or Enter, else -1. Up, Down, Home, End and Page move the selection. `draw` runs for each visible row. |
| grid | `fl_grid_cell(&grid, i)` | the rectangle of cell `i`. |
| title bar | `fl_titlebar(ui, r, title, focused, maximized)` | `FL_ICON_MINIMIZE`, `FL_ICON_MAXIMIZE` or `FL_ICON_CLOSE` when that button is clicked, else -1. `fl_titlebar_ex` leaves room for an app icon before the title; `fl_titlebar_btns` also lets the caller choose the buttons (`close_only`). |
| dead keys | `fl_compose_feed(c, sym, utf8, out, cap)` | the bytes to type. 0 while it waits for the second key. |

Widget IDs must be unique within a window and stable between passes. A click on a `FL_FOCUSABLE` widget gives it
focus, and Tab moves through the focusable widgets in drawing order. The caret blinks every 530 ms. It is solid
after 10 s without a key or click, and hidden while the window has no keyboard focus; `fl_caret_visible(ui, reset)`
returns whether to draw it.

### Keyboard layouts

The installer, `flsetup` and Settings share a layout picker. `fl_xkb_count()` and `fl_xkb_get(i)` list every layout
and variant from `/usr/share/X11/xkb/rules/evdev.lst` (or `$FL_XKB_LST`), sorted by name. `fl_xkb_picker_run()` draws a
search field above that list and returns 1 when the person chose another entry. `fl_xkb_conf_read()` and
`fl_xkb_conf_write()` read and write `LAYOUT=` and `VARIANT=` in `keyboard.conf`. The older four-layout functions
(`fl_kbd_tiles`, `fl_kbd_preview`) are still in the header.

### Time zones and the world map

`fl_tz_count()`, `fl_tz_get()`, `fl_tz_search()` and `fl_tz_local()` read `zone.tab` from tzdata (`$FL_ZONEINFO`,
else `/usr/share/zoneinfo`). `fl_worldmap_draw()` draws the flat map with a dot for every zone and returns the zone
clicked. `fl_tzsearch_field()` and `fl_tzsearch_popup()` make a city search field whose suggestion list opens over
the widgets below. Draw the field first, then the other widgets, and then the popup.

## Input, timers and the clipboard

- Enter, Space and Keypad Enter activate a focused button or switch.
- `ui->key` is set only in the pass where the key was pressed or repeated. The widget that handles it clears it.
- Key repeat uses the rate and delay from the compositor's `wl_keyboard.repeat_info`. Until that arrives, libflui
  uses 25 repeats per second after a 400 ms delay.
- `ui->clicks` counts a second press that comes within 400 ms of the first, at a distance of less than 5 px.
- A raw `key` or `pointer` callback in `fl_win_opts` sees input before the widgets. Return 1 to keep the widgets
  from seeing it.

| Function | Purpose |
|---|---|
| `fl_timer_new(app, cb, ud)` | creates a timer. |
| `fl_timer_arm(t, first_ms, every_ms)` | starts it: first after `first_ms`, then every `every_ms`. `0, 0` stops it. |
| `fl_timer_free(t)` | releases it. |
| `fl_fd_add(app, fd, events, cb, ud)` | calls `cb(ud, fd, revents)` when `fd` is ready for the `poll(2)` mask `events`. |
| `fl_fd_remove(app, fd)` | stops watching `fd`. |
| `fl_clipboard_set(app, text, len)` | takes the Wayland clipboard (`wl_data_device`). |
| `char *fl_clipboard_get(app, &len)` | returns malloc'ed text, or NULL. The caller frees it. |

Timers and descriptors run in the same loop as the windows, so their callbacks may change state and then call
`fl_win_redraw()`. `flview` uses one timer to clear its status line after a few seconds and another to load thumbnails in the
background.

## Translation

Every visible string is marked with `_()` (see [docs/TRANSLATING.md](../TRANSLATING.md) for the whole workflow):

- `_("Save")` returns the text in the desktop language, or `"Save"` when no catalog has it. The English text is the
  key, so a missing entry is never an error.
- `N_("Save")` marks a string in a static table without translating it. Translate it where it is shown, with
  `fl_tr(table[i])`.
- `fl_trn("%d file", "%d files", n)` picks the plural form for `n`.
- `_C("context", "Install")` and `NC_` tell apart two English texts that are the same word in another language
  (for example a step and a button).
- `fl_strftime()` formats dates with the day and month names of the desktop language. Pass the format through
  `_C("date format", ...)` so that a language can reorder it.

The catalogs are loaded by the program's own name (`program_invocation_short_name`, so the binary name) and by
`flui`, from `/usr/share/locale-fl/LANG/`. `FL_LANG` overrides the language for one program. The toolkit does not
translate by itself: each program's strings are its own.

## Header-only helpers

Three headers do not need linking. They are installed next to `flui.h`.

- `flpalette.h`: the colour tokens of both schemes.
- `fluserdir.h`: `fl_user_dir(key, name, out, cap)` finds a user folder (Desktop, Documents, Downloads, Music,
  Pictures, Videos). It reads `user-dirs.dirs` first, then the capitalised folder of the home directory, then the
  lowercase one from older accounts. It never renames anything. `fl_user_dir_make()` creates the default folder.
- `flflat.h`: the flat two-tone sidebar icons of Settings, Themes and Files. `fl_flat_named("home")` returns an icon
  and `fl_flat_draw(&ui->cv, icon, x, y, 20, active, fl_th.bg)` draws it.

## Headless tests

A program can be tested without a compositor. The environment variables are read before the program starts:

| Variable | Effect |
|---|---|
| `FLUI_PPM=FILE` | `fl_app_new()` does not connect. `fl_app_run()` draws the first frame of each window to `FILE` as a PPM picture (`FILE.1`, `FILE.2`, ... for further windows) and returns. |
| `FLUI_PPM_DELAY=MS` | lets fds and timers run for `MS` milliseconds before the picture is taken. |
| `FLUI_CONF=FILE` | another `desktop.conf`. |
| `FL_KEYBOARD_CONF=FILE` | another `keyboard.conf` (default `/etc/keyboard.conf`). |
| `FL_ZONEINFO`, `FL_TZ_ETC`, `FL_NOW` | test hooks of the time zone functions. `FL_NOW=EPOCH` fixes the time. |
| `FL_LANG`, `FL_LOCALE_DIR` | language and catalog directory for translation tests. |

`src/flview/tests/run.sh` shows the pattern: it generates pictures, runs the viewer with `FLUI_PPM` and checks the
PPM and the side effects of the keys. `src/flui/test-scroll.c` (`make check` in `src/flui`) sends synthetic pointer
events to the scrollbar and list code without a compositor or fonts.

## Known limits

- libflui has no accessibility tree and no screen-reader support.
- There is no rich-text or scrollable text view widget. Programs build one from `fl_text_in`, `fl_list` and
  `fl_scrollbar`.
- Decoration is client-side only when `decorated = 1`. Window frames that `flcomp` draws itself are described in
  [chapter 23](23-compositor-protocols.md).
- Only the functions in `flui.h` are the supported API. Internal names in `internal.h` may change without notice.

## See also
- [23. Compositor and protocols](23-compositor-protocols.md): the Wayland side that libflui talks to.
- [24. Writing an app](24-writing-an-app.md): a complete small program, step by step.
- [21. Recipes](21-recipes.md): how a program is packaged.
- [docs/CONFIG.md](../CONFIG.md): every `desktop.conf` key and its owner.
- [docs/TRANSLATING.md](../TRANSLATING.md): the translation workflow.
