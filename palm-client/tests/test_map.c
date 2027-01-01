/* Host-side tests for the basemap reader (src/map_geo.c). Run with `make test`. */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../src/map_geo.h"
#include "../src/map_vec.h"
#include "../src/map_scale.h"
#include <stdlib.h>

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } \
} while (0)

/* Same projection as tools/make_map.py world_xy. */
static void world(double lat, double lon, int z, double *x, double *y)
{
	double n = 256.0 * (1 << z), s = sin(lat * M_PI / 180.0);

	*x = (lon + 180.0) / 360.0 * n;
	*y = (0.5 - log((1 + s) / (1 - s)) / (4 * M_PI)) * n;
}

static UInt8 *put16(UInt8 *p, unsigned v) { p[0] = v >> 8; p[1] = v; return p + 2; }
static UInt8 *put32(UInt8 *p, long v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; return p + 4; }

/* The Philadelphia map's header, zooms 12 and 13, as the tool writes it. */
static UInt32 build_header(UInt8 *buf)
{
	const double S = 39.70, W = -75.49, N = 40.20, E = -74.83;
	const long step = 10000;
	int latn = 51, lonn = 67, i, z;
	UInt8 *p = buf;
	double x, y;

	memcpy(p, "VMap", 4); p += 4;
	p = put16(p, 1); p = put16(p, VM_MAP_TILE);
	*p++ = 2; *p++ = 2;
	p = put32(p, 39700000); p = put32(p, -75490000); p = put32(p, 40200000); p = put32(p, -74830000);
	p = put32(p, step); p = put16(p, latn); p = put16(p, lonn);
	memset(p, 0, 32); memcpy(p, "(c) OpenStreetMap contributors", 30); p += 32;
	for (z = 12; z <= 13; z++) {
		long ox, oy;
		world(N, W, z, &x, &y);
		ox = (long)(x / 160) * 160;
		oy = (long)(y / 160) * 160;
		*p++ = z; *p++ = 0;
		p = put16(p, 13); p = put16(p, 13); p = put16(p, z == 12 ? 1 : 170);
		p = put32(p, ox); p = put32(p, oy);
	}
	for (i = 0; i < latn; i++) {
		world(S + i * 0.01, W, 13, &x, &y);
		p = put32(p, lround(y));
	}
	for (i = 0; i < lonn; i++) {
		world(S, W + i * 0.01, 13, &x, &y);
		p = put32(p, lround(x));
	}
	(void)E;
	return (UInt32)(p - buf);
}

static void test_header(void)
{
	static UInt8 buf[1024];
	UInt32 len = build_header(buf);
	VmMapHeader h;

	CHECK(VmMapParseHeader(buf, len, &h));
	CHECK(h.bpp == 2 && h.zoomCount == 2);
	CHECK(h.latS == 39700000 && h.lonE == -74830000);
	CHECK(strcmp(h.attribution, "(c) OpenStreetMap contributors") == 0);
	CHECK(h.zooms[1].z == 13 && h.zooms[1].first == 170);
	CHECK(!VmMapParseHeader(buf, len - 1, &h));      /* tables cut short */
	buf[0] = 'X';
	CHECK(!VmMapParseHeader(buf, len, &h));
}

static void test_projection(void)
{
	static UInt8 buf[1024];
	UInt32 len = build_header(buf);
	VmMapHeader h;
	/* City Hall, a point between table rows, and the map's corners */
	static const double pts[][2] = {
		{ 39.952583, -75.165222 }, { 40.0137, -75.1803 }, { 39.70, -75.49 }, { 40.20, -74.83 }, { 39.8765, -74.9012 }
	};
	unsigned i;
	Int32 wx, wy, x, y, lat, lon;
	double ex, ey;

	VmMapParseHeader(buf, len, &h);
	for (i = 0; i < sizeof(pts) / sizeof(pts[0]); i++) {
		CHECK(VmMapWorld(&h, (Int32)lround(pts[i][0] * 1e6), (Int32)lround(pts[i][1] * 1e6), &wx, &wy));
		world(pts[i][0], pts[i][1], 13, &ex, &ey);
		CHECK(fabs(wx - ex) <= 1.0 && fabs(wy - ey) <= 1.0);
		/* zoom 12 is half, from that zoom's tile origin */
		VmMapToZoom(&h, 0, wx, wy, &x, &y);
		world(pts[i][0], pts[i][1], 12, &ex, &ey);
		CHECK(fabs((x + h.zooms[0].ox) - ex) <= 1.0 && fabs((y + h.zooms[0].oy) - ey) <= 1.0);
	}
	/* and back: a tapped pixel's position is on that pixel again, give or take the rounding */
	for (i = 0; i < 2000; i++) {
		Int32 lat = h.latS + (Int32)((double)rand() / RAND_MAX * (h.latN - h.latS));
		Int32 lon = h.lonW + (Int32)((double)rand() / RAND_MAX * (h.lonE - h.lonW));
		Int32 lat2, lon2, wx2, wy2;

		if (!VmMapWorld(&h, lat, lon, &wx, &wy) || !VmMapPosition(&h, wx, wy, &lat2, &lon2) ||
		    !VmMapWorld(&h, lat2, lon2, &wx2, &wy2) || labs(wx2 - wx) > 1 || labs(wy2 - wy) > 1 ||
		    labs(lat2 - lat) > 300 || labs(lon2 - lon) > 400) {     /* a pixel here is 172 by 132 of them */
			CHECK(!"position round trip");
			break;
		}
	}
	CHECK(VmMapWorld(&h, h.latS, h.lonW, &wx, &wy) && VmMapPosition(&h, wx, wy, &lat, &lon));
	CHECK(lat == h.latS && lon == h.lonW && !VmMapPosition(&h, wx - 1, wy, &lat, &lon) && !VmMapPosition(&h, wx, wy + 1, &lat, &lon));
	CHECK(VmMapWorld(&h, h.latN, h.lonE, &wx, &wy) && VmMapPosition(&h, wx, wy, &lat, &lon));
	CHECK(lat == h.latN && lon == h.lonE && !VmMapPosition(&h, wx + 1, wy, &lat, &lon) && !VmMapPosition(&h, wx, wy - 1, &lat, &lon));
	CHECK(!VmMapWorld(&h, 39690000, -75165222, &wx, &wy));   /* south of the map */
	CHECK(!VmMapWorld(&h, 39952583, -74800000, &wx, &wy));   /* east of it */
	CHECK(!VmMapWorld(&h, 0, 0, &wx, &wy));                  /* "no position" */
}

static void test_tiles(void)
{
	static UInt8 buf[1024];
	VmMapHeader h;

	VmMapParseHeader(buf, build_header(buf), &h);
	CHECK(VmMapTileRecord(&h, 0, 0, 0) == 1);
	CHECK(VmMapTileRecord(&h, 0, 12, 12) == 1 + 12 * 13 + 12);
	CHECK(VmMapTileRecord(&h, 1, 2, 1) == 170 + 13 + 2);
	CHECK(VmMapTileRecord(&h, 0, 13, 0) == 0);
	CHECK(VmMapTileRecord(&h, 0, -1, 0) == 0);
}

static void test_unpack(void)
{
	/* literal 3, run of 5 x 0xAA, literal 1, a no-op 0x80, run of 2 x 0x00 */
	static const UInt8 src[] = { 2, 1, 2, 3, 0xFC, 0xAA, 0, 9, 0x80, 0xFF, 0 };
	static const UInt8 want[] = { 1, 2, 3, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 9, 0, 0 };
	UInt8 out[11];

	CHECK(VmUnpackBits(src, sizeof(src), out, sizeof(out)));
	CHECK(memcmp(out, want, sizeof(want)) == 0);
	CHECK(!VmUnpackBits(src, sizeof(src), out, 7));          /* the run of 5 crosses the end */
	CHECK(!VmUnpackBits(src, 5, out, sizeof(out)));          /* input ends early */
}

/* --- the world map's lines (map_vec.c) --- */

#define HDR_WORLD_AT (66 + 3 * 16)

static VmMapLevel level = { 5, 3, 1, 1, 0, 0 };        /* 3 cells; the tests use the middle one */

static UInt8 *put_path(UInt8 *p, int kind, const int (*pt)[2], int n)
{
	int i;

	*p++ = kind;
	if (n >= 255) {
		*p++ = 255; *p++ = n >> 8;
	}
	*p++ = n;
	*p++ = pt[0][0]; *p++ = pt[0][1];
	for (i = 1; i < n; i++) {
		int dx = pt[i][0] - pt[i - 1][0], dy = pt[i][1] - pt[i - 1][1];

		if (abs(dx) <= 7 && abs(dy) <= 7) {
			*p++ = (dx + 8) << 4 | (dy + 8);
		} else {
			*p++ = 0; *p++ = pt[i][0]; *p++ = pt[i][1];
		}
	}
	return p;
}

static UInt32 finish(UInt8 *rec, const UInt8 *end)
{
	put16(rec, 8); put16(rec + 2, 8); put16(rec + 4, end - rec); put16(rec + 6, end - rec);
	return (UInt32)(end - rec);
}

static int pixel(const UInt8 *t, int x, int y)
{
	return t[y * 40 + x / 4] >> (6 - 2 * (x % 4)) & 3;
}

static double off_line(double x, double y, const double *a, const double *b)
{
	double dx = b[0] - a[0], dy = b[1] - a[1], l = dx * dx + dy * dy, t = l > 0 ? ((x - a[0]) * dx + (y - a[1]) * dy) / l : 0;

	t = t < 0 ? 0 : t > 1 ? 1 : t;
	return hypot(x - a[0] - t * dx, y - a[1] - t * dy);
}

static unsigned seed = 7;
static int rnd(int n)
{
	seed = seed * 1103515245u + 12345u;
	return (int)((seed >> 8) % (unsigned)n);
}

/*
 * Random rings at every size: each pixel is water or land as its middle's
 * inside or outside them, except on the coast's own line, and there's a line
 * all along the coast.
 */
static void test_vec_rings(void)
{
	static UInt8 rec[4096], dst[VM_MAP_TILE_BYTES + 1];
	int t, k, x, y, wrong = 0, gaps = 0, astray = 0, checked = 0;

	for (t = 0; t < 400; t++) {
		int pt[2][40][2], n[2], land = rnd(2), shift = t % 9 - 1, rings = 1 + rnd(2), i;
		double scale = shift < 0 ? 0.5 : 1 << shift, p[2][41][2];
		VmMapCells c = { &level, 1, 0, 1, 0, 0, 0 };
		UInt8 *e = rec + 8;
		int ox = 0, oy = 0, w = 160;

		if (shift < 0) {
			c.n = 2; c.col = 0;                       /* the middle cell is its right half */
			ox = -80; w = 80;
		} else {
			c.shift = shift;
			ox = c.x = rnd(1 << shift) * 160;
			oy = c.y = rnd(1 << shift) * 160;
		}
		*e++ = land;
		for (k = 0; k < rings; k++) {
			n[k] = 3 + rnd(t % 3 ? 6 : 36);
			for (i = 0; i < n[k]; i++) {
				pt[k][i][0] = i && t % 3 == 0 ? pt[k][i - 1][0] + rnd(15) - 7 : rnd(161);
				pt[k][i][1] = i && t % 3 == 0 ? pt[k][i - 1][1] + rnd(15) - 7 : rnd(161);
				for (x = 0; x < 2; x++) {
					pt[k][i][x] = pt[k][i][x] < 0 ? 0 : pt[k][i][x] > 160 ? 160 : pt[k][i][x];
					p[k][i][x] = (shift < 0 ? pt[k][i][x] / 2 : pt[k][i][x] * (int)scale) - (x ? oy : ox);
				}
			}
			p[k][n[k]][0] = p[k][0][0]; p[k][n[k]][1] = p[k][0][1];
			e = put_path(e, 0, (const int (*)[2])pt[k], n[k]);
		}
		memset(dst, 0, sizeof(dst));
		dst[VM_MAP_TILE_BYTES] = 0x5A;
		CHECK(VmMapVecDraw(&c, shift < 0, 0, 5, rec, finish(rec, e), dst));
		CHECK(dst[VM_MAP_TILE_BYTES] == 0x5A);
		for (y = 0; y < w; y++)
			for (x = 160 - w; x < 160; x++) {
				int in = land, g = pixel(dst, x, y);
				double near = 1e9;

				for (k = 0; k < rings; k++)
					for (i = 0; i < n[k]; i++) {
						const double *a = p[k][i], *b = p[k][i + 1];
						double d = off_line(x, y, a, b);

						near = d < near ? d : near;
						if ((a[1] > y + 0.5) != (b[1] > y + 0.5) &&
						    a[0] + (y + 0.5 - a[1]) * (b[0] - a[0]) / (b[1] - a[1]) < x + 0.5)
							in ^= 1;
					}
				if (g == 2) {
					astray += near > 0.75;
				} else {
					checked++;
					wrong += near > 1.5 && g != !in;
				}
			}
		/* a line all along each edge that isn't along the cell's own edge */
		for (k = 0; k < rings; k++)
			for (i = 0; i < n[k]; i++) {
				const int *a = pt[k][i], *b = pt[k][(i + 1) % n[k]];
				double f;

				if ((a[0] == b[0] && a[0] % 160 == 0) || (a[1] == b[1] && a[1] % 160 == 0))
					continue;
				for (f = 0; f <= 1; f += 0.01) {
					double fx = p[k][i][0] + f * (p[k][i + 1][0] - p[k][i][0]);
					double fy = p[k][i][1] + f * (p[k][i + 1][1] - p[k][i][1]);
					int ix = (int)lround(fx), iy = (int)lround(fy), u, v, hit = 0;

					if (ix < 161 - w || iy < 1 || ix > 158 || iy > w - 2)
						continue;
					for (u = -1; u <= 1; u++)
						for (v = -1; v <= 1; v++)
							hit |= pixel(dst, ix + u, iy + v) == 2;
					gaps += !hit;
				}
			}
	}
	CHECK(checked > 5000000);
	CHECK(wrong == 0);
	CHECK(astray == 0);
	CHECK(gaps == 0);
}

static void test_vec_cells(void)
{
	static UInt8 rec[4096], dst[VM_MAP_TILE_BYTES];
	static const int road[][2] = { { 0, 80 }, { 160, 80 } }, square[][2] = { { 40, 40 }, { 120, 40 }, { 120, 120 }, { 40, 120 } };
	static int many[300][2];
	VmMapCells c = { &level, 1, 0, 1, 0, 0, 0 };
	UInt8 *e;
	int i, n = 0;

	/* nothing in the cell: water */
	memset(dst, 0, sizeof(dst));
	CHECK(VmMapVecDraw(&c, 0, 0, 5, rec, finish(rec, rec + 8), dst));
	for (i = 0; i < VM_MAP_TILE_BYTES; i++)
		n += dst[i] != 0x55;
	CHECK(n == 0);

	/* an island with a lake's worth of road over it: the greys, and what each zoom leaves out */
	e = rec + 8;
	*e++ = 0;
	e = put_path(e, 0, square, 4);
	e = put_path(e, 3, road, 2);
	memset(dst, 0, sizeof(dst));
	CHECK(VmMapVecDraw(&c, 0, 0, 7, rec, finish(rec, e), dst));
	CHECK(pixel(dst, 10, 10) == 1 && pixel(dst, 60, 60) == 0 && pixel(dst, 40, 60) == 2 && pixel(dst, 10, 80) == 2);
	memset(dst, 0, sizeof(dst));
	CHECK(VmMapVecDraw(&c, 0, 0, 6, rec, finish(rec, e), dst));
	CHECK(pixel(dst, 60, 80) == 0 && pixel(dst, 10, 80) == 1);

	/* over 254 points */
	for (i = 0; i < 300; i++) {
		many[i][0] = i < 150 ? i : 299 - i;
		many[i][1] = i < 150 ? 10 : 100;
	}
	e = rec + 8;
	*e++ = 0;
	e = put_path(e, 0, (const int (*)[2])many, 300);
	memset(dst, 0, sizeof(dst));
	CHECK(VmMapVecDraw(&c, 0, 0, 7, rec, finish(rec, e), dst));
	CHECK(pixel(dst, 75, 50) == 0 && pixel(dst, 75, 110) == 1 && pixel(dst, 155, 50) == 1);
}

/* Damaged records: never past the ends (the sanitizers watch). */
static void test_vec_damage(void)
{
	UInt8 rec[600];
	int t, i;

	for (t = 0; t < 20000; t++) {
		int pt[20][2], shift = rnd(8);
		VmMapCells c = { &level, 1, 0, 1, 0, 0, 0 };
		UInt8 *e = rec + 8, *copy, *dst = calloc(1, VM_MAP_TILE_BYTES);
		UInt32 len;
		int kind;

		*e++ = rnd(2);
		for (kind = 0; kind < 7; kind++) {
			for (i = 0; i < 20; i++) {
				pt[i][0] = rnd(161);
				pt[i][1] = rnd(161);
			}
			e = put_path(e, kind, (const int (*)[2])pt, 2 + rnd(18));
		}
		len = finish(rec, e);
		for (i = 0; i <= t % 5; i++)
			rec[rnd(t % 2 ? 24 : (int)len)] = rnd(256);
		if (t % 7 == 0)
			len = rnd((int)len);
		copy = malloc(len ? len : 1);
		memcpy(copy, rec, len);
		c.shift = shift;
		c.x = rnd(1 << shift) * 160;
		c.y = rnd(1 << shift) * 160;
		if (t % 9 == 0) {
			c.n = 2; c.shift = 0; c.x = c.y = 0;
		}
		VmMapVecDraw(&c, c.n == 2 && rnd(2), c.n == 2 && rnd(2), rnd(13), copy, len, dst);
		free(copy);
		free(dst);
	}
}

static void test_vec_cities(void)
{
	static const UInt8 two[] = { 1, 0, 2, 0, 4, 1, 3, 'A', 'b', 'c', 0xFF, 0xFF, 0, 9, 7, 0, 1, 'D' };
	UInt32 at = 0;
	VmMapCity c;

	CHECK(VmMapVecCity(two, sizeof(two), &at, 8, 0, 65535, &c));
	CHECK(c.x == 256 && c.y == 512 && c.zoom == 4 && c.big && c.len == 3 && memcmp(c.name, "Abc", 3) == 0);
	CHECK(VmMapVecCity(two, sizeof(two), &at, 8, 0, 65535, &c) && c.x == 65535 && !c.big && c.len == 1);
	CHECK(!VmMapVecCity(two, sizeof(two), &at, 8, 0, 65535, &c));
	at = 0;
	CHECK(!VmMapVecCity(two, 9, &at, 8, 0, 65535, &c));                   /* the name is cut short */
	CHECK(VmMapVecCity(two, sizeof(two), &at, 8, 257, 65535, &c) && c.len == 1);      /* past the first */
	at = 0;
	CHECK(!VmMapVecCity(two, sizeof(two), &at, 6, 257, 65535, &c));                  /* the second is from zoom 7 */
	CHECK(!VmMapVecCity(two, sizeof(two), &at, 8, 0, 255, &c));
	CHECK(!VmMapVecCity(two, 1, &at, 8, 0, 65535, &c));
}

/* Its header: levels, and zooms made from them; and which cells a tile takes. */
static void test_vec_header(void)
{
	static UInt8 buf[256];
	UInt8 *p = buf;
	UInt32 len;
	VmMapHeader h;
	VmMapCells c;
	int i;
	static const int lv[3][7] = { { 3, 14, 8, 1, 0, 2 }, { 5, 52, 28, 9, 0, 10 }, { 7, 36, 22, 37, 30, 68 } };

	memcpy(p, "VMap", 4); p = put16(p + 4, 3); p = put16(p, 160);
	*p++ = 2; *p++ = 3;
	p = put32(p, -57000000); p = put32(p, -180000000); p = put32(p, 76000000); p = put32(p, 180000000);
	p = put32(p, 250000); p = put16(p, 2); p = put16(p, 2);
	memset(p, 0, 32); p += 32;
	for (i = 0; i < 3; i++) {
		*p++ = lv[i][0]; *p++ = 0;
		p = put16(p, lv[i][1]); p = put16(p, lv[i][2]); p = put16(p, lv[i][3]);
		p = put32(p, lv[i][4] * 160); p = put32(p, lv[i][5] * 160);
	}
	*p++ = 2; *p++ = 12;
	p = put16(p, 59);
	for (i = 0; i < 4; i++)
		p = put32(p, i);
	len = p - buf;
	CHECK(VmMapParseHeader(buf, len, &h));
	CHECK(!VmMapParseHeader(buf, len - 1, &h));
	VmMapParseHeader(buf, len, &h);
	CHECK(h.levelCount == 3 && h.zoomCount == 11 && h.firstCity == 59 && h.latTable == buf + len - 16);
	CHECK(h.zooms[0].z == 2 && h.zooms[0].cols == 7 && h.zooms[0].oy == 160);
	CHECK(h.zooms[10].z == 12 && h.zooms[10].cols == 14 << 9 && h.zooms[10].oy == 320L << 9);

	/* zoom 2: four of the first level's */
	CHECK(VmMapVecCells(&h, 0, 6, 3, &c) && c.level->z == 3 && c.n == 2 && c.col == 12 && c.row == 6);
	CHECK(!VmMapVecCells(&h, 0, 7, 3, &c) && !VmMapVecCells(&h, 0, -1, 0, &c));
	CHECK(VmMapVecCells(&h, 1, 13, 7, &c) && c.level->z == 3 && c.n == 1 && c.shift == 0 && c.col == 13);
	/* zoom 6: the finest where it's there (tile 15, 34 is its first), else the one before, enlarged */
	CHECK(VmMapVecCells(&h, 4, 15, 34 - 16, &c) && c.level->z == 7 && c.n == 2 && c.col == 0 && c.row == 0);
	CHECK(VmMapVecCells(&h, 4, 14, 34 - 16, &c) && c.level->z == 5 && c.shift == 1 && c.col == 7 && c.row == 17 - 10 && c.x == 0 && c.y == 0);
	/* zoom 12: a 32nd of a cell, or a 128th */
	CHECK(VmMapVecCells(&h, 10, 31 * 32 + 5, 70 * 32 + 31 - 1024, &c) && c.level->z == 7 && c.shift == 5 && c.col == 1 && c.row == 2 && c.x == 800 && c.y == 31 * 160);
	CHECK(VmMapVecCells(&h, 10, 40 * 128 + 127, 20 * 128 - 1024, &c) && c.level->z == 5 && c.shift == 7 && c.col == 40 && c.row == 10 && c.x == 127 * 160 && c.y == 0);

	buf[5] = 2;
	CHECK(!VmMapParseHeader(buf, len, &h));
	buf[5] = 3; buf[HDR_WORLD_AT + 1] = 14;                  /* more zooms than there's room for */
	CHECK(!VmMapParseHeader(buf, len, &h));
	buf[HDR_WORLD_AT + 1] = 12; buf[HDR_WORLD_AT] = 1;       /* smaller than half size */
	CHECK(!VmMapParseHeader(buf, len, &h));
}

/* The bar's length against the sphere's, at every zoom and latitude, on both kinds of map. */
static void test_scale(void)
{
	static UInt8 table[4 * 700];
	static const double steps[2] = { 0.01, 0.25 }, south[2] = { 39.7, -57 };
	static const int top[2] = { 13, 12 }, rows[2] = { 51, 533 };
	VmMapHeader h;
	Char label[VM_MAP_SCALE_LABEL];
	int k, z, i, miles, seen = 0;
	double x, y;

	for (k = 0; k < 2; k++) {
		memset(&h, 0, sizeof(h));
		h.latTable = table;
		h.latCount = rows[k];
		h.step = (UInt32)lround(steps[k] * 1e6);
		for (i = 0; i < rows[k]; i++) {
			world(south[k] + i * steps[k], 0, top[k], &x, &y);
			put32(table + 4 * i, lround(y));
		}
		h.zoomCount = k ? 11 : 4;
		for (z = 0; z < h.zoomCount; z++)
			h.zooms[z].z = top[k] - h.zoomCount + 1 + z;
		for (z = 0; z < h.zoomCount; z++)
			for (i = 0; i < rows[k]; i += k ? 7 : 1)
				for (miles = 0; miles < 2; miles++) {
					double lat = south[k] + i * steps[k], metres, value, want;
					UInt16 px;
					char unit[4];

					world(lat, 0, top[k], &x, &y);
					px = VmMapScale(&h, z, (Int32)lround(y), 45, miles, label);
					CHECK(px > 0 && px <= 45 && strlen(label) < sizeof(label));
					CHECK(px > 16);          /* the next one up, at most 2.5 times, didn't fit */
					CHECK(sscanf(label, "%lf %3s", &value, unit) == 2);
					CHECK(strcmp(unit, "m") == 0 || strcmp(unit, "km") == 0 || strcmp(unit, "mi") == 0);
					metres = value * (unit[0] == 'k' ? 1000 : unit[1] == 'i' ? 1609.344 : 1);
					want = metres / (40075016.7 * cos(lat * M_PI / 180) / (256 << h.zooms[z].z));
					CHECK(fabs(px - want) <= 1.5 + want * 0.03);
					seen++;
				}
	}
	CHECK(seen > 1000);
	/* nothing fits */
	CHECK(VmMapScale(&h, 10, (Int32)lround(y), 0, 0, label) == 0);
}

int main(void)
{
	test_scale();
	test_vec_header();
	test_vec_rings();
	test_vec_cells();
	test_vec_damage();
	test_vec_cities();
	test_header();
	test_projection();
	test_tiles();
	test_unpack();
	if (failures) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	printf("map: all tests passed\n");
	return 0;
}
