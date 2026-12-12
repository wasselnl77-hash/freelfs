# 9. Troubleshooting

> What to do when something does not work: the first steps, the messages you may see and what they mean, where the logs
> are, how to go back to an earlier state, and how to send a report that helps. This is the everyday path. The complete
> reference, with every case and every command, is [docs/TROUBLESHOOTING.md](../TROUBLESHOOTING.md).

## In this chapter

- [Start here](#start-here)
- [The desktop does not start](#the-desktop-does-not-start)
- [Boot menu options](#boot-menu-options)
- [Wi-Fi](#wi-fi)
- [Bluetooth, sound and printing](#bluetooth-sound-and-printing)
- [Screen and keyboard](#screen-and-keyboard)
- [Shut down and restart](#shut-down-and-restart)
- [USB sticks and the live system](#usb-sticks-and-the-live-system)
- [Going back to an earlier state](#going-back-to-an-earlier-state)
- [Installing](#installing)
- [Web browser sign-in](#web-browser-sign-in)
- [Updates](#updates)
- [Where the logs are](#where-the-logs-are)
- [Reporting a problem](#reporting-a-problem)
- [Known limits](#known-limits)

## Start here

1. **Read the message.** Most pages in Settings say in plain words what is wrong, and what to do next.
2. **Find your case** in the section below, and follow the steps in order.
3. **Note what you did.** Write down the steps, the time, and what you expected.
4. **If it still does not work,** send a report (see [Reporting a problem](#reporting-a-problem)).

Commands in this chapter are typed in a terminal. Open **Terminal** from the start menu. On the live system, you can also
press **Ctrl+Alt+F2** for a text console, and **Ctrl+Alt+F1** to come back to the desktop.

## The desktop does not start

If the desktop stops within a few seconds, or it stops when it crashes, FreeLFS shows the **Something went wrong** screen.
It keeps your files safe. Programs that were open are closed, and unsaved work in them may be lost.

The screen shows a code, the program that failed, and how it ended:

| Code | Meaning |
|---|---|
| `FL-SIGSEGV` | The desktop crashed. |
| `FL-SIGKILL` | The desktop was stopped, most often because the computer ran out of memory. |
| `FL-START-FAILED` | The desktop stopped within a few seconds of starting. |
| `FL-NO-DISPLAY` | No usable screen was found. The graphics driver did not start, or no screen is connected. |
| `FL-NO-SEAT` | The desktop could not get the screen and keyboard. |
| `FL-EXIT-n` | The desktop ended with the error status `n`. |
| `FL-RESTART-LOOP` | The desktop crashed three times within a minute. |

The keys on the screen:

| Key | What it does |
|---|---|
| **Enter** | Starts the desktop again. |
| **R** | Restarts the computer. |
| **S** | Shows what the system wrote down (the end of the desktop's log). |
| **Esc** | Goes to a text console. |

If the desktop does not start when you try again, do this:

1. Restart the computer. In the boot menu, choose **FreeLFS (Safe graphics, kernel ...)**. See [Boot menu options](#boot-menu-options).
2. If that works, check the screen settings in **Settings > Display**, and report the problem.
3. If the screen stays black or the desktop still does not start, send a report. FreeLFS saves a report by itself when the
   desktop fails early. It is written to `/var/log/flfail-DATE-TIME.txt`. On the live system, it is also copied to the
   folder `freelfs-reports` on the USB stick, if the stick can be written. The screen shows the path in the line **Report**.

## Boot menu options

The boot menu appears when the computer starts. Use the arrow keys and **Enter**. Any key stops the countdown. On the
installed system the menu waits 5 seconds, and on the live stick 3 seconds, before it starts the default entry.

| Entry | When to use it |
|---|---|
| **FreeLFS (kernel VERSION)** | The normal start. Choose it when the computer starts well. |
| **FreeLFS (older kernel VERSION)** | An older kernel, if the newest one gives problems. |
| **FreeLFS (LTS kernel VERSION)** | The long-term kernel, a fallback when the newest kernel does not work with your hardware. Shown only when the LTS kernel is installed. |
| **FreeLFS (Safe graphics, kernel VERSION)** | Starts without a graphics driver, so the screen uses the plain framebuffer of the firmware. Use it for a black screen or a crash at the start. The picture is not accelerated. |
| **Start an earlier state** | Starts a saved snapshot of the system. See [Going back to an earlier state](#going-back-to-an-earlier-state). Shown only when snapshots exist. |
| **Other drives and systems** | Starts another drive or the computer's own firmware options. |
| **Firmware setup (BIOS)** | Opens the computer's setup screen. Shown when the firmware supports it. |

If the boot menu does not open when you press a key at power-on, the firmware may be skipping that window. Turn off **Fast Boot** in the firmware setup.
On the boot screen, press **Esc** to show the text console instead.

## Wi-Fi

Open **Settings > Wi-Fi**. The message at the top of the page says what is wrong.

| Message | What it means and what to do |
|---|---|
| "No Wi-Fi hardware found" | The computer has no Wi-Fi adapter that FreeLFS can drive, or its driver or firmware did not load. Send a report. The report lists the network adapters and their drivers. |
| "Wi-Fi is turned off" | Turn the **Wi-Fi** switch on. |
| "Looking for the Wi-Fi service..." | The Wi-Fi service is starting. Wait a few seconds. |
| "The Wi-Fi service (iwd) is not running" | The service stopped. Restart the computer. If it stays stopped, report it. |
| "You are not allowed to use Wi-Fi" | Your account is not allowed to use Wi-Fi. Ask the administrator of the computer. |
| "Wi-Fi is busy. Try again in a moment." | Wait, then press **Scan** again. |

Notes:

- If a network does not connect, forget it, then connect again with its password.
- The Realtek RTL8852BE Wi-Fi chip worked on the tested AMD laptop. Other chips are not tested yet. See
  [docs/HARDWARE.md](../HARDWARE.md).

## Bluetooth, sound and printing

### Bluetooth

1. Open **Settings > Bluetooth** and turn the switch on. If the page says "No Bluetooth adapter found", the computer
   has no adapter that FreeLFS can use.
2. Put the device in pairing mode, then press **Search**. The search takes 10 seconds.
3. Press **Pair** next to the device.

If the search finds nothing, the page says "No devices found. Put the device in pairing mode and search again." Pairing a
device that asks for a PIN may not work yet. This has not been verified.

### Sound

1. Click the **volume icon** in the panel. Check that the volume is not at zero and that the sound is not muted.
2. If a Bluetooth headset is connected, it may have taken the sound. Disconnect it and try again.
3. Check that the sound output exists. In a terminal, run `wpctl status`. The output marked `*` is the one in use. An empty
   list means the sound service did not start.

The switch **Settings > General > System sounds** only turns off the short event sounds. It does not affect music or video.

### Printing

1. Open **Settings > Printers** and press **Search**. It looks on the network and on USB for about 10 seconds.
2. Press **Add** next to the printer you want.
3. Press **Test page** to check it.

If the page says "No printers found. Check that it is on and connected.", check that the printer is on and on the same network.
If it says "Printing is not installed", the printing tools are missing from your system. Printing has not been tested with a
real printer yet.

## Screen and keyboard

- **The screen is black after the boot menu.** Restart and choose **FreeLFS (Safe graphics, ...)**. See
  [Boot menu options](#boot-menu-options). Intel and NVIDIA graphics are not tested on real hardware yet, so send a report.
- **The resolution or the size is wrong.** Open **Settings > Display**, change the resolution or the scale, and press
  **Apply**. Within 15 seconds, press **Keep**. If you do not, or press **Revert**, the old settings come back. This
  protects you from a setting that the screen cannot show.
- **The keyboard layout is wrong.** Open **Settings > Keyboard**, type your language or country in the search field, and
  pick your layout. Type in the **Try it** field to test it.
- **A key repeats too fast or too slow.** Change **Repeat delay** and **Repeat rate** on the same page.
- **The desktop is stuck.** Press **Ctrl+Alt+F2** for a text console. Log in there and run `pkill flcomp`. Then press
  **Ctrl+Alt+F1** to come back to the desktop.

## Shut down and restart

1. Save your work. The power dialog says "Unsaved work is lost on Restart and Shut down."
2. Choose **Shut down** from the start menu. The dialog counts down 30 seconds, then shuts the computer down.
3. If the screen goes off but the computer stays on, or nothing happens after a minute, hold the power button until it turns off.

On one tested laptop the computer did not always power off after **Shut down** in earlier builds. The cause was not found.
If it happens to you, use the power button as described above, and send a report.

The **Power** page in Settings decides what the power button and the lid do. Use **Ask** for the power button if you want a
choice each time.

## USB sticks and the live system

- **The stick does not appear in Files.** Wait five seconds after you plug it in. Then look for it in **Files**.
- **Files refuses to eject the stick: "FreeLFS is running from this stick".** This is correct. The system runs from files on
  the stick. Choose **Shut down**, then remove the stick. To remove it while you keep working, start the system with
  **FreeLFS live (Load into RAM)** from the boot menu of the stick. That copies the system into memory, and the stick is free.
- **A file is empty (0 bytes) after copying.** The stick was removed too early. Copy the file again, then **eject** the
  stick in Files before you remove it.
- **NTFS sticks cannot be mounted** in this build. Use a stick with FAT32, exFAT, ext4 or btrfs. See
  [07-files-drives-usb.md](07-files-drives-usb.md).
- **"could not find the FreeLFS live system".** The stick is not found, or it is slow to start. The message lists the keys:
  **r** and Enter to look again, **l** to list the disks, **p** to power off, and **b** to restart. Try another USB port.
- **Files are gone after a restart.** The live system keeps everything in memory, so nothing is kept unless you keep your files.
  In **Settings > About**, press **Keep my files on this USB stick**. It creates a 4 GB file on the stick, and needs 4 GB free.

## Going back to an earlier state

FreeLFS takes a snapshot of the system before each change to its installed software, and keeps the newest 8. If an update
breaks something, go back:

1. Restart the computer. In the boot menu, choose **Start an earlier state**, and pick the snapshot from before the change.
   The system starts **read-only**. Your files in your home folder stay as they are.
2. Check that the system works.
3. Make it the current state. A notice on the desktop offers **Make this the current state**. You can also open
   **Settings > Snapshots**, choose **Go back to this**, and confirm with **Go back**. Restart to use the snapshot.

The state you leave is kept as a snapshot too. The kernel is not part of a snapshot, so an old snapshot starts with the newest
kernel. If that does not work, choose an older kernel in the boot menu. This case has not been tested.

## Installing

- **The Check step shows red rows.** A red row stops the installation. Read it:
  - **Boot mode** says the computer started in BIOS (legacy) mode. Open the firmware setup, turn legacy mode off, and start the
    installer in UEFI mode.
  - **Secure Boot is ON** means the installed system will not start. Turn Secure Boot off in the firmware setup.
  - **Memory** and **Disk** rows explain what is too small.
  Press **Check again** after you change something.
- **The installation did not finish.** The screen shows what failed. Press **Save report**. The report is written to
  `/var/log/flinstall-report-DATE-TIME.txt`. If the stick can be written, a copy goes to `freelfs-reports` on the stick.
  Send the copy from the stick. The disk may be partly changed. You can start the installer again.
- **Before you install,** back up everything on the disk. The button **Erase and install** erases the disk you chose.
  Unplug disks and sticks you want to keep.

The installer was tested on a virtual disk. Dual boot with Windows is not tested on a real disk.

## Web browser sign-in

FreeBWS, the built-in browser, does not sign in to every site. Known cases are Google sign-in and some anti-bot checks.

- Reload the page with **Ctrl+R**. If a page stays white or stops, close the tab and open the page again.
- For a site that will not sign in, install **Firefox** from the **Store**. Search for "Firefox" and choose the version from Flathub.

Chapter [27](27-freebws-internals.md) describes the browser itself.

## Updates

- An update notice ("N updates available") appears a few minutes after you sign in, and then once a day. It only tells you that
  updates exist. It never installs anything.
- To install updates, open the **Store** and choose the **Updates** tab.
- The notice can be hidden by **Do not disturb** in the panel.

## Where the logs are

| What | Where | Open it with |
|---|---|---|
| The desktop (windows, screen, panel) | `$XDG_RUNTIME_DIR/flcomp.log`, and the run before as `flcomp.log.1` | `less $XDG_RUNTIME_DIR/flcomp.log` |
| Session services (sound and so on) | `$XDG_RUNTIME_DIR/session.log` | `less $XDG_RUNTIME_DIR/session.log` |
| One program started from the panel or the start menu | `~/.local/state/freelfs/log/NAME.log` | `less ~/.local/state/freelfs/log/NAME.log` |
| Changes in the Store that failed | `~/.local/state/freelfs/log/flstore-changes.log` | `less` on that file |
| Sleep, shut down and battery | `/var/log/flpower.log` | `less /var/log/flpower.log` |
| Wi-Fi | `/var/log/iwd.log` | `less /var/log/iwd.log` |
| The desktop that failed to start | `/var/log/flfail-DATE-TIME.txt` | `less /var/log/flfail-*.txt` |
| The installation | `/run/flinstall.log` (live system), `/var/log/flinstall.log` (installed system) | `less` on that file |

`$XDG_RUNTIME_DIR` is `/run/user/` followed by your user number. In a terminal, `echo $XDG_RUNTIME_DIR` shows it.
On the live system, your home folder is in memory, so copy logs to the stick before you restart.

## Reporting a problem

A useful report has four parts: what you did, what you expected, what happened, and the report file.

1. **Make the report.** Open **Settings > About** and press **Save a report**. It takes about 10 seconds. The page says where
   the file is. A file named `~/freelfs-report-DATE-TIME.tar.gz` is made in your home folder. In a terminal, `flreport` does the
   same. `flreport -o DIR` writes the file to another folder, such as a USB stick.
2. **Copy the file off the live system.** On the live system, your home folder is in memory. Copy the file to a stick with
   **Files** before you shut down.
3. **Check the file before you share it.** The report lists logs, settings, network names and device identifiers, including
   MAC addresses. It does not contain passwords or Wi-Fi keys. It does not contain browser history or your files, except the
   settings files it lists. Remove what you do not want to share.
4. **Open an issue** on GitHub at `github.com/wasselnl77-hash/freelfs`. Describe the problem with the steps, and attach the
   report or link to it.

For a security problem, read [docs/SECURITY.md](../SECURITY.md) first.

## Known limits

- FreeLFS is **pre-alpha**. It can break, and it is not for data you cannot lose. Keep backups.
- **Secure Boot** is not supported. Turn it off in the firmware setup.
- **Intel and NVIDIA graphics** and most Wi-Fi chips are not tested on real hardware. The tested laptop is AMD.
  See [docs/HARDWARE.md](../HARDWARE.md).
- **Printing** has not been tested with a real printer.
- **Sign-in on some websites** does not work in FreeBWS. Use Firefox from the Store for those sites.
- **Dual boot** with Windows is not tested on a real disk.
- **The package repository** must be up to date. If `flpkg` says that the package index has expired, run `flpkg upgrade`. It always updates the index first.

## See also

- [08-settings-reference.md](08-settings-reference.md) for what every setting does.
- [07-files-drives-usb.md](07-files-drives-usb.md) for USB sticks and ejecting.
- [03-installing.md](03-installing.md) for the installer.
- [docs/TROUBLESHOOTING.md](../TROUBLESHOOTING.md) for the full troubleshooting reference.
