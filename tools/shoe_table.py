#!/usr/bin/env python3
"""Decode the Multi Interface Shoe tables from a Sony backup image (read only).

usage: shoe_table.py FILE [FILE ...]

Layouts were read from libObj.so (InfraHotshoe) and libRsrcHotshoe.so, a6300 2.01:
  01120004  "BIN!" size count "CNF!" count*(8 words: event, id, wait_ms, 0...) "FIN!"
  007c0014  word count, events that get LOGIC_VDD
  007c0015  word count, events that get UNREG
  01120005  "BIN!" nports nids ... port modes per id

id = ID3<<16 | ID1<<8 | ID2, where each part is level-1 (0 = open ... 5 = ground).
Event 04ffffff means the camera ignores that id. ID1..ID3 are the firmware's names; they
match the published pin names, since 010505 is the published flash id.
"""
import struct
import sys
sys.path.insert(0, __file__.rsplit("/", 1)[0])
from settings_dump import BackupFile, get, show

R = ["open", "470k", "150k", "56k", "22k", "gnd"]


def name(v):
    parts = (v >> 8 & 255, v & 255, v >> 16 & 255)
    if v >> 24 or any(p > 5 for p in parts):
        return f"{v:08x} (not an id)"
    return f"{v:06x} ID1={R[parts[0]]:<4} ID2={R[parts[1]]:<4} ID3={R[parts[2]]:<4}"


for f in sys.argv[1:]:
    bk = BackupFile(open(f, "rb"))
    print(f"== {f.rsplit('/', 1)[-1]}")
    for pid in (0x7C0000, 0x7C0010, 0x7C0013):
        print(f"  {pid:08x} = {show(get(bk, pid))}")
    powered = {}
    for pid, label in ((0x7C0014, "LOGIC"), (0x7C0015, "UNREG")):
        p = get(bk, pid)
        w = struct.unpack(f"<{len(p.data) // 4}I", p.data) if p else ()
        powered[label] = list(w[1:1 + w[0]]) if w else []
        print(f"  {label} list: {len(powered[label])} ids" + ("" if p else " (setting absent)"))
    d = bk.getProperty(0x1120004).data
    w = struct.unpack(f"<{len(d) // 4}I", d[:len(d) // 4 * 4])
    print(f"  id table: {w[2]} entries, markers {d[:4]} {d[12:16]} {d[16 + 32 * w[2]:20 + 32 * w[2]]}")
    seen = set()
    for i in range(w[2]):
        event, sid, wait = w[4 + 8 * i:7 + 8 * i]
        seen.add(event)
        on = " ".join(k for k, v in powered.items() if event in v)
        state = "ignored " if event == 0x4FFFFFF else f"{event:08x}"
        print(f"   {state:<8} {name(sid):<44} wait={wait:<4} {on}")
    for k, v in powered.items():
        for x in v:
            if x not in seen:
                print(f"   {k} is also listed for event {x:08x}, which no id maps to")
