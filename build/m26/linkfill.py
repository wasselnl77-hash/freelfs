#!/usr/bin/env python3
"""Runs INSIDE flterm: fills the window with one link (osc8: an OSC 8 hyperlink, plain: https:// text), then waits."""
import sys, time
mode = sys.argv[1]
w = sys.stdout.write
w("\x1b[2J\x1b[H")
for _ in range(22):
    if mode == "osc8":
        w("\x1b]8;;https://example.com/osc8-target\x1b\\" + "#" * 76 + "\x1b]8;;\x1b\\\r\n")
    else:
        w("https://example.org/plain-target" + "x" * 30 + "\r\n")
sys.stdout.flush()
time.sleep(600)
