# FreeLFS

Website: https://wasselnl77-hash.github.io/freelfs/ · Support the project: https://buymeacoffee.com/wassel

An independent Linux distribution built from scratch, with no parent distro. It has its own package manager, boot loader,
shell, Wayland compositor and desktop, all written in C. The desktop is a clean, traditional layout in the spirit of Linux Mint's Cinnamon.

**Scratch, from scratch.**

<p align="center"><img src="docs/brand/captain-captain/waving.png" alt="Captain Captain, the FreeLFS mascot: a green pigeon pirate" width="160"></p>

> **FreeLFS is discontinued (December 2026).** The last release is
> [preview-20261218-a5d](https://github.com/wasselnl77-hash/freelfs/releases/tag/preview-20261218-a5d). There will be no
> further development here. **Anyone is welcome to pick it up**: fork it, continue it, build on it. The only condition is
> credit: keep the [NOTICE](NOTICE) file (Apache License 2.0) and say that your project is based on FreeLFS by wasselnl77-hash.
> The signed package repository stays online for now, but its index will expire; forks should run their own.

> **PRE-ALPHA. Do not use this for anything you cannot lose.**
>
> - Things will break. Expect crashes, missing features and changes without notice.
> - Nothing is stable yet: not the package format, not the repository, not the configuration files.
> - The installer erases the disk you choose. Try it on a spare machine or in a virtual machine first.
> - Known vulnerabilities are tracked in [docs/SECURITY.md](docs/SECURITY.md), but there is no security team and no guaranteed update schedule.

## The parts on their own

The main parts also live in their own repositories, with their history: [freebws](https://github.com/wasselnl77-hash/freebws), [flpkg](https://github.com/wasselnl77-hash/flpkg), [flde](https://github.com/wasselnl77-hash/flde), [flapps](https://github.com/wasselnl77-hash/flapps), [flui](https://github.com/wasselnl77-hash/flui), [flsh](https://github.com/wasselnl77-hash/flsh), [flboot](https://github.com/wasselnl77-hash/flboot), [flinstall](https://github.com/wasselnl77-hash/flinstall), [libdssl](https://github.com/wasselnl77-hash/libdssl).
New work belongs there. The copies in this repository stay as they were in the last release.

## Download

The latest preview is [preview-20261218-a5d](https://github.com/wasselnl77-hash/freelfs/releases/tag/preview-20261218-a5d).
Download `freelfs-live-a5d.iso` and its `.sha256` file from that page. All releases are at
https://github.com/wasselnl77-hash/freelfs/releases.

Check the download before you use it. The command prints a hash; it must match the hash in the `.sha256` file.

```sh
sha256sum freelfs-live-a5d.iso
```

Then write the ISO to a USB stick, or copy it to a stick that runs Ventoy:

- **Ventoy:** copy the `.iso` file to the Ventoy partition. Ventoy shows it in its boot menu.
- **dd (Linux):** replace `/dev/sdX` with the whole stick, not a partition. This erases the stick.

  ```sh
  sudo dd if=freelfs-live-a5d.iso of=/dev/sdX bs=4M status=progress conv=fsync
  ```

The live system runs from RAM and writes nothing to the computer's disks. Log in as `tester`; there is no password.

## What works today

- Boots on UEFI computers from the live ISO, with the FreeLFS desktop: panel, start menu, windows, workspaces,
  notifications and a lock screen.
- Files, Terminal, Settings, Themes, a text editor, an image viewer, a PDF viewer, a music and a video player, an archive tool,
  a screenshot and screen recording tool (Snappel), and a task manager (General Manager).
- The Software Store, with Flathub apps and FreeLFS packages. The Web Browser (FreeBWS) runs on WPE WebKit.
- Installer: the whole disk, or free space next to existing partitions, with a keyboard choice, a hostname, automatic login and a
  hardware check.
- English and German for the whole desktop; more languages are being translated.
- Sleep, the lid and the power button work on the AMD laptop that was tested.

Most of this is tested in a virtual machine (QEMU). The earlier builds were run on one AMD and one Intel laptop.
The newest previews were tested only in QEMU.

## What does not work yet

- Most computers are untested. Intel 3D drivers are in the image but not yet confirmed on real hardware.
- The installer does not do dual boot with Windows or disk encryption, and Secure Boot is not implemented.
- The Web Browser has no find in page, history, zoom or private window. Google sign-in is not verified on real hardware.
- Only English and German so far. More languages are open for translators.
- No stable releases, and no promise that an update keeps your system working.

The roadmap is in [chapter 28](docs/manual/28-roadmap.md).

## Documentation

The manual is in [docs/manual/](docs/manual/README.md). It has two parts:

- **Using FreeLFS:** start with [chapter 2, Getting started](docs/manual/02-getting-started.md), then
  [chapter 4, The desktop](docs/manual/04-the-desktop.md). Use [chapter 9, Troubleshooting](docs/manual/09-troubleshooting.md) when something goes wrong.
- **Running, building and developing:** start with [chapter 10, Architecture](docs/manual/10-architecture.md), then
  [chapter 20, Building from source](docs/manual/20-building-from-source.md) and [chapter 24, Writing an app](docs/manual/24-writing-an-app.md).

## Building from source

The build runs as your normal user. No sudo is needed.

```sh
./build/00-host-check.sh   # check the build host
./build/all.sh             # build the whole system, from the packages in recipes/
```

The first build takes hours. [Chapter 20](docs/manual/20-building-from-source.md) lists the host requirements and the stages.

## Contributing and bug reports

- **Report a problem:** run `flreport` in the Terminal, or use **Settings > About > Save a report**. Then open an issue at
  https://github.com/wasselnl77-hash/freelfs/issues and attach the report file.
- **Help:** test on hardware that nobody has tried yet, translate the desktop ([docs/TRANSLATING.md](docs/TRANSLATING.md)), write
  documentation, or fix a bug. [Chapter 26, Contributing](docs/manual/26-contributing.md) explains how.
- **FreeBWS** is a community project. Bug fixes are very welcome.

## Licence

FreeLFS's own code is under the **Apache License 2.0**. See [LICENSE](LICENSE) and [NOTICE](NOTICE).
You may use, change, fork and redistribute it, also commercially, **as long as you credit FreeLFS**: keep the NOTICE file
in your copy and mark the files you changed. Releases up to preview-20261214-a5b were MIT and stay available under MIT.
Upstream packages keep their own licences.
