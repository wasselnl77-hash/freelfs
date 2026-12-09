#!/usr/bin/env python3
"""Runs INSIDE flterm (build/m26/term.cmds): sends the queries a TUI sends at start-up, records every reply as
"name hexbytes" lines in /tmp/probe.out, then /tmp/probe.done. Nothing here pretends: a terminal that does not answer
gives an empty reply and the test greps for it."""
import os, select, sys, termios, time, tty

fd = sys.stdin.fileno()
old = termios.tcgetattr(fd)
tty.setraw(fd)
out = []


def ask(name, seq, end=None, timeout=2.0):
    os.write(1, seq.encode() if isinstance(seq, str) else seq)
    buf, t0 = b"", time.time()
    while time.time() - t0 < timeout:
        r, _, _ = select.select([fd], [], [], 0.2)
        if r:
            buf += os.read(fd, 512)
            if end and buf.endswith(end):
                break
            if not end and not select.select([fd], [], [], 0.2)[0]:
                break
    out.append("%s %s" % (name, buf.hex()))


try:
    ask("dsr5", "\x1b[5n", b"n")
    ask("cpr", "\x1b[3;7H\x1b[6n", b"R")
    ask("da1", "\x1b[c", b"c")
    ask("da2", "\x1b[>c", b"c")
    ask("xtversion", "\x1b[>q", b"\x1b\\")
    ask("osc11", "\x1b]11;?\x1b\\", b"\x1b\\")
    ask("osc10", "\x1b]10;?\x07", b"\x07")
    ask("kitty0", "\x1b[?u", b"u")
    ask("kitty1", "\x1b[>1u\x1b[?u", b"u")
    ask("kittyoff", "\x1b[<u\x1b[?u", b"u")
    ask("rqm2026", "\x1b[?2026$p", b"y")
    ask("rqm2004", "\x1b[?2004$p", b"y")
    ask("rqm1049", "\x1b[?1049$p", b"y")
    ask("rqm1006", "\x1b[?1006$p", b"y")
    ask("rqm1004", "\x1b[?1004$p", b"y")
    ask("rqm25", "\x1b[?25$p", b"y")
    ask("win14", "\x1b[14t", b"t")
    ask("win16", "\x1b[16t", b"t")
    ask("win18", "\x1b[18t", b"t")
    ask("theme996", "\x1b[?996n", b"n")
    # a double-width character takes two cells: the cursor is at column 3 after it
    ask("wide", b"\x1b[2J\x1b[H" + "\u6f22".encode() + b"\x1b[6n", b"R")
    ask("combining", b"\x1b[2J\x1b[H" + "e\u0301x".encode() + b"\x1b[6n", b"R")
    ask("emoji", b"\x1b[2J\x1b[H" + "\U0001F600".encode() + b"\x1b[6n", b"R")
    # alternate screen keeps the main screen
    ask("alt", "\x1b[2J\x1b[Hmain\x1b[?1049h\x1b[2J\x1b[Halt\x1b[?1049l\x1b[6n", b"R")
    # DECSTBM + scroll: the bottom line moves
    ask("region", "\x1b[2J\x1b[H\x1b[5;10r\x1b[10;1H1\n2\n3\x1b[r\x1b[6n", b"R")
finally:
    termios.tcsetattr(fd, termios.TCSADRAIN, old)
    open("/tmp/probe.out", "w").write("\n".join(out) + "\n")
    open("/tmp/probe.done", "w").write("done\n")
    time.sleep(1)
