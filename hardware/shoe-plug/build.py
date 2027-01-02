#!/usr/bin/env python3
"""Build the printable test plug for the a6300 hot shoe (pins 11 and 12 only).

Axes while modelling: x = pin 1 towards pin 21 (pin 11 at 0), y = towards the lens
(0 = centre of the round flash contact), z = up (0 = shoe floor). Millimetres.
The STL files are turned so that the part lies on its pin-1 side: no part
of the contact area then hangs in free air.

Usage: python3 build.py      (needs solidcraft-cli)
"""
import json, struct, subprocess, tempfile
from pathlib import Path

HALF = 9.25      # half foot width; the standard slot is 18.6 to 18.8 wide
FOOT = 1.9       # foot thickness; the standard slot is 2.0 to 2.15 high
NECK = 6.05      # half neck width; the standard opening is 12.5 to 12.9
GAP_TOP = 3.9    # underside of the handle; rails may reach 3.65
TOP = 10.0       # top of the handle
BACK, NECK_FRONT, STOP = -8.0, 7.3, 7.9
TIP_LEFT = -1.2  # pin-1 side of the tongue's tip; from there it widens at 45 degrees
PITCH = 0.5      # contact spacing, estimated 0.49 from photos
SHIFT = 0.0      # move both wires sideways; + is towards pin 21 (steps of 0.1)
GROOVE = 0.8     # one groove for strand + 0.25 mm spacer thread + strand
HOLE = 1.2       # width of the holes up through the handle
NOSE = 0.4       # bevel at the tip, so the strand ends point away from the contacts
SINK = 0.15      # groove depth, so the strand stands out about 0.1
# marks on top: height of the tongue's underside, reach of the tongue beyond the stop.
# The contacts are about 3 mm in (measured with a needle); the bevel takes 0.4 off the reach.
VARIANTS = {0: (0.8, 3.5), 1: (1.0, 3.5), 2: (1.0, 4.0)}
CH = 0.3


def polygon(name, plane, offset, pts, dist, op):
    return [
        {"command": "sketch.create", "params": {"plane": plane, "offset": offset, "name": name + " sketch"}},
        {"command": "sketch.line", "params": {"points": [[round(a, 4), round(b, 4)] for a, b in pts], "closed": True}},
        {"command": "sketch.finish", "params": {}},
        {"command": "solid.extrude", "params": {"distance": dist, "operation": op, "name": name}},
    ]


def commands(marks, under, reach):
    foot = [(-HALF + CH, 0), (HALF - CH, 0), (HALF, CH), (HALF, FOOT - CH), (HALF - CH, FOOT)]
    foot_l = [(-HALF + CH, FOOT), (-HALF, FOOT - CH), (-HALF, CH)]
    upper = [(NECK, FOOT), (NECK, GAP_TOP), (HALF - CH, GAP_TOP), (HALF, GAP_TOP + CH), (HALF, TOP),
             (-HALF, TOP), (-HALF, GAP_TOP + CH), (-HALF + CH, GAP_TOP), (-NECK, GAP_TOP), (-NECK, FOOT)]
    xz = lambda p: [(x, -z) for x, z in p]          # sketch y is -z on the XZ plane
    c = polygon("Body", "XZ", BACK, xz(foot + upper + foot_l), NECK_FRONT - BACK, "new")
    c += polygon("Foot front", "XZ", NECK_FRONT - 0.5, xz(foot + foot_l), STOP - NECK_FRONT + 0.5, "join")
    tip = STOP + reach
    # the slanted side is self-supporting when printed on the pin-1 side
    c += polygon("Tongue", "XY", under, [(TIP_LEFT - reach - .5, STOP - .5), (TIP_LEFT, tip), (2, tip), (2, STOP - .5)], FOOT - under, "join")
    g = under + SINK
    # Printed on the pin-1 side, +x is up. Nothing below may have a flat roof there.
    mid = PITCH / 2 + SHIFT
    z_to_sketch = lambda p: [(x, -z) for x, z in p]
    # open trench under the foot; its upper wall leans 45 degrees
    c += polygon("Trench", "XZ", 3.0, z_to_sketch([(mid - 1.75, -1), (mid - 1.75, under), (mid + 1.75, under), (mid + 2.75 + under, -1)]),
                 STOP + .5 - 3.0, "cut")
    c += polygon("Nose bevel", "YZ", -5, [(tip - NOSE, under), (tip, under + NOSE), (tip + 1, under + NOSE), (tip + 1, -1), (tip - NOSE, -1)], 10, "cut")
    c += polygon("Groove", "YZ", mid - GROOVE / 2, [(3.0, -1), (3.0, g), (tip - NOSE, g), (tip + 1, g + NOSE + 1), (tip + 1, -1)], GROOVE, "cut")
    for pin, x, y in ((11, mid - 1.4, 3.0), (12, mid + .2, 5.0)):      # holes with a pointed roof
        h = HOLE / 2
        c += polygon(f"Pin {pin} hole", "XY", under - .1, [(x, y), (x, y + HOLE), (x + h, y + HOLE), (x + 2 * h, y + h), (x + h, y)], TOP + 1 - under, "cut")
    for i in range(marks):
        x = 4 + 2 * i
        c += polygon(f"Mark {i + 1}", "XZ", BACK - 1, z_to_sketch([(x, TOP - .6), (x - .6, TOP + .1), (x + .7, TOP + .1)]), 5, "cut")
    return c


def lay_on_side(src, dst):
    d = src.read_bytes(); n, = struct.unpack_from("<I", d, 80); out = bytearray(d[:84])
    for i in range(n):
        v = struct.unpack_from("<12fH", d, 84 + 50 * i); w = []
        for k in range(4):
            x, y, z = v[3 * k:3 * k + 3]
            w += (y, z, x) if k == 0 else (y - BACK, z, x + HALF)   # cyclic swap keeps it unmirrored
        out += struct.pack("<12fH", *w, v[12])
    dst.write_bytes(out)


if __name__ == "__main__":
    here = Path(__file__).parent
    with tempfile.TemporaryDirectory() as t:
        for marks, (under, reach) in VARIANTS.items():
            script, raw = Path(t, "plug.json"), Path(t, "raw.stl")
            script.write_text(json.dumps({"commands": commands(marks, under, reach)}))
            name = f"shoe-plug-{marks}"
            r = subprocess.run(["solidcraft-cli", "run", str(script), "--out", str(raw), "--out", str(here / f"{name}.step")], capture_output=True, text=True)
            if r.returncode:
                raise SystemExit(r.stdout + r.stderr)
            lay_on_side(raw, here / f"{name}.stl")
            print(name, "tongue underside", under, "mm, reach", reach, "mm")
