# 15. Users, login and security

> This chapter covers the accounts and groups, the login screen, the password prompt `flauth`, the setuid helpers and what
> each one allows, the lock screen, the root account, the browser sandbox and the status of Secure Boot. It is for
> administrators, testers who check the security model, and contributors. The full security notes are in
> [docs/SECURITY.md](../SECURITY.md).

## In this chapter
- [Accounts and groups](#accounts-and-groups)
- [Login: flgreet](#login-flgreet)
- [The password prompt: flauth](#the-password-prompt-flauth)
- [Setuid and setgid programs](#setuid-and-setgid-programs)
- [Privileged requests to the compositor](#privileged-requests-to-the-compositor)
- [The lock screen](#the-lock-screen)
- [Root and the install defaults](#root-and-the-install-defaults)
- [The browser sandbox (FreeBWS)](#the-browser-sandbox-freebws)
- [Kernel hardening and the firewall](#kernel-hardening-and-the-firewall)
- [Signed packages](#signed-packages)
- [Secure Boot](#secure-boot)
- [Known limits](#known-limits)

## Accounts and groups

Standard accounts and groups are declared in the `sysgroups` and `sysusers` fields of the package recipes, mainly
`recipes/base-files/recipe`. The packages create them when they install, so an upgrade does not replace the account files.
The groups that matter for security:

| Group | GID | Who is in it | What the membership gives |
|---|---|---|---|
| `root` | 0 | root | everything |
| `seat` | 98 | the people at the machine | the screen, the input devices and the setuid helpers that are `root:seat 4750` |
| `wheel` | 97 | the first user on an installed system | `su` (`SU_WHEEL_ONLY yes` in `login.defs`) and the D-Bus policy in `config/iwd/seat-dbus.conf` |
| `netdev` | 86 | the first user on an installed system | network configuration |
| `messagebus` | 18 | the D-Bus daemon's user | `dbus-daemon-launch-helper` |
| `utmp` | 13 | the login record writers | `/run/utmp` and the login logs |
| `tty` | 5 | terminal helpers | `wall` (setgid, see below) |
| `input` | 24 | input device access | the standard udev rules |
| `users` | 999 | every new user (the default group) | none |

New accounts (`recipes/shadow`, file `/etc/default/useradd`) get the group `users`, the supplementary groups `seat,audio,video,render`
and the shell `/usr/bin/flsh`. The installer adds the first user to `seat`, `audio`, `video`, `render`, `wheel` and `netdev`
(`src/flinstall/helper.c`).

## Login: flgreet

`flgreet` runs on tty1 (see [14](14-services-init.md)). `init` starts it again when it exits. The program is in
`src/flgreet/`, and the screen itself is `flgreet-ui`:

1. As root, `flgreet` takes tty1 and starts `flcomp --firstboot` with `flgreet-ui` as the program it runs. It uses a clean
   environment and `XDG_RUNTIME_DIR=/run/flgreet`.
2. `flgreet-ui` shows the accounts, a password field, **Log in** and **Shut down**. A second click on **Shut down** within 4 seconds
   confirms it.
3. `flgreet` accepts only a name from `/etc/passwd` with a UID from 1000 to 59999. It creates `/run/user/UID` (mode 0700, owned
   by the user) and runs `login -f NAME`.
4. The password is checked with `crypt_r` against `/etc/shadow`. An empty hash logs in without a password only for the live
   account `tester`, while `/run/live` exists. A hash that starts with `!` or `*` is locked. A wrong password waits one second.
   The password is never printed or logged, and its buffer is wiped after use.

If the desktop cannot start or crashes, `flgreet` runs `/sbin/agetty` on tty1, so a console login always works. Ctrl+Alt+F2 to F6
give text logins at any time.

### Automatic login

`/etc/flgreet.conf` with the line `autologin=NAME` logs that person in at boot without the password question. The installer
writes this file when **Log in automatically** is ticked. You can also write it by hand. The rules:

- The file must be owned by root and must not be writable by group or others. Otherwise `flgreet` ignores it.
- The name must pass the same checks as a typed name (UID 1000 to 59999, a real shell).
- It applies to the first login after each boot only (`/run/flgreet-autologin-done`). After a logout the login screen appears again.
- The lock screen always asks for the password.

## The password prompt: flauth

`flauth` (`src/flauth/`) asks the person for their password before a root action. It is setuid root, group `seat`
(mode `4750`). It does not use PAM. It checks the password against `/etc/shadow` with `crypt()`. Its dialog, `flauth-dialog`,
runs as the person, and the password comes back through a pipe. The policy code is in `src/flauth/flauth-check.h`. Each helper
includes a copy of it.

| Rule | Value |
|---|---|
| Wrong passwords in a row | three. Then the account is locked out of `flauth` for 30 s, then longer, up to 10 minutes |
| Each wrong password | costs one extra second |
| Stamp after a right password | `/run/flauth/ok-UID.CLASS`, valid for 120 seconds, for that class and for the program that asked (its executable, found through `/proc`) |
| Empty password | refused on an installed system with `set a password first`. The only exception is the live account `tester`, and only while `/run/live` exists |

`flauth --class CLASS [--reason TEXT] [-- CMD ARGS...]` takes one of these classes:

| Class | Used for | Stamp |
|---|---|---|
| `pkg` | `flpkg-seat` install, remove and upgrade | reusable for 120 s by the same program |
| `time` | `fltime-set` | reusable for 120 s |
| `splash` | `flsplash-set` | reusable for 120 s |
| `mount-internal` | `flmount` on an internal disk | reusable for 120 s |
| `disk-write` | `flinstall-helper`, the disk write of the installer | one-shot |
| `persist-create` | `flpersist create` | one-shot |
| `snap-rollback` | `flsnap rollback` | one-shot |
| `snap-delete` | `flsnap delete`, `rm` and `prune` | one-shot |

A one-shot stamp is used up by the check that passes, so the next destructive action asks again. A failed check does not use it up.

Exit codes of `flauth`: 0 when the password is right (or the command ran), 1 for three wrong passwords, 2 cancelled, 3 locked out or
broken, and 4 when no password can unlock the account.

## Setuid and setgid programs

A setuid helper runs as root for whoever starts it. The recipes set the owner and mode with `owner=` (see
[13](13-packages-flpkg.md)). Each helper checks its own arguments. Most helpers are `root:seat 4750`, so only members of `seat`
can run them.

| Program | Recipe | Owner and mode | What it allows | Password |
|---|---|---|---|---|
| `/usr/bin/flmount` | `flmount` | `root:seat 4750` | `list`, `mount`, `unmount`, `eject` for kernel block devices. Mounts go under `/drives`. Internal disks only with `--internal` | no for removable drives; every time for internal disks |
| `/usr/bin/flpower` | `flpanel` | `root:seat 4750` | power off, restart, log out (own session only), and power saving | none |
| `/usr/bin/flpkg-seat` | `flpackages` | `root:seat 4750` | `install NAME...`, `remove NAME...`, `upgrade`. Names only, no options, no paths | every time (class `pkg`) |
| `/usr/bin/fltime-set` | `fltime` | `root:seat 4750` | time zone, NTP on or off, sync | every time (class `time`) |
| `/usr/bin/flsplash-set` | `flsplash` | `root:seat 4750` | the boot screen's style | every time (class `splash`) |
| `/usr/bin/flsnap` | `flsnap` | `root:seat 4750` | `create`, `list`, `show`, `status` need no password; `rollback`, `delete`, `rm` and `prune` do | rollback, delete, rm and prune: every time |
| `/usr/bin/flauth` | `flauth` | `root:seat 4750` | the password prompt, then a command as the person | - |
| `/usr/bin/flpersist` | `flmount` | `root:seat 4750` | `create SIZE` makes the live session's persistent image; `status` | every time (one-shot) |
| `/usr/libexec/flinstall-helper` | `flinstall` | `root:seat 4750` | the installer's steps on the live system. Only started by `/usr/bin/flinstall`, and only on a whole disk that is not the live medium | the disk write: every time (one-shot) |
| `/usr/libexec/fllock-check` | `fllock` | `root:seat 4750` | reads one password line from stdin and says whether it is right for the person who started it | none, one try a second |
| `/usr/bin/traceroute` | `inetutils` | `root:seat 4750` | raw sockets for group `seat` only | - |
| `/usr/libexec/dbus-daemon-launch-helper` | `dbus` | `root:messagebus 4750` | starts D-Bus services on the system bus | - |
| `/usr/bin/su` | `shadow` | `root`, setuid | `su` for members of group `wheel` only | the target's password |
| `/usr/bin/passwd`, `chsh`, `chfn`, `chage`, `gpasswd`, `newgrp` | `shadow` | `root`, setuid | a person changes their own password and groups | the person's own password |
| `/usr/bin/newuidmap`, `/usr/bin/newgidmap` | `shadow` | `root`, setuid (`4755`) | write the user-namespace map for rootless containers, only for the ranges in `/etc/subuid` and `/etc/subgid` | - |
| `/usr/bin/fusermount3` | `fuse3` | `root`, setuid (`4755`) | FUSE mounts for any user | - |
| `/usr/bin/wall` | `util-linux` | `root:tty`, setgid (`2755`) | write to terminals | - |

Notes:

- `flpower off` needs no password for members of `seat`. The panel's power menu works without a prompt.
- The `tester` account on the live system has an empty password. `flinstall-helper` therefore needs no question on the live
  system, for `tester` only. An installed system never takes that path.
- `ping` and `ping6` are not setuid. They use `net.ipv4.ping_group_range`. `mount` and `umount` are not setuid either.
- `docs/SECURITY.md`, section 6.5, lists every setuid and setgid file and the reason for each one.

## Privileged requests to the compositor

`flcomp` accepts some requests on its private `fl_shell` protocol only from the desktop's own programs. These requests
change the whole session: logout, outputs, the desktop layer and the lock. `flcomp` identifies a client by the program its
process runs (`/proc/PID/exe`). The program must be in `/usr/bin`, `/usr/sbin` or `/usr/libexec`. The trusted programs are
`flpanel`, `fllock`, `flgreet`, `flgreet-ui`, `flsettings` and `fldisplay` (`src/flcomp/flshell.c`).
`FLCOMP_TRUST_ANY=1` lifts the check for tests.

## The lock screen

- **Super+L** locks the screen. The panel's Lock button and the lid do the same. Sleep from the menu, the power key, the idle
  timer and the battery also lock first.
- The lock belongs to the compositor. While the screen is locked, only the lock program's surface is drawn and gets input.
  No shortcut works except Ctrl+Alt+F1 to F12 and the media keys.
- If `fllock` exits, the screen stays locked and `flcomp` starts it again after 300 ms. The wait grows with each quick failure.
  After three quick failures in a row, `flcomp` stops restarting it and tells the person to press Enter to start it again.
- The password check is done by `fllock-check`, a setuid helper. `fllock` itself never sees `/etc/shadow`. Attempts take
  turns on a lock file, and a wrong one holds it for a second.
- The lock screen does not use `flauth`. It checks the person's own password, not a root action.

## Root and the install defaults

| Where | Root password | Other accounts |
|---|---|---|
| Live ISO and USB image (released) | **locked** (`!` in `/etc/shadow`). Nobody logs in as root, on any terminal | `tester`, with an empty password, group `seat`. The empty password works only while `/run/live` exists |
| Installed system | **chosen in the installer's account step**: the same password as the first user (default), or a second password. Never empty | the first user, with groups `seat`, `audio`, `video`, `render`, `wheel` and `netdev` |
| Development test image (`FLFS_DEV_ROOT=1`) | empty, and `ttyS0` is added to `/etc/securetty`. Test images only | `tester` as above |

The build refuses a release image whose root hash is empty (`check_root_locked` in `build/lib.sh`). The installer requires
at least 8 characters for a password, up to 128 (`FI_PW_MIN` and `FI_PW_MAX` in `src/flinstall/common.h`), and asks for it twice.
A password changed later with `passwd` must have at least 8 characters too (`PASS_MIN_LEN 8` in `/etc/login.defs`).

Where root may log in: `/etc/securetty` lists tty1 to tty6 only. `login` therefore refuses root on the serial port. The graphical
login lists accounts from UID 1000, so root never appears there. `su` works only for members of `wheel`.

Login attempts: `login` allows three tries per run (`LOGIN_RETRIES 3`), and `agetty` starts it again. There is no lockout
beyond that (see Known limits).

## The browser sandbox (FreeBWS)

FreeBWS uses WPE WebKit. Each web process runs inside WebKit's bubblewrap sandbox: new user, mount, pid and UTS namespaces, a
seccomp filter, a private `/tmp`, and read-only `/etc`, `/usr` and `/lib*`. The home folder, `~/.ssh` and the rest of `/run`
are not visible to it. The session bus is reachable only through `xdg-dbus-proxy`.

- The **network process is not sandboxed**. It handles the cache, cookies and TLS, and writes downloads. It runs no JavaScript.
- Before it creates a web context, `freebws` runs `bwrap` itself. If that fails, the browser stops at the first web process,
  so the probe is checked first. `freebws --sandbox-check` prints the verdict.
- The `sandbox` key in `~/.config/freebws/config` (`auto`, `on` or `off`, default `auto`) decides what happens when the probe fails.
  With `auto` the browser runs without the sandbox and says so in its log and in Settings > About.
- `WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS=1` turns the sandbox off in WebKit. Use it only to test.

Details and limits: `docs/SECURITY.md`, section 3. The sandbox has been tested in QEMU. It has not been tested on a real laptop
with its GPU.

## Kernel hardening and the firewall

- `/etc/sysctl.d/10-freelfs-hardening.conf` is applied at boot. It restricts kernel pointers and `dmesg`, disables unprivileged BPF,
  sets Yama `ptrace_scope` to 1, protects links and files in shared directories, and turns off kexec and io_uring at run time.
  User namespaces stay on, because Flatpak and bubblewrap need them. The table is in `docs/SECURITY.md`, section 6.3.
- The kernel build (`config/kernel/freelfs.config`) enables the hardening options that cost nothing visible: Yama, hardened
  usercopy, zeroed allocations and FORTIFY_SOURCE. `/proc/config.gz` shows the running configuration.
- The `firewall` service loads `/etc/nftables.conf` before the network starts. Inbound traffic is dropped unless it answers
  something this computer started. Loopback, the ICMP messages IP needs and DHCP replies are allowed. mDNS (UDP 5353) is allowed
  only while `avahi-daemon` runs. Outbound traffic is not filtered. To open a port for your own service, add a rule to the
  `input` chain and run `nft -f /etc/nftables.conf`. Set `FIREWALL=0` in `/etc/rc.conf` to turn the firewall off.

## Signed packages

Packages and the repository index are signed with Ed25519 (minisign format). Clients trust the `*.pub` keys in `/etc/flpkg/keys`.
The index carries a serial number and an expiry date, so an old or expired index is refused. The rules and key rotation are in
[13](13-packages-flpkg.md) and `docs/SECURITY.md`, section 1.

Known vulnerabilities are tracked with `build/cve-check.py`. The project's own counts and the kernel review are in
`docs/CVE-REPORT.md` and `docs/CVE-KERNEL.md`. Re-check them before each publication.

## Secure Boot

**Secure Boot is not implemented.** `flboot` and the kernel are not signed, so Secure Boot must be turned off in the firmware.
The options, in the order the project would take them (`docs/SECURITY.md`, section 4):

1. Own keys, enrolled in the firmware, with `sbsign` for the boot loader and the kernel, and module signing. Keeps the Microsoft
   keys in place when Windows is installed.
2. A Microsoft-signed `shim` with a MOK key enrolled on the first boot. This works on unmodified machines with Secure Boot on,
   but needs physical presence.
3. A shim signed by Microsoft for the project. Not realistic at this stage.

Secure Boot checks only PE images. The initrd and the kernel command line are not verified, and the root file system has no
dm-verity. The release notes say to keep Secure Boot off.

## Known limits

- Secure Boot is not implemented. Keep it off.
- The reusable classes (`pkg`, `time`, `splash`, `mount-internal`) let a program that runs as the person reuse another stamp of
  the same program for 120 seconds. Destructive actions still ask for a password each time.
- The live `tester` account has an empty password. On the live system any member of `seat` can run the installer's disk write
  without a question, through `/usr/bin/flinstall`. This is the live session's design.
- There is no login rate limit beyond three tries per `login` run, and no faillock.
- The installer hashes passwords with SHA-512 crypt, while `login.defs` asks for yescrypt for new passwords. Both work. The two are not unified.
- The network process of the browser is outside its sandbox. The sandbox has not been tested on a real GPU.
- The helper programs were compiled and read, and their root paths were tested in QEMU only. They have not been run on hardware.
- Module signing and the removal of kexec and io_uring from the kernel are planned, not done.

## See also
- [14. Services and init](14-services-init.md): the login service and the firewall service in the boot order.
- [13. Packages with flpkg](13-packages-flpkg.md): the signed repository and the snapshots taken before changes.
- [12. Filesystem layout](12-filesystem-layout.md): where the homes, the snapshots and the live persistence image live.
- [docs/SECURITY.md](../SECURITY.md): the full security notes, the known gaps and the tests.
- [docs/CONFIG.md](../CONFIG.md): `/etc/flgreet.conf` (section 22a) and the firewall settings.
