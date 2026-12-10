# FreeLFS app icons

The icon set for the FreeLFS apps: one icon per app, drawn as SVG.

Names (also the `Icon=` names in the .desktop files): flarchive flde fledit flfiles flgm
flinstall flmusic flpdf flpkg flsettings flstore flterm fltheme flvideo flview freebws snappel.

- `svg/NAME.svg` is the source. Edit these.
- `hicolor/SIZExSIZE/apps/NAME.png` are the PNGs for sizes 16, 22, 24, 32, 48, 64, 128 and 256.
  flpanel reads PNG only, so it uses these.

To re-render the PNGs, render each SVG at 16 to 256 px with librsvg. The renderer script is not
in the repo.

The package is `freelfs-icons` (recipes/freelfs-icons). It installs the PNGs into
/usr/share/icons/hicolor and the SVGs into /usr/share/icons/hicolor/scalable/apps. It is in the
desktop group, and flpanel depends on it.
