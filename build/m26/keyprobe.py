#!/usr/bin/env python3
"""Runs INSIDE flterm: puts the terminal in the modes named on the command line (kitty, mouse, paste, focus, appcursor,
mok), reads everything the terminal sends and appends one "hexbytes" line per burst to /tmp/keys.log. A burst ends
after 0.4 s of quiet. Quits on the bytes QQQ. Writes /tmp/keys.ready when it is listening."""
import os, select, sys, termios, time, tty

modes = sys.argv[1:]
fd = sys.stdin.fileno()
old = termios.tcgetattr(fd)
tty.setraw(fd)
on = {"kitty": "\x1b[>1u", "mouse": "\x1b[?1000h\x1b[?1006h", "paste": "\x1b[?2004h", "focus": "\x1b[?1004h",
      "appcursor": "\x1b[?1h", "mok": "\x1b[>4;2m", "drag": "\x1b[?1002h\x1b[?1006h"}
off = {"kitty": "\x1b[<u", "mouse": "\x1b[?1000l\x1b[?1006l", "paste": "\x1b[?2004l", "focus": "\x1b[?1004l",
       "appcursor": "\x1b[?1l", "mok": "\x1b[>4;0m", "drag": "\x1b[?1002l\x1b[?1006l"}
os.write(1, "".join(on[m] for m in modes if m in on).encode())
if "osc52" in modes:
    os.write(1, b"\x1b]52;c;aGVsbG8gcGFzdGU=\x07")
os.write(1, b"keyprobe ready\r\n")
open("/tmp/keys.ready", "w").write("1\n")
try:
    while True:
        r, _, _ = select.select([fd], [], [], 1.0)
        if not r:
            continue
        buf = os.read(fd, 4096)
        while select.select([fd], [], [], 0.4)[0]:
            buf += os.read(fd, 4096)
        with open("/tmp/keys.log", "a") as f:
            f.write(buf.hex() + "\n")
        if buf.startswith(b"QQQ"):
            break
finally:
    os.write(1, "".join(off[m] for m in modes if m in off).encode())
    termios.tcsetattr(fd, termios.TCSADRAIN, old)
