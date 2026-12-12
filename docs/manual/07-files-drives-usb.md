# 7. Files, drives and USB sticks

> This chapter covers the Files app's drives and folders, USB sticks (plugging them in, which file systems work, and
> how to eject them safely), the live system's boot stick, copying and deleting, and which program opens which file.
> It is for anyone who copies files to or from a USB stick, or wants to know where their files are.

## In this chapter

- [Places and Drives](#places-and-drives)
- [USB sticks](#usb-sticks)
- [The boot stick of the live system](#the-boot-stick-of-the-live-system)
- [Copy, move and paste](#copy-move-and-paste)
- [Trash and deleting](#trash-and-deleting)
- [Which program opens a file](#which-program-opens-a-file)
- [Your folders](#your-folders)
- [Known limits](#known-limits)

## Places and Drives

Files (`flfiles`) has a sidebar on the left with two groups.

- **Places** are your home folder, the folders Desktop, Documents, Downloads, Music, Pictures and Videos (each one only when it exists),
  and **Trash**. Desktop, Documents and the others are the folders named in `~/.config/user-dirs.dirs`.
- **Drives** show the system, USB sticks you have plugged in, and the boot stick when you run the live system. Mounted drives
  appear under `/drives` (for example `/drives/MYSTICK`).

A drive that is plugged in but not yet mounted is listed too. Click it to mount it and open it. The eject button next to a drive
unmounts it and powers it off. If mounting fails, Files shows the message in a dialog.

If Files cannot reach the drive helper `flmount`, it lists only the system and the mounts that already exist.

## USB sticks

### What happens when you plug one in

1. The system mounts the stick's partition at `/drives/LABEL`. `LABEL` is the stick's name, changed to a safe folder name.
2. A notification says **USB stick 'LABEL' connected** with an **Open** button. Click **Open** to start Files at the stick.
3. The stick appears under **Drives** in Files.

Sticks are mounted with the options `nosuid`, `nodev` and `noexec`. This means programs stored on the stick cannot run, and device
files on the stick are ignored. This is a safety setting. Programs in your home folder are not affected.

### Which file systems work

| File system | Works | Notes |
|---|---|---|
| FAT32 (`vfat`) | Yes | The usual format for sticks. Files on it belong to your user |
| exFAT | Yes | Large sticks. Files on it belong to your user |
| ext4 | Yes | Linux sticks. Your user gets the top folder when root owns it |
| btrfs | Yes | Same rule as ext4 |
| NTFS (Windows) | No | This build has no NTFS support, so such a stick is not mounted |

Other file systems are not in this build.

If a drive answers "input/output error", for example right after you plug it in, Files asks `flmount` to mount it again.

### Ejecting a stick safely

1. In Files, click the eject button next to the stick. The stick is unmounted and powered off.
2. Wait for the message **Ejected ... It is safe to remove.** Only then take the stick out.

Before it ejects a drive, Files moves its own view to your home folder, so Files does not keep a folder on a drive that is gone.
Programs started from Files, the start menu, the taskbar or the desktop icons also start in your home folder.

If you pull a stick out without ejecting it, the system removes the mount. Files you were writing may be lost. Always eject first.

### Mounting by hand

From a terminal you can use `flmount` yourself. Device names must have the form `/dev/sdb1`.

```bash
flmount list
flmount mount /dev/sdb1
flmount unmount /dev/sdb1
flmount eject /dev/sdb1
```

- `flmount list` prints one line per partition: device, label, file system, size in bytes, mount point and class (`removable`,
  `boot` or `internal`). By default it lists only removable and boot partitions. `--internal` adds internal disks. Files does not use this option.
- `flmount mount` mounts the partition at `/drives/LABEL` and prints where it is.
- `flmount unmount` unmounts it.
- `flmount eject` unmounts every partition of the disk and powers it off.

## The boot stick of the live system

When you start FreeLFS from a USB stick (the live system), the stick shows as **FreeLFS boot stick** in the Drives list.

- **You can save files to it.** The stick is writable for your user. Files you save there stay on the stick after you shut down.
- **Eject and unmount are refused** while FreeLFS runs from the stick. The message says: "FreeLFS is running from this stick. Shut down first,
  or boot with 'Load into RAM'." The live system reads its programs from the stick, so removing it would break the system.
- **Load into RAM** copies the whole system into memory at boot and releases the stick. Then the stick is an ordinary drive,
  and you can eject it. The system chooses this by itself when the computer has at least 4 GiB more RAM than the size of the system image.
  You can choose it in the boot menu.

### Keeping your files between boots

Without persistence, everything you write in the live system's home folder stays in memory. It is lost at shut down.

To keep your files, open **Settings > About** and choose **Keep my files on this USB stick**. This creates a 4 GB file named
`freelfs-persist.img` on the stick's data partition. The file system in it is ext4. The system uses it as your home folder from the next boot on.
The program asks for your password each time.

Persistence works only when the live system was started from an ISO file on the stick (as with Ventoy). A stick written with a plain
disk copy has no file system to hold the file.

Your files remain only on the stick. Copy anything you need to keep to the stick, or use persistence, before you shut down.

## Copy, move and paste

| Action | Keys | Mouse |
|---|---|---|
| Copy | **Ctrl+C** | Right click, **Copy** |
| Cut (to move later) | **Ctrl+X** | Right click, **Cut** |
| Paste | **Ctrl+V** | Right click on a folder, **Paste** |
| Move | Drag onto a folder or a sidebar entry | |
| Copy | Hold **Ctrl** and drag | |
| Move to Trash | Drag onto **Trash** in the sidebar | |

Copy, cut and paste also work between two Files windows, for example from your home folder to a USB stick.

**Name clashes.** If a file with the same name is already there, Files asks:

- **Replace** overwrites the old file. Use it with care.
- **Keep both** gives the new copy a new name.
- **Skip** leaves this item out.

Tick **Do the same for the rest** to answer once for all of them.

**Stop.** The **Stop** button on the progress card ends the job after the file in progress. Files already copied stay where they are.

## Trash and deleting

| Action | Result |
|---|---|
| **Delete** key, or **Move to Trash** | Moves the item to the Trash |
| **Shift+Delete**, or **Delete permanently** | Deletes it for good, after asking |
| **Restore** (in the Trash) | Puts the item back where it was |
| **Empty Trash** (in the Trash) | Deletes everything in the Trash for good |

The Trash follows the freedesktop standard. It is in your home folder, at `~/.local/share/Trash`. Each item has a small `.trashinfo`
file that records where it came from.

**Items on a USB stick.** There is no Trash on the stick. Trashing a file from a stick copies it into your home Trash, and then removes it
from the stick. This needs free space in your home folder. For a file you need to keep, copy it first.

**System folders are protected.** Before deleting or trashing, Files checks the selection. If it contains a vital system folder,
such as `/boot`, a screen says "You can't do that." Choose **Never mind** to keep everything.

## Which program opens a file

**Enter** on a file starts the default program for its type. The type comes from the file name and the shared MIME database.

| File type | Default program |
|---|---|
| Images (PNG, JPEG, WebP) | Images |
| PDF, EPUB, CBZ, XPS | Documents |
| Audio (MP3, FLAC, Ogg, Opus, AAC, WAV, M4A) | Music |
| Video (MP4, MKV, WebM, AVI, MOV, MPEG, Ogg video) | Videos |
| Text, Markdown, JSON, shell scripts | Text Editor |
| Archives (zip, tar, 7z, rar, gz, bz2, xz) | Archives |

A file type with no default program is opened by the first program that can open it. A file with no program shows a message.

**Open with...** (right click) lists every program that can open the type, with the default first.

**Changing the default.** The system defaults are in `/usr/share/applications/mimeapps.list`. Your own choices go in
`~/.config/mimeapps.list`, and they win over the system file. Edit that file to change a default.

## Your folders

Your home folder is `/home/NAME`. The usual folders are:

| Folder | Used for |
|---|---|
| `~/Desktop` | Files and folders that appear as icons on the desktop |
| `~/Documents` | Documents |
| `~/Downloads` | Downloads from FreeBWS |
| `~/Music` | The music library |
| `~/Pictures` | Pictures. Screenshots go to `~/Pictures/screenshots` |
| `~/Videos` | Videos, and recordings from Snappel |
| `~/.config/freelfs` | Settings (`desktop.conf`) and the position of desktop icons |

New accounts have folders with capital first letters, as on most Linux systems. Programs find the folders through
`~/.config/user-dirs.dirs`. A home folder with lower-case names, such as `~/documents`, keeps working. Nothing is renamed or moved.
In Files, the Places list shows the folders in their translated names when the desktop language is German.

**Desktop icons.** Every file and folder in `~/Desktop` appears as an icon on the desktop. Right click an icon for **Open**,
**Open with...**, **Rename**, **Move to Trash** and **Properties**. Right click on empty desktop for **New folder**, **New text file**
and **Open terminal here**.

**Limits.** You cannot drag a file from Files onto the desktop yet.

## Known limits

- NTFS sticks (common on Windows computers) cannot be mounted.
- Files on a stick are not in a Trash on the stick. Trashing copies them into your home Trash.
- Items on a live stick are kept only if you set up persistence. Without it, the live system's files are lost at shut down.
- Programs cannot run from a USB stick, because of the mount options.
- Drag and drop works inside a Files window. Dragging files between the desktop and Files is not done yet.

## See also

- [Chapter 6: Apps](06-apps.md), what Files, Images and the other programs do
- [Chapter 2: Getting started](02-getting-started.md), the live system and the first steps
- [Chapter 3: Installing](03-installing.md), what the installer erases
- [Chapter 9: Troubleshooting](09-troubleshooting.md), when a stick does not mount

[Back to the table of contents](README.md) · [Next: 08, settings reference](08-settings-reference.md)
