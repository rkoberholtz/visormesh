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
#include "mcotxt.h"
#include "ui/text.h"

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
	const UInt8 *const *fonts; /* Mco4Render's */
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
static Int16   FontWord(const UInt8 *f, UInt32 at) VM_SECT7;
static void    Glyph(const UInt8 *f, UInt8 c, UInt16 *x0, UInt16 *x1, Int16 *offset, UInt16 *advance) VM_SECT7;
static Int16   CharsWidth(const UInt8 *f, const Char *s, UInt16 n) VM_SECT7;
static void    DrawChars(Pen *p, const UInt8 *f, UInt16 k, const Char *s, UInt16 n, Int16 x, Int16 y, UInt8 g) VM_SECT7;
static Char    PalmChar(UInt32 cp) VM_SECT7;
static UInt16  TextLine(const UInt8 *f, UInt16 k, const Char *s, UInt16 n, Int32 maxW, UInt16 *next) VM_SECT7;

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

/* An NFNT font's big-endian Int16 field or table entry. */
static Int16 FontWord(const UInt8 *f, UInt32 at)
{
	return (Int16)(((UInt16)f[at] << 8) | f[at + 1]);
}

/* Font f's glyph for c: its strike columns and its advance. */
static void Glyph(const UInt8 *f, UInt8 c, UInt16 *x0, UInt16 *x1, Int16 *offset, UInt16 *advance)
{
	Int16 first = FontWord(f, 2), last = FontWord(f, 4), height = FontWord(f, 14), rowWords = FontWord(f, 24);
	UInt32 locs = 26 + (UInt32)rowWords * 2 * height, ow = 16 + (UInt32)FontWord(f, 16) * 2;
	UInt16 i = (UInt16)(last - first + 1), e;                     /* the missing glyph */

	if (c >= first && c <= last && (UInt16)FontWord(f, ow + 2 * (c - first)) != 0xFFFF)
		i = (UInt16)(c - first);
	*x0 = (UInt16)FontWord(f, locs + 2 * i);
	*x1 = (UInt16)FontWord(f, locs + 2 * i + 2);
	e = (UInt16)FontWord(f, ow + 2 * i);
	*offset = (Int8)(e >> 8);
	*advance = e & 0xFF;
}

static Int16 CharsWidth(const UInt8 *f, const Char *s, UInt16 n)
{
	UInt16 x0, x1, adv;
	Int16 off, w = 0;

	while (n--) {
		Glyph(f, (UInt8)*s++, &x0, &x1, &off, &adv);
		w += (Int16)adv;
	}
	return w;
}

/* Font f's characters magnified k times, top left at (x, y) pixels. */
static void DrawChars(Pen *p, const UInt8 *f, UInt16 k, const Char *s, UInt16 n, Int16 x, Int16 y, UInt8 g)
{
	Int16 height = FontWord(f, 14), rowWords = FontWord(f, 24), off, row, gx, dx, dy;
	UInt16 x0, x1, adv, col;
	const UInt8 *bits = f + 26;

	while (n--) {
		Glyph(f, (UInt8)*s++, &x0, &x1, &off, &adv);
		for (row = 0; row < height; row++)
			for (col = x0; col < x1; col++) {
				if (!(bits[(UInt32)row * rowWords * 2 + (col >> 3)] & (0x80 >> (col & 7))))
					continue;
				gx = (Int16)(x + (off + (Int16)(col - x0)) * (Int16)k);
				for (dy = 0; dy < (Int16)k; dy++)
					for (dx = 0; dx < (Int16)k; dx++)
						Plot(p, gx + dx, (Int16)(y + row * (Int16)k + dy), g);
			}
		x += (Int16)(adv * k);
	}
}

/* A code point as the app's fonts have it, or 0 to leave it out. */
static Char PalmChar(UInt32 cp)
{
	UInt8 u[4];
	Char c[2];
	UInt16 n;

	if (cp == '\t')
		return ' ';
	if (cp < 0x20 || cp == 0x7F || (cp >= 0x80 && cp < 0xA0))
		return 0;                                          /* controls ('\n' breaks lines first) */
	if (cp < 0x80 || cp <= 0xFF)
		return (Char)cp;
	/* the rest as messages have them (ui/text.c): quotes, dashes, the font's symbols, '?' */
	if (cp < 0x800) {
		u[0] = (UInt8)(0xC0 | (cp >> 6));
		u[1] = (UInt8)(0x80 | (cp & 0x3F));
		n = 2;
	} else if (cp < 0x10000) {
		u[0] = (UInt8)(0xE0 | (cp >> 12));
		u[1] = (UInt8)(0x80 | ((cp >> 6) & 0x3F));
		u[2] = (UInt8)(0x80 | (cp & 0x3F));
		n = 3;
	} else {
		u[0] = (UInt8)(0xF0 | (cp >> 18));
		u[1] = (UInt8)(0x80 | ((cp >> 12) & 0x3F));
		u[2] = (UInt8)(0x80 | ((cp >> 6) & 0x3F));
		u[3] = (UInt8)(0x80 | (cp & 0x3F));
		n = 4;
	}
	return TxtUtf8ToPalm(u, n, c, sizeof(c)) ? c[0] : 0;
}

/*
 * The length of the next line of s (n characters) in maxW pixels: up to a
 * line feed, else the most whole words that fit, else the most characters
 * (at least one). *next is where the line after it starts.
 */
static UInt16 TextLine(const UInt8 *f, UInt16 k, const Char *s, UInt16 n, Int32 maxW, UInt16 *next)
{
	UInt16 i, fit = 0, word = 0, x0, x1, adv;
	Int32 w = 0;
	Int16 off;

	for (i = 0; i < n && s[i] != '\n'; i++) {
		Glyph(f, (UInt8)s[i], &x0, &x1, &off, &adv);
		w += (Int32)adv * k;
		if (w > maxW && s[i] != ' ')
			break;
		if (s[i] == ' ')
			word = i + 1;                                  /* a break after the space */
		fit = i + 1;
	}
	if (i == n || s[i] == '\n') {
		*next = i < n ? i + 1 : n;
		return i;
	}
	if (word) {
		*next = word;
		for (i = word; i > 0 && s[i - 1] == ' '; i--)
			;
		return i;
	}
	if (fit == 0)
		fit = 1;
	*next = fit;
	return fit;
}

/*
 * MCOImageV4TextRendering in the app's bitmap fonts: lines a whole number of
 * line boxes (ceil(1.209 x the font size) cells) tall from the origin's cell
 * centre, wrapped at whole words in the area's width and aligned in it, on
 * the area's fill. Of the fonts magnified a whole number of times, the
 * tallest that fits a line box; where none does, a bar in the stroke colour
 * stands for each line.
 */
static void DrawText(Pen *p, const Mco4Figure *f)
{
	const Mco4Doc *d = p->d;
	const Mco4Point *o = &d->points[f->first];
	const UInt8 *font = NULL;
	Int32 W = d->width, area = f->a ? f->a : W - o->x, lineBox, lineH, boxW, x0, y0, y, x;
	UInt16 n, i, k = 0, len, next, lines, best = 0, j, fh, pass;
	UInt32 *runes = NULL;
	Char *s = NULL;
	UInt8 stroke;

	if (f->style.fill == MCO4_NONE && f->style.stroke == MCO4_NONE)
		return;
	if (area > W)
		area = W;
	if (area < 1)
		area = 1;
	lineBox = (f->b * 1209L + 999) / 1000;
	x0 = X(p, o->x);
	y0 = Y(p, o->y);
	boxW = Len(p, area);
	lineH = (Int32)lineBox * p->sy / (256 / SUB);
	/* the text, in the app's character set */
	McoTxtDecode(d->bytes + 1, f->text, f->textBits, NULL, 0, &n);
	if (n) {
		runes = MemPtrNew((UInt32)n * sizeof(UInt32));
		s = MemPtrNew(n);
	}
	len = 0;
	if (runes && s) {
		McoTxtDecode(d->bytes + 1, f->text, f->textBits, runes, n, &n);
		for (i = 0; i < n; i++)
			if (runes[i] == '\n')
				s[len++] = '\n';
			else if ((s[len] = PalmChar(runes[i])) != 0)
				len++;
	}
	/*
	 * The font: the largest whole magnification of either whose capitals are
	 * no taller than Inter's (0.727 em in a 1.209 em line, 3/5 of it), so
	 * lines hold about as much as upstream's; failing that, the largest
	 * whose glyphs fit the line at all.
	 */
	for (pass = 0; pass < 2 && !font; pass++)
		for (j = 0; j < 2; j++) {
			if (!p->fonts || !p->fonts[j])
				continue;
			fh = (UInt16)FontWord(p->fonts[j], pass ? 14 : 18);     /* fRectHeight, ascent */
			for (i = 1; i <= 8 && (Int32)fh * i * SUB * (pass ? 1 : 5) <= lineH * (pass ? 1 : 3); i++)
				if (fh * i >= best) {
					best = fh * i;
					font = p->fonts[j];
					k = i;
				}
		}
	if (font)
		best = (UInt16)FontWord(font, 14) * k;              /* the glyphs' height, for centring */
	/* how many lines, for the fill: an empty text and a final line feed have one too */
	lines = 1;
	if (font)
		for (i = 0; i < len; lines++) {
			TextLine(font, k, s + i, len - i, boxW / SUB, &next);
			i += next;
			if (i == len && s[len - 1] != '\n')
				break;
		}
	if (f->style.fill != MCO4_NONE) {
		p->px[0] = (Int16)x0;
		p->py[0] = (Int16)y0;
		p->px[1] = (Int16)Clamp(x0 + boxW);
		p->py[1] = (Int16)y0;
		p->px[2] = (Int16)Clamp(x0 + boxW);
		p->py[2] = (Int16)Clamp(y0 + lineH * lines);
		p->px[3] = (Int16)x0;
		p->py[3] = (Int16)Clamp(y0 + lineH * lines);
		Fill(p, 4, McoGrey(d->profile, (UInt16)f->style.fill));
	}
	if (f->style.stroke != MCO4_NONE && len) {
		stroke = McoGrey(d->profile, (UInt16)f->style.stroke);
		if (!font) {
			/* too small to read: a bar across most of the area, as the alignment puts it */
			Int32 bar = boxW * 3 / 4;

			x = f->flag == 1 ? x0 + (boxW - bar) / 2 : (f->flag == 2 ? x0 + boxW - bar : x0);
			y = y0 + lineH / 2;
			Segment(p, (Int16)Clamp(x), (Int16)y, (Int16)Clamp(x + bar), (Int16)y, lineH / 4, stroke);
		} else {
			for (i = 0, j = 0; i < len; j++) {
				UInt16 m = TextLine(font, k, s + i, len - i, boxW / SUB, &next);
				Int32 w = (Int32)CharsWidth(font, s + i, m) * k * SUB;

				x = f->flag == 1 ? x0 + (boxW - w) / 2 : (f->flag == 2 ? x0 + boxW - w : x0);
				y = y0 + lineH * j + (lineH - (Int32)best * SUB) / 2;
				DrawChars(p, font, k, s + i, m, (Int16)((x + LIMIT) / SUB - LIMIT / SUB),
				          (Int16)((y + LIMIT) / SUB - LIMIT / SUB), stroke);
				i += next;
			}
		}
	}
	if (s)
		MemPtrFree(s);
	if (runes)
		MemPtrFree(runes);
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

Boolean Mco4Render(const Mco4Doc *doc, UInt8 *grey, UInt16 w, UInt16 h, const UInt8 *const *fonts)
{
	Pen p;
	UInt32 n = (UInt32)w * h, i;
	UInt16 k;
	UInt8 bg = doc->background == MCO4_NONE ? MCO_CLEAR : McoGrey(doc->profile, (UInt16)doc->background);

	p.d = doc;
	p.fonts = fonts;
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
