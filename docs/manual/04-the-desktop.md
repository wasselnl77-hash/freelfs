# 4. The desktop

> The desktop is drawn by **flcomp**, the compositor, and **flpanel**, which provides the panel, the start menu, the tray,
> the taskbar and the notifications. This chapter is for someone using FreeLFS for the first time. It covers the start menu,
> the panel, windows, workspaces, desktop icons, notifications, the clipboard, locking, sleep and leaving the session.
> The keys are in [chapter 5](05-keyboard-shortcuts.md).

## In this chapter

- [The screen at a glance](#the-screen-at-a-glance)
- [The start menu](#the-start-menu)
- [The panel and the tray](#the-panel-and-the-tray)
- [Workspaces](#workspaces)
- [Windows](#windows)
- [The taskbar](#the-taskbar)
- [Desktop icons and the desktop menu](#desktop-icons-and-the-desktop-menu)
- [Notifications](#notifications)
- [The clipboard history](#the-clipboard-history)
- [Drag and drop](#drag-and-drop)
- [Locking, sleep and leaving](#locking-sleep-and-leaving)
- [The "Something went wrong" screen](#the-something-went-wrong-screen)
- [Themes and performance](#themes-and-performance)
- [Known limits](#known-limits)

## The screen at a glance

| Part | Where | What it is |
|---|---|---|
| Panel | Bottom edge of the screen (or the top, see below) | Start button, pinned programs, one button per open window, tray, clock |
| Start menu | Opens from the start button or the Super key | Programs, search, power buttons |
| Tray | Right side of the panel | Keyboard layout, workspace pager, network, volume, battery, Bluetooth, night light, clock |
| Desktop | The rest of the screen | Wallpaper, desktop icons, windows |
| Notification cards | Top right corner | Short messages that go away by themselves |

The panel is 44 pixels high and sits at the bottom. In **Themes**, on the **Panel** page, you can move it to the top and
change its height (36 to 64 pixels) and the icon size (16 to 32 pixels). The settings are kept in `desktop.conf`
(see [docs/CONFIG.md](../CONFIG.md)).

## The start menu

Press the **Super** key on its own, or click the start button at the bottom left. Press Super again, or Esc, to close it.

The menu has a search box and these categories on the left:

| Category | What it lists |
|---|---|
| **All programs** | Every program |
| **Internet** | FreeBWS, the web browser |
| **Office** | Text Editor and Documents |
| **System** | Files, Terminal, Software Store, Archives, Snappel, FreeLFS install and Welcome |
| **Settings** | Settings and Themes |
| **Recent** | The last 8 files you opened that still exist |

General Manager, Music, Videos and Images are only listed under **All programs**.

Each program is a tile. Type to search, use the Up and Down keys to move, and press Enter to start the selected program.
The **Packages** program is hidden on purpose: the Software Store replaces it.

At the bottom of the menu are the power buttons: **Lock**, **Sleep**, **Log out**, **Restart** and **Shut down**. **Lock** is
greyed out when no lock program is installed. **Sleep** appears only when the kernel can sleep. See
[Locking, sleep and leaving](#locking-sleep-and-leaving).

Right-click a program in the menu to get **Add to desktop** (see [Desktop icons and the desktop menu](#desktop-icons-and-the-desktop-menu))
and **Pin to taskbar** or **Unpin from taskbar** (see [The taskbar](#the-taskbar)). The menu stays open while you choose.

### Search

Start typing in the start menu. The list narrows as you type. Search looks at the program's name, its short description,
its command and its English name, so "web" finds FreeBWS.

Search only looks in the category that is open. To search every program, choose **All programs** first. If nothing matches,
the menu says **No program matches**.

## The panel and the tray

The tray is on the right side of the panel. It shows only what the computer can use.

| Item | Shown when | Click | Other |
|---|---|---|---|
| Keyboard layout (for example `de`) | Always | Changes to the next layout: `de`, `us`, `uk`, `fr` | The change lasts for this session. Settings > Keyboard saves a layout for the next start |
| Workspace pager | More than one workspace | Switches to that workspace | Scroll steps through the workspaces. Right-click opens a menu (see [Workspaces](#workspaces)) |
| Network | Always | Opens Settings > Wi-Fi | |
| Volume | Always | Opens a flyout with a slider, a percentage and a mute button | Scroll over the icon changes the volume by 5 %. Right-click mutes |
| Battery | The computer has a battery | Opens a flyout with the charge, the state, the time left and the **Power saving** switch | Accent colour while charging, red at 15 % or less |
| Bluetooth | A Bluetooth adapter is present | Opens a flyout with a switch and the connected devices | **Bluetooth settings...** opens Settings |
| Night light | Always | Opens a flyout with its switch | **Display settings...** opens Settings > Display |
| Clock | Always | Opens the notification centre | |

### Volume

- Click the icon, then drag the bar or click on it. The arrow keys change the level by 5 %, Page Up and Page Down by 10 %,
  Home and End set 0 % and 100 %, and M mutes.
- The volume keys on your keyboard work in the same way and show a small indicator on the screen.
- Changing the level of a muted output unmutes it.

### Battery and power saving

The battery flyout shows whether the computer runs on battery, is charging or is full, and how much time is left. The
**Power saving** switch does three things:

- it dims the screen to 70 % of its brightness,
- it limits the screen to 30 frames a second,
- it sets the processor to its power-saving governor.

Warnings come once for each discharge:

- At 10 %, a notification says **Battery is low** and offers **Turn on power saving**.
- At 5 %, a critical notification **Battery critically low** stays on the screen. Sixty seconds later the computer sleeps,
  unless the charger is connected. Settings > Power changes this.

When you plug the charger in or pull it out, a notification shows the charge and the time left, for example
"Charging: 57 %". Settings > Power has a switch for these notices (**Say when the charger is plugged in or out**). No
notice appears at login.

### Night light

The night light makes the colours warmer. Its switch is in the flyout of the moon icon. In Settings > Display, under
**Night light**, you choose **Off**, **On** or **Auto**. In **Auto** mode the warm colours are used from 20:00 to 07:00 by
default. The temperature and the times are also set there.

## Workspaces

Workspaces are separate desktops arranged in a grid. The default grid is 2 by 2, so there are four. In Settings > Workspaces
you can choose any grid from 1 by 1 to 8 by 8. Windows on a workspace you remove move to the last workspace that is left.

| To | Use |
|---|---|
| Switch to a neighbouring workspace | Super+Ctrl and an arrow key, or click its cell in the pager |
| Move the focused window to a neighbouring workspace | Super+Shift and an arrow key. The view follows the window |
| See all workspaces | Super+Tab. Click a workspace to go there, or a window to focus it. Esc closes the view |
| Move a window | Right-click its panel button, or the title bar of a FreeLFS program, then choose **Move to workspace N** |

The **pager** appears in the tray when there is more than one workspace. It is a small grid. The workspace you are on is
filled in. Its right-click menu has **Workspace overview**, **Add workspace**, **Remove workspace** and **Workspace settings...**.
**Add workspace** adds a column, and a row once there are eight columns.

New windows open on the workspace you are on. A dialog opens on the workspace of the window it belongs to.

## Windows

Windows of FreeLFS programs draw their own title bars. Programs that still use X11 get a simple title bar from flcomp.
The window buttons are on the right by default. In **Themes** you can move them to the left, and choose a normal title bar
(34 pixels) or a compact one (28 pixels).

### Moving, snapping and maximizing

| Action | How |
|---|---|
| Move a window | Drag its title bar |
| Resize a window | Drag an edge or a corner |
| Snap to the left or right half | Drag it to the left or right edge of the screen. A faint outline shows where it will go. Or press Super+Left or Super+Right |
| Return a snapped window to its old place | Press the opposite snap key on it |
| Maximize | Drag it to the top edge, press Super+Up, or use the button in the title bar |
| Restore, or minimize | Press Super+Down. A maximized window is restored, a snapped window goes back to its old place, and any other window is minimized |

### The title-bar menu

Right-click the title bar of a FreeLFS program, for example Files, Settings or FreeBWS. The menu has:

- **Minimize**, or **Restore** for a minimized window,
- **Maximize**, or **Restore** for a maximized window,
- **Always on top**,
- **Move to workspace N**, one line for each other workspace,
- **Close**.

A middle-click on the title bar closes the window.

### Switching windows

- **Alt+Tab** moves to the next window and **Alt+Shift+Tab** to the previous one. Hold Alt while you press Tab. A row of
  window pictures shows the choice, and the picked window has an outline in the accent colour.
- Clicking a window's button in the panel brings it to the front.

## The taskbar

The taskbar is the row of buttons between the start button and the tray.

### Pinned programs

Four programs are pinned by default: **Files**, **Terminal**, **FreeBWS** and **Software Store**. A pinned program has a button
even when it is not running. Clicking it starts the program. While it runs, its pinned button is the button of its window.
A pin list is kept in `panel_pinned` in `desktop.conf`. A pin for a program that is not installed is skipped.

Rest the pointer on a pinned program that is not running to see a short card with its name and its description.

Right-click a pinned button to get **Unpin from taskbar** (and **Open** when the program is not running). Right-click a
button for a running window to get **Minimize** or **Restore**, a **Move to workspace N** entry for each other workspace,
**Pin to taskbar** or **Unpin from taskbar**, and **Close**. A middle-click on a button closes its window.

### Window previews

Rest the pointer on a window's button for a moment (about 0.4 seconds). A popup appears above it with:

- a live picture of each window of that program, with its title,
- a small **x** that closes that window,
- a click on a picture that raises that window,
- a **+N** card when there are more windows than fit.

A minimized window shows its icon instead of a picture. The pictures refresh once a second while the popup is open. The
popup closes about 0.3 seconds after the pointer leaves the button and the popup.

When the program plays media over MPRIS (for example Music, or a browser playing sound), the popup has a strip at the bottom
with the track and the buttons **previous**, **play / pause** and **next**.

## Desktop icons and the desktop menu

The desktop shows the files and folders in `~/Desktop`, and the programs that ask for a desktop icon. On the live system,
that is the **FreeLFS install** icon.

| Action | Result |
|---|---|
| Click an icon | Selects it. Ctrl+click adds it to the selection |
| Drag on empty desktop | Selects all icons inside the rectangle |
| Drag icons | Moves the selected icons to the nearest free places on the grid |
| Double-click | Opens the file, folder or program |

Right-click an icon to get:

- **Open**,
- **Open with...** (files only),
- **Remove from desktop** (program shortcuts only),
- **Rename...**, **Move to Trash** and **Properties** (files and folders).

**Move to Trash** puts the file in the freedesktop trash (`~/.local/share/Trash`). The position of each icon is kept in
`~/.config/freelfs/desktop-icons.conf`.

Right-click empty desktop to get **New folder**, **New text file**, **Open terminal here**, **Change wallpaper...**,
**Display settings...**, **Settings**, and **Show desktop icons** or **Hide desktop icons**.

### Program shortcuts

In the start menu, right-click a program and choose **Add to desktop**. A shortcut appears in `~/Desktop` with the program's
own icon and name. You can also drag the program from the start menu onto the desktop. A double-click starts the program.
To remove the shortcut, right-click it and choose **Remove from desktop**. The program stays installed.

## Notifications

Notifications appear as cards in the top right corner. The panel shows them.

- At most four cards are stacked. The newest is on top.
- A normal card goes away after 6 seconds, and a low-priority card after 4 seconds. A critical card stays until you close it.
  Cards wait while the pointer rests on them.
- Close a card with its **x**, click it, or click one of its buttons (up to three).
- While the screen is locked, no cards are shown.
- Do not disturb: when it is on, normal and low-priority notifications are not shown as cards. Critical ones still appear.

Click the clock to open the **notification centre**. It shows:

- the **Do not disturb** switch,
- **Clear all**,
- the history of the last 50 notifications, newest first, each with an **x**.

The history is kept until you log out. It survives a restart of the panel, but not a new session.

## The clipboard history

The desktop remembers the last 20 pieces of text you copied. The list is kept in memory and is gone when you log out.
Text longer than 32 KiB is not kept.

To paste from the history, **hold Ctrl+V for about half a second**. A list appears in the upper middle of the screen.
Choose an entry with the Up and Down keys and press Enter, or click it. Press Esc to close the list. A quick press of
Ctrl+V pastes the newest text, as usual.

The history holds text only. It does not keep pictures or files.

## Drag and drop

You can drag files out of a Files window:

- Drop them on another Files window to move them. Hold Ctrl to copy.
- Drop them on a program that accepts files.
- Inside one Files window, drag items onto a folder to move them there.

A label with the number of items follows the pointer. Press Esc while you drag to cancel.

## Locking, sleep and leaving

### Locking the screen

The screen locks when you:

- press **Super+L** (only where a lock program is installed),
- choose **Lock** in the start menu,
- close the lid (the default, see below) or ask the computer to sleep.

The lock screen shows a large clock, the date, your user name and a password field. Type your password and press Enter.
Esc or Ctrl+U clears the field.

While the screen is locked, nothing else responds. The start menu, Alt+Tab, Print and Ctrl+Alt+Backspace do nothing. The
volume and brightness keys and Ctrl+Alt+F1 to F12 (text consoles) still work.

Each wrong password costs one second before the next check. If the lock program crashes, the screen stays locked on a plain
colour, and the desktop starts the lock program again. If that fails, press Enter to start the lock again. Or press Ctrl+Alt+F2,
log in on that console, and run `pkill flcomp` to end the session.

### Sleep, the lid and the power button

**Sleep** is the **Sleep** button in the start menu. It locks the screen first and then sleeps, so that on wake you see the
lock screen and never the old desktop. `flpower suspend` does the same from a terminal.

The lid, the power button, the battery and idle time can also make the computer sleep. You set them in **Settings > Power**:

| Setting | Choices | Default |
|---|---|---|
| When the lid is closed | Sleep, Lock, Nothing | Sleep. With an external monitor connected, the lid only locks |
| Power button | Ask, Sleep, Shut down, Nothing | Ask. A small **Power** window offers Sleep, Restart, Shut down and Cancel |
| Battery critically low | Sleep, Shut down, Nothing | Sleep, 60 seconds after the warning, unless the charger is connected |
| Sleep when idle on battery | Never, 5 min, 10 min, 15 min, 30 min | 15 min |
| Sleep when idle on mains | Never, 5 min, 10 min, 15 min, 30 min | Never |

Idle sleep waits while a video or music is playing, or a window is full screen.

Every sleep and wake is logged in `/var/log/flpower.log`. Include that file when you report a sleep problem. See
[09-troubleshooting.md](09-troubleshooting.md).

**Tested:** sleep, the lid, the power button and idle sleep were tested on one AMD laptop. The Intel laptop is not tested yet.

### Log out, restart and shut down

The power buttons at the bottom of the start menu open a dialog with a 30-second countdown:

| Button | What happens |
|---|---|
| **Log out** | Ends your session. The login screen comes back |
| **Restart** | Restarts the computer |
| **Shut down** | Switches the computer off |

Press **Cancel**, Esc, or close the dialog to stop the countdown. Press the main button to go on at once.

On the login screen, **Shut down** asks you to click again within 4 seconds to confirm.

Ctrl+Alt+Backspace ends the session at once, without a countdown or a question. Unsaved work is lost. Use it only when the
desktop is stuck.

## The "Something went wrong" screen

If the desktop ends badly, for example it crashes or runs out of memory, a screen says **Something went wrong** instead of
the login. It explains what happened and shows a technical line that you can give in a bug report.

| Key | What it does |
|---|---|
| Enter | Restarts the desktop. After a repeated failure the same key reads **Try the desktop once more** |
| R | Restarts the computer |
| S | Shows what the system wrote down. Up, Down, Page Up and Page Down scroll. Esc or S goes back |
| Esc | Goes to a text console |

## Themes and performance

- **Dark or light:** Settings > General > **Theme**.
- **Language:** Settings > General > **Language**, under **Language of the desktop**. Open programs follow at once.
- **Accent colour:** six colours, green, teal, blue, amber, orange and rose. The accent colour marks buttons, selections, the
  volume indicator, the Alt+Tab outline and the caret on the lock screen. Choose it in **Themes**.
- **Themes** (its own program) has these pages: **Presets**, **Colours**, **Fonts**, **Windows**, **Panel**, **Animations**
  and **Boot**.
- **Animations** can be **on**, **reduced** (fades only) or **off**. Their speed is set in **Themes**.
- **Performance mode** saves processor work. In the auto setting it turns on by itself while a window is full screen, and
  only that window is drawn. The **Performance mode** switch in the battery flyout keeps it on.

## Known limits

- The menu of a taskbar button has no **Maximize** item yet. Use Super+Up or the title bar.
- Touch screens are not supported.
- Sleep and wake were tested on one AMD laptop only.

## See also

- [05-keyboard-shortcuts.md](05-keyboard-shortcuts.md): every shortcut, in one list.
- [06-apps.md](06-apps.md): the programs that come with FreeLFS.
- [08-settings-reference.md](08-settings-reference.md): every page of Settings and Themes.
- [09-troubleshooting.md](09-troubleshooting.md): what to do when something does not work.
- [docs/CONFIG.md](../CONFIG.md): the settings keys in `desktop.conf` and the other config files.
