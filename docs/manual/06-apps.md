# 6. Apps

> This chapter describes the programs that come with FreeLFS, one section each: what the program is for, how to open it,
> its main features and what it does not do yet. The names are the ones the start menu shows. For the Settings and Themes
> pages, see [chapter 8](08-settings-reference.md). The keys of every program are listed in
> [chapter 5](05-keyboard-shortcuts.md).

## In this chapter

- [Files](#files)
- [Terminal](#terminal)
- [Text Editor](#text-editor)
- [Images](#images)
- [Videos](#videos)
- [Music](#music)
- [Documents](#documents)
- [Archives](#archives)
- [Web Browser (FreeBWS)](#web-browser-freebws)
- [Software Store](#software-store)
- [General Manager](#general-manager)
- [Hardware](#hardware)
- [Snappel](#snappel)
- [Welcome](#welcome)
- [Settings and Themes](#settings-and-themes)
- [Tools without a window](#tools-without-a-window)
- [Known limits](#known-limits)

Each program is a separate program. The start menu name comes first, then the command in brackets.

## Files

Files (`flfiles`) is the file manager. Use it to browse folders and drives and to copy, move, rename and delete items.
Open it from the start menu or with **Super+E**.

The window has:

- A toolbar with back, forward, up, a path field (**Ctrl+L**), a new-folder button, and two buttons to switch between grid and list.
- On the left, **Places**: your home folder, the folders Desktop, Documents, Downloads, Music, Pictures and Videos (when they exist), and Trash.
- On the left, below them, **Drives**: the system, USB sticks and the boot stick. See [chapter 7](07-files-drives-usb.md).
- The main area, in grid view (large icons) or list view (name, size, date and type). Click a column heading in list view to sort.
- A status line at the bottom. It shows the name, size and date of one selected item, or the number of selected items.

**Opening items.** Press **Enter** or double click. A folder opens in the same window. A file opens in the default app for its type.
**Open with...** lists every app that can open the file.

**Copy, move and delete.** Use **Ctrl+C**, **Ctrl+X** and **Ctrl+V**, or drag items. Drag onto a folder or a sidebar entry to move
them, and hold **Ctrl** to copy. Copying, moving and trashing run in the background, with a progress card at the bottom right and a
**Stop** button. Stop ends the job after the file in progress. If a name is already in use, Files asks **Replace**, **Keep both**
or **Skip**. Tick "Do the same for the rest" to answer once for all of them.

**Trash.** **Delete** moves an item to the Trash. **Shift+Delete** deletes it for good after asking. In the Trash, **Restore** puts an
item back where it was, and **Empty Trash** deletes everything in it.

**Properties.** Right click an item and choose **Properties** to see its name, type, size, modified date, permissions and location.

**Hidden files.** Names that start with a dot stay out of sight. **Ctrl+H** shows them.

**System folders.** Deleting or trashing a system folder, such as `/boot`, shows a "You can't do that." screen. Choose **Never mind**
to keep everything.

**Limits.** Items on a USB stick that you trash are copied into the Trash in your home folder, then removed from the stick. For
details, see [chapter 7](07-files-drives-usb.md).

## Terminal

Terminal (`flterm`) is the terminal window. It starts the shell `flsh` in your home folder. Open it with **Ctrl+Alt+T** or from the start menu.

The terminal handles full-screen programs such as `vim`, `tmux` and `htop`. In a program that uses the mouse, hold **Shift** to select text.

- **Tabs.** **Ctrl+Shift+T** opens a tab in the same folder, and **Ctrl+Shift+W** closes it. **Ctrl+PageUp** and **Ctrl+PageDown** switch tabs.
  The tab bar appears when you have two or more tabs.
- **Copy and paste.** A selection is copied as soon as you release the mouse button. **Ctrl+Shift+C** copies it again.
  **Ctrl+Shift+V**, **Shift+Insert** and the middle mouse button paste.
- **Search.** **Ctrl+Shift+F** searches the scrollback. **Enter** finds the next older match and **Shift+Enter** the next newer one.
- **Zoom.** **Ctrl+plus**, **Ctrl+minus** and **Ctrl+0**.
- **Links.** **Ctrl+click** opens a web link.
- **Scrollback.** The window keeps 10 000 lines. Use the wheel, **Shift+PageUp** and **Shift+PageDown**, or drag the bar at the right edge.

**The shell.** `flsh` is a POSIX shell, so commands from tutorials and most shell scripts work. While you type it:

- Colours commands: green when the command exists, red when it does not.
- Shows grey suggestions from your history. Press **Right** to take one.
- Completes commands, file names, variables and options with **Tab**. When several things fit, a menu opens.
- Searches your history with **Ctrl+R**.
- Gives a hint on a typo, for example "grpe: no such command. Did you mean grep?"
- Shows your user name, the folder and the git branch in the prompt. After a failed command a red mark shows the exit status.
  Commands that take longer than 5 seconds show their time.

Settings for the shell are read from `/etc/flshrc` and `~/.config/flsh/flshrc`. The history is kept in `~/.local/share/flsh/history`.
Type `help` in the shell for its built-in commands.

**Limits.** The terminal does not show images or graphics (sixel). Colour emoji are not available.

## Text Editor

Text Editor (`fledit`) writes and edits plain text. It opens files from Files, or from a terminal with `fledit FILE`.

- **Tabs** with an unsaved-change mark. The open files, the active tab and the cursor position are remembered for the last 100 files
  you used, so the next start opens them again.
- **Find and replace** with **Ctrl+F** and **Ctrl+H**. The search can use plain text or regular expressions. **Ctrl+Enter** replaces all matches at once.
- **Go to line** with **Ctrl+G**. Type `120` or `120:8` for a line and column.
- **Syntax colours** for C, C++, Java, C#, shell, Python, JavaScript, TypeScript, JSON, HTML, XML, CSS, Markdown and the usual
  configuration formats (conf, ini, desktop, YAML, TOML).
- **Auto-indent**, bracket matching and list continuation in Markdown.
- **Safe saving.** The editor writes a temporary file and renames it over the old one. A failed save never leaves half a file.
  A UTF-8 byte order mark and CRLF line endings are kept on save.

**Limits.** Files with NUL bytes (binary files) are refused. Files over 16 MB are shown without colours.

## Images

Images (`flview`) shows pictures. It opens PNG, JPEG and WebP. An animated WebP shows its first frame.

Open a picture, or start Images without a file to open your Pictures folder. The window keeps the whole folder at hand.

- **Next and previous:** **Right** and **Left**, or **Page Down** and **Page Up**.
- **Zoom:** **+** and **-**, or the mouse wheel. **0** fits the picture to the window, **1** shows 100 %.
- **Rotate:** **R** turns clockwise, **Shift+R** counter-clockwise.
- **Thumbnail strip:** **T** shows or hides it.
- **Wallpaper:** **W** uses the picture as your desktop wallpaper. The picture is copied to your wallpapers folder first,
  so you can delete the original.
- **Delete** moves the picture to the Trash.
- **Print:** **Ctrl+P** sends the picture to the default printer with `lp`. Set up a printer first in **Settings > Printers**.

Pictures from a camera show the right way up, because the orientation in their EXIF data is used.

**Limits.** Only PNG, JPEG and WebP are opened. Other formats are not shown.

## Videos

Videos (`flvideo`) plays video files. It is drawn in its own window and uses the mpv player engine.

- **Controls** at the bottom: play and pause, 10 seconds back and forward, a seek bar, speed from 0.5 to 2 times, Audio and Subtitles menus,
  mute, volume and full screen. In full screen the bar hides after 3 seconds without mouse movement.
- **Keys:** **Space** pauses, **Left** and **Right** skip 5 seconds, **F** or **F11** goes full screen, **Escape** leaves it,
  and **Ctrl+O** opens a file with the desktop's file dialog.
- **Subtitles** inside the file, and `.srt`, `.ass` or `.sub` files next to the video with a similar name.
- **Resume.** The position is saved every 15 seconds, and the next time you open the same file it starts there.

Video decodes in software by default. To try the graphics card's decoder, start the player with `FLVIDEO_HWDEC=auto-copy-safe` set.
The player writes a log to `~/.cache/flvideo/mpv.log`.

**Limits.** No playlists, DVD or network streams, and no subtitle delay.

## Music

Music (`flmusic`) plays your music. Its library is your Music folder, `~/Music`. The player reads the tags of the files in it.

- **Views:** **Albums**, **Artists** and **Songs**. The search box filters all three.
- **Queue.** Double click a song to play it, with the rest of the list as the queue. **Add to queue** adds a song to the end.
  The queue panel shows what is up next.
- **Shuffle, repeat** (off, one, all), a seek bar and a volume slider.
- **Formats.** MP3, FLAC, AAC and M4A, WAV, Ogg Vorbis and Opus. The formats depend on the GStreamer plugins installed.
- **Media keys.** The Play, Stop, Next and Previous keys control the player. Any program that uses the standard MPRIS interface can
  control it too.

**Limits.** Embedded cover art is not shown yet. Albums without it get a flat colour tile with the first letter of the album name.

## Documents

Documents (`flpdf`) reads PDF, XPS, EPUB and CBZ files.

- Pages are shown in one continuous column. Zoom, fit to width, or fit to page.
- **Search** with **Ctrl+F** or **/**. Every match on the pages in view is highlighted. **F3** goes to the next match.
- **Contents** with **C** or **F9**, when the file has a table of contents. Click an entry to go to its page.
- **Links.** A click on a link inside the document jumps to its page. A click on a web address copies it to the clipboard.

**Limits.** Password-protected files are reported but not opened. You cannot select and copy text, and annotations and forms
are not shown. Printing from this app is not available.

## Archives

Archives (`flarchive`) opens, extracts and creates archive files.

- **Opens** zip, tar (with gzip, bzip2, xz, zstd, lz4 or lzma compression), 7z, rar, cab, cpio, deb, rpm and ISO files.
- **Creates** zip and tar.zst files.
- **Extract** everything with **Ctrl+E**, or the selected item with **Ctrl+Shift+E**. Extraction never overwrites anything.
  If the name is in use, the new name gets a number, such as "project 2".
- **New archive** (**Ctrl+N**): add files and folders, choose the format and the name.
- **From Files:** right click an archive and choose **Extract here**, or select items and choose **Compress**.

**Limits.** Archives with a password are refused. You cannot add items to or remove them from an existing archive. You can read
7z and rar archives, but you cannot create them.

## Web Browser (FreeBWS)

The start menu shows **Web Browser**. The program is FreeBWS (`freebws`), the built-in web browser. It is built on WPE WebKit and
is light enough for a computer with 1 GB of memory.

**Firefox is the browser to use for sites that FreeBWS cannot handle.** Install it from the Software Store (Flathub).

- **Address bar.** Type an address or a search. An address without a scheme gets `https://`. Anything else is a search.
  Brave Search is the default. Choose another engine in `freebws://settings`.
- **Tabs.** **Ctrl+T** opens a tab, **Ctrl+W** closes it and **Ctrl+Shift+T** reopens the last one closed. **Ctrl+Tab** switches tabs.
  **Alt+1** to **Alt+8** select a tab by number, and **Alt+9** selects the last one.
- **Background tabs.** A background tab you have not looked at for 30 minutes is discarded to save memory. Tabs that are loading or
  playing sound are not discarded. Selecting a discarded tab loads the page again, but its scroll position and form input are lost.
- **Bookmarks.** **Ctrl+D** bookmarks a page, **Ctrl+Shift+B** shows the bookmarks bar, and `freebws://bookmarks` manages them.
  You can import the bookmarks HTML file that Firefox or Chromium export.
- **Downloads** go to `~/Downloads`. **Ctrl+J** opens the downloads page.
- **Ad blocker** is on by default. The shield in the toolbar shows how many items were blocked, and a switch turns the blocker off for
  the site you are on.
- **Dark mode** for light web pages. Set it for the whole browser in Settings, or for one site from the menu.
- **Sandbox.** Web pages run in a sandbox (bubblewrap). Run `freebws --sandbox-check` to see whether the sandbox works on your computer.

**Limits.** Find in page, browsing history, zoom and a private window are not available yet. Some sites do not work in FreeBWS,
for example some sign-in pages and sites with anti-bot checks. For those sites, use Firefox from the Software Store.

## Software Store

The Software Store (`flstore`) finds, installs and updates programs. It has three tabs:

- **Explore.** Featured apps, recently updated apps, categories, search and the FreeLFS packages.
- **Installed.** Everything you have installed, from either source.
- **Updates.** What can be updated, with **Update all**.

There are two sources:

| Source | What it is | Password |
|---|---|---|
| **Flathub** | Apps packaged for Flatpak. They are installed for your account only | Not needed |
| **FreeLFS** | The project's own packages, from the repository set up in `/etc/flpkg.conf` | Needed to install, update or remove, through `flauth`. The same program can reuse it for 2 minutes |

The Flathub source is added for your account when you first log in. Installs show a progress bar. **Cancel** stops a Flathub change.
The update notifier opens the **Updates** tab.

**On the live system,** the Store does not load the Flathub catalogue, which saves memory. It offers **Install FreeLFS** instead.
**Try one small app anyway** loads the catalogue, which takes about 100 MB of memory.

The older **Packages** window is hidden from the start menu. The Store replaces it.

## General Manager

General Manager (`general-manager`) is the task manager. Open it from the start menu or with **Ctrl+Shift+Esc**.

| Tab | What it shows |
|---|---|
| **Processes** | Apps with their child processes, your background processes and system processes. CPU, Memory, Disk and Network columns |
| **Performance** | CPU, memory, each disk, each network adapter and each graphics card, with a 60-second graph |
| **Startup apps** | Programs that start at login. A switch turns each one on or off |
| **Users** | One row per user, with totals. Expand a row to see that user's programs |
| **Details** | A flat table of every process, sortable |

- **End task** (the button, or **Delete**) asks the selected program to stop. **Shift+Delete** stops it at once. Use the forced stop only when
  the normal one does not work.
- **Memory** is the program's share of memory. A page that several programs use is split between them.
- **Disk** shows a dash for processes that belong to another user, because you cannot read their figures.
- The window refreshes once a second.

**Limits.** Network use per process always shows a dash. It needs administrator rights.

## Hardware

Hardware (`flhw`) shows what is in the computer and how well FreeLFS supports it. Open it from the start menu.

| Page | What it shows |
|---|---|
| **Overview** | The model, processor, memory, graphics, disks, how the computer starts (UEFI, Secure Boot), the kernel and the processor temperature. Below them, the **Problems**: devices without a driver, and drivers that miss a firmware file |
| **Devices** | Every part by kind (graphics, Wi-Fi, network, Bluetooth, sound, camera, disks, keyboard and touchpad, USB, other), with its connection, its driver and whether it works |
| **Battery** | The charge, the health (what the battery holds now, compared with when it was new), the capacity in Wh and the charge cycles. Only on a computer with a battery |
| **Advanced** | Settings for people who know what they are doing. See below |

- **Save a hardware report** writes `hardware-report-DATE.txt` to your Documents folder. **Copy the report** puts the same text in the
  clipboard. Attach it to a bug report or a forum post. It lists the parts, their drivers and missing firmware, and holds no personal files
  and no network names.
- **Look again** reads the hardware again, for example after you plug in a USB device.

### The Advanced page

The page starts with an amber warning, and the sidebar marks it with an amber square. These settings change how the computer starts. A wrong
one can stop a device, or the whole desktop, from working.

- **Show technical details** adds the IDs, bus addresses, kernel modules, the modalias and the firmware requests to the Devices page.
- **Kernel options**: the sleep mode (`mem_sleep_default`), PCIe power saving (`pcie_aspm=off`), basic graphics (`nomodeset`), the CPU
  security mitigations (`mitigations=off`, faster on old processors and less safe) and IOMMU passthrough (`iommu=pt`). The choices write into
  one line of options, which you can also edit by hand. **Apply after restart** saves it.
- **Drivers**: click a driver in use (or type its module name), then **Do not load it**, or type options and **Set the options**. The list
  below shows what is set, with a button to undo each.
- **Firmware the kernel asked for and did not find**: often harmless, because many drivers try several versions. A device that does not
  work and is listed there needs that file.
- **Undo all advanced changes** removes every extra option and driver setting.

Every change asks for your password and applies after a restart. Nothing can be changed on the live system, because it would not be kept.

**The way back.** While extra kernel options are set, the boot menu also lists **FreeLFS (without the extra options)**. Start that entry if
the computer does not start with them, then undo the change on the Advanced page. The Safe graphics and snapshot entries never get the extra
options either. Some changes are refused: the options the installer sets (`root=`, `ro`, `rw`, `rootflags=`), options that would open a
root shell (`init=`, `rdinit=`, `single`), and blocking the drivers the computer needs to start (the disk, the file system, the keyboard).

## Snappel

Snappel (`snappel`) takes and marks up screenshots and records the screen.

- **Print** opens a small bar at the top of the screen. Choose **Region** (the default), **Window**, **Full screen** or **Record**.
  Set a **Delay** of none, 3, 5 or 10 seconds. Then choose **Save**, **Copy** or **Edit**.
  - For a region, drag the area, then press **Enter**.
  - For a window, click it.
  - For the full screen, one click takes the picture.
  - **Escape** closes the bar.
- **Shift+Print** takes the whole screen at once. It saves the picture to `~/Pictures/screenshots` and shows a notification. Click the notification to open the picture.
- **Super+Shift+S** opens the Snappel window, with Full screen, Window and Region and a delay of none, 3, 5 or 10 seconds.

**The editor** has Arrow, Box, Text, Highlight, Blur, Pixelate and Crop tools, six colours and widths from 1 to 6. **Undo** removes the last mark.
From the editor you can save the picture, copy it to the clipboard, open it in Images or Files, or start a new capture.

**Recording.** In the Print bar, choose **Record**. Then pick a region, a window or the full screen. With **Audio** you can record
the microphone or the system sound. Audio is off by default, and only the sources the computer has are offered.
While a recording runs, a red dot appears in the tray. Click it, or press **Print** again, to stop.
The video is saved in `~/Videos` as an MP4 file. If the computer has no MP4 encoder, it saves a WebM file. A notification tells you where it is saved.

Recordings run at up to 30 frames per second by default. The file stays playable after a crash or a power cut.

## Welcome

Welcome (`flwelcome`) opens at login. It shows the mascot, Captain Captain, and the text "Thanks for trying FreeLFS!", with the version
of the system and how much memory FreeLFS is using. It also has buttons for:

- **Getting started**, a short tour that opens in the text editor.
- **Settings**, **Software Store** and **Manual and help**.
- **Report a bug**, **Website** and **Source code**.

Turn off **Show this at every login** to stop the window at login. Choose **Close** to finish. The **Welcome** entry in the start menu
opens the window again at any time.

## Settings and Themes

**Settings** (`flsettings`) changes the system. Its pages are General, Display, Power, Mouse & touchpad, Keyboard, Workspaces,
Date & time, Wi-Fi, Bluetooth, Printers, Snapshots and About. Open one page from a terminal with `flsettings --page wifi`.
[Chapter 8](08-settings-reference.md) describes every setting.

**Themes** (`fltheme`) changes how the desktop looks, in one window:

- **Presets:** FreeLFS Dark (the default), FreeLFS Light, Compact and Large. Save your own look as **My presets**.
- **Colours:** dark or light, and the accent colour.
- **Fonts:** the interface font and a text size from 11 to 16 pixels.
- **Windows and panel:** where the window buttons are, the title bar height, the panel edge, height and icon size.
- **Animations:** on, reduced or off, and their speed.
- **Boot screen:** Flat or Legacy. This is system-wide, so it asks for your password.

There is no **Apply** button. Each change shows on the preview at the top of the page and on the real windows at once.

## Tools without a window

These programs have no window and no start menu entry. Apps and other tools use them, or you can run them from a terminal.

| Command | What it is for |
|---|---|
| `flreport` | Collects logs and device details into one file for a bug report. **Settings > About** runs it too. See [chapter 9](09-troubleshooting.md) |
| `flnotify` | Shows a notification from a script: `flnotify "Title" "Text"`. `flnotify --dnd on` or `--dnd off` switches Do not disturb |
| `flpower` | Logs out, restarts, shuts down, or suspends. The panel's buttons use it |
| `flsnap` | Creates, lists, shows and restores system snapshots (`flsnap list`). **Settings > Snapshots** uses it |
| `flmount` | Mounts, unmounts and ejects USB drives. Files uses it. See [chapter 7](07-files-drives-usb.md) |
| `flpersist` | Creates and checks the file that keeps your files on the live USB stick. See [chapter 7](07-files-drives-usb.md) |
| `flauth` | Asks for your password before a system change, in a dialog |
| `flsh` | The shell that the Terminal runs |

## FreeLFS install

FreeLFS install (`flinstall`) installs FreeLFS on a computer. It has an icon on the live desktop and an entry under System in the start menu.
It does not appear on an installed system. Read [chapter 3](03-installing.md) before you press any button that erases a disk.

## Known limits

- Most programs were tested in a virtual machine (QEMU). Check the hardware notes in [chapter 17](17-hardware-drivers.md) before you rely on one.
- Find in page, history and a private window are missing from FreeBWS.
- Each section above lists what that program does not do yet.

## See also

- [Chapter 5: Keyboard shortcuts](05-keyboard-shortcuts.md), every shortcut of the desktop and the programs
- [Chapter 7: Files, drives and USB sticks](07-files-drives-usb.md), copying, the Trash and ejecting a stick safely
- [Chapter 8: Settings reference](08-settings-reference.md), every page of Settings and Themes
- [Chapter 9: Troubleshooting](09-troubleshooting.md), what to do when a program fails

[Back to the table of contents](README.md) · [Next: 07, files, drives and USB](07-files-drives-usb.md)
