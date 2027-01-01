#!/usr/bin/env python3
"""Carve Sony's firmware .dat container out of an updater .exe.

fwtool.py only knows the older WinZip/LZH installers. Newer repackaged ones
store the container uncompressed, so walk its chunks and check the DEND CRC.
"""
import mmap, struct, sys, zlib

MAGIC = b'\x89UFU\r\n\x1a\n'

def carve(src, dst):
    with open(src, 'rb') as f:
        m = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
        start = m.find(MAGIC)
        if start < 0:
            raise SystemExit('no firmware container found')
        pos = start + 8
        while True:
            size, kind = struct.unpack_from('>I4s', m, pos)
            print('%s %d' % (kind.decode('ascii'), size))
            if pos + 8 + size > len(m):
                raise SystemExit('chunk runs past end of file')
            if kind == b'DEND':
                stored = struct.unpack_from('>I', m, pos + 8)[0]
                crcs = {'to DEND header': zlib.crc32(m[start:pos]),
                        'incl DEND header': zlib.crc32(m[start:pos + 8])}
                hit = [k for k, v in crcs.items() if v & 0xffffffff == stored]
                print('CRC %08x %s' % (stored, 'OK (%s)' % hit[0] if hit else 'MISMATCH %s' % crcs))
                end = pos + 8 + size
                break
            pos += 8 + size
        with open(dst, 'wb') as o:
            o.write(m[start:end])
        if not hit:
            raise SystemExit(1)

if __name__ == '__main__':
    carve(*sys.argv[1:3])
