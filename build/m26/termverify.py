#!/usr/bin/env python3
"""termverify.py NAME: checks one reply of termprobe.py (/tmp/probe.out). Exit 0 = the terminal answered right."""
import re, sys

r = {}
for l in open("/tmp/probe.out").read().splitlines():
    k, _, v = l.partition(" ")
    r[k] = bytes.fromhex(v)
name = sys.argv[1]
g = r.get(name, b"")
ok = {
    "dsr5": g == b"\x1b[0n",
    "cpr": g == b"\x1b[3;7R",
    "da1": re.fullmatch(rb"\x1b\[\?62(;\d+)*c", g) is not None,
    "da2": re.fullmatch(rb"\x1b\[>\d+;\d+;\d+c", g) is not None,
    "xtversion": g.startswith(b"\x1bP>|flterm(") and g.endswith(b"\x1b\\"),
    "osc11": g == b"\x1b]11;rgb:1616/1919/1c1c\x1b\\",
    "osc10": g == b"\x1b]10;rgb:d8d8/dcdc/e0e0\x07",
    "kitty0": g == b"\x1b[?0u",
    "kitty1": g == b"\x1b[?1u",
    "kittyoff": g == b"\x1b[?0u",
    "rqm2026": g == b"\x1b[?2026;2$y",
    "rqm2004": g == b"\x1b[?2004;2$y",
    "rqm1049": g == b"\x1b[?1049;2$y",
    "rqm1006": g == b"\x1b[?1006;2$y",
    "rqm1004": g == b"\x1b[?1004;2$y",
    "rqm25": g == b"\x1b[?25;1$y",
    "win14": re.fullmatch(rb"\x1b\[4;\d+;\d+t", g) is not None and int(g.split(b";")[1]) > 100,
    "win16": re.fullmatch(rb"\x1b\[6;\d+;\d+t", g) is not None and int(g.split(b";")[2][:-1]) >= 6,
    "win18": re.fullmatch(rb"\x1b\[8;\d+;\d+t", g) is not None and int(g.split(b";")[1]) >= 20,
    "theme996": g == b"\x1b[?997;1n",
    "wide": g == b"\x1b[1;3R",
    "combining": g == b"\x1b[1;3R",
    "emoji": g == b"\x1b[1;3R",
    "alt": g == b"\x1b[1;5R",
    "region": g == b"\x1b[1;1R",
}.get(name)
if ok is None:
    print("unknown check", name, file=sys.stderr)
    sys.exit(2)
if not ok:
    print("reply for %s: %r" % (name, g), file=sys.stderr)
sys.exit(0 if ok else 1)
