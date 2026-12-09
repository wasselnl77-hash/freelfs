#!/usr/bin/env python3
"""Runs INSIDE flterm: draws colours and styles (build/m26/term.cmds takes a screenshot and counts pixels), then waits."""
import sys, time
w = sys.stdout.write
w("\x1b[2J\x1b[H")
w("\x1b[48;2;40;80;120m" + " " * 78 + "\x1b[0m\r\n")          # 24-bit background: 285078
w("\x1b[48;5;196m" + " " * 78 + "\x1b[0m\r\n")                 # 256 colour: ff0000 (index 196)
w("\x1b[48:5:21m" + " " * 78 + "\x1b[0m\r\n")                  # colon form: 0000ff (index 21)
w("\x1b[7m" + " " * 78 + "\x1b[0m\r\n")                        # reverse of the default: d8dce0
w("\x1b[4:3;58:2::255:80:80mcurly underline in a colour, 30 chars\x1b[0m \x1b[1mbold\x1b[0m \x1b[3mitalic\x1b[0m \x1b[9mstrike\x1b[0m \x1b[2mdim\x1b[0m\r\n")
w("".join("\x1b[48;5;%dm  " % i for i in range(16, 52)) + "\x1b[0m\r\n")
w("box: ┌──┐ │  │ └──┘  blocks █▓▒░  é  \r\n")
sys.stdout.flush()
time.sleep(600)
