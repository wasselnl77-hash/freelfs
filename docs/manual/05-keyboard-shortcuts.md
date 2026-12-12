# 5. Keyboard shortcuts

> This chapter lists the keys of the desktop, the media keys, the lock screen and the programs that come with FreeLFS.
> It is for everyone who uses FreeLFS. Each key was checked against the program's source code. Where a shortcut is
> described in [chapter 4](04-the-desktop.md), this chapter gives only the key.

## In this chapter

- [How to read the tables](#how-to-read-the-tables)
- [Desktop](#desktop)
- [Media keys](#media-keys)
- [Start menu and panel](#start-menu-and-panel)
- [Workspace overview](#workspace-overview)
- [Clipboard history](#clipboard-history)
- [While the screen is locked](#while-the-screen-is-locked)
- [Files](#files)
- [Terminal and shell](#terminal-and-shell)
- [Text Editor](#text-editor)
- [Images](#images)
- [Videos](#videos)
- [Music](#music)
- [Documents](#documents)
- [Archives](#archives)
- [General Manager](#general-manager)
- [Snappel](#snappel)
- [FreeBWS](#freebws)
- [Settings, Themes and the login screen](#settings-themes-and-the-login-screen)
- [Known limits](#known-limits)

## How to read the tables

- **Super** is the key with the Windows logo. Some keyboards call it Meta or the Command key.
- Keys joined with `+` are pressed together: **Ctrl+Shift+C** means hold Ctrl and Shift, then press C.
- "Hold" means keep the key down.
- A key marked "Esc closes" closes the current window, list or popup.

## Desktop

These keys work anywhere on the desktop. The desktop takes them before the program you are using sees them.

| Keys | What it does |
|---|---|
| Super (pressed on its own) | Opens or closes the start menu |
| Alt+Tab | Next window. Hold Alt while you press Tab |
| Alt+Shift+Tab | Previous window |
| Super+Left | Snaps the window to the left half. On a window snapped to the right, it returns it to its old place |
| Super+Right | Snaps the window to the right half. On a window snapped to the left, it returns it to its old place |
| Super+Up | Maximizes the window |
| Super+Down | Restores a maximized window, returns a snapped window to its old place, or minimizes a normal window |
| Super+E | Opens Files |
| Super+T | Opens Terminal |
| Ctrl+Alt+T | Opens Terminal |
| Super+L | Locks the screen (only where a lock program is installed) |
| Super+Ctrl+Left, Right, Up, Down | Switches to the workspace next to this one. There is no wrap-around at the edges |
| Super+Shift+Left, Right, Up, Down | Moves the focused window to the workspace next to this one. The view follows the window |
| Super+Tab | Opens the workspace overview. Esc closes it |
| Print | Opens the Snappel bar. Press Print again during a recording to stop it |
| Shift+Print | Takes a picture of the whole screen at once. It is saved to `~/Pictures/screenshots` |
| Super+Shift+S | Opens the Snappel window |
| Ctrl+Shift+Esc | Opens General Manager, the task manager |
| Ctrl+Alt+F1 to F12 | Switches to a text console |
| Ctrl+Alt+Backspace | Ends the desktop session at once. Unsaved work is lost |
| Esc (while dragging) | Cancels a drag and drop |

Notes:

- Print needs Snappel. Without Snappel, Print and Shift+Print save the whole screen to `~/Pictures` at once.
- On the login screen, Super+E, Super+T, Ctrl+Alt+T and Ctrl+Shift+Esc do nothing.
- Ctrl+Alt+Backspace has no confirmation. It is the way out of a stuck desktop.

## Media keys

These keys are on many laptops and keyboards. A small indicator on the screen shows what changed. They also work
while the screen is locked.

| Key | What it does |
|---|---|
| Volume up, Volume down | Changes the volume by 5 %, up to 100 %. Hold the key to repeat |
| Mute | Mutes or unmutes the sound |
| Microphone mute | Mutes or unmutes the microphone |
| Brightness up, Brightness down | Changes the screen brightness in steps of 5 %, never below 5 % |
| Play / pause | Plays or pauses the music player (Music) |
| Stop | Stops the music player |
| Next track, Previous track | Moves to the next or previous track in Music |

## Start menu and panel

| Keys | What it does |
|---|---|
| Super | Opens or closes the start menu |
| Type | Searches the programs in the open category |
| Up, Down | Moves the selection in the list |
| Enter | Starts the selected program |
| Esc | Closes the start menu, a flyout (volume, battery, notification centre, night light) or a popup |
| Left, Down (volume bar) | Lowers the volume by 5 % |
| Right, Up (volume bar) | Raises the volume by 5 % |
| Page Down, Page Up (volume bar) | Lowers or raises the volume by 10 % |
| Home, End (volume bar) | Sets the volume to 0 % or 100 % |
| M (volume bar) | Mutes or unmutes |
| Enter, Esc (power window) | Enter does the main button, Esc cancels. Esc also cancels the 30-second countdown of a shutdown or restart |

## Workspace overview

These keys work while the overview (Super+Tab) is open.

| Keys | What it does |
|---|---|
| Tab, Shift+Tab | Moves the highlight to the next or previous workspace, and round |
| Arrow keys | Move the highlight between the workspaces |
| 1 to 9 | Goes to that numbered workspace |
| Enter, Space | Goes to the highlighted workspace |
| Esc | Closes the overview |

## Clipboard history

| Keys | What it does |
|---|---|
| Ctrl+V, held for about half a second | Opens the list of the last 20 pieces of copied text |
| Up, Down, Enter | Chooses an entry and pastes it |
| Esc | Closes the list |
| Ctrl+V, pressed and released quickly | Pastes the newest text, as usual |

## While the screen is locked

Only these keys do anything while the screen is locked. Typing your password is the normal action.

| Keys | What it does |
|---|---|
| Enter | Unlocks, when the password is typed |
| Esc, Ctrl+U | Clears the password field |
| Backspace | Deletes one character of the password |
| Ctrl+Alt+F1 to F12 | Switches to a text console |
| Volume, mute, brightness and microphone keys | Work as in the table above |
| Enter, on the screen that says the lock program is not running | Starts the lock program again |

## Files

The Files program (`flfiles`).

| Keys | What it does |
|---|---|
| Enter | Opens the selected folder, or opens the selected file in its default program |
| Backspace, Alt+Up | Goes up one folder |
| Alt+Left, Alt+Right | Goes back and forward through the folders you visited |
| Arrow keys | Move the selection. Shift with an arrow key extends the selection |
| Page Up, Page Down, Home, End | Move the selection by a page, or to the first and last item |
| Ctrl+A | Selects all |
| Ctrl+C, Ctrl+X, Ctrl+V | Copies, cuts and pastes |
| Ctrl+H | Shows or hides hidden files |
| Ctrl+L | Puts the cursor in the path field |
| Ctrl+Shift+N | Creates a new folder |
| F2 | Renames the selected item |
| F5 | Refreshes the view |
| Delete | Moves the item to the Trash |
| Shift+Delete | Deletes the item for good. Files asks first, because this cannot be undone |
| Menu key | Opens the menu for the selected item |
| Letters | Jumps to the first item whose name starts with that letter |

## Terminal and shell

Terminal (`flterm`) runs the shell `flsh`. The keys in the first table belong to Terminal. The keys in the second table
belong to `flsh`, the line editor at the prompt.

### Terminal

| Keys | What it does |
|---|---|
| Ctrl+Shift+C, Ctrl+Insert | Copies the selection |
| Ctrl+C, with text selected | Copies the selection. Without a selection, Ctrl+C is the usual interrupt |
| Ctrl+Shift+V, Shift+Insert | Pastes |
| Middle click | Pastes |
| Right click | Copies the selection if there is one, otherwise pastes |
| Ctrl+Shift+F | Opens the search in the scrollback. Enter, Up or Page Up goes to an earlier match. Shift+Enter, Down or Page Down goes to a later match. Esc closes the search |
| Ctrl+Shift+T | Opens a new tab |
| Ctrl+Shift+W | Closes the tab |
| Ctrl+Tab, Ctrl+Page Down | Next tab |
| Ctrl+Shift+Tab, Ctrl+Page Up | Previous tab |
| Ctrl+plus, Ctrl+minus | Makes the text bigger, or smaller |
| Ctrl+0 | Returns the text to its normal size |
| Shift+Page Up, Shift+Page Down | Scrolls back and forward through the history |
| Shift+Home, Shift+End | Goes to the start, or the end, of the history |
| Shift+drag | Selects text even when a program asks for the mouse |
| Ctrl+click on a link | Opens the link |

Selecting text with the mouse copies it. The history keeps 10 000 lines.

### Line editor (`flsh`)

| Keys | What it does |
|---|---|
| Ctrl+A, Ctrl+E | Goes to the start, or the end, of the line |
| Ctrl+B, Ctrl+F, Left, Right | Moves one character |
| Alt+B, Alt+F | Moves one word |
| Ctrl+W | Deletes the word before the cursor |
| Alt+D | Deletes the word after the cursor |
| Ctrl+U | Deletes from the cursor to the start of the line |
| Ctrl+K | Deletes from the cursor to the end of the line |
| Ctrl+Y | Pastes what you deleted last |
| Ctrl+T | Swaps the two characters before the cursor |
| Ctrl+L | Clears the screen |
| Ctrl+C | Cancels the line. Nothing runs |
| Ctrl+D | Leaves the shell, on an empty line |
| Ctrl+R | Searches the history for any text you type |
| Up, Down, Ctrl+P, Ctrl+N | Goes through the history. Lines that start with what you already typed come first |
| Right, End, Ctrl+E (at the end of the line) | Accepts the grey suggestion. Ctrl+Right or Alt+F accepts one word of it |
| Alt+. | Inserts the last argument of the previous command |
| Tab | Completes a command, file name, variable or option. When several fit, a menu opens: Tab moves, Enter picks, Esc cancels |

## Text Editor

The editor (`fledit`).

| Keys | What it does |
|---|---|
| Ctrl+N, Ctrl+T | New tab |
| Ctrl+O | Opens a file |
| Ctrl+S | Saves |
| Ctrl+Shift+S | Saves as |
| Ctrl+W | Closes the tab |
| Ctrl+Q | Quits. The editor asks about each tab with unsaved changes |
| Ctrl+Tab, Ctrl+Page Down | Next tab |
| Ctrl+Shift+Tab, Ctrl+Page Up | Previous tab |
| Alt+1 to Alt+9 | Goes to tab 1 to 9 |
| Ctrl+Z | Undoes |
| Ctrl+Y, Ctrl+Shift+Z | Redoes |
| Ctrl+C, Ctrl+X, Ctrl+V | Copies, cuts and pastes |
| Ctrl+A | Selects all |
| Ctrl+F | Finds text. Enter or F3 goes to the next match, Shift+F3 to the previous one. Esc closes the find bar |
| Ctrl+H | Finds and replaces. Tab moves between the two fields. Enter replaces the match and moves on. Ctrl+Enter replaces all |
| Ctrl+G | Goes to a line. Type `120` for line 120, or `120:8` for line 120, column 8 |
| Tab, Shift+Tab | Indents or unindents the selected lines |
| Shift with the movement keys | Extends the selection |
| Home | Goes to the first character of the line. Press again to go to column 0 |

In the find bar, **Aa** makes the search case-sensitive, and **.\*** turns on regular expressions.

## Images

The image viewer (`flview`).

| Keys | What it does |
|---|---|
| Right, Page Down | Next picture |
| Left, Page Up, Backspace | Previous picture |
| Home, End | First, last picture |
| Plus, minus | Zooms in, zooms out. The mouse wheel also zooms |
| 0 or F | Fits the picture to the window |
| 1 | Shows the picture at 100 % |
| Up, Down | Zooms in and out, or pans a picture that is zoomed in |
| R, Shift+R | Turns the picture a quarter turn, and then a quarter turn back the other way |
| [ and ] | Turns the picture a quarter turn each: [ one way, ] the other way |
| W | Makes the picture the desktop wallpaper (PNG and JPEG only) |
| T | Shows or hides the strip of thumbnails |
| Delete | Moves the picture to the Trash |
| Ctrl+P | Prints the picture |
| Q, Esc or Ctrl+W | Quits |

## Videos

The video player (`flvideo`).

| Keys | What it does |
|---|---|
| Space or K | Plays or pauses |
| Left, Right | Back or forward 5 seconds. Shift: 30 seconds. Ctrl: 60 seconds |
| J, L | Back or forward 10 seconds |
| Up, Down | Volume up or down |
| M | Mutes or unmutes |
| F or F11 | Full screen |
| Esc | Leaves full screen, or closes the menu |
| V | Next subtitle track. After the last track, subtitles are off |
| A | Next audio track |
| [ and ] | Slower, faster |
| Ctrl+O | Opens a file |
| Q | Quits |

## Music

The music player (`flmusic`).

| Keys | What it does |
|---|---|
| Space | Plays or pauses |
| Left, Right | Back or forward 5 seconds |
| Alt+Left, Alt+Right | Previous or next track |
| N, P | Next or previous track |
| M | Mutes or unmutes |
| S | Turns shuffle on or off |
| R | Changes the repeat setting |
| A | Adds the selected song to the queue |
| Q | Shows or hides the queue |
| 1, 2, 3 | Albums, Artists, Songs |
| Ctrl+F or / | Moves to the search box |
| Esc | Clears the search |
| Ctrl+Q | Quits |

## Documents

The document viewer (`flpdf`), for PDF, XPS, EPUB and CBZ files.

| Keys | What it does |
|---|---|
| Up, Down, Left, Right | Scroll |
| Space, Page Down | One screen down |
| Shift+Space, Page Up | One screen up |
| Home, End | First, last part of the document |
| N | Next page |
| P | Previous page |
| + or =, - | Zooms in, zooms out |
| Ctrl+mouse wheel | Zooms at the pointer |
| 0 | Fits the page to the width |
| 9 | Fits the whole page |
| 1 | Shows the page at 100 % |
| Ctrl+F or / | Moves to the search box |
| F3, Ctrl+G | Next match. With Shift, the previous match |
| C or F9 | Shows or hides the contents |
| Ctrl+P | Prints the document |
| Esc | Clears the search. With no search, quits |
| Q | Quits |

## Archives

The archive tool (`flarchive`).

| Keys | What it does |
|---|---|
| Up, Down, Page Up, Page Down, Home, End | Moves the selection |
| Enter | Opens the selected row |
| Backspace, Alt+Up | Goes up one folder |
| Ctrl+E | Extracts the whole archive |
| Ctrl+Shift+E | Extracts the selected row |
| Ctrl+O | Opens an archive |
| Ctrl+N | Creates a new archive |
| Ctrl+Q, Ctrl+W | Quits |

## General Manager

General Manager (`general-manager`) is the task manager. It opens with Ctrl+Shift+Esc from anywhere on the desktop.

| Keys | What it does |
|---|---|
| Ctrl+F | Moves to the search box. Esc clears it |
| Ctrl+1 to Ctrl+5 | Switches to tab 1 to 5 |
| Ctrl+Page Up, Ctrl+Page Down, Ctrl+Shift+Tab, Ctrl+Tab | Previous and next tab |
| Up, Down, Page Up, Page Down, Home, End | Moves the selection |
| Right | Expands a collapsed group |
| Left | Collapses a group |
| Enter | Expands or collapses the selected group |
| Delete | Ends the selected task. This sends the normal stop signal (SIGTERM) |
| Shift+Delete | Ends the selected task at once (SIGKILL). Use it only when a task does not respond to Delete |

## Snappel

Snappel (`snappel`) takes screenshots and records the screen. Print and Shift+Print are handled by the desktop.

| Keys | What it does |
|---|---|
| Print | Opens the bar: Region, Window, Full screen, Record, delay, and Save or Copy. During a recording, Print stops it |
| Shift+Print | Takes a picture of the whole screen at once, with a notification |
| Super+Shift+S | Opens the Snappel window |
| In Region mode: drag, then Enter | Saves the selected area. Enter uses the default action, Save or Copy |
| In Region mode: Esc | Cancels |
| Ctrl+Z | Undoes the last mark in the editor |
| Ctrl+C | Copies the picture in the editor |
| Ctrl+S | Saves the picture in the editor |

The last three keys work when you are not typing text.

## FreeBWS

FreeBWS (`freebws`) is the web browser.

| Keys | What it does |
|---|---|
| Ctrl+L, Alt+D, F6 | Selects the address bar |
| Escape, in the address bar | Puts the page's address back. Press Escape again to leave the address bar |
| F5, Ctrl+R | Reloads the page |
| Alt+Left, Alt+Right | Goes back, forward |
| Ctrl+T | Opens a new tab with the address bar selected |
| Ctrl+W, Ctrl+F4 | Closes the tab |
| Ctrl+Shift+T | Reopens the tab you closed last |
| Ctrl+Tab, Ctrl+Page Down | Next tab |
| Ctrl+Shift+Tab, Ctrl+Page Up | Previous tab |
| Alt+1 to Alt+8, or Ctrl+1 to Ctrl+8 | Goes to tab 1 to 8 |
| Alt+9, or Ctrl+9 | Goes to the last tab |
| Ctrl+D | Bookmarks the page |
| Ctrl+Shift+B | Shows or hides the bookmarks bar |
| Ctrl+Shift+O | Opens the bookmarks page |
| Ctrl+J | Opens the downloads page |
| Escape | Closes a menu or a pop-up in the browser |

A middle-click on a tab closes it. Ctrl+click or a middle-click on a link opens it in a background tab.

## Settings, Themes and the login screen

Settings (`flsettings`) and Themes (`fltheme`) have no shortcuts of their own. The usual controls apply: Tab moves between
fields, Enter confirms, and Esc closes a dialog.

Settings > Keyboard shows a read-only list of the main desktop shortcuts. It is shorter than the table in this chapter.
Settings > Workspaces explains the keys for workspaces.

On the login screen and the lock screen, Enter logs in or unlocks. Esc or Ctrl+U clears the password field.

## Known limits

- The keys cannot be changed yet.
- Settings > Keyboard lists **Ctrl+Alt+F1 ... F6** for text consoles. The desktop accepts **Ctrl+Alt+F1** to **F12**.
- Settings > Keyboard does not list **Super+L**, **Shift+Print** or **Super+Shift+S**. Its **Print** line describes an
  old behaviour, so use the table in this chapter.

## See also

- [04-the-desktop.md](04-the-desktop.md): what each shortcut does in context.
- [06-apps.md](06-apps.md): the programs that come with FreeLFS.
- [08-settings-reference.md](08-settings-reference.md): the Settings pages.
- [09-troubleshooting.md](09-troubleshooting.md): what to do when a key or program does not respond.
