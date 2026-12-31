#include "map_vec.h"

/* make_world_map.py's KINDS */
#define KIND_COAST       0
#define KIND_LAKE        1
#define KIND_RIVER       2
#define KIND_LESSER_ROAD 3
#define KIND_ROAD        4
#define KIND_STATE       5
#define KIND_BORDER      6

#define LIGHT 1            /* water */
#define DARK  2
#define BLACK 3
#define WIDE  4            /* two pixels */
#define DASH1 0x10         /* pixels on, then as many off */
#define DASH2 0x20
#define DASH4 0x40

#define ROW_BYTES (VM_MAP_TILE / 4)

/* Where a cell goes in the tile. */
typedef struct {
	UInt8 *dst;
	Int16  x0, y0, x1, y1;   /* its pixels: from x0, y0 to before x1, y1 */
	Int16  offX, offY;
	UInt8  shift;
	Boolean half;
} Place;

/* A path's points, one after another. */
typedef struct {
	const UInt8 *p, *end;
	UInt8 x, y;
} Points;

static UInt8 Style(UInt8 kind, UInt8 z) VM_SECT7;
static Boolean NextPoint(Points *s) VM_SECT7;
static void Put(const Place *t, Int16 px, Int16 py, Int16 *x, Int16 *y) VM_SECT7;
static void Flip(const Place *t, Int16 x0, Int16 y0, Int16 x1, Int16 y1) VM_SECT7;
static void Shade(const Place *t, Boolean land) VM_SECT7;
static void Line(const Place *t, Int16 x0, Int16 y0, Int16 x1, Int16 y1, UInt8 style) VM_SECT7;
static Boolean Path(const Place *t, Points *s, UInt16 n, Boolean ring, UInt8 style) VM_SECT7;
static Boolean Paths(const Place *t, const UInt8 *p, const UInt8 *end, UInt8 z, Boolean fill) VM_SECT7;

/* 0: not drawn. */
static UInt8 Style(UInt8 kind, UInt8 z)
{
	switch (kind) {
	case KIND_COAST:       return DARK;
	case KIND_RIVER:       return LIGHT | WIDE;
	case KIND_LESSER_ROAD: return z >= 7 ? DARK : 0;
	case KIND_ROAD:        return z >= 8 ? DARK | WIDE : DARK;
	case KIND_STATE:       return z < 6 ? DARK | DASH1 : BLACK | DASH2;
	case KIND_BORDER:      return z < 4 ? DARK : z < 6 ? BLACK : BLACK | DASH4;
	default:               return 0;
	}
}

static Boolean NextPoint(Points *s)
{
	UInt8 b;
	Int16 x, y;

	if (s->p >= s->end)
		return 0;
	b = *s->p++;
	if (b) {
		x = (Int16)s->x + (b >> 4) - 8;
		y = (Int16)s->y + (b & 15) - 8;
	} else {
		if (s->end - s->p < 2)
			return 0;
		x = *s->p++;
		y = *s->p++;
	}
	if (x < 0 || y < 0 || x > VM_MAP_TILE || y > VM_MAP_TILE)
		return 0;
	s->x = (UInt8)x;
	s->y = (UInt8)y;
	return 1;
}

static void Put(const Place *t, Int16 px, Int16 py, Int16 *x, Int16 *y)
{
	if (t->half) {
		*x = (px >> 1) + t->x0;
		*y = (py >> 1) + t->y0;
	} else {
		*x = (Int16)(px << t->shift) - t->offX;
		*y = (Int16)(py << t->shift) - t->offY;
	}
}

/*
 * One edge of a ring: in each row it crosses, marks the first pixel right of
 * it. Shade then goes along the row, changing between land and water at each
 * mark. Coordinates are within 20,480 either way, so 16.16 fits.
 */
static void Flip(const Place *t, Int16 x0, Int16 y0, Int16 x1, Int16 y1)
{
	Int32 at, step;
	Int16 y, x;
	UInt8 *row;

	if (y0 == y1)
		return;
	if (y0 > y1) {
		y = y0; y0 = y1; y1 = y;
		x = x0; x0 = x1; x1 = x;
	}
	if (y1 <= t->y0 || y0 >= t->y1 || (x0 >= t->x1 && x1 >= t->x1))
		return;
	at = (Int32)x0 * 65536;
	step = 0;
	if (x0 != x1) {
		step = y1 - y0 == 1 ? (Int32)(x1 - x0) * 65536 : (Int32)(x1 - x0) * 65536 / (y1 - y0);
		at += step / 2 + 0x8000;           /* the middle of the row, to the nearest pixel */
	}
	y = y0;
	if (y < t->y0) {
		at += step * (t->y0 - y);
		y = t->y0;
	}
	if (y1 > t->y1)
		y1 = t->y1;
	for (row = t->dst + y * ROW_BYTES; y < y1; y++, row += ROW_BYTES, at += step) {
		x = (Int16)(at >> 16);
		if (x >= t->x1)
			continue;
		if (x < t->x0)
			x = t->x0;
		row[x >> 2] ^= (UInt8)(0x40 >> ((x & 3) << 1));
	}
}

static void Shade(const Place *t, Boolean land)
{
	UInt8 *row = t->dst + t->y0 * ROW_BYTES, *p, *end, b, water;
	Int16 y;

	for (y = t->y0; y < t->y1; y++, row += ROW_BYTES) {
		water = land ? 0 : 0x55;
		end = row + (t->x1 >> 2);
		for (p = row + (t->x0 >> 2); p < end; p++) {
			b = *p;
			if (b) {
				b ^= b >> 2;
				b ^= b >> 4;
				b ^= water;
				water = b & 1 ? 0x55 : 0;
				*p = b;
			} else {
				*p = water;
			}
		}
	}
}

static void Line(const Place *t, Int16 x0, Int16 y0, Int16 x1, Int16 y1, UInt8 style)
{
	Int16 dx = x1 - x0, dy = y1 - y0, v, m, last, n, x, y;
	Int32 at, step;
	UInt8 *p, shift, grey = style & 3, dash = style >> 4, i;
	Boolean steep = (dy < 0 ? -dy : dy) > (dx < 0 ? -dx : dx);

	if ((x0 < t->x0 && x1 < t->x0) || (x0 >= t->x1 && x1 >= t->x1) ||
	    (y0 < t->y0 && y1 < t->y0) || (y0 >= t->y1 && y1 >= t->y1))
		return;
	if (steep) {                               /* x0 is along the line from here on, y0 across it */
		v = x0; x0 = y0; y0 = v;
		v = x1; x1 = y1; y1 = v;
	}
	if (x0 > x1) {
		v = x0; x0 = x1; x1 = v;
		v = y0; y0 = y1; y1 = v;
	}
	step = y0 == y1 ? 0 : (Int32)(y1 - y0) * 65536 / (x1 - x0);
	at = (Int32)y0 * 65536 + 0x8000;
	m = steep ? t->y0 : t->x0;
	last = (steep ? t->y1 : t->x1) - 1;
	if (x0 < m)
		at += step * (m - x0);
	else
		m = x0;
	if (x1 < last)
		last = x1;
	for (; m <= last; m++, at += step) {
		if (m & dash)
			continue;
		n = (Int16)(at >> 16);
		for (i = 0; i <= (style & WIDE); i += WIDE, n++) {
			x = steep ? n : m;
			y = steep ? m : n;
			if (x < t->x0 || x >= t->x1 || y < t->y0 || y >= t->y1)
				continue;
			p = t->dst + y * ROW_BYTES + (x >> 2);
			shift = (UInt8)(6 - ((x & 3) << 1));
			*p = (UInt8)((*p & ~(3 << shift)) | grey << shift);
		}
	}
}

/* style 0: marks a ring's edges for Shade. */
static Boolean Path(const Place *t, Points *s, UInt16 n, Boolean ring, UInt8 style)
{
	UInt8 fx, fy, px, py, nx, ny;
	Int16 x0, y0, x1, y1;
	UInt16 i;

	if (n < 2 || s->end - s->p < 2 || s->p[0] > VM_MAP_TILE || s->p[1] > VM_MAP_TILE)
		return 0;
	fx = px = s->x = *s->p++;
	fy = py = s->y = *s->p++;
	Put(t, px, py, &x0, &y0);
	for (i = 1; i <= n; i++) {
		if (i < n) {
			if (!NextPoint(s))
				return 0;
			nx = s->x;
			ny = s->y;
		} else if (ring) {
			nx = fx;
			ny = fy;
		} else {
			break;
		}
		Put(t, nx, ny, &x1, &y1);
		if (!style)
			Flip(t, x0, y0, x1, y1);
		else if (!ring || !((px == nx && (px == 0 || px == VM_MAP_TILE)) || (py == ny && (py == 0 || py == VM_MAP_TILE))))
			Line(t, x0, y0, x1, y1, style);    /* but not where the cell's edge cuts the ring */
		px = nx;
		py = ny;
		x0 = x1;
		y0 = y1;
	}
	return 1;
}

static Boolean Paths(const Place *t, const UInt8 *p, const UInt8 *end, UInt8 z, Boolean fill)
{
	Points s;
	UInt8 kind, style;
	UInt16 n;
	Boolean ring;

	s.p = p;
	s.end = end;
	while (s.p < end) {
		if (end - s.p < 2)
			return 0;
		kind = *s.p++;
		n = *s.p++;
		if (n == 255) {
			if (end - s.p < 2)
				return 0;
			n = (UInt16)(s.p[0] << 8 | s.p[1]);
			s.p += 2;
		}
		ring = kind <= KIND_LAKE;
		if (fill && !ring)
			return 1;                          /* the rings come first */
		style = fill ? 0 : Style(kind, z);
		if (!fill && !style) {                     /* only step over it */
			if (n < 2 || end - s.p < 2)
				return 0;
			for (s.p += 2; n > 1; n--) {
				if (s.p >= end)
					return 0;
				s.p += *s.p ? 1 : 3;
			}
			if (s.p > end)
				return 0;
		} else if (!Path(t, &s, n, ring, style)) {
			return 0;
		}
	}
	return 1;
}

Boolean VmMapVecCells(const VmMapHeader *h, UInt8 zi, Int32 col, Int32 row, VmMapCells *out)
{
	const VmMapZoom *zoom = &h->zooms[zi];
	const VmMapLevel *l;
	UInt8 i, up;
	Int32 c, r;

	if (col < 0 || row < 0 || col >= (Int32)zoom->cols || row >= (Int32)zoom->rows)
		return 0;
	col += zoom->ox / VM_MAP_TILE;
	row += zoom->oy / VM_MAP_TILE;
	for (i = h->levelCount; i-- > 0; ) {           /* the finest that isn't too fine, and is there */
		l = &h->levels[i];
		if (l->z > zoom->z + 1)
			continue;
		out->level = l;
		out->n = 1;
		out->shift = 0;
		out->x = out->y = 0;
		if (l->z > zoom->z) {
			out->n = 2;
			c = col * 2;
			r = row * 2;
		} else {
			up = out->shift = (UInt8)(zoom->z - l->z);
			c = col >> up;
			r = row >> up;
			out->x = (Int16)((col - (c << up)) * VM_MAP_TILE);
			out->y = (Int16)((row - (r << up)) * VM_MAP_TILE);
		}
		c -= l->col0;
		r -= l->row0;
		if (c >= 0 && r >= 0 && c + out->n <= (Int32)l->cols && r + out->n <= (Int32)l->rows) {
			out->col = (UInt16)c;
			out->row = (UInt16)r;
			return 1;
		}
	}
	return 0;
}

Boolean VmMapVecDraw(const VmMapCells *c, UInt8 i, UInt8 j, UInt8 z, const UInt8 *rec, UInt32 len, UInt8 *dst)
{
	Place t;
	UInt32 table = 2UL * (c->level->cols + 1), from, to;
	const UInt8 *at;
	Boolean ok, land = 0;

	t.dst = dst;
	t.half = c->n == 2;
	t.shift = c->shift;
	t.offX = c->x;
	t.offY = c->y;
	t.x0 = t.half && i ? VM_MAP_TILE / 2 : 0;
	t.y0 = t.half && j ? VM_MAP_TILE / 2 : 0;
	t.x1 = t.x0 + (t.half ? VM_MAP_TILE / 2 : VM_MAP_TILE);
	t.y1 = t.y0 + (t.half ? VM_MAP_TILE / 2 : VM_MAP_TILE);
	if (len < table)
		return 0;
	at = rec + 2 * (c->col + i);
	from = (UInt16)(at[0] << 8 | at[1]);
	to = (UInt16)(at[2] << 8 | at[3]);
	if (from < table || to < from || to > len)
		return 0;
	ok = 1;
	if (to > from) {
		land = rec[from] & 1;
		from++;
		ok = Paths(&t, rec + from, rec + to, z, 1);
	}
	Shade(&t, land);
	return ok && Paths(&t, rec + from, rec + to, z, 0);
}

Boolean VmMapVecCity(const UInt8 *rec, UInt32 len, UInt32 *at, UInt8 z, UInt16 left, UInt16 right, VmMapCity *out)
{
	const UInt8 *p = rec + *at, *end = rec + len;
	UInt16 x;

	/* hundreds are passed over for each one drawn */
	for (; end - p >= 7 && p[4] <= z; p += 7 + p[6]) {
		if (p[6] > VM_MAP_CITY_NAME || end - p - 7 < p[6])
			return 0;
		x = (UInt16)(p[0] << 8 | p[1]);
		if (x < left || x > right)
			continue;
		out->x = x;
		out->y = (UInt16)(p[2] << 8 | p[3]);
		out->zoom = p[4];
		out->big = p[5] != 0;
		out->len = p[6];
		out->name = (const Char *)p + 7;
		*at = (UInt32)(p - rec) + 7 + p[6];
		return 1;
	}
	return 0;
}
