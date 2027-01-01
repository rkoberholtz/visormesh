#include "field_font.h"
#include "fontmetrics.h"

/* An NFNT's parts. Entry last - first + 1 of loc and ow is the missing-character glyph. */
typedef struct {
	const UInt8 *bits, *loc, *ow;
	UInt16       first, last, rowBytes, height, ascent;
} Nfnt;

static UInt16  Get(const UInt8 *p, UInt16 i) VM_SECT3;
static void    Put(UInt8 *p, UInt16 i, UInt16 v) VM_SECT3;
static void    Open(Nfnt *f, const UInt8 *p) VM_SECT3;
static Boolean Has(const Nfnt *f, UInt16 c) VM_SECT3;
static Boolean IsEmoji(UInt16 c) VM_SECT3;
static void    Copy(const Nfnt *f, UInt16 from, UInt8 *bits, UInt16 rowBytes, UInt16 x, UInt16 height, UInt16 ascent) VM_SECT3;

/* The header's words */
#define FIRST    1
#define LAST     2
#define MAX_W    3
#define RECT_W   6
#define RECT_H   7
#define OW_LOC   8        /* words from here to the offset/width table */
#define ASCENT   9
#define ROW_W    12
#define HEADER   13
#define NO_GLYPH 0xFFFF
#define NEW_FIRST 1       /* the emoji start at code 1 */

static UInt16 Get(const UInt8 *p, UInt16 i)
{
	return (UInt16)((p[2 * i] << 8) | p[2 * i + 1]);
}

static void Put(UInt8 *p, UInt16 i, UInt16 v)
{
	p[2 * i] = (UInt8)(v >> 8);
	p[2 * i + 1] = (UInt8)v;
}

static void Open(Nfnt *f, const UInt8 *p)
{
	f->first = Get(p, FIRST);
	f->last = Get(p, LAST);
	f->height = Get(p, RECT_H);
	f->ascent = Get(p, ASCENT);
	f->rowBytes = (UInt16)(2 * Get(p, ROW_W));
	f->bits = p + 2 * HEADER;
	f->loc = f->bits + f->rowBytes * f->height;
	f->ow = p + 2 * (OW_LOC + Get(p, OW_LOC));
}

static Boolean Has(const Nfnt *f, UInt16 c)
{
	return c >= f->first && c <= f->last && Get(f->ow, c - f->first) != NO_GLYPH;
}

static Boolean IsEmoji(UInt16 c)
{
	UInt16 i;

	if (c == (UInt8)GLYPH_EMOJI)
		return 1;                        /* the plain smiley, for those without a picture */
	for (i = 0; i < VM_EMOJI_CPS; i++)
		if (gEmojiGlyphs[i] == c)
			return 1;
	return 0;
}

/* Glyph 'from' of f into the new strip at x, its baseline on the new font's. */
static void Copy(const Nfnt *f, UInt16 from, UInt8 *bits, UInt16 rowBytes, UInt16 x, UInt16 height, UInt16 ascent)
{
	UInt16 x0 = Get(f->loc, from), w = Get(f->loc, from + 1) - x0, row, i, sx, dx;
	Int16 y;

	for (row = 0; row < f->height; row++) {
		y = (Int16)(row + ascent) - (Int16)f->ascent;
		if (y < 0 || y >= (Int16)height)
			continue;
		for (i = 0; i < w; i++) {
			sx = x0 + i;
			dx = x + i;
			if (f->bits[row * f->rowBytes + sx / 8] & (0x80 >> (sx % 8)))
				bits[(UInt16)y * rowBytes + dx / 8] |= (UInt8)(0x80 >> (dx % 8));
		}
	}
}

UInt16 VmFieldFont(const UInt8 *std, const UInt8 *app, UInt8 *out, UInt16 outSize)
{
	Nfnt s, a;
	const Nfnt *f;
	UInt8 *bits = 0, *loc = 0, *ow = 0;
	UInt16 last, n, pass, c, from, x = 0, rowWords = 0, size = 0, i;

	Open(&s, std);
	Open(&a, app);
	last = s.last > a.last ? s.last : a.last;
	n = last - NEW_FIRST + 1;
	/* once to measure the strip, once to fill it in */
	for (pass = 0; pass < 2; pass++) {
		for (c = NEW_FIRST, x = 0; c <= last + 1; c++) {
			f = 0;
			from = 0;
			if (c > last) {                         /* the missing-character glyph */
				f = &s;
				from = s.last - s.first + 1;
			} else if (Has(&a, c) && IsEmoji(c)) {
				f = &a;
				from = c - a.first;
			} else if (Has(&s, c)) {
				f = &s;
				from = c - s.first;
			}
			if (pass) {
				Put(loc, c - NEW_FIRST, x);
				Put(ow, c - NEW_FIRST, f ? Get(f->ow, from) : NO_GLYPH);
				if (f)
					Copy(f, from, bits, 2 * rowWords, x, s.height, s.ascent);
			}
			if (f)
				x += Get(f->loc, from + 1) - Get(f->loc, from);
		}
		if (pass)
			break;
		rowWords = (x + 15) / 16;
		size = 2 * (HEADER + rowWords * s.height + 2 * (n + 2));
		if (!out)
			return size;
		if (size > outSize)
			return 0;
		for (i = 0; i < size; i++)
			out[i] = i < 2 * HEADER ? std[i] : 0;
		Put(out, FIRST, NEW_FIRST);
		Put(out, LAST, last);
		for (i = MAX_W; i <= RECT_W; i += RECT_W - MAX_W)
			if (Get(app, i) > Get(std, i))
				Put(out, i, Get(app, i));
		Put(out, ROW_W, rowWords);
		Put(out, OW_LOC, HEADER + rowWords * s.height + n + 2 - OW_LOC);
		bits = out + 2 * HEADER;
		loc = bits + 2 * rowWords * s.height;
		ow = loc + 2 * (n + 2);
	}
	Put(loc, n + 1, x);
	Put(ow, n + 1, NO_GLYPH);
	return size;
}
