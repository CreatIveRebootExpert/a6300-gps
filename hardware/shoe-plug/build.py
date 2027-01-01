#!/usr/bin/env python3
"""Build the printable test plug for the a6300 hot shoe (pins 11 and 12 only).

Axes while modelling: x = pin 1 towards pin 21 (pin 11 at 0), y = towards the lens
(0 = centre of the round flash contact), z = up (0 = shoe floor). Millimetres.
The STL files are turned so that the part lies on its pin-1 side: 0.1 mm layers
then form the 0.5 mm contact spacing exactly.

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
TONGUE = 1.6     # reach of the tongue beyond the stop, over the contact ledge
PITCH = 0.5      # contact spacing, estimated 0.49 from photos
SHIFT = 0.0      # move both wires sideways; + is towards pin 21 (steps of 0.1)
GROOVE = 0.4     # groove width for a 0.25 mm strand; widened away from the other pin
RIB = 0.2        # plastic between the two grooves
HOLE = 1.2       # square holes up through the handle
SINK = 0.15      # groove depth, so the strand stands out about 0.1
VARIANTS = {0: 0.8, 1: 1.0}   # marks on top: height of the tongue's underside
CH = 0.3


def polygon(name, plane, offset, pts, dist, op):
    return [
        {"command": "sketch.create", "params": {"plane": plane, "offset": offset, "name": name + " sketch"}},
        {"command": "sketch.line", "params": {"points": [[round(a, 4), round(b, 4)] for a, b in pts], "closed": True}},
        {"command": "sketch.finish", "params": {}},
        {"command": "solid.extrude", "params": {"distance": dist, "operation": op, "name": name}},
    ]


def commands(marks, under):
    foot = [(-HALF + CH, 0), (HALF - CH, 0), (HALF, CH), (HALF, FOOT - CH), (HALF - CH, FOOT)]
    foot_l = [(-HALF + CH, FOOT), (-HALF, FOOT - CH), (-HALF, CH)]
    upper = [(NECK, FOOT), (NECK, GAP_TOP), (HALF - CH, GAP_TOP), (HALF, GAP_TOP + CH), (HALF, TOP),
             (-HALF, TOP), (-HALF, GAP_TOP + CH), (-HALF + CH, GAP_TOP), (-NECK, GAP_TOP), (-NECK, FOOT)]
    xz = lambda p: [(x, -z) for x, z in p]          # sketch y is -z on the XZ plane
    c = polygon("Body", "XZ", BACK, xz(foot + upper + foot_l), NECK_FRONT - BACK, "new")
    c += polygon("Foot front", "XZ", NECK_FRONT - 0.5, xz(foot + foot_l), STOP - NECK_FRONT + 0.5, "join")
    tip = STOP + TONGUE
    # the slanted side is self-supporting when printed on the pin-1 side
    c += polygon("Tongue", "XY", under, [(-2 - TONGUE - .5, STOP - .5), (-2, tip), (2, tip), (2, STOP - .5)], FOOT - under, "join")
    g = under + SINK
    mid = PITCH / 2 + SHIFT
    box = lambda name, lo, hi: {"command": "solid.box", "params": {
        "corner": [round(v, 4) for v in lo], "length": round(hi[0] - lo[0], 4), "width": round(hi[1] - lo[1], 4),
        "height": round(hi[2] - lo[2], 4), "operation": "cut", "name": name}}
    # open trench under the foot: the strands are laid in from below
    c.append(box("Trench", (mid - 1.75, 3.0, -1), (mid + 1.75, STOP + 1, under)))
    for pin, side, y in ((11, -1, 3.0), (12, 1, 5.0)):
        span = lambda w: sorted((mid + side * RIB / 2, mid + side * (RIB / 2 + w)))
        x0, x1 = span(GROOVE)
        c.append(box(f"Pin {pin} groove", (x0, y, under - .1), (x1, tip + 1, g)))
        c.append(box(f"Pin {pin} tip slot", (x0, tip - .4, under - .1), (x1, tip + 1, FOOT + .5)))
        x0, x1 = span(HOLE)
        c.append(box(f"Pin {pin} hole", (x0, y, under - .1), (x1, y + HOLE, TOP + 1)))
    for i in range(marks):
        c.append({"command": "solid.box", "params": {"corner": [4 + 1.6 * i, BACK - 1, TOP - .6], "length": .8, "width": 5, "height": 2,
                                                     "operation": "cut", "name": f"Mark {i + 1}"}})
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
        for marks, under in VARIANTS.items():
            script, raw = Path(t, "plug.json"), Path(t, "raw.stl")
            script.write_text(json.dumps({"commands": commands(marks, under)}))
            name = f"shoe-plug-{marks}"
            r = subprocess.run(["solidcraft-cli", "run", str(script), "--out", str(raw), "--out", str(here / f"{name}.step")], capture_output=True, text=True)
            if r.returncode:
                raise SystemExit(r.stdout + r.stderr)
            lay_on_side(raw, here / f"{name}.stl")
            print(name, "tongue underside", under, "mm")
