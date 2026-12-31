#!/usr/bin/env python3
"""Tests tools/make_rom.py. Run from palm-client/ (make test).

GOLDEN is the CRC-32 of what Handspring's own MakeROM (Handspring_SDK.zip)
made from the same two databases on 2026-12-25, with -hdr 0x08000000
-chBigRomOffset 0x08008000 -chZCrDate -chName SB-LoRa -chManuf VisorMesh
-chVersion 200 -tokStr HsAT 250 and -romBlock / -chRomTokens at this image's
sizes. The images were identical, as were ones holding the real app.
"""
import binascii
import struct
import sys

sys.path.insert(0, 'tools')
import make_rom  # noqa: E402

GOLDEN = 0xB29D231F
GOLDEN_RECORDS = 0x5E2B5CA2   # (2026-12-31) the same, with pdb(RECORDS) too


def prc(name, creator, version, sizes, attributes=0x0009):
    head = struct.pack('>32sHHIIIIII4s4sIIH', name, attributes, version, 5, 6, 0, 0, 0, 0,
                       b'appl', creator, 0, 0, len(sizes))
    at = 80 + 10 * len(sizes)
    entries = body = b''
    for i, n in enumerate(sizes):
        data = bytes((i * 31 + k * 7) & 0xFF for k in range(n))
        entries += struct.pack('>4sHI', b'code' if i < 2 else b'tSTR', i, at + len(body))
        body += data
    return head + entries + b'\0\0' + body


def pdb(sizes):
    head = struct.pack('>32sHHIIIIII4s4sIIH', b'World', 0x0008, 1, 5, 6, 0, 0, 0, 0, b'Map ', b'VMsh', 0, 0, len(sizes))
    at = 80 + 8 * len(sizes)
    entries = body = b''
    for i, n in enumerate(sizes):
        entries += struct.pack('>IBBH', at + len(body), 0x40 + i, 0, i + 1)
        body += bytes((i * 13 + k * 5) & 0xFF for k in range(n))
    return head + entries + b'\0\0' + body


RECORDS = [16, 9001, 1, 40000]
INSTALLER = prc(b'CardWelcome', b'VMin', 200, [24, 1501, 7])
APP = prc(b'VisorMesh', b'VMsh', 200, [40, 30001, 9, 1, 2048])


def image():
    return make_rom.build([make_rom.Prc(INSTALLER), make_rom.Prc(APP, 'VMap')], 200)


def rejected(call, *args):
    try:
        call(*args)
    except (ValueError, struct.error):
        return True
    return False


def main():
    fails = []

    def check(ok, what):
        if not ok:
            fails.append(what)

    im = image()
    check(binascii.crc32(im) == GOLDEN, 'differs from MakeROM: crc32 0x%08x' % binascii.crc32(im))
    dbs = make_rom.check(im)
    check([d[:4] for d in dbs] == [('VisorMesh', b'VMap', b'VMsh', 200),
                                   ('CardWelcome', b'appl', b'VMin', 200)], 'databases')
    check([len(r[2]) for r in dbs[0][4]] == [40, 30001, 9, 1, 2048], 'resource sizes')
    check(dbs[0][4] == make_rom.Prc(APP).resources, 'resources')

    # the installer's hidden attribute gets into the image, and only there
    im2 = make_rom.build([make_rom.Prc(prc(b'CardWelcome', b'VMin', 200, [24], 0x0109)), make_rom.Prc(APP, 'VMap')], 200)
    make_rom.check(im2)
    for name, want in ((b'CardWelcome', 0x010B), (b'VisorMesh\0', 0x000B)):
        at = im2.index(name, make_rom.HEAP_AT)
        check(struct.unpack('>H', im2[at + 32:at + 34])[0] == want, 'attributes of %r' % name)

    # every byte of the structures the OS walks matters to check()
    heap = make_rom.HEAP_AT
    for at in (8, 100, 113, 256, 304, 316, 521, 522, heap, heap + 4, heap + 8, heap + 18, len(im) - 14):
        bad = bytearray(im)
        bad[at] ^= 0x55
        check(rejected(make_rom.check, bytes(bad)), 'damage at 0x%x not seen' % at)

    big = make_rom.Prc(prc(b'VisorMesh', b'VMsh', 1, [60000] * 16))
    check(rejected(make_rom.build, [big], 1), 'an image over the limit')
    check(rejected(make_rom.Prc, prc(b'Data', b'VMsh', 1, [])), 'an empty database')
    check(rejected(make_rom.Prc, pdb([5, 0, 7])), 'an empty record')

    # a database of records, as the world map is
    world = make_rom.Prc(pdb(RECORDS))
    im3 = make_rom.build([make_rom.Prc(INSTALLER), make_rom.Prc(APP, 'VMap'), world], 200)
    check(binascii.crc32(im3) == GOLDEN_RECORDS, 'records differ from MakeROM: crc32 0x%08x' % binascii.crc32(im3))
    dbs3 = make_rom.check(im3)
    check(dbs3[0][:4] == ('World', b'Map ', b'VMsh', 1), 'the record database comes first')
    check([(a, u, len(d)) for a, u, d in dbs3[0][4]] ==
          [(0x40 + i, bytes([0, 0, i + 1]), n) for i, n in enumerate(RECORDS)], 'records')
    check(dbs3[0][4] == world.resources, 'record data')
    check(dbs3[1:] == dbs, 'the others are as they were')
    check(make_rom.crc16(b'123456789') == 0x31C3, 'crc16')

    for f in fails:
        print('FAIL make_rom:', f)
    if not fails:
        print('make_rom: all tests passed')
    return bool(fails)


if __name__ == '__main__':
    sys.exit(main())
