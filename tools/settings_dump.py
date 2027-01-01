#!/usr/bin/env python3
"""Read settings from a Sony backup image (shipped defaults or your own Backup.bin).

usage: settings_dump.py FILE ID [ID ...]      IDs are hex; "00f9xxxx" lists a subsystem
       settings_dump.py --gps FILE [FILE ...] compare the GPS and shoe settings

The parser is Sony-PMCA-RE's (third_party/, MIT). Nothing is ever written.
"""
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "third_party" / "Sony-PMCA-RE"))
from pmca.backup import BackupFile  # noqa: E402

GROUPS = {
    "GPS power / port pins": [0xF90156, 0xF9014E, 0xF90089, 0xF90045, 0xF9039F, 0xF903A0],
    "Shoe supply pins": [0xF901A4, 0xF901A3, 0xF903FA, 0xF903F9],
    "Shoe ADC channels": [0xF901B5, 0xF901B6, 0xF901B7, 0xF901B8, 0xF903ED, 0xF903EE],
    "Shoe ADC thresholds and poll": [0x16C0000, 0x16C0001, 0x16C0002, 0x16C0003, 0x16C0004,
                                     0x16C0005, 0x16C0006, 0x16C0007, 0x16C0008, 0x16C0009],
    "Shoe port table": [0x1120005],
    "GPS module": [0x1080000 + i for i in range(0x60)],
    "Other": [0x51000F],
}


def get(bk, pid):
    try:
        return bk.getProperty(pid)
    except Exception:
        return None


def show(p):
    if p is None:
        return "-"
    d = p.data
    if len(d) in (1, 2, 4):
        return f"0x{int.from_bytes(d, 'little'):0{2 * len(d)}x}"
    return f"[{len(d)}] {d.hex()}"


def main(argv):
    if argv[0] == "--gps":
        files = argv[1:]
        bks = [BackupFile(open(f, "rb")) for f in files]
        for i, f in enumerate(files):
            print(f"{i}: {Path(f).name}")
        for title, ids in GROUPS.items():
            print(f"\n## {title}")
            for pid in ids:
                vals = [show(get(b, pid)) for b in bks]
                if set(vals) != {"-"}:
                    print(f"{pid:08x}  " + "  |  ".join(vals) + ("" if len(set(vals)) == 1 else "   <>"))
        return
    bk = BackupFile(open(argv[0], "rb"))
    for a in argv[1:]:
        if a.endswith("xxxx"):
            sub = int(a[:-4], 16)
            for pid, p in bk.listProperties():
                if pid >> 16 == sub:
                    print(f"{pid:08x}  {show(p)}")
        else:
            print(f"{int(a, 16):08x}  {show(get(bk, int(a, 16)))}")


if __name__ == "__main__":
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    main(sys.argv[1:])
