#!/usr/bin/env python3
# flaudio against the REAL pw-dump of an HP 255 G10 (Realtek ALC236, alc236.json) and fake pw-cli / wpctl.
# Never talks to the PipeWire of the machine it runs on: every program flaudio starts is replaced.
import json, os, subprocess, sys, tempfile

exe = os.path.abspath(sys.argv[1])
here = os.path.dirname(os.path.abspath(__file__))
fix = os.path.join(here, "alc236.json")
fails = 0


def check(name, ok, extra=""):
    global fails
    print(("PASS " if ok else "FAIL ") + name + (("  " + extra) if (extra and not ok) else ""))
    fails += 0 if ok else 1


tmp = tempfile.mkdtemp()
log = os.path.join(tmp, "calls.log")


os.mkdir(os.path.join(tmp, "bin"))
os.symlink("/usr/bin/cat", os.path.join(tmp, "bin", "cat"))


def script(name, body):
    p = os.path.join(tmp, name)
    open(p, "w").write("#!/bin/sh\n" + body)
    os.chmod(p, 0o755)
    return p


def env(dump=fix):
    return dict(PATH=os.path.join(tmp, "bin"), FLAUDIO_WAIT_MS="200", FLAUDIO_PWDUMP=script("pwdump", "cat '%s'\n" % dump),
                FLAUDIO_PWCLI=script("pwcli", 'echo "pw-cli $*" >> %s\n' % log),
                FLAUDIO_WPCTL=script("wpctl", 'echo "wpctl $*" >> %s\n' % log))


def run(args, e):
    open(log, "w").close()
    r = subprocess.run([exe] + args, env=e, capture_output=True, text=True)
    return r, open(log).read().splitlines()


# columns: 0 id, 1 dev, 2 route, 3 cdev, 4 profile, 5 available, 6 active, 7 type, 8 description, 9 card
# --- list on the real dump
r, _ = run(["list"], env())
rows = [l.split("\t") for l in r.stdout.splitlines()]
check("list exits 0", r.returncode == 0, r.stderr)
check("list: two outputs (Speaker, Headphones; the unplugged HDMI is left out)", len(rows) == 2, str(rows))
by = {x[0]: x for x in rows}
sp, hp = by.get("44:0", [""] * 10), by.get("44:3", [""] * 10)
check("Speaker row", sp[7:9] == ["speaker", "Speaker"] and sp[4] == "2" and sp[5] == "unknown" and sp[6] == "0", str(sp))
check("Headphones row", hp[7:9] == ["headphones", "Headphones"] and hp[4] == "1" and hp[5] == "yes" and hp[6] == "1", str(hp))
check("card name", hp[9] == "Ryzen HD Audio Controller")

# --- the bug: the speaker is the route in use, the headphone port says "no" (plug never noticed)
d = json.load(open(fix))
for o in d:
    if o["id"] == 44:
        P = o["info"]["params"]
        P["Profile"] = [dict(p, **{"index": 2}) for p in P["Profile"]]
        spk = [x for x in P["EnumRoute"] if x["index"] == 0][0]
        P["Route"] = [dict(spk, device=0, profile=2)]
        [x for x in P["EnumRoute"] if x["index"] == 3][0]["available"] = "no"
    if o["type"].endswith("Metadata") and o["props"].get("metadata.name") == "default":
        for m in o["metadata"]:
            if m["key"] == "default.audio.sink":
                m["value"]["name"] = "alsa_output.pci-0000_03_00.6.HiFi__Speaker__sink"
    if o["id"] == 54:
        o["info"]["props"]["node.name"] = "alsa_output.pci-0000_03_00.6.HiFi__Speaker__sink"
        o["info"]["props"]["card.profile.device"] = 0
alt = os.path.join(tmp, "speaker.json")
json.dump(d, open(alt, "w"))
r, _ = run(["list"], env(alt))
rows = {l.split("\t")[0]: l.split("\t") for l in r.stdout.splitlines()}
sp, hp = rows.get("44:0", [""] * 10), rows.get("44:3", [""] * 10)
check("headphones with available=no are still listed", hp[5] == "no" and hp[6] == "0", str(rows))
check("the speaker is the active one", sp[6] == "1", str(rows))

# --- set: headphones are the active route's own profile: only Route + default sink
r, calls = run(["set", "44:3"], env())
check("set 44:3 exits 0", r.returncode == 0, r.stderr)
check("set 44:3: route with save, no profile change, default sink 54",
      calls == ["pw-cli set-param 44 Route { index: 3, device: 3, save: true }", "wpctl set-default 54"], str(calls))

# --- set the speaker from the headphone profile: profile first, then route (the sink never appears in the fixture: exit 1, noted)
r, calls = run(["set", "44:0"], env())
check("set 44:0 switches the profile (2) before the route",
      calls[:2] == ["pw-cli set-param 44 Profile { index: 2, save: true }", "pw-cli set-param 44 Route { index: 0, device: 0, save: true }"], str(calls))
check("set 44:0 reports a sink that did not appear", r.returncode == 1 and "sink did not appear" in r.stderr, r.stderr)

# --- set works for an availability of "no" (the whole point)
r, calls = run(["set", "44:3"], env(alt))
check("set 44:3 although available=no", calls and calls[0].startswith("pw-cli set-param 44 Profile { index: 1") and
      calls[1] == "pw-cli set-param 44 Route { index: 3, device: 3, save: true }", str(calls))

# --- errors
r, calls = run(["set", "44:9"], env())
check("unknown output: exit 2, nothing run", r.returncode == 2 and not calls, r.stderr)
r, calls = run(["set", "abc"], env())
check("bad id: exit 2, nothing run", r.returncode == 2 and not calls)
bad = os.path.join(tmp, "bad.json")
open(bad, "w").write("{not json")
r, _ = run(["list"], env(bad))
check("garbage dump: exit 1, message", r.returncode == 1 and "cannot read" in r.stderr)
r = subprocess.run([exe], env=env(), capture_output=True, text=True)
check("usage exit 1", r.returncode == 1 and "usage" in r.stderr)

print("%d failure(s)" % fails)
sys.exit(1 if fails else 0)
