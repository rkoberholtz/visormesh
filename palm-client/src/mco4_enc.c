/*
 * MCOimg v4 encoding (mco4.h): the figures a sketch makes, written as
 * mco4.c reads them (and so as upstream's decoder does). Only the plain
 * commands: style changes, DOT, LINE, RECT and ELLIPSE (the axis forms when
 * they fit), and PATH in whichever of its absolute and delta forms is
 * shortest. No groups, repeats, text or layers.
 */
#include "mco4.h"

#ifndef __palmos__
#ifndef true
#define true  1
#define false 0
#endif
#endif

#define OP_END        0
#define OP_FILL       1
#define OP_STROKE     2
#define OP_WIDTH      3
#define OP_DOT        4
#define OP_LINE       5
#define OP_RECT       6
#define OP_ELLIPSE    7
#define OP_RECT_AXIS  8
#define OP_PATH       9
#define OP_PATH_DELTA 10
#define OP_ELLIPSE_AXIS 13

#define FIT_BACK 16      /* how far back Fit looks: the time it takes grows with the square */

typedef struct {
	UInt8  *out;             /* NULL: only count */
	UInt32  pos, max;        /* bits */
	Boolean full;
	UInt16  W, H, xBits, yBits, scalarBits, colorBits;
	Int16   mx, my;
} Wr;

static void    Put(Wr *w, UInt32 v, UInt16 n) VM_SECT7;
static void    PutCompact(Wr *w, UInt32 v) VM_SECT7;
static UInt16  Bitlen(UInt32 v) VM_SECT7;
static UInt32  Zig(Int32 v) VM_SECT7;
static void    PutPoint(Wr *w, Mco4Point p) VM_SECT7;
static void    PutOptional(Wr *w, Int16 c) VM_SECT7;
static UInt32  PathBits(const Wr *w, const Mco4Point *p, UInt16 n, UInt16 shortBits) VM_SECT7;
static void    PutPath(Wr *w, const Mco4Figure *f, const Mco4Point *p) VM_SECT7;
static Boolean Encodable(const Wr *w, const Mco4Doc *d) VM_SECT7;
static UInt32  Near2(Mco4Point a, Mco4Point b) VM_SECT7;
static UInt16  OffPoint(const Mco4Point *p, UInt16 i, UInt16 j, UInt16 tol, Boolean any) VM_SECT7;
static void    Fit(const Mco4Point *p, UInt16 n, UInt16 tol, const Mco4Doc *doc, Mco4Fit *f, UInt8 *keep) VM_SECT7;

static const UInt16 kWidths[4] = { 3, 4, 5, 6 };
static const UInt16 kSize[16] = { 2, 4, 8, 16, 32, 64, 16, 32, 8, 8, 16, 32, 64, 128, 256, 512 };

/* v's low n bits, LSB first. */
static void Put(Wr *w, UInt32 v, UInt16 n)
{
	while (n--) {
		if (w->pos >= w->max) {
			w->full = true;
			return;
		}
		if (w->out) {
			if (w->pos % 8 == 0)
				w->out[w->pos >> 3] = 0;
			if (v & 1)
				w->out[w->pos >> 3] |= (UInt8)(1 << (w->pos & 7));
		}
		v >>= 1;
		w->pos++;
	}
}

/* writeCompactUint: the shortest form, which is the only one a reader takes. */
static void PutCompact(Wr *w, UInt32 v)
{
	if (v < 4) {
		Put(w, 0, 1);
		Put(w, v, 2);
	} else if (v < 20) {
		Put(w, 1, 1);
		Put(w, 0, 1);
		Put(w, v - 4, 4);
	} else if (v < 276) {
		Put(w, 3, 2);
		Put(w, 0, 1);
		Put(w, v - 20, 8);
	} else {
		Put(w, 7, 3);
		do {
			Put(w, (v & 0x7f) | (v > 0x7f ? 0x80 : 0), 8);
			v >>= 7;
		} while (v);
	}
}

static UInt16 Bitlen(UInt32 v)
{
	UInt16 n = 0;

	while (v) {
		n++;
		v >>= 1;
	}
	return n;
}

static UInt32 Zig(Int32 v)
{
	return v >= 0 ? (UInt32)v << 1 : ((UInt32)(-v) << 1) - 1;
}

static void PutPoint(Wr *w, Mco4Point p)
{
	Put(w, (UInt32)(p.x + w->mx), w->xBits);
	Put(w, (UInt32)(p.y + w->my), w->yBits);
}

static void PutOptional(Wr *w, Int16 c)
{
	if (c == MCO4_NONE) {
		Put(w, 0, 1);
	} else {
		Put(w, 1, 1);
		Put(w, (UInt32)c, w->colorBits);
	}
}

/* A path's points in the delta form with shortBits (0: the absolute form). */
static UInt32 PathBits(const Wr *w, const Mco4Point *p, UInt16 n, UInt16 shortBits)
{
	UInt32 bits = w->xBits + w->yBits, k;
	Int32 d;

	for (k = 1; k < n; k++) {
		if (!shortBits) {
			bits += w->xBits + w->yBits;
			continue;
		}
		d = p[k].x - p[k - 1].x;
		bits += 1 + (Zig(d) < (1UL << shortBits) ? shortBits : w->xBits);
		d = p[k].y - p[k - 1].y;
		bits += 1 + (Zig(d) < (1UL << shortBits) ? shortBits : w->yBits);
	}
	return bits;
}

static void PutPath(Wr *w, const Mco4Figure *f, const Mco4Point *p)
{
	UInt16 k, best = 0, sel = 0, bits;
	UInt32 size = PathBits(w, p, f->count, 0), t;
	Int32 d;

	for (k = 0; k < 4; k++) {
		t = PathBits(w, p, f->count, kWidths[k]) + 2;
		if (t < size) {
			size = t;
			best = kWidths[k];
			sel = k;
		}
	}
	Put(w, best ? OP_PATH_DELTA : OP_PATH, 4);
	Put(w, f->flag ? 1 : 0, 1);
	if (best)
		Put(w, sel, 2);
	PutCompact(w, (UInt32)f->count - (f->flag ? 3 : 2));
	PutPoint(w, p[0]);
	for (k = 1; k < f->count; k++) {
		if (!best) {
			PutPoint(w, p[k]);
			continue;
		}
		d = p[k].x - p[k - 1].x;
		bits = best;
		if (Zig(d) < (1UL << bits)) {
			Put(w, 0, 1);
			Put(w, Zig(d), bits);
		} else {
			Put(w, 1, 1);
			Put(w, (UInt32)(p[k].x + w->mx), w->xBits);
		}
		d = p[k].y - p[k - 1].y;
		if (Zig(d) < (1UL << bits)) {
			Put(w, 0, 1);
			Put(w, Zig(d), bits);
		} else {
			Put(w, 1, 1);
			Put(w, (UInt32)(p[k].y + w->my), w->yBits);
		}
	}
}

/* Whether every figure is one this writes, and valid as upstream checks them. */
static Boolean Encodable(const Wr *w, const Mco4Doc *d)
{
	UInt16 i, j, big = w->W > w->H ? w->W : w->H;
	const Mco4Figure *f;
	const Mco4Point *p;

	if (d->mode != 0 || d->profile > 15 || d->width < 1 || d->width > 256 || d->height < 1 || d->height > 256)
		return false;
	for (i = 0; i < d->nFigures; i++) {
		f = &d->figures[i];
		p = &d->points[f->first];
		if (f->style.width < 1 || f->style.width > big ||
		    (f->style.fill != MCO4_NONE && (UInt16)f->style.fill >= kSize[d->profile]) ||
		    (f->style.stroke != MCO4_NONE && (UInt16)f->style.stroke >= kSize[d->profile]))
			return false;
		for (j = 0; j < f->count; j++)
			if (p[j].x < -w->mx || p[j].x >= (Int16)w->W + w->mx || p[j].y < -w->my || p[j].y >= (Int16)w->H + w->my)
				return false;
		switch (f->kind) {
		case MCO4_DOT:
			if (f->count != 1 || f->style.stroke == MCO4_NONE)
				return false;
			break;
		case MCO4_LINE:
			if (f->count != 2)
				return false;
			break;
		case MCO4_RECT:
		case MCO4_ELLIPSE:
			if (f->count != 3 || (p[0].x == p[1].x && p[0].y == p[1].y) ||
			    (p[0].x == p[2].x && p[0].y == p[2].y) || (p[1].x == p[2].x && p[1].y == p[2].y))
				return false;
			break;
		case MCO4_PATH:
			if (f->count < (f->flag ? 3 : 2))
				return false;
			break;
		default:
			return false;
		}
	}
	return true;
}

UInt16 Mco4Encode(const Mco4Doc *d, UInt8 nonce, UInt8 *out, UInt16 max)
{
	Wr w;
	Mco4Style st;
	UInt16 i, W = d->width, H = d->height;
	const Mco4Figure *f;
	const Mco4Point *p;
	Boolean swapped;

	if (max < 2)
		return 0;
	w.out = out ? out + 1 : (UInt8 *)0;
	w.pos = 0;
	w.max = (UInt32)(max - 1) * 8;
	w.full = false;
	w.W = W;
	w.H = H;
	w.mx = (Int16)((W + 7) / 8 < 1 ? 1 : ((W + 7) / 8 > 16 ? 16 : (W + 7) / 8));
	w.my = (Int16)((H + 7) / 8 < 1 ? 1 : ((H + 7) / 8 > 16 ? 16 : (H + 7) / 8));
	w.xBits = Bitlen((UInt32)W + 2 * w.mx - 1);
	w.yBits = Bitlen((UInt32)H + 2 * w.my - 1);
	w.scalarBits = Bitlen((UInt32)(W > H ? W : H) - 1);
	if (w.scalarBits < 1)
		w.scalarBits = 1;
	if (d->profile <= 15)
		w.colorBits = Bitlen((UInt32)kSize[d->profile] - 1);
	if (!Encodable(&w, d))
		return 0;

	Put(&w, 0, 2);                       /* vector */
	Put(&w, d->profile, 4);
	/* _writeDimensions: the shortest of the four forms */
	if (W == H && W <= 64) {
		Put(&w, 0, 2);
		Put(&w, W - 1, 6);
	} else if (W <= 32 && H <= 32) {
		Put(&w, 1, 2);
		Put(&w, W - 1, 5);
		Put(&w, H - 1, 5);
	} else if (W != H && W <= 64 && H <= 64) {
		Put(&w, 2, 2);
		Put(&w, W - 1, 6);
		Put(&w, H - 1, 6);
	} else {
		Put(&w, 3, 2);
		Put(&w, W != H, 1);
		Put(&w, W - 1, 8);
		if (W != H)
			Put(&w, H - 1, 8);
	}
	if (d->background == (Int16)McoWhite(d->profile)) {
		Put(&w, 0, 1);
	} else {
		Put(&w, 1, 1);
		PutOptional(&w, d->background);
	}
	st.fill = MCO4_NONE;
	st.stroke = (Int16)McoBlack(d->profile);
	st.width = 1;

	for (i = 0; i < d->nFigures; i++) {
		f = &d->figures[i];
		p = &d->points[f->first];
		if (f->style.fill != st.fill) {
			Put(&w, OP_FILL, 4);
			PutOptional(&w, f->style.fill);
		}
		if (f->style.stroke != st.stroke) {
			Put(&w, OP_STROKE, 4);
			PutOptional(&w, f->style.stroke);
		}
		if (f->style.width != st.width) {
			Put(&w, OP_WIDTH, 4);
			Put(&w, f->style.width - 1, w.scalarBits);
		}
		st = f->style;
		switch (f->kind) {
		case MCO4_DOT:
			Put(&w, OP_DOT, 4);
			PutPoint(&w, p[0]);
			break;
		case MCO4_LINE:
			Put(&w, OP_LINE, 4);
			PutPoint(&w, p[0]);
			PutPoint(&w, p[1]);
			break;
		case MCO4_RECT:
		case MCO4_ELLIPSE:
			/* the axis form when the third point is the corner it implies */
			swapped = p[2].x == p[1].x && p[2].y == p[0].y;
			if (swapped || (p[2].x == p[0].x && p[2].y == p[1].y)) {
				Put(&w, f->kind == MCO4_RECT ? OP_RECT_AXIS : OP_ELLIPSE_AXIS, 4);
				Put(&w, swapped, 1);
				PutPoint(&w, p[0]);
				PutPoint(&w, p[1]);
			} else {
				Put(&w, f->kind == MCO4_RECT ? OP_RECT : OP_ELLIPSE, 4);
				PutPoint(&w, p[0]);
				PutPoint(&w, p[1]);
				PutPoint(&w, p[2]);
			}
			break;
		case MCO4_PATH:
			PutPath(&w, f, p);
			break;
		}
	}
	Put(&w, OP_END, 4);
	while (w.pos % 8)
		Put(&w, 0, 1);
	if (w.full)
		return 0;
	if (out)
		out[0] = nonce;
	return (UInt16)(1 + w.pos / 8);
}

static UInt32 Near2(Mco4Point a, Mco4Point b)
{
	Int16 x = (Int16)(a.x - b.x), y = (Int16)(a.y - b.y);

	return (UInt32)((Int32)x * x + (Int32)y * y);
}

/*
 * Of the points between i and j, the farthest of those more than tol/4 from
 * the segment joining the two; 0 if none is. With any, the first one found.
 * (16-bit differences multiply in one 68k instruction; this is most of a fit's time.)
 */
static UInt16 OffPoint(const Mco4Point *p, UInt16 i, UInt16 j, UInt16 tol, Boolean any)
{
	Mco4Point a = p[i], b = p[j];
	Int16 dx = (Int16)(b.x - a.x), dy = (Int16)(b.y - a.y), qx, qy;
	UInt16 t2 = (UInt16)(tol * tol), far = 0, k;
	Int32 len2 = (Int32)dx * dx + (Int32)dy * dy, dot, cross, best = -1;
	UInt32 rest = (UInt32)t2 * (UInt32)len2 / 16, root = 0, bit = 1UL << 30, d;

	/* |cross| / len > tol / 4, as |cross| > the root of tol^2 len^2 / 16 (exact: both are integers) */
	while (bit > rest)
		bit >>= 2;
	for (; bit; bit >>= 2) {
		d = root + bit;
		root >>= 1;
		if (rest >= d) {
			rest -= d;
			root += bit;
		}
	}
	for (k = i + 1; k < j; k++) {
		qx = (Int16)(p[k].x - a.x);
		qy = (Int16)(p[k].y - a.y);
		dot = (Int32)dx * qx + (Int32)dy * qy;
		if (dot <= 0 || dot >= len2) {       /* beyond an end: the distance to it */
			d = Near2(p[k], dot <= 0 ? a : b);
			if (d * 16 <= t2)
				continue;
			cross = (Int32)(d + len2);       /* splits before any point beside the segment */
		} else {
			cross = (Int32)dx * qy - (Int32)dy * qx;
			if (cross < 0)
				cross = -cross;
			if ((UInt32)cross <= root)
				continue;
		}
		if (any)
			return k;
		if (cross > best) {
			best = cross;
			far = k;
		}
	}
	return far;
}

/*
 * Chooses the points (keep: the plain choice, then the better one) by the
 * fewest bits to reach each point from an earlier one it can be joined to, for
 * the absolute form and each delta width. Looks FIT_BACK points back, and
 * along the plain choice's own segments, so it's never worse than that.
 */
static void Fit(const Mco4Point *p, UInt16 n, UInt16 tol, const Mco4Doc *doc, Mco4Fit *f, UInt8 *keep)
{
	UInt16 i, j, s, last = 0, from, count, bits, x, y, bestS = 0, bestBits = 0xFFFF, W = doc->width, H = doc->height;
	UInt16 mx = (UInt16)((W + 7) / 8), my = (UInt16)((H + 7) / 8), zx, zy;
	UInt16 xBits = Bitlen((UInt32)W + 2 * (mx < 1 ? 1 : mx > 16 ? 16 : mx) - 1);
	UInt16 yBits = Bitlen((UInt32)H + 2 * (my < 1 ? 1 : my > 16 ? 16 : my) - 1);

	for (s = 0; s < 5; s++)
		f->cost[s][0] = 0;
	for (i = 1; i < n; i++) {
		for (s = 0; s < 5; s++)
			f->cost[s][i] = 0xFFFF;
		for (from = 1; from <= FIT_BACK + 1; from++) {
			if (from <= FIT_BACK && from <= i) {
				j = i - from;
				if (from > 1 && OffPoint(p, j, i, tol, true))
					continue;
			} else if (keep[i]) {
				j = last;
				from = FIT_BACK + 1;
			} else {
				break;
			}
			zx = (UInt16)Zig(p[i].x - p[j].x);
			zy = (UInt16)Zig(p[i].y - p[j].y);
			for (s = 0; s < 5; s++) {
				bits = f->cost[s][j];
				if (!s) {
					bits += xBits + yBits;
				} else {
					x = kWidths[s - 1];
					y = (UInt16)(1 << x);
					bits += 2 + (zx < y ? x : xBits) + (zy < y ? x : yBits);
				}
				if (bits <= f->cost[s][i]) {     /* a tie: the farther, so fewer points */
					f->cost[s][i] = bits;
					f->prev[s][i] = (UInt8)j;
				}
			}
		}
		if (keep[i])
			last = i;
	}
	for (s = 0; s < 5; s++) {
		for (count = 0, i = n - 1; i; i = f->prev[s][i])
			count++;
		bits = f->cost[s][n - 1] + (s ? 2 : 0) + (count < 5 ? 3 : count < 21 ? 6 : 11);   /* PutCompact's */
		if (bits < bestBits) {
			bestBits = bits;
			bestS = s;
		}
	}
	for (i = 1; i < n; i++)
		keep[i] = false;
	for (i = n - 1; i; i = f->prev[bestS][i])
		keep[i] = true;
}

UInt16 Mco4Simplify(Mco4Point *p, UInt16 n, UInt16 tol, const Mco4Doc *doc, Mco4Fit *work)
{
	UInt8 keep[MCO4_SIMPLIFY_MAX];
	UInt16 i, j, m, far;

	if (n > MCO4_SIMPLIFY_MAX)
		n = MCO4_SIMPLIFY_MAX;
	for (i = m = 0; i < n; i++)
		if (m == 0 || p[i].x != p[m - 1].x || p[i].y != p[m - 1].y)
			p[m++] = p[i];
	n = m;
	if (n <= 2)
		return n;
	for (i = 0; i < n; i++)
		keep[i] = i == 0 || i == n - 1;
	/* a stretch between kept points with one too far off its line is split there, then looked at again */
	for (i = 0; i < n - 1; ) {
		for (j = i + 1; !keep[j]; j++)
			;
		far = OffPoint(p, i, j, tol, false);
		if (far)
			keep[far] = true;
		else
			i = j;
	}
	if (work)
		Fit(p, n, tol, doc, work, keep);
	for (i = m = 0; i < n; i++)
		if (keep[i])
			p[m++] = p[i];
	return m;
}
