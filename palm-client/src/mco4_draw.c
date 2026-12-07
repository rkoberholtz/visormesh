/*
 * MCOimg v4 drawing (mco4.h): upstream's MCOImageV4Painter without
 * anti-aliasing, in integers (the 68k has no FPU).
 *
 * Geometry follows lib/widgets/mco_image_v4_view.dart: a cell's point is its
 * centre; dots are filled circles of the stroke width; strokes have square
 * caps (and here square-capped segments stand in for mitred joins, exact at
 * right angles); fills use the non-zero rule; an ellipse thinner than half a
 * cell is drawn as its chord; a wave is a quadratic curve whose control point
 * is twice its depth off the chord. Pixels are lit when their centre is
 * inside, and strokes thinner than 1.5 pixels are drawn one pixel wide so a
 * scaled-down picture keeps its lines.
 *
 * Positions are in sixteenths of a pixel, clamped to +-1024 pixels, which no
 * figure in range reaches, so products fit in 32 bits.
 */
#ifdef __palmos__
#include <PalmOS.h>
#endif
#ifndef __palmos__
#include <stdlib.h>
#define MemPtrNew(n) malloc(n)
#define MemPtrFree(p) free(p)
#ifndef true
#define true 1
#define false 0
#endif
#endif
#include "mco4.h"

#define SUB   16              /* subpixels a pixel */
#define LIMIT (1024 * SUB)
#define ARC   64              /* segments of an ellipse or a dot */
#define CURVE 24              /* segments of a wave */

typedef struct {
	const Mco4Doc *d;
	UInt8  *grey;
	Int16   w, h;
	Int32   sx, sy;           /* pixels a cell, times 256 */
	Int16  *px, *py;          /* polygon scratch */
	Int16  *cx;               /* crossings: x */
	Int8   *cd;               /* crossings: direction */
	UInt16  max;              /* points either holds */
} Pen;

static Int32   Clamp(Int32 v) VM_SECT7;
static Int16   X(const Pen *p, Int32 cell) VM_SECT7;
static Int16   Y(const Pen *p, Int32 cell) VM_SECT7;
static Int32   Len(const Pen *p, Int32 cells) VM_SECT7;
static UInt32  Isqrt(UInt32 v) VM_SECT7;
static Int16   Sin(UInt16 step) VM_SECT7;
static void    Plot(Pen *p, Int16 x, Int16 y, UInt8 g) VM_SECT7;
static void    Fill(Pen *p, UInt16 n, UInt8 g) VM_SECT7;
static void    Thin(Pen *p, Int16 x0, Int16 y0, Int16 x1, Int16 y1, UInt8 g) VM_SECT7;
static void    Segment(Pen *p, Int16 x0, Int16 y0, Int16 x1, Int16 y1, Int32 hw, UInt8 g) VM_SECT7;
static void    Stroke(Pen *p, UInt16 n, Boolean closed, Int32 hw, UInt8 g) VM_SECT7;
static void    Shape(Pen *p, UInt16 n, const Mco4Style *st, Boolean closed) VM_SECT7;
static void    Circle(Pen *p, Int16 x, Int16 y, Int32 r, UInt8 g) VM_SECT7;
static UInt16  Draw(Pen *p, UInt16 i) VM_SECT7;
static void    DrawLayer(Pen *p, const Mco4Figure *f) VM_SECT7;
static void    DrawText(Pen *p, const Mco4Figure *f) VM_SECT7;

/* sin over a quarter turn in 16 steps, x 16384 */
static const Int16 kSin[17] = {
	0, 1606, 3196, 4756, 6270, 7723, 9102, 10394, 11585, 12665, 13623, 14449, 15137, 15679, 16069,
	16305, 16384
};

static Int32 Clamp(Int32 v)
{
	return v < -LIMIT ? -LIMIT : (v > LIMIT ? LIMIT : v);
}

/* A cell's centre, in subpixels. */
static Int16 X(const Pen *p, Int32 cell)
{
	return (Int16)Clamp(((2 * cell + 1) * p->sx) / (2 * 256 / SUB));
}

static Int16 Y(const Pen *p, Int32 cell)
{
	return (Int16)Clamp(((2 * cell + 1) * p->sy) / (2 * 256 / SUB));
}

/* A length in cells, in subpixels (the larger scale, so nothing shrinks). */
static Int32 Len(const Pen *p, Int32 cells)
{
	Int32 s = p->sx > p->sy ? p->sx : p->sy;

	return Clamp(cells * s / (256 / SUB));
}

static UInt32 Isqrt(UInt32 v)
{
	UInt32 r = 0, bit = 1UL << 30;

	while (bit > v)
		bit >>= 2;
	while (bit) {
		if (v >= r + bit) {
			v -= r + bit;
			r = (r >> 1) + bit;
		} else {
			r >>= 1;
		}
		bit >>= 2;
	}
	return r;
}

/* sin of step / ARC of a turn, x 16384 */
static Int16 Sin(UInt16 step)
{
	step %= ARC;
	if (step <= 16)
		return kSin[step];
	if (step <= 32)
		return kSin[32 - step];
	if (step <= 48)
		return (Int16)-kSin[step - 32];
	return (Int16)-kSin[64 - step];
}

static void Plot(Pen *p, Int16 x, Int16 y, UInt8 g)
{
	if (x >= 0 && y >= 0 && x < p->w && y < p->h)
		p->grey[(UInt32)y * p->w + x] = g;
}

/* The polygon in px/py, closed, by the non-zero rule: pixels whose centre is inside. */
static void Fill(Pen *p, UInt16 n, UInt8 g)
{
	Int16 top = 0x7fff, bottom = -0x7fff, row, x0, x1, t;
	Int32 yc, ya, yb, xa;
	UInt16 i, j, k, m;
	Int8 dir, wind;

	if (n < 3)
		return;
	for (i = 0; i < n; i++) {
		if (p->py[i] < top)
			top = p->py[i];
		if (p->py[i] > bottom)
			bottom = p->py[i];
	}
	top = (Int16)((top + SUB / 2 - 1) / SUB - 1);
	bottom = (Int16)(bottom / SUB + 1);
	if (top < 0)
		top = 0;
	if (bottom > p->h - 1)
		bottom = p->h - 1;
	for (row = top; row <= bottom; row++) {
		yc = (Int32)row * SUB + SUB / 2;
		m = 0;
		for (i = 0; i < n; i++) {
			j = i + 1 == n ? 0 : i + 1;
			ya = p->py[i];
			yb = p->py[j];
			if (ya == yb)
				continue;
			if (ya < yb) {
				if (yc < ya || yc >= yb)
					continue;
				dir = 1;
			} else {
				if (yc < yb || yc >= ya)
					continue;
				dir = -1;
			}
			xa = p->px[i] + (yc - ya) * (p->px[j] - p->px[i]) / (yb - ya);
			/* insertion sort by x */
			for (k = m; k > 0 && p->cx[k - 1] > xa; k--) {
				p->cx[k] = p->cx[k - 1];
				p->cd[k] = p->cd[k - 1];
			}
			p->cx[k] = (Int16)xa;
			p->cd[k] = dir;
			m++;
		}
		wind = 0;
		for (k = 0; k < m; k++) {
			wind += p->cd[k];
			if (wind == 0 || k + 1 >= m)
				continue;
			/* pixels whose centre is in [cx[k], cx[k+1]) */
			x0 = (Int16)((p->cx[k] - SUB / 2 + SUB - 1 + LIMIT) / SUB - LIMIT / SUB);
			x1 = (Int16)((p->cx[k + 1] - SUB / 2 + SUB - 1 + LIMIT) / SUB - LIMIT / SUB);
			if (x0 < 0)
				x0 = 0;
			if (x1 > p->w)
				x1 = p->w;
			for (t = x0; t < x1; t++)
				p->grey[(UInt32)row * p->w + t] = g;
		}
	}
}

/* A one-pixel line (Bresenham) between subpixel points. */
static void Thin(Pen *p, Int16 x0, Int16 y0, Int16 x1, Int16 y1, UInt8 g)
{
	Int16 ax = (Int16)((x0 + LIMIT) / SUB - LIMIT / SUB), ay = (Int16)((y0 + LIMIT) / SUB - LIMIT / SUB);
	Int16 bx = (Int16)((x1 + LIMIT) / SUB - LIMIT / SUB), by = (Int16)((y1 + LIMIT) / SUB - LIMIT / SUB);
	Int16 dx = bx > ax ? bx - ax : ax - bx, dy = by > ay ? ay - by : by - ay;
	Int16 sx = ax < bx ? 1 : -1, sy = ay < by ? 1 : -1, e = dx + dy, e2;
	UInt16 guard = 0;

	for (;;) {
		Plot(p, ax, ay, g);
		if ((ax == bx && ay == by) || ++guard > 4100)
			break;
		e2 = 2 * e;
		if (e2 >= dy) {
			e += dy;
			ax += sx;
		}
		if (e2 <= dx) {
			e += dx;
			ay += sy;
		}
	}
}

/* A square-capped segment hw (subpixels) either side of its line. */
static void Segment(Pen *p, Int16 x0, Int16 y0, Int16 x1, Int16 y1, Int32 hw, UInt8 g)
{
	Int32 dx = x1 - x0, dy = y1 - y0, len, ex, ey;

	if (hw < SUB * 3 / 4) {
		Thin(p, x0, y0, x1, y1, g);
		return;
	}
	len = (Int32)Isqrt((UInt32)(dx * dx) + (UInt32)(dy * dy));
	if (len == 0)
		return;
	ex = dx * hw / len;
	ey = dy * hw / len;
	p->px[0] = (Int16)Clamp(x0 - ex - ey);
	p->py[0] = (Int16)Clamp(y0 - ey + ex);
	p->px[1] = (Int16)Clamp(x1 + ex - ey);
	p->py[1] = (Int16)Clamp(y1 + ey + ex);
	p->px[2] = (Int16)Clamp(x1 + ex + ey);
	p->py[2] = (Int16)Clamp(y1 + ey - ex);
	p->px[3] = (Int16)Clamp(x0 - ex + ey);
	p->py[3] = (Int16)Clamp(y0 - ey - ex);
	Fill(p, 4, g);
}

/*
 * The polyline in px/py (n points, at index 4 onward: Segment uses 0..3),
 * stroked segment by segment.
 */
static void Stroke(Pen *p, UInt16 n, Boolean closed, Int32 hw, UInt8 g)
{
	UInt16 i, last = closed ? n : n - 1;
	Int16 x0, y0, x1, y1;

	for (i = 0; i < last; i++) {
		x0 = p->px[4 + i];
		y0 = p->py[4 + i];
		x1 = p->px[4 + (i + 1 == n ? 0 : i + 1)];
		y1 = p->py[4 + (i + 1 == n ? 0 : i + 1)];
		Segment(p, x0, y0, x1, y1, hw, g);
	}
}

/* _drawPath: the outline in px/py from index 4, filled (closed) and stroked. */
static void Shape(Pen *p, UInt16 n, const Mco4Style *st, Boolean closed)
{
	UInt16 i;

	if (st->fill != MCO4_NONE && n >= 3) {
		/* Fill wants the points from 0: move them down and back */
		for (i = 0; i < n; i++) {
			p->px[i] = p->px[4 + i];
			p->py[i] = p->py[4 + i];
		}
		Fill(p, n, McoGrey(p->d->profile, (UInt16)st->fill));
		for (i = n; i-- > 0; ) {
			p->px[4 + i] = p->px[i];
			p->py[4 + i] = p->py[i];
		}
	}
	if (st->stroke != MCO4_NONE)
		Stroke(p, n, closed, Len(p, st->width) / 2, McoGrey(p->d->profile, (UInt16)st->stroke));
}

static void Circle(Pen *p, Int16 x, Int16 y, Int32 r, UInt8 g)
{
	UInt16 i;

	if (r < SUB * 3 / 4) {
		Plot(p, (Int16)((x + LIMIT) / SUB - LIMIT / SUB), (Int16)((y + LIMIT) / SUB - LIMIT / SUB), g);
		return;
	}
	for (i = 0; i < ARC; i++) {
		p->px[i] = (Int16)Clamp(x + r * Sin(i + ARC / 4) / 16384);
		p->py[i] = (Int16)Clamp(y + r * Sin(i) / 16384);
	}
	Fill(p, ARC, g);
}

static void DrawLayer(Pen *p, const Mco4Figure *f)
{
	const Mco4Layer *l = &p->d->layers[f->a];
	const Mco4Point *o = &p->d->points[f->first];
	Int16 x, y;
	Int32 cx, cy;
	UInt16 ref;

	for (y = 0; y < p->h; y++) {
		cy = (((Int32)y * 2 + 1) * 128) / p->sy - o->y;     /* the cell this pixel's centre is in */
		if (cy < 0 || cy >= l->h)
			continue;
		for (x = 0; x < p->w; x++) {
			cx = (((Int32)x * 2 + 1) * 128) / p->sx - o->x;
			if (cx < 0 || cx >= l->w)
				continue;
			ref = l->pixels[(UInt32)cy * l->w + cx];
			if (l->hasTransparent && ref == l->transparent)
				continue;
			p->grey[(UInt32)y * p->w + x] = McoGrey(p->d->profile, ref);
		}
	}
}

/*
 * Text this port doesn't read: its box (fill) and, in the stroke colour, a
 * bar where the line would be, placed by the alignment.
 */
static void DrawText(Pen *p, const Mco4Figure *f)
{
	const Mco4Point *o = &p->d->points[f->first];
	Int32 W = p->d->width, area = f->a ? f->a : W - o->x, box, x0, y0, x1, bar, lineH;

	if (area > W)
		area = W;
	if (area < 1)
		area = 1;
	lineH = (f->b * 1209L + 999) / 1000;                 /* MCOImageV4TextRendering.lineBoxFor */
	x0 = X(p, o->x) - Len(p, 1) / 2;
	y0 = Y(p, o->y) - Len(p, 1) / 2;
	box = Len(p, area);
	if (f->style.fill != MCO4_NONE) {
		p->px[0] = (Int16)x0;
		p->py[0] = (Int16)y0;
		p->px[1] = (Int16)Clamp(x0 + box);
		p->py[1] = (Int16)y0;
		p->px[2] = (Int16)Clamp(x0 + box);
		p->py[2] = (Int16)Clamp(y0 + Len(p, lineH));
		p->px[3] = (Int16)x0;
		p->py[3] = (Int16)Clamp(y0 + Len(p, lineH));
		Fill(p, 4, McoGrey(p->d->profile, (UInt16)f->style.fill));
	}
	if (f->style.stroke == MCO4_NONE)
		return;
	bar = box * 3 / 4;
	x1 = f->flag == 1 ? x0 + (box - bar) / 2 : (f->flag == 2 ? x0 + box - bar : x0);
	y0 += Len(p, lineH) / 2;
	Segment(p, (Int16)Clamp(x1), (Int16)y0, (Int16)Clamp(x1 + bar), (Int16)y0, Len(p, f->b) / 6,
	        McoGrey(p->d->profile, (UInt16)f->style.stroke));
}

/* A figure; returns the record after it (and a group's children). */
static UInt16 Draw(Pen *p, UInt16 i)
{
	const Mco4Doc *d = p->d;
	const Mco4Figure *f = &d->figures[i];
	const Mco4Point *q = &d->points[f->first];
	const Mco4Style *st = &f->style;
	UInt16 k, end;
	Int32 ax, ay, bx, by, dx, dy, len, cross, minor, ux, uy, mx, my, cx, cy, depth;

	switch (f->kind) {
	case MCO4_DOT:
		if (st->stroke != MCO4_NONE)
			Circle(p, X(p, q[0].x), Y(p, q[0].y), Len(p, st->width) / 2, McoGrey(d->profile, (UInt16)st->stroke));
		break;
	case MCO4_LINE:
		if (st->stroke != MCO4_NONE)
			Segment(p, X(p, q[0].x), Y(p, q[0].y), X(p, q[1].x), Y(p, q[1].y), Len(p, st->width) / 2,
			        McoGrey(d->profile, (UInt16)st->stroke));
		break;
	case MCO4_RECT:
		/* a = first, b = third, c = second, d = a + c - b */
		p->px[4] = X(p, q[0].x);
		p->py[4] = Y(p, q[0].y);
		p->px[5] = X(p, q[2].x);
		p->py[5] = Y(p, q[2].y);
		p->px[6] = X(p, q[1].x);
		p->py[6] = Y(p, q[1].y);
		p->px[7] = X(p, (Int32)q[0].x + q[1].x - q[2].x);
		p->py[7] = Y(p, (Int32)q[0].y + q[1].y - q[2].y);
		Shape(p, 4, st, true);
		break;
	case MCO4_ELLIPSE:
		/* _ellipseMetrics, in cells first: thinner than half a cell is the chord */
		dx = q[1].x - q[0].x;
		dy = q[1].y - q[0].y;
		cross = (2L * q[2].x - q[0].x - q[1].x) * -dy + (2L * q[2].y - q[0].y - q[1].y) * dx;
		if (cross < 0)
			cross = -cross;
		if (dx == 0 && dy == 0)
			break;
		if (cross < 1024 && cross * cross < dx * dx + dy * dy) {   /* (a chord is under 400 cells) */
			p->px[4] = X(p, q[0].x);
			p->py[4] = Y(p, q[0].y);
			p->px[5] = X(p, q[1].x);
			p->py[5] = Y(p, q[1].y);
			Shape(p, 2, st, false);
			break;
		}
		ax = X(p, q[0].x);
		ay = Y(p, q[0].y);
		bx = X(p, q[1].x);
		by = Y(p, q[1].y);
		dx = bx - ax;
		dy = by - ay;
		len = (Int32)Isqrt((UInt32)(dx * dx) + (UInt32)(dy * dy));
		if (len == 0)
			break;
		cx = (ax + bx) / 2;
		cy = (ay + by) / 2;
		/* the semi-minor axis, then its vector along the normal */
		minor = ((X(p, q[2].x) - cx) * -dy + (Y(p, q[2].y) - cy) * dx) / len;
		if (minor < 0)
			minor = -minor;
		ux = -dy * minor / len;
		uy = dx * minor / len;
		for (k = 0; k < ARC; k++) {
			p->px[4 + k] = (Int16)Clamp(cx + dx * Sin(k + ARC / 4) / 32768 + ux * Sin(k) / 16384);
			p->py[4 + k] = (Int16)Clamp(cy + dy * Sin(k + ARC / 4) / 32768 + uy * Sin(k) / 16384);
		}
		Shape(p, ARC, st, true);
		break;
	case MCO4_PATH:
		end = f->count < p->max - 4 ? f->count : p->max - 4;
		for (k = 0; k < end; k++) {
			p->px[4 + k] = X(p, q[k].x);
			p->py[4 + k] = Y(p, q[k].y);
		}
		Shape(p, end, st, f->flag);
		break;
	case MCO4_WAVE:
		ax = X(p, q[0].x);
		ay = Y(p, q[0].y);
		bx = X(p, q[1].x);
		by = Y(p, q[1].y);
		dx = bx - ax;
		dy = by - ay;
		len = (Int32)Isqrt((UInt32)(dx * dx) + (UInt32)(dy * dy));
		if (len == 0)
			break;
		depth = 2 * Len(p, f->a < 0 ? -f->a : f->a);
		if (f->a < 0)
			depth = -depth;
		mx = (ax + bx) / 2 + -dy * depth / len;     /* the control point */
		my = (ay + by) / 2 + dx * depth / len;
		mx = Clamp(mx);
		my = Clamp(my);
		for (k = 0; k <= CURVE; k++) {
			Int32 a = (Int32)(CURVE - k) * (CURVE - k), b = 2L * k * (CURVE - k), c = (Int32)k * k;

			p->px[4 + k] = (Int16)((a * ax + b * mx + c * bx) / (CURVE * CURVE));
			p->py[4 + k] = (Int16)((a * ay + b * my + c * by) / (CURVE * CURVE));
		}
		Shape(p, CURVE + 1, st, f->flag);
		break;
	case MCO4_TEXT:
		DrawText(p, f);
		break;
	case MCO4_LAYER:
		DrawLayer(p, f);
		break;
	case MCO4_GROUP:
		end = i + 1 + f->a;
		for (k = i + 1; k < end; )
			k = Draw(p, k);
		return end;
	}
	return i + 1;
}

Boolean Mco4Render(const Mco4Doc *doc, UInt8 *grey, UInt16 w, UInt16 h)
{
	Pen p;
	UInt32 n = (UInt32)w * h, i;
	UInt16 k;
	UInt8 bg = doc->background == MCO4_NONE ? MCO_CLEAR : McoGrey(doc->profile, (UInt16)doc->background);

	p.d = doc;
	p.grey = grey;
	p.w = (Int16)w;
	p.h = (Int16)h;
	p.sx = (Int32)w * 256 / doc->width;
	p.sy = (Int32)h * 256 / doc->height;
	if (p.sx < 1)
		p.sx = 1;
	if (p.sy < 1)
		p.sy = 1;
	p.max = MCO4_MAX_POINTS + 8;
	if (p.max < ARC + 8)
		p.max = ARC + 8;
	p.px = MemPtrNew(p.max * sizeof(Int16));
	p.py = MemPtrNew(p.max * sizeof(Int16));
	p.cx = MemPtrNew(p.max * sizeof(Int16));
	p.cd = MemPtrNew(p.max);
	for (i = 0; i < n; i++)
		grey[i] = bg;
	if (p.px && p.py && p.cx && p.cd)
		for (k = 0; k < doc->nFigures; )
			k = Draw(&p, k);
	if (p.px)
		MemPtrFree(p.px);
	if (p.py)
		MemPtrFree(p.py);
	if (p.cx)
		MemPtrFree(p.cx);
	if (p.cd)
		MemPtrFree(p.cd);
	return p.px && p.py && p.cx && p.cd;
}
