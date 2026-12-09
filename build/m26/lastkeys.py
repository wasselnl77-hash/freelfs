#!/usr/bin/env python3
"""lastkeys.py N REGEX: exit 0 when the last N bursts in /tmp/keys.log (as latin-1 text, ESC = \\x1b) match REGEX.
lastkeys.py N exact HEX: the last burst is exactly HEX."""
import re, sys

n = int(sys.argv[1])
lines = [l.strip() for l in open("/tmp/keys.log").read().splitlines() if l.strip()]
if not lines:
    sys.exit(1)
if sys.argv[2] == "exact":
    ok = lines[-1] == sys.argv[3]
else:
    text = "".join(bytes.fromhex(l).decode("latin-1") for l in lines[-n:])
    ok = re.search(sys.argv[2], text, re.S) is not None
if not ok:
    print("last bursts:", [bytes.fromhex(l) for l in lines[-n:]], file=sys.stderr)
sys.exit(0 if ok else 1)
