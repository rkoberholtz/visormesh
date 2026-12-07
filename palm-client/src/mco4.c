/*
 * MCOimg v4 decoder (mco4.h). The names of the Dart functions it follows are
 * given where they help; reading order and checks match them, so damaged
 * input fails here where it fails there, and the same way (invalid, or a
 * newer feature: MCO_IM4).
 */
#ifdef __palmos__
#include <PalmOS.h>
#endif
#ifndef __palmos__
#include <stdlib.h>
#endif
#include "mco4.h"
#include "mcotxt.h"

#ifndef __palmos__
#define MemPtrNew(n) malloc(n)
#define MemPtrFree(p) free(p)
#ifndef true
#define true 1
#define false 0
#endif
#endif

/* Host tests only: how often each command was read (16 + n for extended n). */
#ifdef MCO4_COVER
unsigned long gMco4Cover[32];
#define COVER(n) (gMco4Cover[n]++)
#else
#define COVER(n)
#endif

typedef struct {
	const UInt8 *b;
	UInt32 pos, limit;       /* bits */
} Rd4;

/* The last few figures, for the repeat commands (REPEAT_BACK reaches 8 back). */
typedef struct {
	UInt16 idx[8];
	UInt32 count;
} Hist;

/* Where a command's figures go: the document (checked as they're added) or a group. */
typedef struct {
	Hist   *hist;
	Boolean top;
	UInt32  children, limit; /* a group's: so far, and how many it declared */
} Adder;

typedef struct {
	Mco4Doc  *d;
	Rd4       r;
	UInt8     why;           /* the first failure, or 0 */
	UInt16    W, H, xBits, yBits, scalarBits, colorBits, psize;
	Int16     mx, my;        /* coordinate overscan */
	UInt16    nest;
} D4;

static void     Fail(D4 *s, UInt8 why) VM_SECT7;
static UInt32   Bits(D4 *s, UInt16 n) VM_SECT7;
static Boolean  Bit(D4 *s) VM_SECT7;
static UInt32   Compact(D4 *s) VM_SECT7;
static Int32    ZigZag(UInt32 v) VM_SECT7;
static UInt16   BitLength(UInt32 v) VM_SECT7;
static Int16    Margin(UInt16 size) VM_SECT7;
static Boolean  InRange(D4 *s, Int32 v, Boolean y) VM_SECT7;
static Int16    ReadCoord(D4 *s, Boolean y) VM_SECT7;
static Mco4Point ReadPoint(D4 *s) VM_SECT7;
static Int16    Colour(D4 *s) VM_SECT7;
static Int16    Optional(D4 *s) VM_SECT7;
static Int16    NewFigure(D4 *s, UInt8 kind, const Mco4Style *st, UInt16 points) VM_SECT7;
static Boolean  SameStyle(const Mco4Style *a, const Mco4Style *b) VM_SECT7;
static UInt16   Span(D4 *s, UInt16 i) VM_SECT7;
static Int16    Copy(D4 *s, UInt16 src, Int32 dx, Int32 dy, const Mco4Style *st) VM_SECT7;
static void     Validate(D4 *s, UInt16 i) VM_SECT7;
static void     Add(D4 *s, Adder *a, Int16 i) VM_SECT7;
static void     Push(Hist *h, UInt16 i) VM_SECT7;
static Int16    Figure(D4 *s, UInt8 op, const Mco4Style *st) VM_SECT7;
static Int16    Path(D4 *s, UInt8 op, const Mco4Style *st) VM_SECT7;
static Int16    Deltas(D4 *s, UInt8 kind, UInt16 count, const Mco4Style *st) VM_SECT7;
static void     Repeat(D4 *s, Adder *a, Boolean shortForm, const Mco4Style *st) VM_SECT7;
static void     Extended(D4 *s, Adder *a, Mco4Style *st, UInt8 *align, UInt16 *font, Boolean layers) VM_SECT7;
static Int16    Group(D4 *s, const Mco4Style *st, UInt8 align, UInt16 font) VM_SECT7;
static Int16    Text(D4 *s, const Mco4Style *st, UInt8 *align, UInt16 *font) VM_SECT7;
static Int16    Layer(D4 *s) VM_SECT7;
static Boolean  Utf8(const UInt8 *p, UInt16 n) VM_SECT7;
static UInt8    Tail(const UInt8 *p, UInt16 n) VM_SECT7;

static const UInt16 kDeltaWidths[4] = { 3, 4, 5, 6 };
static const UInt16 kProfileSize[16] = { 2, 4, 8, 16, 32, 64, 16, 32, 8, 8, 16, 32, 64, 128, 256, 512 };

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
#define OP_WAVE       11
#define OP_REPEAT     12
#define OP_ELLIPSE_AXIS 13
#define OP_REPEAT_SHORT 14
#define OP_EXTENDED   15

#define X_LINE_DELTA      0
#define X_LINE_AXIS_DELTA 1
#define X_AREA_DELTA      2
#define X_WAVE_DELTA      3
#define X_PATH_ORTHO      4
#define X_PATH_BOUNDS     5
#define X_PATH_BOUNDS_DELTA 6
#define X_LINE_AXIS       7
#define X_ELLIPSE_DEPTH   8
#define X_REPEAT_BACK     9
#define X_DOT_RUN         10
#define X_STYLE           11
#define X_COLOUR_RUN      12
#define X_GROUP           13
#define X_LAYER           14
#define X_ESCAPE          15

/* ---- reading ---- */

static void Fail(D4 *s, UInt8 why)
{
	if (!s->why)
		s->why = why;
	s->r.pos = s->r.limit;     /* nothing more reads */
}

static UInt32 Bits(D4 *s, UInt16 n)
{
	UInt32 v = 0;
	UInt16 i;

	if (s->why || s->r.pos + n > s->r.limit) {
		Fail(s, MCO_INVALID);
		return 0;
	}
	for (i = 0; i < n; i++, s->r.pos++)
		v |= (UInt32)((s->r.b[s->r.pos >> 3] >> (s->r.pos & 7)) & 1) << i;
	return v;
}

static Boolean Bit(D4 *s)
{
	return Bits(s, 1) != 0;
}

/* readCompactUint; a value past 32 bits saturates (it fails later anyway). */
static UInt32 Compact(D4 *s)
{
	UInt32 v = 0, byte;
	UInt16 i, shift = 0;

	if (!Bit(s))
		return Bits(s, 2);
	if (!Bit(s))
		return Bits(s, 4) + 4;
	if (!Bit(s))
		return Bits(s, 8) + 20;
	for (i = 0; i < 5; i++, shift += 7) {
		byte = Bits(s, 8);
		if (s->why)
			return 0;
		if (shift == 28 && (byte & 0x70))
			v = 0xFFFFFFFFUL;
		else if (v != 0xFFFFFFFFUL)
			v |= (byte & 0x7f) << shift;
		if (!(byte & 0x80)) {
			if (i > 0 && (byte & 0x7f) == 0)
				Fail(s, MCO_INVALID);
			else if (v <= 275)
				Fail(s, MCO_INVALID);       /* non-canonical */
			return v;
		}
	}
	Fail(s, MCO_INVALID);
	return 0;
}

static Int32 ZigZag(UInt32 v)
{
	return (v & 1) ? -(Int32)((v + 1) >> 1) : (Int32)(v >> 1);
}

static UInt16 BitLength(UInt32 v)
{
	UInt16 n = 0;

	while (v) {
		n++;
		v >>= 1;
	}
	return n;
}

static Int16 Margin(UInt16 size)
{
	Int16 m = (Int16)((size + 7) / 8);

	return m < 1 ? 1 : (m > 16 ? 16 : m);
}

static Boolean InRange(D4 *s, Int32 v, Boolean y)
{
	Int16 m = y ? s->my : s->mx;

	return v >= -m && v < (Int32)(y ? s->H : s->W) + m;
}

/* _readCoordinate */
static Int16 ReadCoord(D4 *s, Boolean y)
{
	Int16 m = y ? s->my : s->mx;
	UInt32 v = Bits(s, y ? s->yBits : s->xBits);

	if (v >= (UInt32)(y ? s->H : s->W) + 2 * m) {
		Fail(s, MCO_INVALID);
		return 0;
	}
	return (Int16)((Int32)v - m);
}

static Mco4Point ReadPoint(D4 *s)
{
	Mco4Point p;

	p.x = ReadCoord(s, false);
	p.y = ReadCoord(s, true);
	return p;
}

/* A colour reference in the profile. */
static Int16 Colour(D4 *s)
{
	UInt32 ref = Bits(s, s->colorBits);

	if (ref >= s->psize) {
		Fail(s, MCO_INVALID);
		return 0;
	}
	return (Int16)ref;
}

static Int16 Optional(D4 *s)
{
	return Bit(s) ? Colour(s) : MCO4_NONE;
}

/* ---- figures ---- */

/* A new record with room for its points; -1 (and TOO_BIG) if the document is full. */
static Int16 NewFigure(D4 *s, UInt8 kind, const Mco4Style *st, UInt16 points)
{
	Mco4Doc *d = s->d;
	Mco4Figure *f;

	if (s->why)
		return -1;
	if (d->nFigures >= MCO4_MAX_FIGURES || points > MCO4_MAX_POINTS - d->nPoints) {
		Fail(s, MCO_TOO_BIG);
		return -1;
	}
	f = &d->figures[d->nFigures];
	f->kind = kind;
	f->flag = 0;
	f->style = *st;
	f->first = d->nPoints;
	f->count = points;
	f->a = f->b = 0;
	f->text = f->textBits = 0;
	d->nPoints += points;
	return (Int16)d->nFigures++;
}

static Boolean SameStyle(const Mco4Style *a, const Mco4Style *b)
{
	return a->fill == b->fill && a->stroke == b->stroke && a->width == b->width;
}

/* Records a figure takes: 1, or a group and everything in it. */
static UInt16 Span(D4 *s, UInt16 i)
{
	return s->d->figures[i].kind == MCO4_GROUP ? 1 + s->d->figures[i].a : 1;
}

/*
 * figure.translated(dx, dy).withStyle(style): a copy at the end. A group
 * restyled with its own style keeps its children's; with another, every
 * figure in it takes the new one (MCOImageV4Group.withStyle).
 */
static Int16 Copy(D4 *s, UInt16 src, Int32 dx, Int32 dy, const Mco4Style *st)
{
	Mco4Doc *d = s->d;
	UInt16 n = Span(s, src), i, j, end, at;
	Int16 k;
	Mco4Figure *f;

	if (s->why)
		return -1;
	at = d->nFigures;
	for (i = 0; i < n; i++) {
		f = &d->figures[src + i];
		k = NewFigure(s, f->kind, &f->style, f->count);
		if (k < 0)
			return -1;
		d->figures[k].flag = d->figures[src + i].flag;
		d->figures[k].a = d->figures[src + i].a;
		d->figures[k].b = d->figures[src + i].b;
		d->figures[k].text = d->figures[src + i].text;
		d->figures[k].textBits = d->figures[src + i].textBits;
		for (j = 0; j < d->figures[k].count; j++) {
			Mco4Point p = d->points[d->figures[src + i].first + j];

			/* off the coordinate range is caught when the figure is checked */
			d->points[d->figures[k].first + j].x = (Int16)(p.x + dx);
			d->points[d->figures[k].first + j].y = (Int16)(p.y + dy);
		}
	}
	end = at + n;
	for (i = at; i < end; ) {
		f = &d->figures[i];
		if (f->kind == MCO4_GROUP && SameStyle(&f->style, st)) {
			i += 1 + f->a;
			continue;
		}
		if (f->kind != MCO4_LAYER)
			f->style = *st;
		i++;
	}
	return (Int16)at;
}

/* _validateFigure: a figure, and all of a group. */
static void Validate(D4 *s, UInt16 i)
{
	Mco4Doc *d = s->d;
	UInt16 end = i + Span(s, i), j;
	UInt16 big = s->W > s->H ? s->W : s->H;
	Mco4Figure *f;
	Mco4Point *p;

	for (; i < end && !s->why; i++) {
		f = &d->figures[i];
		p = &d->points[f->first];
		if (f->kind != MCO4_LAYER && (f->style.width < 1 || f->style.width > big)) {
			Fail(s, MCO_INVALID);
			return;
		}
		for (j = 0; j < f->count; j++)
			if (!InRange(s, p[j].x, false) || !InRange(s, p[j].y, true)) {
				Fail(s, MCO_INVALID);
				return;
			}
		switch (f->kind) {
		case MCO4_DOT:
			if (f->style.stroke == MCO4_NONE)
				Fail(s, MCO_INVALID);
			break;
		case MCO4_RECT:
		case MCO4_ELLIPSE:
			if ((p[0].x == p[1].x && p[0].y == p[1].y) || (p[0].x == p[2].x && p[0].y == p[2].y) ||
			    (p[1].x == p[2].x && p[1].y == p[2].y))
				Fail(s, MCO_INVALID);
			break;
		case MCO4_WAVE:
			if (f->a == 0 || f->a > (Int32)big || f->a < -(Int32)big)
				Fail(s, MCO_INVALID);
			break;
		case MCO4_TEXT:
			if (f->a > (Int32)s->W || f->b < 1 || f->b > (Int32)big)
				Fail(s, MCO_INVALID);
			break;
		}
	}
}

static void Push(Hist *h, UInt16 i)
{
	h->idx[h->count & 7] = i;
	h->count++;
}

/* addFigure, or a group's addNestedFigures. */
static void Add(D4 *s, Adder *a, Int16 i)
{
	if (i < 0 || s->why)
		return;
	if (a->top) {
		Validate(s, (UInt16)i);
	} else if (++a->children > a->limit) {
		Fail(s, MCO_INVALID);      /* more than the group said it holds */
		return;
	}
	if (s->d->figures[i].kind != MCO4_LAYER)
		Push(a->hist, (UInt16)i);
}

/* _readFigure: the plain opcodes. */
static Int16 Figure(D4 *s, UInt8 op, const Mco4Style *st)
{
	Mco4Doc *d = s->d;
	Mco4Point a, b, c;
	Boolean swapped, closed, negative;
	Int16 i;
	Int32 depth;

	switch (op) {
	case OP_DOT:
		a = ReadPoint(s);
		i = NewFigure(s, MCO4_DOT, st, 1);
		if (i >= 0)
			d->points[d->figures[i].first] = a;
		return i;
	case OP_LINE:
		a = ReadPoint(s);
		b = ReadPoint(s);
		i = NewFigure(s, MCO4_LINE, st, 2);
		if (i >= 0) {
			d->points[d->figures[i].first] = a;
			d->points[d->figures[i].first + 1] = b;
		}
		return i;
	case OP_RECT:
	case OP_ELLIPSE:
	case OP_RECT_AXIS:
	case OP_ELLIPSE_AXIS:
		swapped = (op == OP_RECT_AXIS || op == OP_ELLIPSE_AXIS) ? Bit(s) : false;
		a = ReadPoint(s);
		b = ReadPoint(s);
		if (op == OP_RECT || op == OP_ELLIPSE) {
			c = ReadPoint(s);
		} else {
			c.x = swapped ? b.x : a.x;
			c.y = swapped ? a.y : b.y;
		}
		i = NewFigure(s, (op == OP_RECT || op == OP_RECT_AXIS) ? MCO4_RECT : MCO4_ELLIPSE, st, 3);
		if (i >= 0) {
			d->points[d->figures[i].first] = a;
			d->points[d->figures[i].first + 1] = b;
			d->points[d->figures[i].first + 2] = c;
		}
		return i;
	case OP_PATH:
	case OP_PATH_DELTA:
		return Path(s, op, st);
	case OP_WAVE:
		closed = Bit(s);
		a = ReadPoint(s);
		b = ReadPoint(s);
		negative = Bit(s);
		depth = (Int32)Bits(s, s->scalarBits) + 1;
		i = NewFigure(s, MCO4_WAVE, st, 2);
		if (i >= 0) {
			d->figures[i].flag = closed;
			d->figures[i].a = (Int16)(negative ? -depth : depth);
			d->points[d->figures[i].first] = a;
			d->points[d->figures[i].first + 1] = b;
		}
		return i;
	}
	Fail(s, MCO_INVALID);
	return -1;
}

/* _readPath: absolute points, or deltas with a per-component escape to absolute. */
static Int16 Path(D4 *s, UInt8 op, const Mco4Style *st)
{
	Mco4Doc *d = s->d;
	Boolean closed = Bit(s);
	UInt16 shortBits = op == OP_PATH_DELTA ? kDeltaWidths[Bits(s, 2)] : 0;
	UInt32 count = Compact(s) + (closed ? 3 : 2), minBits, k;
	Mco4Point *p;
	Int32 v;
	Int16 i;

	if (s->why)
		return -1;
	minBits = shortBits ? 2 * (shortBits + 1) : s->xBits + s->yBits;
	if (count - 1 > (s->r.limit - s->r.pos) / (minBits ? minBits : 1)) {
		Fail(s, MCO_INVALID);
		return -1;
	}
	if (count > MCO4_MAX_POINTS) {
		Fail(s, MCO_TOO_BIG);
		return -1;
	}
	i = NewFigure(s, MCO4_PATH, st, (UInt16)count);
	if (i < 0)
		return -1;
	d->figures[i].flag = closed;
	p = &d->points[d->figures[i].first];
	p[0] = ReadPoint(s);
	for (k = 1; k < count && !s->why; k++) {
		if (!shortBits) {
			p[k] = ReadPoint(s);
			continue;
		}
		v = Bit(s) ? ReadCoord(s, false) : p[k - 1].x + ZigZag(Bits(s, shortBits));
		if (!InRange(s, v, false))
			Fail(s, MCO_INVALID);
		p[k].x = (Int16)v;
		v = Bit(s) ? ReadCoord(s, true) : p[k - 1].y + ZigZag(Bits(s, shortBits));
		if (!InRange(s, v, true))
			Fail(s, MCO_INVALID);
		p[k].y = (Int16)v;
	}
	return s->why ? -1 : i;
}

/* _readPointDeltaSequence: a first point, then short deltas, into a new figure. */
static Int16 Deltas(D4 *s, UInt8 kind, UInt16 count, const Mco4Style *st)
{
	Mco4Doc *d = s->d;
	UInt16 shortBits = kDeltaWidths[Bits(s, 2)], k;
	Mco4Point q[3];
	Int16 i;

	q[0] = ReadPoint(s);
	for (k = 1; k < count && !s->why; k++) {
		q[k].x = (Int16)(q[k - 1].x + ZigZag(Bits(s, shortBits)));
		q[k].y = (Int16)(q[k - 1].y + ZigZag(Bits(s, shortBits)));
		if (!s->why && (!InRange(s, q[k].x, false) || !InRange(s, q[k].y, true)))
			Fail(s, MCO_INVALID);
	}
	i = NewFigure(s, kind, st, count);
	if (i >= 0)
		for (k = 0; k < count; k++)
			d->points[d->figures[i].first + k] = q[k];
	return i;
}

/* REPEAT_LAST and REPEAT_SHORT: the last figure moved, in the current style. */
static void Repeat(D4 *s, Adder *a, Boolean shortForm, const Mco4Style *st)
{
	UInt16 bits;
	Int32 dx, dy;

	if (a->hist->count == 0) {
		Fail(s, MCO_INVALID);
		return;
	}
	if (shortForm) {
		bits = kDeltaWidths[Bits(s, 2)];
		dx = ZigZag(Bits(s, bits));
		dy = ZigZag(Bits(s, bits));
	} else {
		dx = ZigZag(Bits(s, s->xBits + 1));
		dy = ZigZag(Bits(s, s->yBits + 1));
	}
	if (s->why)
		return;
	Add(s, a, Copy(s, a->hist->idx[(a->hist->count - 1) & 7], dx, dy, st));
}

/* _readExtendedCommand */
static void Extended(D4 *s, Adder *a, Mco4Style *st, UInt8 *align, UInt16 *font, Boolean layers)
{
	Mco4Doc *d = s->d;
	UInt8 sub = (UInt8)Bits(s, 4), mask;
	Boolean vertical, flag, negative, shortForm, stroke, changes;
	UInt16 bits, k;
	UInt32 count, minBits;
	Int32 dx, dy, depth, L2, L, nx, ny, v0, v1, v2;
	Mco4Point p, q;
	Mco4Style run;
	Int16 i, prev;

	if (s->why)
		return;
	COVER(16 + sub);
	switch (sub) {
	case X_STYLE:
		mask = (UInt8)Bits(s, 3);
		if (!s->why && mask == 0) {
			Fail(s, MCO_INVALID);
			return;
		}
		if (mask & 1)
			st->fill = Optional(s);
		if (mask & 2)
			st->stroke = Optional(s);
		if (mask & 4)
			st->width = (UInt16)(Bits(s, s->scalarBits) + 1);
		return;
	case X_LINE_DELTA:
		Add(s, a, Deltas(s, MCO4_LINE, 2, st));
		return;
	case X_LINE_AXIS_DELTA:
		vertical = Bit(s);
		bits = kDeltaWidths[Bits(s, 2)];
		p = ReadPoint(s);
		dx = ZigZag(Bits(s, bits));
		q = p;
		if (vertical)
			v0 = p.y + dx;
		else
			v0 = p.x + dx;
		if (!s->why && !InRange(s, v0, vertical))
			Fail(s, MCO_INVALID);
		if (vertical)
			q.y = (Int16)v0;
		else
			q.x = (Int16)v0;
		i = NewFigure(s, MCO4_LINE, st, 2);
		if (i >= 0) {
			d->points[d->figures[i].first] = p;
			d->points[d->figures[i].first + 1] = q;
		}
		Add(s, a, i);
		return;
	case X_LINE_AXIS:
		vertical = Bit(s);
		if (vertical) {
			p.x = ReadCoord(s, false);
			p.y = ReadCoord(s, true);
			q.x = p.x;
			q.y = ReadCoord(s, true);
		} else {
			p.y = ReadCoord(s, true);
			p.x = ReadCoord(s, false);
			q.y = p.y;
			q.x = ReadCoord(s, false);
		}
		i = NewFigure(s, MCO4_LINE, st, 2);
		if (i >= 0) {
			d->points[d->figures[i].first] = p;
			d->points[d->figures[i].first + 1] = q;
		}
		Add(s, a, i);
		return;
	case X_AREA_DELTA:
		flag = Bit(s);
		Add(s, a, Deltas(s, flag ? MCO4_ELLIPSE : MCO4_RECT, 3, st));
		return;
	case X_WAVE_DELTA:
		flag = Bit(s);
		negative = Bit(s);
		depth = (Int32)Bits(s, s->scalarBits) + 1;
		i = Deltas(s, MCO4_WAVE, 2, st);
		if (i >= 0) {
			d->figures[i].flag = flag;
			d->figures[i].a = (Int16)(negative ? -depth : depth);
		}
		Add(s, a, i);
		return;
	case X_ELLIPSE_DEPTH:
		p = ReadPoint(s);
		q = ReadPoint(s);
		negative = Bit(s);
		depth = (Int32)Bits(s, s->scalarBits) + 1;
		if (s->why)
			return;
		if (negative)
			depth = -depth;
		/* _ellipseThirdFromDepth in integers: the chord's length must be whole,
		   and the point at depth along its normal must land on a cell */
		dx = q.x - p.x;
		dy = q.y - p.y;
		L2 = dx * dx + dy * dy;
		for (L = 0; L * L < L2; L++)
			;
		if (L2 == 0 || L * L != L2) {
			Fail(s, MCO_INVALID);
			return;
		}
		nx = (Int32)(p.x + q.x) * L - 2 * dy * depth;
		ny = (Int32)(p.y + q.y) * L + 2 * dx * depth;
		if (nx % (2 * L) || ny % (2 * L)) {
			Fail(s, MCO_INVALID);
			return;
		}
		i = NewFigure(s, MCO4_ELLIPSE, st, 3);
		if (i >= 0) {
			d->points[d->figures[i].first] = p;
			d->points[d->figures[i].first + 1] = q;
			d->points[d->figures[i].first + 2].x = (Int16)(nx / (2 * L));
			d->points[d->figures[i].first + 2].y = (Int16)(ny / (2 * L));
		}
		Add(s, a, i);
		return;
	case X_REPEAT_BACK:
		k = (UInt16)Bits(s, 3) + 1;
		if (s->why)
			return;
		if (k < 2 || k > a->hist->count) {
			Fail(s, MCO_INVALID);
			return;
		}
		if (Bit(s)) {
			bits = kDeltaWidths[Bits(s, 2)];
			dx = ZigZag(Bits(s, bits));
			dy = ZigZag(Bits(s, bits));
		} else {
			dx = ZigZag(Bits(s, s->xBits + 1));
			dy = ZigZag(Bits(s, s->yBits + 1));
		}
		if (s->why)
			return;
		Add(s, a, Copy(s, a->hist->idx[(a->hist->count - k) & 7], dx, dy, st));
		return;
	case X_COLOUR_RUN:
		if (a->hist->count == 0) {
			Fail(s, MCO_INVALID);
			return;
		}
		stroke = Bit(s);
		shortForm = Bit(s);
		if (shortForm) {
			bits = kDeltaWidths[Bits(s, 2)];
			dx = ZigZag(Bits(s, bits));
			dy = ZigZag(Bits(s, bits));
		} else {
			dx = ZigZag(Bits(s, s->xBits + 1));
			dy = ZigZag(Bits(s, s->yBits + 1));
		}
		count = Compact(s) + 2;
		changes = Bit(s);
		run = *st;
		prev = (Int16)a->hist->idx[(a->hist->count - 1) & 7];
		for (k = 0; k < count && !s->why; k++) {
			if (k > 0 && changes) {
				run = *st;
				if (stroke)
					run.stroke = Optional(s);
				else
					run.fill = Optional(s);
			}
			i = Copy(s, (UInt16)prev, dx, dy, &run);
			Add(s, a, i);
			prev = i;
		}
		*st = run;
		return;
	case X_DOT_RUN:
		flag = Bit(s);
		bits = flag ? kDeltaWidths[Bits(s, 2)] : 0;
		count = Compact(s) + 2;
		if (s->why)
			return;
		/* more points than the bits left can hold fails upstream too */
		minBits = flag ? 2 * bits : s->xBits + s->yBits;
		if (count - 1 > (s->r.limit - s->r.pos) / (minBits ? minBits : 1)) {
			Fail(s, MCO_INVALID);
			return;
		}
		p = ReadPoint(s);
		for (k = 0; k < count && !s->why; k++) {
			if (k > 0) {
				if (!flag) {
					p = ReadPoint(s);
				} else {
					v0 = p.x + ZigZag(Bits(s, bits));
					v1 = p.y + ZigZag(Bits(s, bits));
					if (!s->why && (!InRange(s, v0, false) || !InRange(s, v1, true)))
						Fail(s, MCO_INVALID);
					p.x = (Int16)v0;
					p.y = (Int16)v1;
				}
			}
			if (s->why)
				return;
			i = NewFigure(s, MCO4_DOT, st, 1);
			if (i >= 0)
				d->points[d->figures[i].first] = p;
			/* _readDotRun reads them all, then they're added */
			if (i >= 0 && a->top)
				d->figures[i].b = 1;      /* marks it unchecked until the run is read */
		}
		if (s->why)
			return;
		{
			UInt16 last = d->nFigures, first = (UInt16)(last - count);

			for (k = first; k < last; k++) {
				d->figures[k].b = 0;
				Add(s, a, (Int16)k);
			}
		}
		return;
	case X_PATH_ORTHO:
	case X_PATH_BOUNDS:
	case X_PATH_BOUNDS_DELTA:
		flag = Bit(s);                                  /* closed */
		bits = sub != X_PATH_BOUNDS ? kDeltaWidths[Bits(s, 2)] : 0;
		count = Compact(s) + (flag ? 3 : 2);
		if (s->why)
			return;
		minBits = sub == X_PATH_ORTHO ? 1 + bits : (sub == X_PATH_BOUNDS ? 2 : 2 * bits);
		if (count - 1 > (s->r.limit - s->r.pos) / minBits) {
			Fail(s, MCO_INVALID);               /* would run out of bits upstream */
			return;
		}
		if (count > MCO4_MAX_POINTS) {
			Fail(s, MCO_TOO_BIG);
			return;
		}
		i = NewFigure(s, MCO4_PATH, st, (UInt16)count);
		if (i < 0)
			return;
		d->figures[i].flag = flag;
		{
			Mco4Point *pts = &d->points[d->figures[i].first];
			UInt16 bw = 0, bh = 0, lx = 0, ly = 0;

			p = ReadPoint(s);
			if (sub != X_PATH_ORTHO) {
				bw = (UInt16)Bits(s, s->xBits) + 1;
				bh = (UInt16)Bits(s, s->yBits) + 1;
				if (!s->why && (!InRange(s, (Int32)p.x + bw - 1, false) ||
				                !InRange(s, (Int32)p.y + bh - 1, true))) {
					Fail(s, MCO_INVALID);
					return;
				}
				lx = BitLength(bw - 1);
				ly = BitLength(bh - 1);
				if (lx < 1)
					lx = 1;
				if (ly < 1)
					ly = 1;
			}
			for (k = 0; k < count && !s->why; k++) {
				if (sub == X_PATH_ORTHO) {
					if (k == 0) {
						pts[0] = p;
						continue;
					}
					vertical = Bit(s);
					dx = ZigZag(Bits(s, bits));
					v0 = vertical ? pts[k - 1].x : pts[k - 1].x + dx;
					v1 = vertical ? pts[k - 1].y + dx : pts[k - 1].y;
					if (!s->why && (!InRange(s, v0, false) || !InRange(s, v1, true)))
						Fail(s, MCO_INVALID);
				} else if (sub == X_PATH_BOUNDS || k == 0) {
					v0 = (Int32)Bits(s, lx);
					v1 = (Int32)Bits(s, ly);
					if (!s->why && (v0 >= bw || v1 >= bh))
						Fail(s, MCO_INVALID);
					v0 += p.x;
					v1 += p.y;
				} else {
					v0 = pts[k - 1].x + ZigZag(Bits(s, bits));
					v1 = pts[k - 1].y + ZigZag(Bits(s, bits));
					v2 = v0 - p.x;
					if (!s->why && (v2 < 0 || v2 >= bw || v1 - p.y < 0 || v1 - p.y >= bh))
						Fail(s, MCO_INVALID);
				}
				pts[k].x = (Int16)v0;
				pts[k].y = (Int16)v1;
			}
		}
		Add(s, a, s->why ? -1 : i);
		return;
	case X_ESCAPE:
		k = (UInt16)Bits(s, 4);
		if (s->why)
			return;
		if (k != 0) {
			Fail(s, MCO_IM4);                   /* a command newer than this port */
			return;
		}
		Add(s, a, Text(s, st, align, font));
		return;
	case X_LAYER:
		if (!layers) {
			Fail(s, MCO_INVALID);
			return;
		}
		Add(s, a, Layer(s));
		return;
	case X_GROUP:
		Add(s, a, Group(s, st, *align, *font));
		return;
	}
}

/* EXT GROUP: its own style, text state and history, which end with it. */
static Int16 Group(D4 *s, const Mco4Style *st, UInt8 align, UInt16 font)
{
	Mco4Doc *d = s->d;
	Mco4Style inner = *st;
	Hist hist;
	Adder a;
	UInt8 op;
	Int16 g;

	if (++s->nest > MCO4_MAX_NEST) {
		Fail(s, MCO_TOO_BIG);
		return -1;
	}
	hist.count = 0;
	a.hist = &hist;
	a.top = false;
	a.children = 0;
	a.limit = Compact(s) + 1;
	g = NewFigure(s, MCO4_GROUP, st, 0);
	while (!s->why && a.children < a.limit) {
		op = (UInt8)Bits(s, 4);
		if (s->why)
			break;
		COVER(op);
		switch (op) {
		case OP_END:
			Fail(s, MCO_INVALID);
			break;
		case OP_FILL:
			inner.fill = Optional(s);
			break;
		case OP_STROKE:
			inner.stroke = Optional(s);
			break;
		case OP_WIDTH:
			inner.width = (UInt16)(Bits(s, s->scalarBits) + 1);
			break;
		case OP_REPEAT:
		case OP_REPEAT_SHORT:
			Repeat(s, &a, op == OP_REPEAT_SHORT, &inner);
			break;
		case OP_EXTENDED:
			Extended(s, &a, &inner, &align, &font, false);
			break;
		default:
			Add(s, &a, Figure(s, op, &inner));
			break;
		}
	}
	s->nest--;
	if (s->why || g < 0)
		return -1;
	d->figures[g].a = (Int16)(d->nFigures - g - 1);
	d->figures[g].b = (Int16)a.limit;
	return g;
}

/* EXT ESCAPE TEXT: the area, the sticky alignment and size, and the MCOtxt stream (checked, kept where it lies). */
static Int16 Text(D4 *s, const Mco4Style *st, UInt8 *align, UInt16 *font)
{
	Mco4Doc *d = s->d;
	Mco4Point o = ReadPoint(s);
	UInt8 mask = (UInt8)Bits(s, 3);
	Int16 width = 0, i;
	UInt32 bits, at;
	UInt16 chars;
	UInt8 why;

	if (mask & 1)
		width = (Int16)(Bits(s, s->xBits) + 1);
	if (mask & 2) {
		*align = (UInt8)Bits(s, 2);
		if (!s->why && *align > 2) {
			Fail(s, MCO_INVALID);
			return -1;
		}
	}
	if (mask & 4)
		*font = (UInt16)(Bits(s, s->scalarBits) + 1);
	bits = Compact(s);
	if (s->why)
		return -1;
	if (bits > s->r.limit - s->r.pos) {
		Fail(s, MCO_INVALID);
		return -1;
	}
	at = s->r.pos;
	why = McoTxtDecode(s->r.b, at, bits, NULL, 0, &chars);
	if (why != MCO_OK) {
		Fail(s, why);
		return -1;
	}
	s->r.pos += bits;
	i = NewFigure(s, MCO4_TEXT, st, 1);
	if (i >= 0) {
		d->points[d->figures[i].first] = o;
		d->figures[i].flag = *align;
		d->figures[i].a = width;
		d->figures[i].b = (Int16)*font;
		d->figures[i].text = (UInt16)at;
		d->figures[i].textBits = (UInt16)bits;
	}
	return i;
}

/* EXT RASTER_LAYER: a v3 body without its nonce, in the document's profile. */
static Int16 Layer(D4 *s)
{
	Mco4Doc *d = s->d;
	Mco4Point o = ReadPoint(s);
	UInt8 high = (UInt8)Bits(s, 4), *bytes = d->work->bytes;   /* built where the v3 decoder reads */
	UInt32 n = Compact(s), k, total = 0;
	McoInfo info;
	Mco4Style none;
	Mco4Layer *l;
	UInt16 *tmp;
	UInt8 kind;
	Int16 i;

	if (s->why)
		return -1;
	if (n < 2 || n > (s->r.limit - s->r.pos) / 8) {
		Fail(s, MCO_INVALID);
		return -1;
	}
	if (n + 3 > sizeof(d->work->bytes)) {
		Fail(s, MCO_TOO_BIG);
		return -1;
	}
	bytes[0] = 0x13;                 /* as the v3 text form decodes: subtype, nonce, header */
	bytes[1] = 0;
	bytes[2] = (UInt8)((high << 4) | d->profile);
	for (k = 0; k < n; k++)
		bytes[3 + k] = (UInt8)Bits(s, 8);
	kind = McoProbeData(bytes, (UInt16)(n + 3), &info, d->work);
	if (kind != MCO_OK) {
		Fail(s, kind == MCO_TOO_BIG ? MCO_TOO_BIG : MCO_INVALID);
		return -1;
	}
	for (k = 0; k < d->nLayers; k++)
		total += (UInt32)d->layers[k].w * d->layers[k].h;
	if (d->nLayers >= MCO4_MAX_LAYERS || total + (UInt32)info.width * info.height > MCO4_MAX_LAYER_PX) {
		Fail(s, MCO_TOO_BIG);
		return -1;
	}
	l = &d->layers[d->nLayers];
	l->w = info.width;
	l->h = info.height;
	l->pixels = MemPtrNew((UInt32)info.width * info.height * sizeof(UInt16));
	tmp = MemPtrNew((UInt32)info.width * info.height * sizeof(UInt16));
	if (!l->pixels || !tmp) {
		if (tmp)
			MemPtrFree(tmp);
		if (l->pixels)
			MemPtrFree(l->pixels);
		l->pixels = NULL;
		Fail(s, MCO_TOO_BIG);
		return -1;
	}
	d->nLayers++;
	kind = McoDecodeData(bytes, (UInt16)(n + 3), &info, l->pixels, tmp, (UInt16)(info.width * info.height),
	                     d->work);
	MemPtrFree(tmp);
	if (kind != MCO_OK) {
		Fail(s, kind == MCO_TOO_BIG ? MCO_TOO_BIG : MCO_INVALID);
		return -1;
	}
	l->hasTransparent = info.hasTransparent;
	l->transparent = info.transparent;
	none.fill = none.stroke = MCO4_NONE;
	none.width = 1;
	i = NewFigure(s, MCO4_LAYER, &none, 1);
	if (i >= 0) {
		d->points[d->figures[i].first] = o;
		d->figures[i].a = (Int16)(d->nLayers - 1);
	}
	return i;
}

/* ---- the document ---- */

/* utf8.decode's strictness: no overlongs, surrogates or code points past U+10FFFF. */
static Boolean Utf8(const UInt8 *p, UInt16 n)
{
	UInt16 i = 0, k, more;
	UInt32 c, min;

	while (i < n) {
		c = p[i++];
		if (c < 0x80)
			continue;
		if ((c & 0xE0) == 0xC0) {
			more = 1;
			c &= 0x1F;
			min = 0x80;
		} else if ((c & 0xF0) == 0xE0) {
			more = 2;
			c &= 0x0F;
			min = 0x800;
		} else if ((c & 0xF8) == 0xF0) {
			more = 3;
			c &= 0x07;
			min = 0x10000;
		} else {
			return false;
		}
		for (k = 0; k < more; k++, i++) {
			if (i >= n || (p[i] & 0xC0) != 0x80)
				return false;
			c = (c << 6) | (p[i] & 0x3F);
		}
		if (c < min || c > 0x10FFFF || (c >= 0xD800 && c <= 0xDFFF))
			return false;
	}
	return true;
}

/* The transport tail after the document: flags, a target name, a reply timestamp. */
static UInt8 Tail(const UInt8 *p, UInt16 n)
{
	UInt16 i = 0, k;
	UInt32 len = 0;
	UInt8 flags, byte;

	if (n == 0)
		return MCO_OK;
	flags = p[i++];
	if (flags & ~0x03)
		return MCO_INVALID;
	if (flags & 1) {
		for (k = 0; ; k++) {
			if (k == 5 || i >= n)
				return MCO_INVALID;
			byte = p[i++];
			len |= (UInt32)(byte & 0x7f) << (7 * k);
			if (!(byte & 0x80)) {
				if (k > 0 && (byte & 0x7f) == 0)
					return MCO_INVALID;
				break;
			}
		}
		if (len == 0 || len > (UInt32)(n - i) || !Utf8(p + i, (UInt16)len))
			return MCO_INVALID;
		i += (UInt16)len;
	}
	if (flags & 2) {
		if (n - i < 4)
			return MCO_INVALID;
		i += 4;
	}
	return i == n ? MCO_OK : MCO_INVALID;
}

UInt8 Mco4Decode(const Char *text, UInt16 len, Mco4Doc *doc)
{
	D4 s;
	UInt16 i, n, mode, end;
	UInt8 op, align = 0;
	UInt16 font;
	Boolean ok, mixedLayer = false;
	Mco4Style st;
	Hist hist;
	Adder a;

	doc->nFigures = doc->nPoints = doc->nLayers = 0;
	for (i = 0; i < MCO4_MAX_LAYERS; i++)
		doc->layers[i].pixels = NULL;
	if (McoKind(text, len) != MCO_IM4)
		return MCO_NOT_IMAGE;
	/* decodeTextWithBody: the prefix after leading blanks, then every character is Base91 */
	for (i = 0; i < len && (text[i] == ' ' || text[i] == '\t' || text[i] == '\n' || text[i] == '\r'); i++)
		;
	i += 4;
	n = McoBase91(text + i, len - i, doc->bytes, sizeof(doc->bytes), &ok);
	if (!ok || n == 0)
		return MCO_INVALID;

	s.d = doc;
	s.why = 0;
	s.nest = 0;
	s.r.b = doc->bytes + 1;          /* after the nonce */
	s.r.pos = 0;
	s.r.limit = (UInt32)(n - 1) * 8;
	mode = (UInt16)Bits(&s, 2);
	if (!s.why && mode >= 2)
		return MCO_IM4;          /* raster-only, or reserved: a placeholder upstream too */
	doc->mode = (UInt8)mode;
	doc->profile = (UInt8)Bits(&s, 4);
	/* _readDimensions */
	switch (Bits(&s, 2)) {
	case 0:
		s.W = s.H = (UInt16)Bits(&s, 6) + 1;
		break;
	case 1:
		s.W = (UInt16)Bits(&s, 5) + 1;
		s.H = (UInt16)Bits(&s, 5) + 1;
		if (s.W == s.H)
			Fail(&s, MCO_INVALID);
		break;
	case 2:
		s.W = (UInt16)Bits(&s, 6) + 1;
		s.H = (UInt16)Bits(&s, 6) + 1;
		if (s.W == s.H || (s.W <= 32 && s.H <= 32))
			Fail(&s, MCO_INVALID);
		break;
	default:
		if (!Bit(&s)) {
			s.W = s.H = (UInt16)Bits(&s, 8) + 1;
			if (s.W <= 64)
				Fail(&s, MCO_INVALID);
		} else {
			s.W = (UInt16)Bits(&s, 8) + 1;
			s.H = (UInt16)Bits(&s, 8) + 1;
			if (s.W == s.H || (s.W <= 64 && s.H <= 64))
				Fail(&s, MCO_INVALID);
		}
		break;
	}
	if (s.why)
		return s.why;
	doc->width = s.W;
	doc->height = s.H;
	s.mx = Margin(s.W);
	s.my = Margin(s.H);
	s.xBits = BitLength((UInt32)s.W + 2 * s.mx - 1);
	s.yBits = BitLength((UInt32)s.H + 2 * s.my - 1);
	s.scalarBits = BitLength((UInt32)(s.W > s.H ? s.W : s.H) - 1);
	if (s.scalarBits < 1)
		s.scalarBits = 1;
	s.psize = kProfileSize[doc->profile];
	s.colorBits = BitLength(s.psize - 1);
	doc->background = Bit(&s) ? Optional(&s) : (Int16)McoWhite(doc->profile);
	st.fill = MCO4_NONE;
	st.stroke = (Int16)McoBlack(doc->profile);
	st.width = 1;
	font = (UInt16)((s.W * 12) / 100);
	if (font < 1)
		font = 1;
	hist.count = 0;
	a.hist = &hist;
	a.top = true;
	a.children = a.limit = 0;

	while (!s.why) {
		op = (UInt8)Bits(&s, 4);
		if (s.why || op == OP_END)
			break;
		COVER(op);
		switch (op) {
		case OP_FILL:
			st.fill = Optional(&s);
			break;
		case OP_STROKE:
			st.stroke = Optional(&s);
			break;
		case OP_WIDTH:
			st.width = (UInt16)(Bits(&s, s.scalarBits) + 1);
			break;
		case OP_REPEAT:
		case OP_REPEAT_SHORT:
			Repeat(&s, &a, op == OP_REPEAT_SHORT, &st);
			break;
		case OP_EXTENDED:
			Extended(&s, &a, &st, &align, &font, mode == 1);
			break;
		default:
			Add(&s, &a, Figure(&s, op, &st));
			break;
		}
	}
	if (s.why)
		return s.why;
	for (i = 0; i < doc->nFigures; i++)
		if (doc->figures[i].kind == MCO4_LAYER)
			mixedLayer = true;
	if (mode == 1 && !mixedLayer)
		return MCO_INVALID;
	/* finishByte: zero padding to the byte, then the transport tail */
	if (s.r.pos & 7) {
		if (Bits(&s, (UInt16)(8 - (s.r.pos & 7))) != 0 || s.why)
			return MCO_INVALID;
	}
	end = (UInt16)(1 + s.r.pos / 8);
	return Tail(doc->bytes + end, n - end);
}

void Mco4Free(Mco4Doc *doc)
{
	UInt16 i;

	for (i = 0; i < MCO4_MAX_LAYERS; i++) {
		if (doc->layers[i].pixels)
			MemPtrFree(doc->layers[i].pixels);
		doc->layers[i].pixels = NULL;
	}
	doc->nLayers = 0;
}
