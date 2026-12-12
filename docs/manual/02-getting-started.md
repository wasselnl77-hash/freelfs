# 2. Getting started

> This chapter takes you from a downloaded image to a running live session: what you need, how to put the image on a
> USB stick, how the boot menu works, and how to log in and look around. The live session runs from the stick, and
> everything you change is kept in memory unless you set up persistence. It is for people who want to try FreeLFS
> before they install it.

## In this chapter

- [What you need](#what-you-need)
- [Get the image](#get-the-image)
- [Put the image on a USB stick](#put-the-image-on-a-usb-stick)
  - [Option A: write it with dd](#option-a-write-it-with-dd)
  - [Option B: Ventoy](#option-b-ventoy)
  - [Load into RAM](#load-into-ram)
- [Start the computer from the stick](#start-the-computer-from-the-stick)
- [The boot menu](#the-boot-menu)
- [The first login and the keyboard question](#the-first-login-and-the-keyboard-question)
- [The live session](#the-live-session)
- [Keeping your files (persistence)](#keeping-your-files-persistence)
- [Shutting down](#shutting-down)
- [If nothing shows up](#if-nothing-shows-up)

## What you need

| Item | Requirement | Notes |
|---|---|---|
| Computer | 64-bit Intel or AMD processor | ARM is not supported |
| Firmware | **UEFI** mode | BIOS-only computers are not supported |
| Secure Boot | **Off** | The boot loader and kernels are not signed yet |
| Memory | 1 GB | 2 GB or more is more comfortable, because the live session keeps its files in RAM |
| Graphics | A card that the kernel drives | Tested on the two laptops and in QEMU. See [docs/HARDWARE.md](../HARDWARE.md) |
| USB stick | At least 2 GB for the image alone | The image is about 1.1 GB. For saved files, see [Keeping your files](#keeping-your-files-persistence) |
| Network | Optional | Wi-Fi is set up in Settings > Wi-Fi. A network cable works too |

Writing the image erases everything on the stick. Use a stick with nothing you need on it.

## Get the image

The image is one file, named `freelfs-live-` followed by the version, with the extension `.iso`. The current preview is
on the GitHub releases page of the project, at `https://github.com/wasselnl77-hash/freelfs/releases`, with the download
page of the website next to it. Each release also has a `.sha256` file.

Check the file before you use it:

```bash
sha256sum freelfs-live.iso
```

Replace `freelfs-live.iso` with the name of your file. The output must match the value in the `.sha256` file. If the
values differ, the download is damaged. Download it again.

## Put the image on a USB stick

There are two ways. Choose one.

| | Option A: `dd` | Option B: Ventoy |
|---|---|---|
| Stick afterwards | Only FreeLFS | Ventoy, plus any ISO files you copy onto it |
| Keep your files between sessions | No | Yes, with a persistence file |
| Secure Boot | Must be off | Must be off |

### Option A: write it with dd

`dd` is a command that copies the image onto the stick byte for byte. It needs a Linux system, for example the live
system of another distribution or a virtual machine.

1. Plug in the stick and find its name:

   ```bash
   lsblk
   ```

   The stick is the device with the right size. Use the whole device name (for example `sdb`), not a partition (`sdb1`).

2. Write the image as the administrator:

   ```bash
   sudo dd if=freelfs-live.iso of=/dev/sdX bs=4M status=progress conv=fsync
   ```

   Replace `freelfs-live.iso` with your file name and `/dev/sdX` with your stick.

**dd does not ask for confirmation.** If you give the name of your main disk, that disk is erased. Check the name
twice. When the command ends, remove the stick.

### Option B: Ventoy

[Ventoy](https://www.ventoy.net) is a free tool that makes a USB stick start any ISO file you copy onto it. Install
Ventoy on the stick with its own tool first. That step erases the stick. Then:

1. Copy the FreeLFS image file onto the stick. Keep its name, which starts with `freelfs-live`. The live system looks
   for that name.
2. Start the computer from the stick. Ventoy shows a list of the ISO files on the stick. Choose the FreeLFS file.
3. Choose **Boot in normal mode**. Ventoy works in UEFI mode only, with Secure Boot off.

If the stick holds several FreeLFS images, the live system picks the one that matches its own kernel. Keeping only one
image on the stick avoids confusion.

The live system reads its programs from the image on the stick, so **do not unplug the stick while the system runs**.
To use the stick as an ordinary drive, see [Load into RAM](#load-into-ram).

### Load into RAM

With **Load into RAM**, the live system copies the image (about 1 GB) into memory at boot. After that it no longer needs
the stick, and you can remove the stick at any time.

| How | When |
|---|---|
| Automatic | The computer has at least 4 GiB more RAM than the image is large, and the stick has no persistence file |
| Boot menu entry **FreeLFS live (Load into RAM)** | Always loads into RAM. It needs the image size plus 1 GiB of RAM. With less memory, the system stays on the stick |

The copy takes a while, depending on the speed of the stick. The live system shows its progress while it copies. A stick with a persistence file is not loaded automatically, because the file is your home folder. The menu
entry still loads the system, and then the persistent home is not used.

When the system runs from RAM, the file `/run/live/toram` exists.

## Start the computer from the stick

1. Plug in the stick and turn the computer on.
2. Open the boot menu of the firmware. The key depends on the computer. It is often F12, F8, F9 or Esc, and the first
   screen usually shows it.
3. Choose the USB stick. Choose the entry for the stick itself, not a Windows or other entry.

If the computer starts its installed system instead, open the boot menu again, or change the boot order in the
firmware settings. Make sure Secure Boot is off.

## The boot menu

The boot loader is called **flboot**. On the live stick it shows three entries:

| Entry | What it does |
|---|---|
| **FreeLFS live** | The normal start. It starts after a countdown of 3 seconds |
| **FreeLFS live (Load into RAM)** | Copies the system into memory, then frees the stick (see above) |
| **FreeLFS live (verbose: flive.debug)** | The same start, with the boot messages on the screen. Use it when something goes wrong |

Keys in the menu:

| Key | Action |
|---|---|
| Up and Down | Choose an entry |
| Enter | Start the chosen entry |
| Any other key | Stop the countdown, so the menu waits for you |

After the boot menu, the boot screen (flsplash) appears. The system then looks for the image on the disks. It waits up to
20 seconds. If it cannot find the image, it shows a short prompt with four keys:

| Key | Action |
|---|---|
| `r` | Try again |
| `l` | List the disks that were found |
| `p` | Power off |
| `b` | Reboot |

After the boot, the login screen appears. On an installed system the boot menu has more entries, for example earlier
kernels and the snapshots. They are described in [03-installing.md](03-installing.md).

## The first login and the keyboard question

The live user is called **tester**, and it has **no password**. On the login screen, pick **tester** and press
**Log in**.

Before the desktop appears, the system asks which keyboard you use. The window is called **Which keyboard do you have?**.
It works like the installer's keyboard step:

- A search field and a list of all keyboard layouts. Type part of a language or country name to narrow the list.
- A picture of the keys, drawn from the layout you pick.
- A field to try the keys in.

Press **Continue** to save your choice. The live system asks again at the next boot, because the setting is kept in
memory and not on the stick. The installed system keeps the choice (see [03-installing.md](03-installing.md)).

Ctrl+Alt+F2 opens a plain text console with its own login, and Ctrl+Alt+F1 returns to the desktop. The live system has
only this one text console, to save memory. Log in there as `tester` too.

## The live session

The live system is read-only. Its programs come from a compressed image. Everything you change is kept in a layer in
RAM on top of the image:

| What | Where it goes |
|---|---|
| Files in your home folder, changed settings, installed programs, logs | **RAM**. They are lost at shutdown, unless you set up persistence |
| Your computer's disks | **Not written**. The live system does not touch them |
| The stick | Read only. Its data partition is mounted for you, so you can save files there |

The stick's data partition is mounted for the live user, so you can save files to it. Copy files there before you shut
down if you want to keep them.

The Software Store does not load the Flathub catalogue on the live system, because it would use too much memory. It
offers two buttons:

- **Install FreeLFS** opens the installer.
- **Try one small app anyway** loads the catalogue. It uses about 100 MB of memory.

**FreeLFS install** is a desktop icon that starts the installer.

A good first look:

| Try | Where | What to expect |
|---|---|---|
| The start menu | The start button at the bottom left | Programs, grouped, with a search box |
| Wi-Fi | Start menu > Settings > **Wi-Fi** | The networks around you, if the computer has a Wi-Fi card |
| The keyboard layout | Start menu > Settings > **Keyboard** | The layout you chose at the first login |
| The language | Start menu > Settings > **General**, section **Language** | The language of the desktop. See [08-settings-reference.md](08-settings-reference.md) |
| The Terminal | Start menu > **Terminal** | The shell `flsh` with colours and suggestions while you type |
| The web browser | Start menu > **Web Browser** (FreeBWS) | Web pages. See [06-apps.md](06-apps.md) for its limits |
| A report | Settings > **About** > **Save a report** | A file in your home folder that you can attach to a bug report |

## Keeping your files (persistence)

On a **Ventoy** stick you can keep your home folder between sessions. The live system then stores `/home` in a file on
the stick instead of in RAM.

The file is called `freelfs-persist.img`. It is created on the stick's data partition, and the live system uses it from
the next boot. It needs 4 GB of free space on the stick.

There are two ways to create it:

1. Open **Settings > About**, in the section **Live system**, and press **Keep my files on this USB stick**. The window
   says that it creates a 4 GB file and takes a few minutes.
2. In the Terminal, run:

   ```bash
   flpersist create 4G
   ```

   Add `--btrfs` at the end for a btrfs file system instead of ext4. Check the state with `flpersist status`. It prints
   `none` (no file), `ready` (the file exists and is used from the next boot) or `active` (it is in use now).

After you create the file, restart the live system to use it. Only `/home` is kept. The system itself stays the read-only
image.

Notes:

- A stick written with `dd` has no place for the file, so persistence does not work with it.
- Flatpak apps that you install on the live system are stored in your home folder, so they are kept too.

## Shutting down

Open the start menu and choose **Shut down**, **Restart** or **Log out**. A countdown of 30 seconds starts, and
**Shut down now** skips the wait.

Everything in RAM is lost when you shut down, unless you use persistence. Copy the files you want to keep to a stick
first, with Files (see [07-files-drives-usb.md](07-files-drives-usb.md)).

## If nothing shows up

| Symptom | What to try |
|---|---|
| The stick is not in the boot menu | Check the boot menu key, check that Secure Boot is off, and try another USB port |
| The live entry does not start | Choose **FreeLFS live (verbose: flive.debug)** and read the messages on the screen |
| The system does not find the image | Press `r` to try again. Press `l` to see the disks it found. Check that the file name starts with `freelfs-live` |
| The screen stays black after the boot screen | The graphics card may not be supported yet. Try the verbose entry, and report the card in a bug report |
| Something fails after the login | Press Ctrl+Alt+F2 and log in as `tester`. Run `flreport` there, and see [09-troubleshooting.md](09-troubleshooting.md) |

## Known limits

- The live system needs UEFI and Secure Boot off. It does not start on BIOS-only computers.
- Ventoy is tested in its normal mode only.
- Without persistence, everything you change on the live system is lost at shutdown.
- Hardware support is limited. See [docs/HARDWARE.md](../HARDWARE.md) for the status of each machine.

## See also

- [03-installing.md](03-installing.md): install FreeLFS on a disk.
- [04-the-desktop.md](04-the-desktop.md): the desktop, the panel and the tray.
- [07-files-drives-usb.md](07-files-drives-usb.md): files and USB drives.
- [09-troubleshooting.md](09-troubleshooting.md): common problems and how to report them.
