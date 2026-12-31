#!/usr/bin/env python3
"""Builds VisorMesh's basic world map, the one the Map screen falls back on
when no map of the user's own area is installed (make_map.py, map_picker.py).

    uv run --with shapely python3 tools/make_world_map.py --cache DIR [--fetch] [--out FILE.pdb]

Coasts, lakes, borders and cities for the world, and in the lower 48 states
and southern Canada finer coasts, rivers and main roads. The data is Natural
Earth's, which is in the public domain.

It's lines, not pictures as make_map.py's are: half the size, since it has to
fit in the SB-LoRa module's flash beside the app, and it can be drawn closer
than its own detail. src/map_vec.c draws it.

Database layout (big-endian). The lines are there three times, simplified for
zooms 3, 5 and 7 (a "level"; the last only for part of the world), each cut
into cells of 160 x 160 pixels at its zoom.
  record 0: header, as make_map.py's with version 3; its zoom list is the levels:
              zoom u8, pad u8, cols u16, rows u16, first record u16,
              origin x i32, origin y i32 (world pixels at that zoom, multiples of 320)
            then lowest and highest zoom to show (u8 each), first city record u16
            then the lat and lon tables, at the highest zoom to show
  a level's records: a row of cells each. cols + 1 u16s, where each cell's data
            starts and the last one ends (from the record's start), then the data.
            A cell with none is all water. Otherwise:
              u8: 1 if it's land where no ring says otherwise, or 0
              paths, in drawing order: kind u8 (KINDS), points u8 (255: a u16
              follows with the number), the first point x u8, y u8 (0 to 160),
              then for each other point a byte (dx + 8) << 4 | (dy + 8) if both
              are within 7, or 0 and its x and y.
            A ring closes itself, and turns the land inside it to water or water
            to land. The parts of a ring along the cell's edge aren't coast.
  city records: 16, a slice of longitude each. Per city, by the zoom it first
            shows at: x u16, y u16 (world pixels at zoom 8), that zoom u8,
            1 if it's over a million people u8, name length u8, name (Latin-1).
"""
import argparse
import collections
import json
import math
import os
import struct
import sys
import urllib.request

from shapely import make_valid
from shapely.geometry import shape
from shapely.ops import unary_union

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_map import TILE, world_xy, write_pdb  # noqa: E402

SOURCE = 'https://raw.githubusercontent.com/nvkelso/natural-earth-vector/master/geojson/'
FILES = ('ne_50m_land', 'ne_50m_lakes', 'ne_50m_admin_0_boundary_lines_land', 'ne_10m_land', 'ne_10m_lakes',
         'ne_10m_admin_0_boundary_lines_land', 'ne_10m_admin_1_states_provinces_lines',
         'ne_10m_rivers_lake_centerlines', 'ne_10m_roads', 'ne_10m_populated_places_simple')
ATTRIBUTION = 'Natural Earth'
STEP_E6 = 250000                                # projection table step
WORLD = (-57.0, -180.0, 76.0, 180.0)            # S, W, N, E: Antarctica and the far Arctic left out
NEAR = (24.0, -125.5, 50.5, -66.0)              # the lower 48 states and southern Canada
LEVELS = ((3, WORLD), (5, WORLD), (7, NEAR))
MIN_ZOOM, MAX_ZOOM = 2, 12
CITY_ZOOM, CITY_SLICES = 8, 16
# a city first shows at the first of these zooms whose limit its Natural Earth min_zoom is within
CITY_LIMITS = ((2, 1.7), (3, 2.1), (4, 3.7), (5, 4.7), (6, 6.0), (7, 7.0), (8, 8.0))
COAST, LAKE, RIVER, LESSER_ROAD, ROAD, STATE, BORDER = KINDS = range(7)
TOLERANCE = 0.6                                 # pixels a simplified line may be off


def load(cache, name):
    with open(os.path.join(cache, name + '.geojson'), encoding='utf-8') as f:
        return json.load(f)['features']


def parts(feature):
    """A feature's lines or rings."""
    g = feature['geometry']
    if not g:
        return []
    c = g['coordinates']
    if g['type'] == 'MultiPolygon':
        return [r for p in c for r in p]
    return c if g['type'] in ('Polygon', 'MultiLineString') else [c]


def merged(features):
    return unary_union([make_valid(shape(f['geometry'])) for f in features if f['geometry']])


def rings(area):
    for p in getattr(area, 'geoms', [area]):
        if p.geom_type == 'Polygon' and not p.is_empty:
            yield list(p.exterior.coords)
            for hole in p.interiors:
                yield list(hole.coords)


def simplify(pts, tolerance):
    """Douglas-Peucker."""
    keep = [False] * len(pts)
    keep[0] = keep[-1] = True
    todo = [(0, len(pts) - 1)]
    while todo:
        a, b = todo.pop()
        (x0, y0), (x1, y1) = pts[a], pts[b]
        dx, dy = x1 - x0, y1 - y0
        length = math.hypot(dx, dy)
        far, at = tolerance, None
        for i in range(a + 1, b):
            x, y = pts[i]
            d = abs(dy * (x - x0) - dx * (y - y0)) / length if length > 1e-9 else math.hypot(x - x0, y - y0)
            if d > far:
                far, at = d, i
        if at:
            keep[at] = True
            todo += [(a, at), (at, b)]
    return [p for p, k in zip(pts, keep) if k]


def rounded(pts):
    out = []
    for x, y in pts:
        p = (int(round(x)), int(round(y)))
        if not out or p != out[-1]:
            out.append(p)
    return out


def cut(ring, axis, at, above):
    """The part of a ring on one side of a line (Sutherland-Hodgman)."""
    out = []
    for i, b in enumerate(ring):
        a = ring[i - 1]
        ina, inb = (a[axis] >= at, b[axis] >= at) if above else (a[axis] <= at, b[axis] <= at)
        if ina != inb:
            lo, hi = (a, b) if a < b else (b, a)              # the same point whichever way it's crossed
            o = 1 - axis
            v = int(round(lo[o] + (hi[o] - lo[o]) * (at - lo[axis]) / (hi[axis] - lo[axis])))
            out.append((at, v) if axis == 0 else (v, at))
        if inb:
            out.append(b)
    return out


def band(ring, axis, at):
    lo, hi = min(p[axis] for p in ring), max(p[axis] for p in ring)
    if hi <= at or lo >= at + TILE:
        return []
    if lo < at:
        ring = cut(ring, axis, at, True)
    if ring and hi > at + TILE:
        ring = cut(ring, axis, at + TILE, False)
    return ring


def tidy(ring):
    out = []
    for p in ring:
        if not out or p != out[-1]:
            out.append(p)
    while len(out) > 1 and out[0] == out[-1]:
        out.pop()
    return out


class Level:
    def __init__(self, z, area):
        s, w, n, e = area
        x0, y0 = world_xy(n, w, z)
        x1, y1 = world_xy(s, e, z)
        self.z = z
        self.c0, self.r0 = int(x0 // TILE) & ~1, int(y0 // TILE) & ~1      # even: a tile of the zoom below is 2 x 2
        self.cols = (int(math.ceil(x1 / TILE)) - self.c0 + 1) & ~1
        self.rows = (int(math.ceil(y1 / TILE)) - self.r0 + 1) & ~1
        self.cells = collections.defaultdict(list)

    def project(self, line):
        return [world_xy(max(-85.0, min(85.0, p[1])), p[0], self.z) for p in line]

    def range(self, pts, axis):
        first, count = (self.c0, self.cols) if axis == 0 else (self.r0, self.rows)
        lo, hi = min(p[axis] for p in pts), max(p[axis] for p in pts)
        return range(max(int(lo // TILE), first), min(int(hi // TILE), first + count - 1) + 1)

    def ring(self, kind, line):
        p = tidy(rounded(simplify(self.project(line), TOLERANCE)))
        if len(p) < 3 or max(max(q[a] for q in p) - min(q[a] for q in p) for a in (0, 1)) < 2:
            return
        for r in self.range(p, 1):
            strip = band(p, 1, r * TILE)
            if not strip:
                continue
            for c in self.range(strip, 0):
                q = tidy([(x - c * TILE, y - r * TILE) for x, y in band(strip, 0, c * TILE)])
                if len(q) >= 3:
                    self.cells[c, r].append((kind, q))

    def line(self, kind, line):
        p = rounded(simplify(self.project(line), TOLERANCE))
        run = {}
        for a, b in zip(p, p[1:]):
            now = {}
            for r in self.range((a, b), 1):
                for c in self.range((a, b), 0):
                    s = self.inside(a, b, c * TILE, r * TILE)
                    if not s:
                        continue
                    old = run.get((c, r))
                    if old and old[-1] == s[0]:
                        old.append(s[1])
                        now[c, r] = old
                    else:
                        now[c, r] = s
                        self.cells[c, r].append((kind, s))
            run = now

    @staticmethod
    def inside(a, b, x, y):
        """The part of a-b in a cell, in the cell's pixels; None if there's nothing of it."""
        t0, t1 = 0.0, 1.0
        dx, dy = b[0] - a[0], b[1] - a[1]
        for d, near, far in ((dx, x - a[0], x + TILE - a[0]), (dy, y - a[1], y + TILE - a[1])):
            if d == 0:
                if near > 0 or far < 0:
                    return None
                continue
            u, v = sorted((near / d, far / d))
            t0, t1 = max(t0, u), min(t1, v)
        if t0 >= t1:
            return None
        s = [(int(round(a[0] + dx * t)) - x, int(round(a[1] + dy * t)) - y) for t in (t0, t1)]
        return s if s[0] != s[1] else None

    def cell(self, c, r):
        paths = sorted(self.cells.get((c, r), []), key=lambda p: p[0])
        land, out = 0, b''
        corners = {(0, 0), (TILE, 0), (0, TILE), (TILE, TILE)}
        for kind, p in paths:
            if kind in (COAST, LAKE) and len(p) == 4 and set(p) == corners:
                land ^= 1
                continue
            assert all(0 <= v <= TILE for q in p for v in q)
            out += bytes([kind]) + (bytes([len(p)]) if len(p) < 255 else struct.pack('>BH', 255, len(p)))
            out += bytes(p[0])
            for (x0, y0), (x1, y1) in zip(p, p[1:]):
                dx, dy = x1 - x0, y1 - y0
                out += bytes([dx + 8 << 4 | dy + 8]) if abs(dx) <= 7 and abs(dy) <= 7 else bytes([0, x1, y1])
        return bytes([land]) + out if land or out else b''

    def records(self):
        for r in range(self.r0, self.r0 + self.rows):
            cells = [self.cell(c, r) for c in range(self.c0, self.c0 + self.cols)]
            at = [2 * (self.cols + 1)]
            for c in cells:
                at.append(at[-1] + len(c))
            yield struct.pack('>%dH' % len(at), *at) + b''.join(cells)


def draw(level, data):
    z, fine = level.z, level.z >= 7
    res = 'ne_10m_' if fine else 'ne_50m_'
    # Some lakes are in the data twice, or overlap (Georgian Bay is in Lake Huron as well), and a
    # ring within a ring would turn the water back to land: they're merged first.
    land = merged(data[res + 'land'])
    lakes = merged(f for f in data[res + 'lakes'] if f['properties'].get('scalerank', 9) <= (z if fine else z - 2))
    for ring in rings(land.difference(lakes) if fine else land):
        level.ring(COAST, ring)
    if not fine:
        for ring in rings(lakes.intersection(land)):
            level.ring(LAKE, ring)
    for f in data[res + 'admin_0_boundary_lines_land']:
        for ln in parts(f):
            level.line(BORDER, ln)
    if z >= 5:
        for f in data['ne_10m_admin_1_states_provinces_lines']:
            if f['properties'].get('ADM0_A3') in ('USA', 'CAN', 'MEX', 'AUS', 'BRA'):
                for ln in parts(f):
                    level.line(STATE, ln)
    if fine:
        for f in data['ne_10m_rivers_lake_centerlines']:
            if (f['properties'].get('scalerank') or 99) <= z and f['properties'].get('featurecla') == 'River':
                for ln in parts(f):
                    level.line(RIVER, ln)
        for f in data['ne_10m_roads']:
            p = f['properties']
            if p.get('continent') == 'North America' and p.get('featurecla') == 'Road' and p.get('type') == 'Major Highway':
                for ln in parts(f):
                    level.line(ROAD if p.get('expressway') else LESSER_ROAD, ln)


def city_records(places):
    slices = [[] for _ in range(CITY_SLICES)]
    s, _, n, _ = WORLD
    for f in places:
        p = f['properties']
        lon, lat = f['geometry']['coordinates'][:2]
        zoom = next((z for z, limit in CITY_LIMITS if p['min_zoom'] <= limit), None)
        name = p['name'].encode('cp1252', 'ignore')
        if zoom is None or not name or not s <= lat <= n:
            continue
        x, y = (min(65535, int(v)) for v in world_xy(lat, lon, CITY_ZOOM))
        slices[x * CITY_SLICES >> 16].append((zoom, -p['pop_max'], x, y, p['pop_max'] >= 1000000, name[:30]))
    return [b''.join(struct.pack('>HHBBB', x, y, zoom, big, len(name)) + name
                     for zoom, _, x, y, big, name in sorted(sl)) or b'\0' for sl in slices]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--cache', required=True)
    ap.add_argument('--fetch', action='store_true')
    ap.add_argument('--out', default=os.path.join(os.path.dirname(__file__), '..', 'resources', 'VisorMeshWorld.pdb'))
    a = ap.parse_args()
    if a.fetch:
        os.makedirs(a.cache, exist_ok=True)
        for f in FILES:
            with urllib.request.urlopen(SOURCE + f + '.geojson', timeout=120) as r, \
                    open(os.path.join(a.cache, f + '.geojson'), 'wb') as out:
                out.write(r.read())
    data = {f: load(a.cache, f) for f in FILES}

    records, levels = [], b''
    for z, area in LEVELS:
        level = Level(z, area)
        draw(level, data)
        rows = list(level.records())
        levels += struct.pack('>BBHHHii', z, 0, level.cols, level.rows, 1 + len(records), level.c0 * TILE, level.r0 * TILE)
        records += rows
        print('level %d: %d x %d cells, %.1f KB' % (z, level.cols, level.rows, sum(map(len, rows)) / 1024), flush=True)
    cities = city_records(data['ne_10m_populated_places_simple'])
    print('cities: %.1f KB' % (sum(map(len, cities)) / 1024))

    s, w, n, e = WORLD
    lat0, lon0 = int(s * 1e6), int(w * 1e6)
    lat_n, lon_n = int((n - s) * 1e6 // STEP_E6) + 1, int((e - w) * 1e6 // STEP_E6) + 1
    hdr = struct.pack('>4sHHBBiiiiIHH32s', b'VMap', 3, TILE, 2, len(LEVELS), lat0, lon0, int(n * 1e6), int(e * 1e6),
                      STEP_E6, lat_n, lon_n, ATTRIBUTION.encode('latin-1'))
    hdr += levels + struct.pack('>BBH', MIN_ZOOM, MAX_ZOOM, 1 + len(records))
    hdr += b''.join(struct.pack('>i', int(round(world_xy((lat0 + i * STEP_E6) / 1e6, w, MAX_ZOOM)[1]))) for i in range(lat_n))
    hdr += b''.join(struct.pack('>i', int(round(world_xy(s, (lon0 + i * STEP_E6) / 1e6, MAX_ZOOM)[0]))) for i in range(lon_n))
    records = [hdr] + records + cities
    os.makedirs(os.path.dirname(os.path.abspath(a.out)), exist_ok=True)
    assert max(map(len, records)) < 65000
    write_pdb(a.out, 'VisorMeshWorld', records)
    print('%d records, the largest %d bytes; %.1f KB' % (len(records), max(map(len, records)), os.path.getsize(a.out) / 1024))


if __name__ == '__main__':
    main()
