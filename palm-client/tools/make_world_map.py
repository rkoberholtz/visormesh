#!/usr/bin/env python3
"""Builds VisorMesh's basic world map, the one the Map screen can fall back on
when no map of the user's own area is installed (make_map.py, map_picker.py).

    uv run --with pillow tools/make_world_map.py --cache DIR [--fetch] [--out FILE.pdb] [--preview DIR]

Coasts, lakes, borders and the bigger cities for the world, and closer zooms
of the United States and southern Canada with state lines, main roads and more
cities. The data is Natural Earth's, which is in the public domain.

The database is make_map.py's format (version 2) but for how tiles are packed,
as it has to fit in the SB-LoRa module's flash beside the app. A tile that's
all one grey is a 1-byte record holding that byte. In any other, each row is
coded by its changes of grey, from left to right, a row starting white:

  repeat    (only at a row's start) the row is the same as the one above
  0 to 6    a change at 3 left .. 3 right of the next one above, to its grey;
            3 is right under it, and with none left above, the row's end
  pass (7)  the next change above has none like it here
  other (8) a change spelt out: how far from the last one (from 0 at a row's
            start), then to which grey

"The next one above" is the first change of the row above that's right of the
last change here, to another grey than the one we're in, and hasn't been passed
since that change. The symbols are Huffman codes of up to 8 bits, first bit at
the top of the first byte. The 16 tables follow the projection tables in record
0: after each symbol 0 to 8, a row's start, a row's start after a repeat, how
far (0 to 29; 30: the next 8 bits say), and the grey changed to from each of
the four. Each is 256 u16s by the next 8 bits: symbol << 8 | bits used.
"""
import argparse
import collections
import heapq
import json
import math
import multiprocessing
import os
import struct
import sys
import urllib.request

from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gen_font import decode_nfnt                                   # noqa: E402
from make_map import TILE, world_xy, write_pdb  # noqa: E402

SOURCE = 'https://raw.githubusercontent.com/nvkelso/natural-earth-vector/master/geojson/'
FILES = ('ne_50m_land', 'ne_50m_lakes', 'ne_50m_admin_0_boundary_lines_land', 'ne_10m_land', 'ne_10m_lakes',
         'ne_10m_admin_0_boundary_lines_land', 'ne_10m_admin_1_states_provinces_lines',
         'ne_10m_rivers_lake_centerlines', 'ne_10m_roads', 'ne_10m_populated_places_simple')
ATTRIBUTION = 'Natural Earth'
BPP = 2
WHITE, LIGHT, DARK, BLACK = 0, 1, 2, 3          # LIGHT: water
STEP_E6 = 250000                                # projection table step: at zoom 7 it's right to a pixel
WORLD = (-57.0, -180.0, 76.0, 180.0)            # S, W, N, E: Antarctica and the far Arctic left out
NEAR = (24.0, -125.5, 50.5, -66.0)              # the lower 48 states and southern Canada
# zoom: (area, 1:10m data?, cities up to this Natural Earth min_zoom)
ZOOMS = {2: (WORLD, False, 1.7), 3: (WORLD, False, 2.1), 4: (WORLD, False, 3.7),
         5: (WORLD, False, 4.7), 6: (NEAR, True, 6.0), 7: (NEAR, True, 7.0)}


class Font:
    """The app's small font (resources/smallfont.nfnt)."""
    def __init__(self):
        with open(os.path.join(os.path.dirname(__file__), '..', 'resources', 'smallfont.nfnt'), 'rb') as f:
            self.glyphs = decode_nfnt(f.read())

    def rows(self, text):
        g = [self.glyphs[ord(c)] for c in text if ord(c) in self.glyphs]
        return [''.join(r) for r in zip(*g)] if g else []


def load(cache, name):
    with open(os.path.join(cache, name + '.geojson'), encoding='utf-8') as f:
        return json.load(f)['features']


def lines_of(geometry):
    if not geometry:
        return []
    c = geometry['coordinates']
    return [c] if geometry['type'] == 'LineString' else c if geometry['type'] == 'MultiLineString' else []


def polygons_of(geometry):
    if not geometry:
        return []
    c = geometry['coordinates']
    return [c] if geometry['type'] == 'Polygon' else c


class Zoom:
    def __init__(self, z, area):
        s, w, n, e = area
        size = 256 << z
        x0, y0 = world_xy(n, w, z)
        x1, y1 = world_xy(s, e, z)
        c0, r0 = int(x0 // TILE), int(y0 // TILE)
        self.z = z
        self.cols = min(int(math.ceil(x1 / TILE)), -(-size // TILE)) - c0
        self.rows = int(math.ceil(y1 / TILE)) - r0
        self.ox, self.oy = c0 * TILE, r0 * TILE
        self.w, self.h = self.cols * TILE, self.rows * TILE
        self.im = Image.new('L', (self.w, self.h), LIGHT)
        self.d = ImageDraw.Draw(self.im)
        self.d.fontmode = '1'
        self.taken = []

    def pt(self, p):
        x, y = world_xy(max(-85.0, min(85.0, p[1])), p[0], self.z)
        return int(round(x - self.ox)), int(round(y - self.oy))

    def path(self, pts):
        """The points in pixels, without repeats; [] if they're all off one side."""
        out = []
        for p in pts:
            q = self.pt(p)
            if not out or q != out[-1]:
                out.append(q)
        xs, ys = [p[0] for p in out], [p[1] for p in out]
        if max(xs) < 0 or min(xs) >= self.w or max(ys) < 0 or min(ys) >= self.h:
            return []
        return out

    def area(self, polygon, inside, outside, edge):
        for i, ring in enumerate(polygon):
            p = self.path(ring)
            if len(p) < 3:
                continue
            self.d.polygon(p, fill=outside if i else inside)
            if edge is not None:
                self.d.line(p + p[:1], fill=edge)

    def line(self, pts, v, width=1, dash=0):
        p = self.path(pts)
        if len(p) < 2:
            return
        if not dash:
            self.d.line(p, fill=v, width=width)
            return
        n = 0
        for (x0, y0), (x1, y1) in zip(p, p[1:]):
            steps = max(abs(x1 - x0), abs(y1 - y0))
            for i in range(steps):
                if n // dash % 2 == 0:
                    x, y = x0 + (x1 - x0) * i // steps, y0 + (y1 - y0) * i // steps
                    if 0 <= x < self.w and 0 <= y < self.h:
                        self.im.putpixel((x, y), v)
                n += 1

    def city(self, place, font, big):
        """A dot and the name, unless they'd cover another's."""
        x, y = self.pt(place['geometry']['coordinates'])
        rows = font.rows(place['properties']['name'].encode('cp1252', 'ignore').decode('cp1252'))
        if not rows or not (0 <= x < self.w and 0 <= y < self.h):
            return
        tw, th = len(rows[0]), len(rows)
        for tx, ty in ((x + 4, y - th // 2), (x - 4 - tw, y - th // 2), (x - tw // 2, y + 3), (x - tw // 2, y - 3 - th)):
            box = (min(tx, x - 2) - 1, min(ty, y - 2) - 1, max(tx + tw, x + 2) + 1, max(ty + th, y + 2) + 1)
            if box[0] < 0 or box[1] < 0 or box[2] >= self.w or box[3] >= self.h:
                continue
            if any(box[0] < b[2] and b[0] < box[2] and box[1] < b[3] and b[1] < box[3] for b in self.taken):
                continue
            break
        else:
            return
        self.taken.append(box)
        ink = [(tx + i, ty + j) for j, row in enumerate(rows) for i, c in enumerate(row) if c == '#']
        for px, py in ink:                          # a white outline, as the app gives node names
            self.d.rectangle((px - 1, py - 1, px + 1, py + 1), fill=WHITE)
        r = 2 if big else 1
        self.d.rectangle((x - r - 1, y - r - 1, x + r + 1, y + r + 1), fill=WHITE)
        self.d.rectangle((x - r, y - r, x + r, y + r), fill=BLACK)
        for p in ink:
            self.im.putpixel(p, BLACK)

    def tile(self, col, row):
        """A byte per pixel."""
        return self.im.crop((col * TILE, row * TILE, (col + 1) * TILE, (row + 1) * TILE)).tobytes()


PASS, OTHER, REPEAT = 7, 8, 9
TAB_ROW, TAB_REPEAT, TAB_LEN, TAB_GREY = 9, 10, 11, 12
LEN_LONG = 30
TABLES = 16


def changes(row):
    out, v = [], 0
    for x, w in enumerate(row):
        if w != v:
            out.append((x, w))
            v = w
    return out


def symbols(px):
    """A tile as (table, symbol) pairs; a table of None is 8 plain bits."""
    out, above, table = [], [], TAB_ROW
    end = (TILE, None)
    for y in range(TILE):
        row = changes(px[y * TILE:(y + 1) * TILE])
        if row == above:
            out.append((table, REPEAT))
            table = TAB_REPEAT
            continue
        last, grey, j = -1, 0, 0
        for x, to in row + [end]:
            while True:
                while j < len(above) and (above[j][0] <= last or above[j][1] == grey):
                    j += 1
                bx, bto = above[j] if j < len(above) else end
                if to == bto and abs(x - bx) <= 3:
                    s = x - bx + 3
                else:
                    s = PASS if x > bx else OTHER
                out.append((table, s))
                table = s
                if s != PASS:
                    break
                j += 1
            if s == OTHER:
                n = x - max(last, 0)
                out.append((TAB_LEN, min(n, LEN_LONG)))
                if n >= LEN_LONG:
                    out.append((None, n))
                out.append((TAB_GREY + grey, to))
            last, grey = x, to
            while j > 0 and above[j - 1][0] > last:
                j -= 1
        above, table = row, TAB_ROW
    return out


def lengths(counts):
    """Huffman code lengths, 8 at most: rare symbols are counted as less rare until they fit."""
    floor = 1
    while True:
        heap = [(max(n, floor), i, [i]) for i, n in counts.items()]
        if len(heap) == 1:
            return {heap[0][1]: 1}
        out = dict.fromkeys(counts, 0)
        heapq.heapify(heap)
        while len(heap) > 1:
            a, b = heapq.heappop(heap), heapq.heappop(heap)
            for i in a[2] + b[2]:
                out[i] += 1
            heapq.heappush(heap, (a[0] + b[0], min(a[1], b[1]), a[2] + b[2]))
        if max(out.values()) <= 8:
            return out
        floor *= 2


def codes(counts):
    """{symbol: (code, bits)}, shortest first."""
    out, code, was = {}, 0, 0
    for n, s in sorted((n, s) for s, n in lengths(counts).items()):
        code <<= n - was
        out[s] = (code, n)
        code, was = code + 1, n
    return out


def table_bytes(code):
    t = [0] * 256
    for s, (c, n) in code.items():
        for i in range(c << 8 - n, c + 1 << 8 - n):
            t[i] = s << 8 | n
    return struct.pack('>256H', *t)


def count(px):
    return collections.Counter(p for p in symbols(px) if p[0] is not None)


def encode(job):
    px, code = job
    bits = n = 0
    for table, s in symbols(px):
        c, k = (s, 8) if table is None else code[table][s]
        bits, n = bits << k | c, n + k
    pad = -n % 8
    return (bits << pad).to_bytes((n + pad) // 8, 'big')


def render(z, data, font):
    area, fine, cities = ZOOMS[z]
    m = Zoom(z, area)
    res = 'ne_10m_' if fine else 'ne_50m_'
    for f in data[res + 'land']:
        for p in polygons_of(f['geometry']):
            m.area(p, WHITE, LIGHT, DARK)
    if z >= 3:
        for f in data[res + 'lakes']:
            if f['properties'].get('scalerank', 9) <= (z - 2 if z < 6 else z):
                for p in polygons_of(f['geometry']):
                    m.area(p, LIGHT, WHITE, DARK if z >= 6 else None)
    if fine:
        for f in data['ne_10m_rivers_lake_centerlines']:
            if (f['properties'].get('scalerank') or 99) <= z and f['properties'].get('featurecla') == 'River':
                for ln in lines_of(f['geometry']):
                    m.line(ln, LIGHT, 2)
        for f in data['ne_10m_roads']:
            p = f['properties']
            if p.get('continent') == 'North America' and p.get('featurecla') == 'Road' and \
                    (p.get('type') == 'Major Highway' and (p.get('expressway') or z >= 7)):
                for ln in lines_of(f['geometry']):
                    m.line(ln, DARK)
    if z >= 4:
        for f in data['ne_10m_admin_1_states_provinces_lines']:
            if f['properties'].get('ADM0_A3') in ('USA', 'CAN', 'MEX', 'AUS', 'BRA'):
                for ln in lines_of(f['geometry']):
                    m.line(ln, DARK if z < 6 else BLACK, dash=1 if z < 6 else 2)
    if z >= 2:
        for f in data[res + 'admin_0_boundary_lines_land']:
            for ln in lines_of(f['geometry']):
                m.line(ln, DARK if z < 4 else BLACK, dash=0 if z < 6 else 4)
    places = [f for f in data['ne_10m_populated_places_simple'] if f['properties']['min_zoom'] <= cities]
    for f in sorted(places, key=lambda f: (f['properties']['min_zoom'], -f['properties']['pop_max'])):
        m.city(f, font, f['properties']['pop_max'] >= 1000000)
    return m


def write_preview(m, path):
    m.im.point([255, 170, 85, 0] + [0] * 252).save(path)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--cache', required=True)
    ap.add_argument('--fetch', action='store_true')
    ap.add_argument('--out', default=os.path.join(os.path.dirname(__file__), '..', 'build', 'VisorMeshWorld.pdb'))
    ap.add_argument('--preview')
    a = ap.parse_args()
    if a.fetch:
        os.makedirs(a.cache, exist_ok=True)
        for f in FILES:
            with urllib.request.urlopen(SOURCE + f + '.geojson', timeout=120) as r, \
                    open(os.path.join(a.cache, f + '.geojson'), 'wb') as out:
                out.write(r.read())
    data = {f: load(a.cache, f) for f in FILES}
    font = Font()
    if a.preview:
        os.makedirs(a.preview, exist_ok=True)

    zooms, raw = [], []
    for z in sorted(ZOOMS):
        m = render(z, data, font)
        if a.preview:
            write_preview(m, os.path.join(a.preview, 'world-z%d.png' % z))
        zooms.append((z, m.cols, m.rows, 1 + len(raw), m.ox, m.oy))
        raw += [m.tile(c, r) for r in range(m.rows) for c in range(m.cols)]
    drawn = [i for i, px in enumerate(raw) if px != px[:1] * len(px)]
    with multiprocessing.Pool() as pool:
        counts = [{} for _ in range(TABLES)]
        for (t, sym), n in sorted(sum(pool.map(count, [raw[i] for i in drawn], 16), collections.Counter()).items()):
            counts[t][sym] = n
        code = [codes(c) if c else {} for c in counts]
        coded = dict(zip(drawn, pool.map(encode, [(raw[i], code) for i in drawn], 16)))
    tiles = [coded.get(i, bytes([px[0] * 0x55])) for i, px in enumerate(raw)]
    rom = 0
    for z, cols, rows, first, _, _ in zooms:
        part = tiles[first - 1:first - 1 + cols * rows]
        size = sum(16 + (len(t) + 1 & ~1) for t in part)  # with its heap chunk and list entry, in the module's flash
        rom += size
        print('zoom %d: %d x %d tiles (%d all one grey), %.1f KB'
              % (z, cols, rows, sum(len(t) == 1 for t in part), size / 1024), flush=True)

    s, w, n, e = WORLD
    top = max(ZOOMS)
    lat0, lon0 = int(s * 1e6), int(w * 1e6)
    lat_n, lon_n = int((n - s) * 1e6 // STEP_E6) + 1, int((e - w) * 1e6 // STEP_E6) + 1
    hdr = struct.pack('>4sHHBBiiiiIHH32s', b'VMap', 2, TILE, BPP, len(zooms), lat0, lon0, int(n * 1e6), int(e * 1e6),
                      STEP_E6, lat_n, lon_n, ATTRIBUTION.encode('latin-1'))
    for z, cols, rows, first, ox, oy in zooms:
        hdr += struct.pack('>BBHHHii', z, 0, cols, rows, first, ox, oy)
    hdr += b''.join(struct.pack('>i', int(round(world_xy((lat0 + i * STEP_E6) / 1e6, w, top)[1]))) for i in range(lat_n))
    hdr += b''.join(struct.pack('>i', int(round(world_xy(s, (lon0 + i * STEP_E6) / 1e6, top)[0]))) for i in range(lon_n))
    hdr += b''.join(table_bytes(c) for c in code)
    os.makedirs(os.path.dirname(os.path.abspath(a.out)), exist_ok=True)
    write_pdb(a.out, 'VisorMeshWorld', [hdr] + tiles)
    print('%d tiles, %.1f KB as a file, about %.1f KB in the module\'s flash'
          % (len(tiles), os.path.getsize(a.out) / 1024, (rom + len(hdr) + 100) / 1024))


if __name__ == '__main__':
    main()
