# 8. Settings reference

> Every page of **Settings** and of **Themes**: what each setting does, and the key it writes in
> `~/.config/freelfs/desktop.conf` (or in the file named). You do not have to edit that file by hand.
> This chapter is for people who set up FreeLFS and want to know what a setting changes.

## In this chapter

- [Opening Settings](#opening-settings)
- [General](#general)
- [Display](#display)
- [Power](#power)
- [Mouse & touchpad](#mouse--touchpad)
- [Keyboard](#keyboard)
- [Workspaces](#workspaces)
- [Date & time](#date--time)
- [Wi-Fi](#wi-fi)
- [Bluetooth](#bluetooth)
- [Printers](#printers)
- [Snapshots](#snapshots)
- [About](#about)
- [Themes](#themes)

## Opening Settings

- Open the start menu and choose **Settings**. You can also choose **Settings** from the desktop's right-click menu.
- Settings has a sidebar with these pages, in this order: **General**, **Display**, **Power**, **Mouse & touchpad**,
  **Keyboard**, **Workspaces**, **Date & time**, **Wi-Fi**, **Bluetooth**, **Printers**, **Snapshots**, **About**.
  A page that has no hardware to work with says so on the page.
- To open one page from a terminal, use `flsettings --page NAME`. The names are `general`, `display`, `power`, `mouse`,
  `keyboard`, `workspaces`, `datetime`, `wifi`, `bluetooth`, `printers`, `snapshots` and `about`. A few other names work too
  (for example `wallpaper` opens Display).
- `flsettings --set-wallpaper FILE` sets a PNG or JPEG picture as the wallpaper, without opening a window.

Most settings apply at once and have no **Apply** button. The exceptions are on the Display page (see below).
Settings writes its values to `~/.config/freelfs/desktop.conf`. Programs that are open follow the change at once.

## General

| Setting | Key | What it does |
|---|---|---|
| **Language of the desktop** | `language` | Shows the current language as a button. Press it to choose a language. Only languages with a translation are listed; more appear as they are translated. Programs that are open switch at once. For text in Chinese, Japanese, Korean, Arabic, Hindi, Bengali, Hebrew or Thai (on web pages, in file names), install the optional package **fonts-noto-world** from the Software Store. |
| **Theme** | `theme` | **Dark** or **Light**: the colours of the panel, windows and menus. |
| **Accent color** | `accent` | Six colour squares: green, teal, blue, amber, orange and rose. The chosen colour is used for buttons, selections and highlights. |
| **More in Themes** | | The **Open Themes** button opens the Themes app. See [Themes](#themes). |
| **Show names** | `panel_labels` | Shows the name of each open window next to its icon in the panel. Off by default. |
| **System sounds** | `sounds` | Turns the short sounds for sign-in, alerts, volume and screenshots on or off. Music and video are not affected. |
| **Test** | | Plays a notification sound. It is shown only while **System sounds** is on. |

## Display

The Display page has four parts: **Screens**, **Night light**, **Brightness** and **Wallpaper**.

### Screens

| Setting | Key | What it does |
|---|---|---|
| **Arrangement** | `output.NAME` | Drag a screen to move it. Screens snap edge to edge. |
| **Enabled** | `output.NAME` | Turns a screen on or off. |
| **Resolution and refresh** | `output.NAME` | The size and the refresh rate the screen runs at. The list shows only the modes that the screen reports. |
| **Scale** | `output.NAME` | 100, 125, 150, 175 or 200 percent. A larger scale makes text and windows bigger. Scales that leave too little room for the desktop are not offered. |
| **Primary** | `output.NAME` | The main screen. The panel and the start menu are shown there. |

Changes to screens are not final until you keep them. When you change a screen, the page shows **Apply** and
the note "You get 15 seconds to keep the change." Press **Apply**. The page then asks **Keep these settings?**
with a countdown. Press **Keep** to keep the new settings. Press **Revert**, or wait until the countdown ends,
and the old settings come back. This protects you from a mode that your screen cannot show.

The `output.NAME` key holds the state of one screen, for example `mode=1920x1080@60 scale=1 pos=0,0 enabled=1 primary=1`.
Settings writes it for you.

### Night light

| Setting | Key | What it does |
|---|---|---|
| **Night light** | `nightlight` | **Off**, **On** or **Auto**. Night light makes the colours warmer. |
| **Warmth** | `nightlight_temp` | Shown in kelvin, from 2700 K (very warm) to 6500 K (normal). It appears when the night light is On or Auto. |
| **From** and **To** | `nightlight_from`, `nightlight_to` | The times for **Auto**, written as `HH:MM`. The default is 20:00 to 07:00. |

### Brightness

| Setting | Key | What it does |
|---|---|---|
| **Brightness** | `brightness` | Changes the brightness of the screen's backlight, in steps of 5 percent. The brightness keys on the keyboard change the same value. |

If the screen has no backlight that FreeLFS can change (for example an external monitor), the page says
"This screen has no backlight to adjust".

### Wallpaper

| Setting | Key | What it does |
|---|---|---|
| **Match the accent color** | `wallpaper` = `accent` | The default. The big F on the desktop takes the colour of the accent. |
| Accent colour squares | `wallpaper` | One of the six accent colours as a plain wallpaper. |
| **Use your own picture (PNG or JPEG)** | `wallpaper` = `user:NAME` | Type or paste the path of a picture, then press **Use picture**. The picture is scaled to fit 2560 by 1440 pixels and kept in your data folder. Pictures larger than 64 megapixels and CMYK JPEG files are refused. |
| **Remove** | | Deletes a picture you imported. |

## Power

The Power page decides what the computer does when you close the lid, press the power button, run low on battery or
stay idle. It has three groups: **Closing the lid and the power button**, **Battery** and **Power saving**.

| Setting | Key | Choices and default |
|---|---|---|
| **When the lid is closed** | `lid_action` | **Sleep** (default), **Lock**, **Nothing**. The screen locks before the computer sleeps. With an external monitor connected, closing the lid only locks the screen. |
| **Power button** | `power_key_action` | **Ask** (default), **Sleep**, **Shut down**, **Nothing**. With **Ask**, a press opens a window with Sleep, Restart, Shut down and Cancel. |
| **Battery critically low** | `battery_critical_action` | **Sleep** (default), **Shut down**, **Nothing**. The action happens 60 seconds after the warning, unless the charger is plugged in. |
| **Sleep when idle on battery** | `idle_suspend_battery_min` | **Never**, 5, 10, 15 (default) or 30 minutes without any key, mouse or touchpad input. |
| **Sleep when idle on mains** | `idle_suspend_ac_min` | The same, while the charger is plugged in. The default is **Never**. |
| **Say when the charger is plugged in or out** | `notify_power_source` | Shows a short notice with the charge and the time left. On by default. |
| **Power saving mode** | `power_saver` | A slower processor, a dimmer screen and 30 frames a second. Turn it off to get the full speed back. |

Idle sleep waits while a window is full screen or a program plays sound or video. The critical battery level (`battery_critical_pct`, 5 percent by default) has no page; it is set in the configuration file only.

## Mouse & touchpad

The page has three groups: **Pointer**, **Mouse** and **Touchpad**. A group that finds no device says "none detected".

| Setting | Key | What it does |
|---|---|---|
| **Pointer speed** | `pointer_speed` | How far the pointer moves for a given movement, from -100 to 100. |
| **Acceleration** | `pointer_accel` | **Adaptive** (default) moves the pointer faster on quick movements. **Flat** keeps one speed. |
| **Left-handed** | `left_handed` | Swaps the left and right mouse buttons. |
| **Natural scrolling** (Mouse) | `mouse_natural` | The content moves with the wheel, as on a phone. |
| **Natural scrolling** (Touchpad) | `touchpad_natural` | Two fingers move the content, not the scrollbar. |
| **Tap to click** | `tap_click` | A light tap on the touchpad counts as a click. On by default. |
| **Disable while typing** | `typing_disable` | Ignores the touchpad while you type. On by default. |

## Keyboard

| Setting | Key | What it does |
|---|---|---|
| **Layout** | `keyboard`, `/etc/keyboard.conf` | A list of keyboard layouts with a search field. Type a language, country or layout name to find one, then pick it. The layout is used at once in every program. The page says where the choice is saved: "Saved for every user, from the next start." when the computer allows it. Otherwise it says "Saved for you" and gives the administrator rights it needs. |
| **Repeat delay** | `key_repeat_delay` | How long a key must be held before it repeats. Default 600 ms. |
| **Repeat rate** | `key_repeat_rate` | How many times a held key repeats per second. Default 25. |
| **Num Lock at start** | `numlock` | Turns Num Lock on when the desktop starts. |
| **Try it** | | A text field. Type here to test the layout and the repeat. |
| **Shortcuts** | | A read-only list of the main desktop keys. The full list is in [05-keyboard-shortcuts.md](05-keyboard-shortcuts.md). |

The layout is the setting for the whole computer. Only the administrator can change `/etc/keyboard.conf` for every user.

## Workspaces

Workspaces are separate desktops. You can have up to 8 across and 8 down.

| Setting | Key | What it does |
|---|---|---|
| **Across** and **Down** | `workspaces` | The number of workspaces side by side and in rows, from 1 to 8 each. The line below shows the total, for example "4 across, 2 down". |
| **Quick choice** | `workspaces` | 1, 2, 4, 6 or 8 workspaces, in one click. |

The default is 2 across and 2 down. The key holds the grid as `COLSxROWS`, for example `3x2`.
Windows on a workspace that is removed move to the last workspace that is left.

The page also lists the keys: **Super+Ctrl+Arrows** switches workspace, **Super+Shift+Arrows** moves a window to the
next workspace, and **Super+Tab** shows the overview. In the panel, click a square of the workspace picture to go there,
scroll over it to step through them, or right-click it to add or remove a workspace.

## Date & time

| Setting | Key | What it does |
|---|---|---|
| **Time zone** map and search | | Click a place on the map to choose its time zone, or type a city or country in the **Search for a city or country** field. |
| **Clock format**: **24-hour** or **12-hour** | `clock_24h` | How the time is written in the panel. Default 24-hour. |
| **Set time automatically** | | Turns the automatic time service on or off. A line below the switch says when the time was last synchronized, or whether the service is still waiting for the network. |
| **Sync now** | | Asks the time service for the time again. Shown while the automatic time is on. |
| **Date and time** (fields `YYYY-MM-DD` and `HH:MM`, and **Set**) | | Sets the date and time yourself. Shown only while **Set time automatically** is off. Turn it off first. |

Changing the time zone or the clock asks for your password, in the password dialog. Nothing changes if the password is
wrong or the dialog is cancelled. The time zone is a system setting. Settings also writes `tz_changed` to `desktop.conf`, so the panel's clock follows it.

## Wi-Fi

| Setting | What it does |
|---|---|
| **Wi-Fi** switch | Turns Wi-Fi on or off. |
| **Networks** | The networks around you. Each row shows the signal strength and a lock for a secured network. |
| **Scan** | Looks for networks again. Press it when the list is old. |
| **Connect** | Connects to the selected network. A secured network asks for its password first. |
| **Show** / **Hide** | Shows or hides the password you are typing. |
| **Disconnect** | Leaves the current network. |
| **Forget** | Removes a saved network, so that the computer no longer joins it by itself. |
| **Wired** | A status line for a network cable. It says "No cable plugged in" or "No wired adapter" when there is none. |

Notes:

Some network types are not supported yet. For those, the page says so. "No Wi-Fi hardware found" means the kernel did not
load a driver or firmware for the adapter. See [09-troubleshooting.md](09-troubleshooting.md#wi-fi).

## Bluetooth

| Setting | What it does |
|---|---|
| **Bluetooth** switch | Turns the Bluetooth adapter on or off. |
| **Paired devices** | Devices you have paired before. Each row can **Connect**, **Disconnect** or **Forget** the device. Forget asks first. A battery level shows when the device reports it. |
| **Nearby devices** and **Search** | **Search** looks for devices for 10 seconds. Put the device in pairing mode first. Then press **Pair** next to it. |

Without an adapter the page says "No Bluetooth adapter found". The Bluetooth icon in the panel only appears when there is an adapter.

## Printers

| Setting | What it does |
|---|---|
| **Find printers** and **Search** | Looks for printers on the network and on USB for about 10 seconds. |
| **Add** | Adds a printer that was found. It uses the printer's own driverless support (IPP Everywhere). |
| **Default** | Makes this printer the default. |
| **Test page** | Sends a test page to the printer. |
| **Cancel jobs** | Stops all print jobs of this printer. |
| **Remove** | Removes the printer. It asks first: "Remove this printer? Its queue and settings go." |

Without the printing tools the page says "Printing is not installed". Printing has not been tested with a real printer yet
(see [Known limits](#known-limits)).

## Snapshots

A snapshot is a saved copy of the system. FreeLFS takes one before each change to the installed software, so an update that
breaks something can be undone. The page keeps the newest 8 snapshots (`keep` in `/etc/flsnap.conf`). The oldest go first.
The snapshot that the system runs from is never removed.

| Setting | What it does |
|---|---|
| **Take a snapshot** | Saves a snapshot now, with the reason "taken in Settings". The row also says that updates take one, and how many are kept. |
| **Go back to this** | Makes that snapshot the system you start after the next restart. It asks **Go back to this state?** first. The state you leave is kept as a snapshot too. |
| **Delete** | Removes a snapshot. It asks **Delete this snapshot?** first. A deleted snapshot cannot be brought back. |
| **Make this the current state** | Appears when you started an earlier state. It keeps that state as the current one. |

Each snapshot shows its number, its date, the reason and the number of packages. The list says "No snapshots yet" until the first one is taken.
To go back to a snapshot from the boot menu instead, see [09-troubleshooting.md](09-troubleshooting.md#going-back-to-an-earlier-state).

## About

| Section | What it shows or does |
|---|---|
| **This computer**: **System**, **Kernel**, **Processor**, **Memory**, **Computer**, **Graphics** | The version of FreeLFS, the kernel, the processor, the memory, the computer's make and model, and the graphics driver. |
| **Save a report** | Makes a report of logs and hardware information. It takes about ten seconds. The page says where the file is. See [Reporting a problem](09-troubleshooting.md#reporting-a-problem). |
| **Keep my files on this USB stick** | On the live system only. Creates a 4 GB file on the stick, so your files and settings stay on the stick after a restart. It asks first, and changes nothing else on the stick. |

## Themes

Themes is the place for the look of the desktop. Open it with **Open Themes** on the General page, or with `fltheme` in a
terminal. Its sidebar has seven pages. Each change is saved at once, and the desktop follows it. There is no Apply button.

### Presets

| Option | What it does |
|---|---|
| **FreeLFS Dark** | The default look. Dark colours, green accent, and every setting back to its default. |
| **FreeLFS Light** | Light colours. The other settings stay as they are. |
| **Compact** | Smaller text, a smaller title bar and a smaller panel. |
| **Large** | Bigger text, a bigger panel and bigger icons. |
| **My presets** | Saves the current look under a name (**Save current**). Each saved look has **Apply** and **Delete**. Names can have letters, digits, spaces, `-` and `_`, up to 32 characters. |
| **Reset** | Puts every setting of this page back to its default. |

### Colours

| Setting | Key | What it does |
|---|---|---|
| **Scheme**: **Dark** or **Light** | `theme` | The colour scheme. |
| **Accent colour** | `accent` | The six colour squares, the same as on the General page. |
| **Custom accent** | `accent` | Six hexadecimal digits, for example `3A7BD5`, then Enter. **Reset** removes the custom colour. |
| **Wallpaper** | `wallpaper` | Says that the wallpaper follows the accent colour. **Change in Settings** opens the Display page. |

### Fonts

| Setting | Key | What it does |
|---|---|---|
| **Family** | `font` | The font of the interface: IBM Plex Sans, IBM Plex Mono, DejaVu Sans or DejaVu Sans Mono (only the ones installed). The terminal keeps its own monospace font. |
| **Text size** | `font_size` | From 11 to 16 pixels. 13 is the default. |

### Windows

| Setting | Key | What it does |
|---|---|---|
| **Buttons** | `buttons` | **Right** (default) or **Left**: the side of the minimize, maximize and close buttons. |
| **Title bar** | `titlebar` | **Normal** (34 pixels) or **Compact** (28 pixels). |
| **Corners** | | Square. There is no setting for rounded corners. |

### Panel

| Setting | Key | What it does |
|---|---|---|
| **Position** | `panel_position` | **Bottom** (default) or **Top**. The start menu moves with the panel. |
| **Height** | `panel_height` | From 36 to 60 pixels. The default is 44. |
| **Icon size** | `panel_icon_size` | From 16 to 28 pixels. |

### Animations

| Setting | Key | What it does |
|---|---|---|
| **Motion** | `animations` | **On** (default), **Reduced** (fades only) or **Off** (every change happens at once). |
| **Speed** | `animation_speed` | From 0.5 to 2 times the normal speed. The default is 1. With **Off** chosen, the page says "Animations are off". |

### Boot screen

| Setting | What it does |
|---|---|
| **Flat (default)** | A flat F with a thin spinner. It fades in, then the login screen appears. |
| **Legacy (3D)** | The glossy 3D logo, with glow and a light sweep. |

The choice is for the whole computer, and it applies at the next boot. Changing it asks for your password.
Press **Esc** on the boot screen to show the text console instead.

### Command line

```sh
fltheme --page presets       # or: colours, fonts, windows, panel, animations
fltheme --list               # the presets, yours and the built-in ones
fltheme --apply NAME         # apply a preset
fltheme --save NAME          # save the current look as a preset
fltheme --reset              # back to the defaults
```

Your own presets are small files in `~/.config/freelfs/themes/`. A preset does not change the wallpaper.

## Known limits

- Settings can only show what the kernel and the drivers report. See [HARDWARE.md](../HARDWARE.md) for what is tested.
- The screen arrangement and the scale are tested on the QEMU virtual display and on the AMD laptop. Intel graphics are not
  tested on real hardware yet.
- Most languages other than German show English for the parts that are not translated yet.
- The boot screen asks for your password when you change it. The keyboard layout for all users needs administrator rights, and the page says so when it cannot save it.

## See also

- [05-keyboard-shortcuts.md](05-keyboard-shortcuts.md) for every keyboard shortcut.
- [07-files-drives-usb.md](07-files-drives-usb.md) for USB sticks and ejecting.
- [09-troubleshooting.md](09-troubleshooting.md) for what to do when a setting does not work.
- [docs/CONFIG.md](../CONFIG.md) for every key of `desktop.conf` and the other configuration files.
