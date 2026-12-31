#!/usr/bin/env python3
"""Builds the SB-LoRa module's flash image: what the Visor needs to find at the
start of csSlot0 to mount the module and run its Welcome app.

    make_rom.py --version N --out image.bin [--chunks DIR] INSTALLER.prc APP.prc:TYPE [MAP.pdb]

A PRC given as FILE:TYPE goes in under that database type instead of its own.
VisorMesh is stored as 'VMap', not 'appl', so the Visor never runs it from the
module: its interrupt handler has to be in RAM (module/installer.c copies it
there). The basic world map goes in as it is, and is read where it lies.
--chunks also writes the image as RomI resources for the updater.

The layout is that of Handspring's MakeROM (Handspring_SDK.zip, Handspring
Tools/MakeROM/Src): card header, store header, RAM block list, heap list, one
read-only version 3 heap holding the databases, then the ROM tokens. All
offsets are from the card's logical base, 0x08000000 below csSlot0.
Everything is big-endian. check() reads an image back without using the
code that wrote it.
"""
import argparse
import os
import struct
import sys

HDR_OFFSET = 0x08000000     # csSlot0 - the card's logical base; the updater checks it
MAX_SIZE = 0xE0000          # above this is the SB-LoRa Test's sector once there's an image (sb_flash.h)
CHUNK = 0x8000              # ROM_CHUNK in module/rom_write.h
ACCESS_NS = '250'           # for the slower of the flash and the UART; the slot's most is 300
CARD_SIG, STORE_SIG = 0xFEEDBEEF, 0xFEEDFACE
MGR, REC = 1, 2             # heap chunk owners
RSRC_DB, READ_ONLY = 0x0001, 0x0002
HEAP_AT = 0x212
CHECKSUM_BYTES = 0x1000
CHECKSUM_AT = 112


def crc16(data, crc=0):
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            crc = (crc << 1 ^ 0x1021 if crc & 0x8000 else crc << 1) & 0xFFFF
    return crc


class Prc:
    """A database read from a .prc or .pdb file: resources as (type, id, data), records as (attributes, unique ID, data)."""
    def __init__(self, data, newtype=None):
        self.header = bytearray(data[:72])
        self.attributes = struct.unpack('>H', data[32:34])[0]
        if data[52:60] != bytes(8):
            raise ValueError('app info and sort info blocks are not supported')
        if newtype:
            self.header[60:64] = newtype.encode('ascii')
        self.name = bytes(data[:32]).split(b'\0')[0].decode('latin1')
        self.type, self.creator = bytes(self.header[60:64]), bytes(self.header[64:68])
        self.version = struct.unpack('>H', data[34:36])[0]
        count = struct.unpack('>H', data[76:78])[0]
        if self.attributes & RSRC_DB:
            entries = [struct.unpack('>4sHI', data[78 + 10 * i:88 + 10 * i]) for i in range(count)]
        else:
            entries = [(data[82 + 8 * i], bytes(data[83 + 8 * i:86 + 8 * i]), struct.unpack('>I', data[78 + 8 * i:82 + 8 * i])[0])
                       for i in range(count)]
        if not entries:
            raise ValueError('nothing in it')
        ends = [e[2] for e in entries[1:]] + [len(data)]
        if any(end <= e[2] for e, end in zip(entries, ends)):
            raise ValueError('an empty resource or record, or offsets out of order')
        self.entry = 10 if self.attributes & RSRC_DB else 8
        self.resources = [(t, i, bytes(data[at:end])) for (t, i, at), end in zip(entries, ends)]


class Heap:
    """A version 3 ROM heap: data chunks grow from the start, management chunks from the end."""
    def __init__(self, image, start, size):
        self.im, self.start, self.end = image, start, start + size
        self.low, self.high = start + 16, self.end - 4

    def alloc(self, data, owner, at_end=False):
        size = len(data) + 8
        odd = size & 1
        size += odd
        if self.high - self.low < size + 8:     # 8: the free chunk that must remain
            raise ValueError('heap full')
        if at_end:
            self.high -= size
            at = self.high
        else:
            at = self.low
            self.low += size
        self.im[at:at + 8] = struct.pack('>II', odd << 24 | size, (0xF0 | owner) << 24)
        self.im[at + 8:at + 8 + len(data)] = data
        return HDR_OFFSET + at + 8

    def finish(self):
        self.im[self.start:self.start + 16] = struct.pack(
            '>HIIHI', 0x4001, self.end - self.start, (self.low - self.start) // 2, 0, 0)
        self.im[self.low:self.low + 8] = struct.pack(
            '>II', 0x80 << 24 | self.high - self.low, (self.end - self.low - 4) // 2)


def chunk_size(n):
    return n + 8 + (n & 1)


def tokens():
    out = b''
    for name, text in ((b'HsAT', ACCESS_NS),):
        value = text.encode('ascii')      # no NUL, as MakeROM writes it
        out += name + struct.pack('>H', len(value)) + value + (b'\xff' if len(value) & 1 else b'')
    return out + b'\xff' * 4


def build(dbs, version, name='SB-LoRa', manuf='VisorMesh', date=0):
    tok = tokens()
    dir_len = 6 + 4 * len(dbs)
    heap_size = 16 + 8 + 4 + chunk_size(dir_len)
    for db in dbs:
        heap_size += chunk_size(80 + db.entry * len(db.resources))
        heap_size += sum(chunk_size(len(r[2])) for r in db.resources)
    size = HEAP_AT + heap_size + len(tok)
    if size > MAX_SIZE:
        raise ValueError('the image is %d bytes; the most is %d' % (size, MAX_SIZE))
    im = bytearray(size)
    heap = Heap(im, HEAP_AT, heap_size)
    dir_id = heap.alloc(bytes(dir_len), MGR, at_end=True)
    ids = []
    for db in dbs:
        hdr = bytearray(80 + db.entry * len(db.resources))
        hdr[:72] = db.header
        hdr[32:34] = struct.pack('>H', db.attributes | READ_ONLY)
        hdr[76:78] = struct.pack('>H', len(db.resources))
        hdr_id = heap.alloc(hdr, MGR, at_end=True)
        for i, (kind, rid, data) in enumerate(db.resources):
            at = hdr_id - HDR_OFFSET + 78 + db.entry * i
            chunk = heap.alloc(data, REC)
            im[at:at + db.entry] = struct.pack('>4sHI', kind, rid, chunk) if db.entry == 10 else \
                struct.pack('>IB3s', chunk, kind, rid)
        ids.append(((db.type, db.creator, -db.version), hdr_id))
    ids = [i for _, i in sorted(ids, key=lambda k: k[0])]     # the OS searches them in this order
    at = dir_id - HDR_OFFSET
    im[at:at + dir_len] = struct.pack('>IH%dI' % len(ids), 0, len(ids), *ids)
    heap.finish()

    im[:126] = struct.pack('>IIIHH32s32sHIHIIIIIIH3I', 0x3000, 0, CARD_SIG, 4, 0x20,
                           name.encode('ascii'), manuf.encode('ascii'), version, date, 0,
                           HDR_OFFSET + 512, 0, 0, HDR_OFFSET + HEAP_AT + heap_size,
                           HDR_OFFSET + 0x8000, CHECKSUM_BYTES, 0, 0, 0, 0)
    store = struct.pack('>IHH32s8I', STORE_SIG, 1, 0, b'ROM Store', 0, 0, HDR_OFFSET + 520,
                        0, 0, dir_id, 0, 0)
    im[256:256 + len(store)] = store
    im[352:354] = struct.pack('>H', 0x17)       # the default country, US, as MakeROM has it
    im[520:526] = struct.pack('>HI', 1, HDR_OFFSET + HEAP_AT)
    im[HEAP_AT + heap_size:] = tok
    crc = crc16(im[:CHECKSUM_AT])
    crc = crc16(im[CHECKSUM_AT + 2:max(CHECKSUM_BYTES, 0)], crc)
    im[CHECKSUM_AT:CHECKSUM_AT + 2] = struct.pack('>H', crc)
    return bytes(im)


def check(im):
    """Reads an image back as the OS would. Returns [(name, type, creator, version, [(type, id, data)])],
    or (attributes, unique ID, data) for a database of records."""
    def need(ok, what):
        if not ok:
            raise ValueError('bad image: ' + what)

    def u16(at):
        return struct.unpack_from('>H', im, at)[0]

    def u32(at):
        return struct.unpack_from('>I', im, at)[0]

    def offset(at):
        v = u32(at) - HDR_OFFSET
        need(0 <= v < len(im), 'offset at 0x%x' % at)
        return v

    need(u32(8) == CARD_SIG and u32(256) == STORE_SIG, 'signatures')
    need(len(im) % 2 == 0 and len(im) >= CHECKSUM_BYTES, 'size')
    whole = bytearray(im[:u32(108)])
    stored = whole[112:114]
    del whole[112:114]
    need(crc16(whole) == struct.unpack('>H', stored)[0], 'checksum')
    heap_list = offset(304)
    need(u16(heap_list) == 1, 'heap count')
    heap = offset(heap_list + 2)
    end = heap + u32(heap + 2)
    need(u16(heap) == 0x4001 and end <= len(im), 'heap header')

    chunks, free, at = {}, [], heap + 16        # walk every chunk
    while at < end - 4:
        word = u32(at)
        size = word & 0xFFFFFF
        need(size >= 8 and size % 2 == 0 and at + size <= end - 4, 'chunk at 0x%x' % at)
        if word >> 31:
            free.append(at)
        else:
            chunks[at + 8] = size - 8 - (word >> 24 & 15)
        at += size
    need(at == end - 4 and u32(at) == 0, 'heap end')
    need(free == [heap + 2 * u32(heap + 6)], 'free chunk')

    def chunk(at):
        at = offset(at)
        need(at in chunks, 'no chunk at 0x%x' % at)
        return at, chunks[at]

    tok = offset(100)
    need(tok == end, 'tokens')
    need(im[tok:tok + 4] == b'HsAT', 'no access time token')
    while im[tok:tok + 4] != b'\xff' * 4:
        tok += 6 + u16(tok + 4)
        tok += tok & 1
        need(tok + 4 <= len(im), 'token list')

    out = []
    directory, _ = chunk(316)
    for i in range(u16(directory + 4)):
        db, size = chunk(directory + 6 + 4 * i)
        need(u16(db + 32) & READ_ONLY, 'a writable database')
        count = u16(db + 76)
        res = []
        if not u16(db + 32) & RSRC_DB:
            need(size == 80 + 8 * count, 'database header')
            for e in range(db + 78, db + 78 + 8 * count, 8):
                at, n = chunk(e)
                res.append((im[e + 4], im[e + 5:e + 8], im[at:at + n]))
        else:
            need(size == 80 + 10 * count, 'database header')
            for e in range(db + 78, db + 78 + 10 * count, 10):
                at, n = chunk(e + 6)
                res.append((im[e:e + 4], u16(e + 4), im[at:at + n]))
        out.append((im[db:db + 32].split(b'\0')[0].decode('latin1'), im[db + 60:db + 64],
                    im[db + 64:db + 68], u16(db + 34), res))
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--version', type=int, required=True)
    ap.add_argument('--out', required=True)
    ap.add_argument('--chunks')
    ap.add_argument('prc', nargs='+')
    args = ap.parse_args()
    dbs = []
    for arg in args.prc:
        path, _, newtype = arg.partition(':')
        with open(path, 'rb') as f:
            dbs.append(Prc(f.read(), newtype or None))
    if dbs[0].name != 'CardWelcome' or dbs[0].type != b'appl':
        sys.exit('make_rom: the first PRC must be the application CardWelcome')
    if any(db.type == b'appl' for db in dbs[1:]):
        sys.exit('make_rom: only CardWelcome may be an application (see the top of this file)')
    image = build(dbs, args.version)
    found = sorted((d[1:4], d[4]) for d in check(image))
    if found != sorted(((d.type, d.creator, d.version), d.resources) for d in dbs):
        sys.exit('make_rom: the image does not hold what went in')
    with open(args.out, 'wb') as f:
        f.write(image)
    if args.chunks:
        os.makedirs(args.chunks, exist_ok=True)
        for i in range(0, len(image), CHUNK):
            with open(os.path.join(args.chunks, 'RomI%04x.bin' % (1000 + i // CHUNK)), 'wb') as f:
                f.write(image[i:i + CHUNK])
        with open(os.path.join(args.chunks, 'RomC03e8.bin'), 'wb') as f:
            f.write(struct.pack('>IHH', len(image), crc16(image), args.version))
    print('module image: %d bytes of %d, %s' % (len(image), MAX_SIZE, ', '.join(d.name for d in dbs)))


if __name__ == '__main__':
    main()
