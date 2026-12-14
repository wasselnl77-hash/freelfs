# 3. Installing FreeLFS

> This chapter installs FreeLFS on a disk with **FreeLFS install**, the graphical installer. It is for people who have
> tried the live system and want to keep FreeLFS on their computer. **The default mode erases the whole disk you pick.**
> Read the disk step carefully, and try the installer in a virtual machine first.

## In this chapter

- [Before you start](#before-you-start)
- [Start the installer](#start-the-installer)
- [The steps](#the-steps)
  - [1. Language](#1-language)
  - [2. Keyboard](#2-keyboard)
  - [3. Wi-Fi](#3-wi-fi)
  - [4. Check](#4-check)
  - [5. Disk](#5-disk)
  - [6. Account](#6-account)
  - [7. Time zone](#7-time-zone)
  - [8. Summary](#8-summary)
  - [9. Install](#9-install)
- [What the installer does to the disk](#what-the-installer-does-to-the-disk)
- [The layout on disk](#the-layout-on-disk)
- [The first start](#the-first-start)
- [Known limits](#known-limits)
- [If the installer fails](#if-the-installer-fails)

## Before you start

- You need a live session, as described in [02-getting-started.md](02-getting-started.md). The installer runs from the
  live system.
- The computer must start in **UEFI** mode, with **Secure Boot off**. The Check step looks at both and says so.
- Memory: at least 1 GB. 2 GB or more is better.
- Disk: at least **8 GB**. The installer refuses smaller disks. The installed system is about 3.6 GB, so 16 GB or more is
  more comfortable, because updates, snapshots and Flatpak apps fill a small disk quickly.
- Back up everything on the disk you will install to. The default mode erases it.
- Keep the stick you started from. You need it if the installed system does not start.
- Use a spare computer or a virtual machine for the first try.

The installer copies the programs from the live system, so it does not download anything. An internet connection is not
needed. Wi-Fi is optional. It only copies Wi-Fi networks that you already connected to on the live system.

## Start the installer

Open the start menu and choose **FreeLFS install**. It is also a desktop icon on the live desktop.

The window shows the steps in order:

**Language**, **Keyboard**, **Wi-Fi**, **Check**, **Disk**, **Account**, **Time zone**, **Summary**, **Install**.

Press **Continue** to go to the next step, and **Back** to change an earlier one. On the last step, the button reads
**Erase and install** when the chosen mode erases a disk. Otherwise it reads **Install**.

## The steps

### 1. Language

Choose a language. The list shows only the languages that have a translation: English (United States and United Kingdom),
German, French, Spanish, Italian, Portuguese (Brazil), Dutch, Polish, Czech, Swedish and Turkish.

- The language sets the language of the installer, the desktop and the installed system.
- Choosing a language also suggests a keyboard layout and a time zone for the next steps.
- A program without a translation yet stays in English.
- You can change the desktop language later in **Settings > General**, section **Language**.

### 2. Keyboard

The list shows every keyboard layout and variant that the system knows. There are about 1000 entries, for example
"German", "German (no dead keys)" or "French (AZERTY)".

- Type part of a language, a country or a layout name in the search field. Every word you type must match.
- Press Enter or click a row to choose it.
- The list starts with the keyboard that the live system uses. The language you chose in step 1 suggests a layout.
- Below the list there is a picture of the keys and a field to try the keys in. The try field and the other fields of
  the installer use the chosen layout at once.

The choice is saved on the installed system in `/etc/keyboard.conf`, as `LAYOUT=de` (and `VARIANT=` for a variant). The
first start therefore does not ask about the keyboard again. You can change the layout later in **Settings > Keyboard**.

### 3. Wi-Fi

This step is titled **Connect to a network (you can skip this)**. It lists the Wi-Fi networks, with the same service as
the Wi-Fi page of Settings. The networks you connected to on the live system are copied to the installed system, so the
installed system can connect to them by itself. You can skip this step.

### 4. Check

Before the disk step, the installer checks the computer. It shows one row per item, with a coloured square:

- **Green**: fine.
- **Amber**: works, but read the text.
- **Red**: the computer cannot be used for the install as it is.

**Continue** stays greyed out while a row is red. Fix the problem, then press **Check again**. For example, plug in the
charger, or change a setting in the firmware.

| Row | Green | Amber | Red |
|---|---|---|---|
| Memory | 1.8 GiB or more | Less than 1.8 GiB. It works, but the install may be slow | Less than about 700 MiB |
| Processor | 64-bit x86 | | Not 64-bit x86 |
| Boot mode | UEFI | | BIOS (legacy). The text says how to change the firmware setting |
| Secure Boot | Off | On. The installed system will not start until you turn it off | |
| Graphics | The driver in use, for example `amdgpu`, `i915`, or a virtual machine's | Basic graphics only (no 3D), NVIDIA `nouveau` (3D is slow), or no driver found | |
| Wi-Fi | The Wi-Fi card and its driver | No card found, or its driver did not load. A network cable still works | |
| Battery | No battery (a desktop), or the charge is 30 % or more | Below 30 % and running on the battery | |
| Disk | The largest usable disk is 16 GB or more | 8 to 16 GB. It fits, but fills up quickly | No usable disk, or the largest is under 8 GB |

The disk row refers to the largest disk that the installer can use. The stick you started from does not count.

### 5. Disk

The installer lists the disks it found. Some disks are shown but cannot be chosen. Each of them has a label:

- **Installation medium**: the stick you started from.
- **Too small: 8 GB needed**: a disk under 8 GB.
- **In use**: the disk is mounted or busy.
- **Read-only**: the disk cannot be written.

Choose one disk, then choose one of three modes:

| Mode | What it does | What it erases |
|---|---|---|
| **Use the whole disk** (the default) | Makes a new GPT partition table, with an EFI system partition and one btrfs partition for the system | **Everything on the disk** |
| **Install next to existing partitions** | Uses free space only. It needs a free gap of at least 6.5 GiB, and the disk must have a GPT partition table | Nothing. Existing partitions are not touched |
| **Manual** | Lets you make, delete and format partitions yourself | Only what you choose |

**Install next to existing partitions** does not support dual boot with Windows. The installer does not shrink Windows
partitions or add boot entries for other systems.

In **Manual** mode, the window shows the disk as a bar and a list of partitions:

- **New partition table** creates an empty GPT table. It erases the disk.
- To make a partition, pick a free gap, choose the size, and choose what it is used for: the system (`/`), the boot
  partition (`/boot`), swap, or data.
- **Format** erases the partition, or **Keep what is on it** keeps it. The system partition is always formatted as
  btrfs with the FreeLFS layout.
- **Delete partition** removes a partition.

The rules the editor checks: the system partition must be btrfs, and `/boot` must be at least 200 MiB.

The default mode erases the disk. Before **Erase and install** becomes active, you must tick a box in the summary to
confirm the erase.

### 6. Account

The window has two columns. The left column is about you. The right column is about the computer.

**Left column**

| Field | Rule |
|---|---|
| **Your name** | Optional. Free text |
| **User name** | Lower-case letters, digits, `_` and `-`, starting with a letter or `_`. At most 32 characters. Names that already exist as a user, a group or a folder in `/home` are refused |
| **Password** and **Password again** | At least 8 characters. The two entries must match |

Your home folder will be `/home/` followed by the user name. For example, `anna` gets `/home/anna`.

**Right column**

| Field | What it does |
|---|---|
| **Computer name** | The name of the computer on the network. Lower-case letters, digits and `-`, at most 63 characters, no `-` at the start or the end. Written to `/etc/hostname` and `/etc/hosts` |
| **Log in automatically** | Off unless you tick it. See below |
| **Same password for the administrator (root)** | Ticked by default. The administrator account gets the same password as your user. Untick it to give root its own password, typed twice |

**Log in automatically** skips the password question only at the first login after the computer starts. After you log
out, the login screen asks for the password again. The lock screen (for example Super+L, or closing the lid) always asks
for the password.

The new user is added to these groups: `users`, `seat`, `audio`, `video`, `render`, `wheel` and `netdev`. The group
`wheel` lets the user switch to the administrator with `su`.

The live user `tester` is not copied to the installed system.

**The password question.** When you press the install button, the installer asks for your password in a small dialog
called **Install FreeLFS on DISK**. A wrong or cancelled password stops the install before the disk is touched.

### 7. Time zone

The window shows a world map and a search field, as the time zone page of Settings does. The first time zone comes from
the language you chose.

- Click a place on the map to choose the nearest time zone.
- Or type a city or a country. Press Enter to take the first suggestion.

Below the map, the window shows the local time and the name of the zone. The name is written to `/etc/timezone`.

### 8. Summary

The summary lists what the installer will do: the partitions it makes, the file systems, the copy and the boot setup.
It also shows:

- The computer name and whether automatic login is on.
- **Use zram (compressed swap in RAM; makes small memories go further)**. It is ticked by default. zram keeps a part of
  the memory as compressed swap. The swap is half of the RAM, at most 8 GiB, compressed with zstd. Untick it to turn it off
  on the installed system. See [08-settings-reference.md](08-settings-reference.md) for the settings.

Read the list once more before you confirm. There is no undo.

### 9. Install

The install runs in five stages, with a progress bar:

1. Preparing the disk.
2. Formatting.
3. Copying the system.
4. Installing the boot loader.
5. Writing to the disk.

The last lines of each command appear under the bar. The installer writes a log of every step to `/run/flinstall.log`
on the live system. A copy of the log up to the copy step goes to the installed system, as `/var/log/flinstall.log`.

When the install is done, the window offers **Restart now**. Remove the stick before the computer starts again, so
that it starts from the disk.

## What the installer does to the disk

In the default mode, the installer:

1. Writes a new GPT partition table with `sfdisk`. The partitions get new random identifiers, and the installer finds
   them again by those identifiers.
2. Makes the file systems: FAT32 for `/boot`, btrfs for the system, and the other file systems for any extra partitions.
3. Builds the btrfs system in a private work area. The installer does not mount the new system on the disk while it
   builds it.
4. Writes the boot loader `flboot` and the kernel to the EFI system partition, with a boot configuration that names the
   system partition.
5. Writes everything to the disk.

The installer changes these files in the copied system: `/etc/fstab` (with the file systems named by their identifiers),
the keyboard, the language, the time zone, the computer name, the new user and the administrator password. The home
folder of the new user is made from `/etc/skel`.

## The layout on disk

```text
disk (GPT)
  partition 1   512 MiB    EFI system partition   FAT32   mounted at /boot
  partition 2   the rest   btrfs                          mounted at /
                                                          subvolume @           (/)
                                                          subvolume @home      (/home)
                                                          subvolume @snapshots (/.snapshots)
```

Swap and data partitions are made only in **Manual** mode.

The `@snapshots` subvolume holds the snapshots of the system. The package manager takes one before each transaction. See
[09-troubleshooting.md](09-troubleshooting.md) for how to start an earlier state.

## The first start

1. The computer starts from the disk. The boot menu appears for a few seconds. The default entry is the newest kernel. The
   LTS kernel is the fallback, and older kernels and a **Safe graphics** entry are listed as well.
2. The boot screen appears, then the login screen. Log in with the account you made.
3. The desktop starts. The keyboard is already set, so the system does not ask about it.
4. Wi-Fi networks that you copied during the install are already known to the system.

The boot menu of an installed system has these entries besides the kernels:

| Entry | When it appears |
|---|---|
| **Firmware setup (BIOS)** | When the firmware supports opening its setup screen from the system |
| **Other drives and systems** | When other drives or firmware boot options are found. It lists them, for example a USB stick |
| **Start an earlier state** | When snapshots exist |

## Known limits

**Not supported:**

- Dual boot with Windows, or with another system's boot loader
- Boot in BIOS (legacy, non-UEFI) mode
- Disk encryption
- LVM and RAID
- A swap file of the installer's own. Swap is zram, or a swap partition in **Manual** mode

**Not tested:**

- The Check step's Secure Boot, battery and Wi-Fi rows have been tested only with simulated system data and in QEMU.
- The installer was tested in QEMU, installing onto a virtual disk and booting the result. A real disk in a physical
  computer has not been tested yet.
- The other two disk modes, **Install next to existing partitions** and **Manual**, have not been run on a real disk.

## If the installer fails

- The install window shows a failure message and the last lines of the command that failed. Press **Save report**.
  The report is written to `/var/log/flinstall-report-DATE-TIME.txt` and holds the install log, the hardware check,
  the disk list, the mounts and the end of the kernel log.
- When the stick you started from is writable, a copy goes into its folder `freelfs-reports/`. Send that copy in a bug
  report. The file in `/var/log` is kept in memory and is lost at restart.
- The install log while the live system runs is `/run/flinstall.log`.
- A disk may be partly written after a failure. Start the install again from the beginning. The default mode writes a
  new partition table, so it does not depend on what was on the disk before.

You can also make a report with **Settings > About > Save a report** on the live system. See
[09-troubleshooting.md](09-troubleshooting.md).

## See also

- [02-getting-started.md](02-getting-started.md): the live system and the boot menu.
- [08-settings-reference.md](08-settings-reference.md): the settings for keyboard, language, Wi-Fi and zram.
- [09-troubleshooting.md](09-troubleshooting.md): problems after the install, and how to start an earlier state.
- [docs/HARDWARE.md](../HARDWARE.md): which hardware is tested.
