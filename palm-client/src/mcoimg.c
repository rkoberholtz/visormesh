/*
 * MCOimg v3 decoder (mcoimg.h). A port of the decoding half of upstream's JS
 * codec (decodeBody and the functions it calls), with the same checks, so an
 * image either decodes as upstream's would or is rejected.
 *
 * Errors don't unwind: a failed check sets r.err, every read after that
 * returns 0, loops stop on it, and McoDecode reports MCO_INVALID. Lengths are
 * checked before every write, so a bad image can't write past a buffer.
 */
#include "mcoimg.h"
#include "mcoimg_tab.h"

#ifndef __palmos__
#include <stddef.h>
#ifndef true
#define true  1
#define false 0
#endif
#endif

#define TRANSPARENT_FLAG 0x80
#define IMPLICIT_WHITE   0x40

/* Containers */
#define C_BLOCK          0
#define C_COMPACT_BLOCK  1
#define C_BOUNDS         2
#define C_COMPACT_BOUNDS 3
#define C_REGIONS        4
#define C_COMPACT_REGIONS 5
#define C_SOLID          6
#define C_SOLID_RECTS    7

/* Block algorithms */
#define A_RAW_GLOBAL     0
#define A_RAW_LOCAL      1
#define A_COMPACT_RLE    2
#define A_COMPACT_SPARSE 3
#define A_BICOLOR        4
#define A_ROW_REPEAT     5
#define A_LZ             6
#define A_QUADTREE       7
#define A_BITPLANES      8
#define A_ADAPTIVE       9
#define A_DIRECT_BITPLANES 10
#define A_COMPACT_ROW_DELTA 11
#define A_DIRECT_ROW_DELTA 12
#define A_ROW_DELTA      13
#define A_VAR_RLE        14
#define A_VAR_SPARSE     15

#define SCAN_H  0
#define SCAN_V  1
#define SCAN_S  2
#define SCAN_SV 3

#define PRED_SAME  0
#define PRED_LEFT  1
#define PRED_RIGHT 2

typedef struct {
	const UInt8 *b;
	UInt16 len, pos;
	UInt8  bit;
	Boolean err;
} Rd;

typedef struct {
	Rd      r;
	UInt8   profile, gbits;
	UInt16  psize;
	McoWork *w;
} Dec;

typedef struct {
	Int32 x, y, w, h;
} Box;

static UInt8   Base91Value(Char c) VM_SECT6;
static Char    Base91Char(UInt16 v) VM_SECT6;
static UInt16  Load(Dec *d, const Char *text, UInt16 len, UInt8 *kind) VM_SECT6;
static UInt8   Body(Dec *d, UInt16 n, McoInfo *info, UInt16 *pixels, UInt16 *tmp, UInt16 max) VM_SECT6;
static Boolean Take(Dec *d, const UInt8 *bytes, UInt16 n) VM_SECT6;
static UInt16  Base91Decode(const Char *s, UInt16 n, UInt8 *out, UInt16 max, Boolean *ok) VM_SECT6;
static UInt16  BodyStart(const Char *text, UInt16 len, UInt16 *end) VM_SECT6;
static UInt8   BitLength(UInt32 v) VM_SECT6;
static UInt32  Bits(Rd *r, UInt8 n) VM_SECT6;
static UInt32  VarUint(Rd *r) VM_SECT6;
static UInt32  CompactUint(Rd *r) VM_SECT6;
static UInt32  RangeUint(Rd *r, Int32 max) VM_SECT6;
static UInt32  BoundedUint(Rd *r, Int32 max) VM_SECT6;
static Boolean Finish(Rd *r) VM_SECT6;
static UInt8   Preamble(Dec *d, UInt16 n, McoInfo *info, UInt8 *container, UInt8 *context, UInt8 *scan, Boolean *white) VM_SECT6;
static UInt16  ColorRef(Dec *d) VM_SECT6;
static UInt16  Background(Dec *d, Boolean white) VM_SECT6;
static Boolean Seen(Dec *d, UInt16 ref) VM_SECT6;
static void    ZeroSeen(Dec *d) VM_SECT6;
static UInt16  PaletteLength(Dec *d) VM_SECT6;
static UInt16  Palette(Dec *d, UInt16 *pal) VM_SECT6;
static UInt16  Descriptor(Dec *d, UInt16 *pal, UInt8 descriptor) VM_SECT6;
static UInt16  Banked(Dec *d, UInt16 *pal) VM_SECT6;
static UInt8   LocalBits(UInt16 n) VM_SECT6;
static UInt8   GeomBits(Int32 size) VM_SECT6;
static Boolean Geometry(Dec *d, UInt16 W, UInt16 H, Boolean compact, Box *b) VM_SECT6;
static Int32   SignedCompact(Rd *r) VM_SECT6;
static Boolean MapLocal(Dec *d, UInt16 *px, UInt32 n, const UInt16 *pal, UInt16 npal) VM_SECT6;
static void    Quadtree(Dec *d, UInt16 *px, UInt16 stride, UInt16 x, UInt16 y, UInt16 w, UInt16 h, const UInt16 *pal, UInt16 npal, UInt8 bits) VM_SECT6;
static UInt32  ShortRun(Rd *r, UInt32 remaining) VM_SECT6;
static void    Runs(Rd *r, UInt16 *px, UInt8 bit, UInt32 n, Boolean shortRuns) VM_SECT6;
static void    SparsePlane(Rd *r, UInt16 *px, UInt8 bit, UInt32 n, UInt8 minority) VM_SECT6;
static void    Adaptive(Dec *d, UInt16 *px, UInt32 n, UInt8 bits) VM_SECT6;
static void    Bitplanes(Dec *d, UInt16 *px, UInt32 n, UInt8 bits) VM_SECT6;
static UInt8   Predictor(Rd *r) VM_SECT6;
static UInt16  Predicted(const UInt16 *v, UInt16 rowLen, UInt32 row, UInt16 x, UInt8 pred, Boolean virt) VM_SECT6;
static void    PredictRow(UInt16 *v, UInt16 rowLen, UInt32 row, UInt8 pred, Boolean virt) VM_SECT6;
static UInt16  Value(Rd *r, UInt8 bits, UInt16 max) VM_SECT6;
static void    RowDelta(Dec *d, UInt16 *v, UInt32 n, UInt16 rowLen, UInt8 bits, UInt16 max) VM_SECT6;
static UInt16  CompactValue(Rd *r, const UInt16 *v, UInt16 rowLen, UInt32 row, UInt16 x, UInt8 bits, UInt8 pred, Boolean virt, Boolean residual, UInt16 max) VM_SECT6;
static void    CompactRowDelta(Dec *d, UInt16 *v, UInt32 n, UInt16 rowLen, UInt8 bits, Boolean grey, UInt16 max) VM_SECT6;
static void    RowRepeat(Dec *d, UInt16 *v, UInt32 n, UInt16 rowLen, UInt8 bits) VM_SECT6;
static Boolean CompactHeader(UInt8 alg) VM_SECT6;
static UInt16  RowLength(UInt8 scan, UInt16 w, UInt16 h) VM_SECT6;
static void    Block(Dec *d, UInt16 *px, UInt16 w, UInt16 h, UInt8 alg, UInt8 scan, Boolean white, Boolean inherited, UInt16 bg, const UInt16 *shared, UInt16 nshared) VM_SECT6;
static void    Scatter(const UInt16 *src, UInt16 w, UInt16 h, UInt8 scan, UInt16 *dst, UInt16 W, UInt16 x0, UInt16 y0) VM_SECT6;
static void    Fill(UInt16 *px, UInt32 n, UInt16 v) VM_SECT6;
static void    BoundsBlock(Dec *d, UInt16 *px, UInt16 *tmp, UInt16 W, UInt16 H, UInt8 alg, UInt8 scan, Boolean compact, Boolean white) VM_SECT6;
static void    Regions(Dec *d, UInt16 *px, UInt16 *tmp, UInt16 W, UInt16 H, UInt8 context, Boolean compact, Boolean white) VM_SECT6;
static void    SolidRects(Dec *d, UInt16 *px, UInt16 W, UInt16 H, UInt8 context, Boolean white) VM_SECT6;

#define FAIL(r) ((r)->err = true)

/* ---- text ---- */

/* The Base91 alphabet's index of c, or 91 if c isn't in it. */
static UInt8 Base91Value(Char c)
{
	UInt8 u = (UInt8)c;

	if (u >= 'A' && u <= 'Z') return u - 'A';
	if (u >= 'a' && u <= 'z') return u - 'a' + 26;
	if (u >= '0' && u <= '9') return u - '0' + 52;
	switch (u) {
	case '!': return 62;  case '#': return 63;  case '$': return 64;  case '%': return 65;
	case '&': return 66;  case '(': return 67;  case ')': return 68;  case '*': return 69;
	case '+': return 70;  case ',': return 71;  case '.': return 72;  case '/': return 73;
	case ':': return 74;  case ';': return 75;  case '<': return 76;  case '=': return 77;
	case '>': return 78;  case '?': return 79;  case '@': return 80;  case '[': return 81;
	case ']': return 82;  case '^': return 83;  case '_': return 84;  case '`': return 85;
	case '{': return 86;  case '|': return 87;  case '}': return 88;  case '~': return 89;
	case '"': return 90;
	}
	return 91;
}

static UInt16 Base91Decode(const Char *s, UInt16 n, UInt8 *out, UInt16 max, Boolean *ok)
{
	Int32 value = -1;
	UInt32 queue = 0;
	UInt8 bits = 0, c;
	UInt16 i, o = 0;

	*ok = false;
	for (i = 0; i < n; i++) {
		c = Base91Value(s[i]);
		if (c >= 91)
			return 0;
		if (value < 0) {
			value = c;
		} else {
			value += (Int32)c * 91;
			queue |= (UInt32)value << bits;
			bits += (value & 8191) > 88 ? 13 : 14;
			while (bits > 7) {
				if (o >= max)
					return 0;
				out[o++] = (UInt8)(queue & 0xff);
				queue >>= 8;
				bits -= 8;
			}
			value = -1;
		}
	}
	if (value >= 0) {
		if (o >= max)
			return 0;
		out[o++] = (UInt8)((queue | ((UInt32)value << bits)) & 0xff);
	}
	*ok = true;
	return o;
}

/* The Base91 alphabet's character for v (0..90): Base91Value backwards. */
static Char Base91Char(UInt16 v)
{
	if (v < 26) return (Char)('A' + v);
	if (v < 52) return (Char)('a' + v - 26);
	if (v < 62) return (Char)('0' + v - 52);
	switch (v) {
	case 62: return '!';  case 63: return '#';  case 64: return '$';  case 65: return '%';
	case 66: return '&';  case 67: return '(';  case 68: return ')';  case 69: return '*';
	case 70: return '+';  case 71: return ',';  case 72: return '.';  case 73: return '/';
	case 74: return ':';  case 75: return ';';  case 76: return '<';  case 77: return '=';
	case 78: return '>';  case 79: return '?';  case 80: return '@';  case 81: return '[';
	case 82: return ']';  case 83: return '^';  case 84: return '_';  case 85: return '`';
	case 86: return '{';  case 87: return '|';  case 88: return '}';  case 89: return '~';
	}
	return '"';
}

UInt16 McoTextFromData(const UInt8 *data, UInt16 len, Char *out, UInt16 max)
{
	UInt32 nameLen = 0;
	UInt16 i = 0, o = 0, shift = 0, n;

	/* senderNameLen: LEB128, at most five bytes */
	do {
		if (i >= len || i >= 5)
			return 0;
		nameLen |= (UInt32)(data[i] & 0x7f) << shift;
		shift += 7;
	} while (data[i++] & 0x80);
	if (nameLen >= (UInt32)(len - i) || (data[i + nameLen] != 0x13 && data[i + nameLen] != 0x14))
		return 0;
	if (nameLen + 2 + 4 > max)
		return 0;
	if (nameLen) {                       /* "Name: ", as channel text has it */
		for (; o < nameLen; o++)
			out[o] = (Char)data[i + o];
		out[o++] = ':';
		out[o++] = ' ';
	}
	i += (UInt16)nameLen;
	out[o++] = 'i';
	out[o++] = 'm';
	out[o++] = data[i] == 0x13 ? '3' : '4';
	out[o++] = ':';
	if (data[i] == 0x14)
		i++;                         /* v4 text is the body alone; v3 keeps its subtype byte */
	if (i == len)
		return o;
	n = McoBase91Encode(data + i, len - i, out + o, max - o);
	return n ? o + n : 0;
}

/* basE91, the encoder McoBase91 undoes */
UInt16 McoBase91Encode(const UInt8 *data, UInt16 len, Char *out, UInt16 max)
{
	UInt32 queue = 0;
	UInt16 i, o = 0, bits = 0, v;

	for (i = 0; i < len; i++) {
		queue |= (UInt32)data[i] << bits;
		bits += 8;
		if (bits > 13) {
			v = (UInt16)(queue & 8191);
			if (v > 88) {
				queue >>= 13;
				bits -= 13;
			} else {
				v = (UInt16)(queue & 16383);
				queue >>= 14;
				bits -= 14;
			}
			if (o + 2 > max)
				return 0;
			out[o++] = Base91Char(v % 91);
			out[o++] = Base91Char(v / 91);
		}
	}
	if (bits) {
		if (o >= max)
			return 0;
		out[o++] = Base91Char((UInt16)(queue % 91));
		if (bits > 7 || queue > 90) {
			if (o >= max)
				return 0;
			out[o++] = Base91Char((UInt16)(queue / 91));
		}
	}
	return o;
}

UInt16 McoDataFromBody(const Char *name, UInt16 nameLen, UInt8 version, const UInt8 *body, UInt16 len,
                       UInt8 *out, UInt16 max)
{
	UInt16 o = 0, n = nameLen;
	UInt32 need = (UInt32)nameLen + 1 + len;

	do                                   /* the name length's own bytes */
		need++;
	while (n >>= 7);
	if (need > max)
		return 0;
	n = nameLen;
	do {                                 /* senderNameLen, LEB128 */
		out[o++] = (UInt8)((n & 0x7f) | (n > 0x7f ? 0x80 : 0));
		n >>= 7;
	} while (n);
	for (n = 0; n < nameLen; n++)
		out[o++] = (UInt8)name[n];
	out[o++] = (UInt8)(0x10 | version);
	for (n = 0; n < len; n++)
		out[o++] = body[n];
	return o;
}

/* Where the body starts once leading blanks are skipped; *end is past its last non-blank. */
static UInt16 BodyStart(const Char *text, UInt16 len, UInt16 *end)
{
	UInt16 s = 0, e = len;

	while (s < e && (text[s] == ' ' || text[s] == '\t' || text[s] == '\n' || text[s] == '\r'))
		s++;
	while (e > s && (text[e - 1] == ' ' || text[e - 1] == '\t' || text[e - 1] == '\n' || text[e - 1] == '\r'))
		e--;
	*end = e;
	return s;
}

UInt8 McoKind(const Char *text, UInt16 len)
{
	UInt16 s, e;

	s = BodyStart(text, len, &e);
	if (e - s < 4 || e - s > MCO_MAX_TEXT || text[s] != 'i' || text[s + 1] != 'm' || text[s + 3] != ':')
		return MCO_NOT_IMAGE;
	if (text[s + 2] == '3')
		return MCO_OK;
	if (text[s + 2] == '4')
		return MCO_IM4;
	return MCO_NOT_IMAGE;
}

/* ---- bits ---- */

static UInt8 BitLength(UInt32 v)
{
	UInt8 n = 0;

	while (v) {
		n++;
		v >>= 1;
	}
	return n;
}

/* n (0..32) bits, least significant first. */
static UInt32 Bits(Rd *r, UInt8 n)
{
	UInt32 v = 0;
	UInt8 shift = 0, take;

	if (r->err)
		return 0;
	while (n > 0) {
		if (r->pos >= r->len) {
			FAIL(r);
			return 0;
		}
		take = 8 - r->bit;
		if (take > n)
			take = n;
		v |= (UInt32)((r->b[r->pos] >> r->bit) & ((1 << take) - 1)) << shift;
		r->bit += take;
		if (r->bit == 8) {
			r->pos++;
			r->bit = 0;
		}
		shift += take;
		n -= take;
	}
	return v;
}

/* 7 bits per byte with a continuation bit, at most 5 bytes; saturates rather than wrap. */
static UInt32 VarUint(Rd *r)
{
	UInt32 v = 0, b;
	UInt8 i;

	for (i = 0; i < 5; i++) {
		b = Bits(r, 8);
		if (i < 4)
			v |= (b & 0x7f) << (7 * i);
		else if ((b & 0x7f) > 0x0f)
			v = 0xffffffffUL;   /* past 32 bits: bigger than anything it's checked against */
		else
			v |= (b & 0x7f) << 28;
		if (!(b & 0x80))
			return v;
	}
	FAIL(r);
	return 0;
}

static UInt32 CompactUint(Rd *r)
{
	if (Bits(r, 1) == 0) return Bits(r, 2);
	if (Bits(r, 1) == 0) return Bits(r, 4) + 4;
	if (Bits(r, 1) == 0) return Bits(r, 8) + 20;
	return VarUint(r);
}

static UInt32 RangeUint(Rd *r, Int32 max)
{
	UInt32 v;

	if (max < 0) {
		FAIL(r);
		return 0;
	}
	v = max <= 7 ? Bits(r, BitLength((UInt32)max)) : CompactUint(r);
	if (v > (UInt32)max) {
		FAIL(r);
		return 0;
	}
	return v;
}

/* Upstream doesn't check the small form (max <= 7) against max; callers bound it. */
static UInt32 BoundedUint(Rd *r, Int32 max)
{
	UInt32 v;

	if (max < 0) {
		FAIL(r);
		return 0;
	}
	if (max <= 7)
		return Bits(r, BitLength((UInt32)max));
	if (Bits(r, 1) == 0)
		v = Bits(r, 2);
	else if (Bits(r, 1) == 0)
		v = Bits(r, 4) + 4;
	else if (Bits(r, 1) == 0)
		v = Bits(r, 8) + 20;
	else {
		if (max < 276) {
			FAIL(r);
			return 0;
		}
		v = Bits(r, BitLength((UInt32)max - 276)) + 276;
	}
	if (v > (UInt32)max) {
		FAIL(r);
		return 0;
	}
	return v;
}

/* Zero padding to the byte, then nothing after it. */
static Boolean Finish(Rd *r)
{
	if (r->err)
		return false;
	if (r->bit != 0) {
		if (r->b[r->pos] & (UInt8)(0xff << r->bit))
			return false;
		r->pos++;
		r->bit = 0;
	}
	return r->pos == r->len;
}

/* ---- colours and palettes ---- */

static UInt16 ColorRef(Dec *d)
{
	UInt16 v = (UInt16)Bits(&d->r, d->gbits);

	if (v >= d->psize) {
		FAIL(&d->r);
		return 0;
	}
	return v;
}

/* White is reference 0 in every profile (upstream's whiteIndexFor). */
static UInt16 Background(Dec *d, Boolean white)
{
	return white ? 0 : ColorRef(d);
}

static void ZeroSeen(Dec *d)
{
	UInt8 i;

	for (i = 0; i < sizeof(d->w->seen); i++)
		d->w->seen[i] = 0;
}

/* Marks ref as used; true if it already was (or is out of range). */
static Boolean Seen(Dec *d, UInt16 ref)
{
	UInt8 m;

	if (ref >= d->psize)
		return true;
	m = 1 << (ref & 7);
	if (d->w->seen[ref >> 3] & m)
		return true;
	d->w->seen[ref >> 3] |= m;
	return false;
}

/* The length field of the sorted-delta and ordered-banked descriptors. */
static UInt16 PaletteLength(Dec *d)
{
	Rd *r = &d->r;
	UInt32 n;

	if (d->psize <= 64)
		return (UInt16)Bits(r, d->gbits) + 1;
	if (Bits(r, 1) == 0) return (UInt16)Bits(r, 6) + 1;
	if (Bits(r, 1) == 0) return (UInt16)Bits(r, 6) + 65;
	if (d->psize <= 128) {
		FAIL(r);
		return 0;
	}
	n = Bits(r, BitLength(d->psize - 129)) + 129;
	if (n > d->psize) {
		FAIL(r);
		return 0;
	}
	return (UInt16)n;
}

/* Reads a local palette into pal (psize entries); its length, or 0 on error. */
static UInt16 Palette(Dec *d, UInt16 *pal)
{
	Rd *r = &d->r;
	UInt16 i, n, ref;

	ZeroSeen(d);
	if (d->psize <= 64) {
		if (Bits(r, 1))
			return Descriptor(d, pal, (UInt8)Bits(r, 2));
		n = (UInt16)Bits(r, d->gbits) + 1;
	} else if (Bits(r, 1) == 0) {
		n = (UInt16)Bits(r, 6) + 1;
	} else if (Bits(r, 1) == 0) {
		n = (UInt16)Bits(r, 6) + 65;
	} else if (Bits(r, 1) == 0) {
		n = (UInt16)Bits(r, 8) + 129;
	} else if (Bits(r, 1) == 0) {
		n = (UInt16)Bits(r, 7) + 385;
	} else {
		return Descriptor(d, pal, (UInt8)Bits(r, 2));
	}
	if (r->err || n > d->psize) {
		FAIL(r);
		return 0;
	}
	for (i = 0; i < n && !r->err; i++) {
		ref = ColorRef(d);
		if (Seen(d, ref))
			FAIL(r);
		pal[i] = ref;
	}
	return r->err ? 0 : n;
}

static UInt16 Descriptor(Dec *d, UInt16 *pal, UInt8 descriptor)
{
	Rd *r = &d->r;
	UInt16 n = 0, count, i, ref;
	UInt32 runs, start, length, prevEnd, next;
	UInt8 bank, mask;

	switch (descriptor) {
	case 0:                         /* bitmap: one bit per profile colour */
		for (ref = 0; ref < d->psize && !r->err; ref++)
			if (Bits(r, 1))
				pal[n++] = ref;
		break;
	case 1:                         /* sorted delta */
		count = PaletteLength(d);
		if (r->err || count == 0 || count > d->psize) {
			FAIL(r);
			return 0;
		}
		next = Bits(r, d->gbits);
		while (!r->err) {
			if (next >= d->psize) {
				FAIL(r);
				break;
			}
			pal[n++] = (UInt16)next;
			if (n == count)
				break;
			next = next + CompactUint(r) + 1;
		}
		break;
	case 2:                         /* range runs */
		runs = RangeUint(r, d->psize - 1) + 1;
		prevEnd = 0;                 /* one past the previous run's end */
		for (i = 0; i < runs && !r->err; i++) {
			start = Bits(r, d->gbits);
			length = CompactUint(r) + 1;
			if (r->err || (i > 0 && start < prevEnd) || length > d->psize ||
			    start + length > d->psize || n + length > d->psize) {
				FAIL(r);
				break;
			}
			while (length--)
				pal[n++] = (UInt16)start++;
			prevEnd = start;
		}
		break;
	case 3:                         /* banked, dynamicGlobal512 only */
		if (d->psize != 512 || r->err) {
			FAIL(r);
			return 0;
		}
		if (Bits(r, 1))
			return Banked(d, pal);
		mask = (UInt8)Bits(r, 8);
		if (mask == 0)
			FAIL(r);
		for (bank = 0; bank < 8 && !r->err; bank++) {
			if (!(mask & (1 << bank)))
				continue;
			count = n;
			for (i = 0; i < 64; i++)
				if (Bits(r, 1))
					pal[n++] = ((UInt16)bank << 6) | i;
			if (n == count)
				FAIL(r);
		}
		break;
	}
	if (r->err || n == 0 || n > d->psize) {
		FAIL(r);
		return 0;
	}
	ZeroSeen(d);
	for (i = 0; i < n; i++)
		if (Seen(d, pal[i])) {
			FAIL(r);
			return 0;
		}
	return n;
}

/* The ordered 8x64 banked descriptor: any order, references by bank and offset. */
static UInt16 Banked(Dec *d, UInt16 *pal)
{
	Rd *r = &d->r;
	UInt16 count, i, n = 0;
	UInt8 mask, banks[8], nbanks = 0, bankBits, bank, idx, used = 0;

	count = PaletteLength(d);
	if (Bits(r, 1) == 0) {
		if (count > 64) {
			FAIL(r);
			return 0;
		}
		bank = (UInt8)Bits(r, 3);
		for (i = 0; i < count && !r->err; i++)
			pal[n++] = ((UInt16)bank << 6) | (UInt16)Bits(r, 6);
	} else {
		mask = (UInt8)Bits(r, 8);
		for (bank = 0; bank < 8; bank++)
			if (mask & (1 << bank))
				banks[nbanks++] = bank;
		if (nbanks <= 1 || count > (UInt16)nbanks * 64) {
			FAIL(r);
			return 0;
		}
		bankBits = BitLength(nbanks - 1);
		for (i = 0; i < count && !r->err; i++) {
			idx = (UInt8)Bits(r, bankBits);
			if (idx >= nbanks) {
				FAIL(r);
				return 0;
			}
			used |= 1 << idx;
			pal[n++] = ((UInt16)banks[idx] << 6) | (UInt16)Bits(r, 6);
		}
		if (used != (UInt8)((1 << nbanks) - 1))
			FAIL(r);
	}
	if (r->err || n == 0) {
		FAIL(r);
		return 0;
	}
	ZeroSeen(d);
	for (i = 0; i < n; i++)
		if (Seen(d, pal[i])) {
			FAIL(r);
			return 0;
		}
	return n;
}

static UInt8 LocalBits(UInt16 n)
{
	return n <= 1 ? 0 : BitLength(n - 1);
}

static UInt8 GeomBits(Int32 size)
{
	return size <= 1 ? 0 : BitLength((UInt32)size - 1);
}

/* A region's rectangle: 8-bit fields, or compact ones sized by what's left of the image. */
static Boolean Geometry(Dec *d, UInt16 W, UInt16 H, Boolean compact, Box *b)
{
	Rd *r = &d->r;
	UInt8 xb = compact ? GeomBits(W) : 8, yb = compact ? GeomBits(H) : 8;

	b->x = Bits(r, xb);
	b->y = Bits(r, yb);
	if (b->x >= W || b->y >= H) {
		FAIL(r);
		return false;
	}
	b->w = Bits(r, compact ? GeomBits(W - b->x) : xb) + 1;
	b->h = Bits(r, compact ? GeomBits(H - b->y) : yb) + 1;
	if (r->err || b->x + b->w > W || b->y + b->h > H) {
		FAIL(r);
		return false;
	}
	return true;
}

/* Zigzag: 0, -1, 1, -2, 2, ... */
static Int32 SignedCompact(Rd *r)
{
	UInt32 e = CompactUint(r);

	if (e > 0x7ffffffeUL) {
		FAIL(r);
		return 0;
	}
	return (e & 1) == 0 ? (Int32)(e / 2) : -(Int32)((e + 1) / 2);
}

/* Local palette indexes in px[n] to colour references. */
static Boolean MapLocal(Dec *d, UInt16 *px, UInt32 n, const UInt16 *pal, UInt16 npal)
{
	UInt32 i;

	if (d->r.err)
		return false;
	for (i = 0; i < n; i++) {
		if (px[i] >= npal) {
			FAIL(&d->r);
			return false;
		}
		px[i] = pal[px[i]];
	}
	return true;
}

/* ---- block algorithms ---- */

static void Quadtree(Dec *d, UInt16 *px, UInt16 stride, UInt16 x, UInt16 y, UInt16 w, UInt16 h,
                     const UInt16 *pal, UInt16 npal, UInt8 bits)
{
	Rd *r = &d->r;
	UInt16 i, j, c, hw, hh;

	if (r->err)
		return;
	if (Bits(r, 1)) {
		c = (UInt16)Bits(r, bits);
		if (c >= npal) {
			FAIL(r);
			return;
		}
		for (j = 0; j < h; j++)
			for (i = 0; i < w; i++)
				px[(UInt32)(y + j) * stride + x + i] = pal[c];
		return;
	}
	if (w == 1 && h == 1) {
		FAIL(r);
		return;
	}
	hw = w / 2;
	hh = h / 2;
	if (w == 1) {
		Quadtree(d, px, stride, x, y, w, hh, pal, npal, bits);
		Quadtree(d, px, stride, x, y + hh, w, h - hh, pal, npal, bits);
	} else if (h == 1) {
		Quadtree(d, px, stride, x, y, hw, h, pal, npal, bits);
		Quadtree(d, px, stride, x + hw, y, w - hw, h, pal, npal, bits);
	} else {
		Quadtree(d, px, stride, x, y, hw, hh, pal, npal, bits);
		Quadtree(d, px, stride, x + hw, y, w - hw, hh, pal, npal, bits);
		Quadtree(d, px, stride, x, y + hh, hw, h - hh, pal, npal, bits);
		Quadtree(d, px, stride, x + hw, y + hh, w - hw, h - hh, pal, npal, bits);
	}
}

static UInt32 ShortRun(Rd *r, UInt32 remaining)
{
	if (remaining == 0) {
		FAIL(r);
		return 0;
	}
	if (Bits(r, 1) == 0) return 1;
	if (remaining < 2) { FAIL(r); return 0; }
	if (Bits(r, 1) == 0) return 2;
	if (remaining < 3) { FAIL(r); return 0; }
	if (Bits(r, 1) == 0) return 3;
	if (remaining < 4) { FAIL(r); return 0; }
	return RangeUint(r, (Int32)remaining - 4) + 4;
}

/* One bitplane as alternating runs from a starting bit. */
static void Runs(Rd *r, UInt16 *px, UInt8 bit, UInt32 n, Boolean shortRuns)
{
	UInt8 value = (UInt8)Bits(r, 1);
	UInt32 pos = 0, len, i;

	while (pos < n && !r->err) {
		len = shortRuns ? ShortRun(r, n - pos) : RangeUint(r, (Int32)(n - pos - 1)) + 1;
		if (r->err || len == 0 || pos + len > n) {
			FAIL(r);
			return;
		}
		if (value)
			for (i = 0; i < len; i++)
				px[pos + i] |= 1 << bit;
		pos += len;
		value ^= 1;
	}
}

/* The few positions of a bitplane that differ from the rest, gap-coded. */
static void SparsePlane(Rd *r, UInt16 *px, UInt8 bit, UInt32 n, UInt8 minority)
{
	UInt32 count, i, gap;
	Int32 prev = -1, pos, maxGap;

	count = RangeUint(r, (Int32)n - 1) + 1;
	if (count > n) {
		FAIL(r);
		return;
	}
	for (i = 0; i < count && !r->err; i++) {
		maxGap = (Int32)n - prev - (Int32)(count - i - 1) - 2;
		gap = RangeUint(r, maxGap);
		pos = prev + (Int32)gap + 1;
		if (r->err || pos <= prev || pos >= (Int32)n) {
			FAIL(r);
			return;
		}
		if (minority)
			px[pos] |= 1 << bit;
		else
			px[pos] &= ~(1 << bit);
		prev = pos;
	}
}

/* adaptiveBitplanes: local indexes (bits wide) into px[n], which must start zeroed. */
static void Adaptive(Dec *d, UInt16 *px, UInt32 n, UInt8 bits)
{
	Rd *r = &d->r;
	UInt8 bit;
	UInt32 i;

	for (bit = 0; bit < bits && !r->err; bit++) {
		if (Bits(r, 1) == 0) {
			for (i = 0; i < n; i++)
				px[i] |= (UInt16)Bits(r, 1) << bit;
		} else if (Bits(r, 1) == 0) {
			Runs(r, px, bit, n, false);
		} else if (Bits(r, 1) == 0) {
			Runs(r, px, bit, n, true);
		} else {
			switch (Bits(r, 2)) {
			case 0:
				break;
			case 1:
				for (i = 0; i < n; i++)
					px[i] |= 1 << bit;
				break;
			case 2:
				SparsePlane(r, px, bit, n, 1);
				break;
			case 3:
				for (i = 0; i < n; i++)
					px[i] |= 1 << bit;
				SparsePlane(r, px, bit, n, 0);
				break;
			}
		}
	}
}

/* bitplanes: raw or RLE planes; px[n] must start zeroed. */
static void Bitplanes(Dec *d, UInt16 *px, UInt32 n, UInt8 bits)
{
	Rd *r = &d->r;
	UInt8 bit;
	UInt32 i;

	for (bit = 0; bit < bits && !r->err; bit++) {
		if (Bits(r, 1) == 0) {
			for (i = 0; i < n; i++)
				px[i] |= (UInt16)Bits(r, 1) << bit;
		} else {
			Runs(r, px, bit, n, false);
		}
	}
}

static UInt8 Predictor(Rd *r)
{
	if (Bits(r, 1) == 0)
		return PRED_SAME;
	return Bits(r, 1) == 0 ? PRED_LEFT : PRED_RIGHT;
}

/* The predicted value at x of row: from the row above (wrapping when shifted), or 0 for the virtual row. */
static UInt16 Predicted(const UInt16 *v, UInt16 rowLen, UInt32 row, UInt16 x, UInt8 pred, Boolean virt)
{
	const UInt16 *above;

	if (row == 0 && virt)
		return 0;
	above = v + (row - 1) * rowLen;
	if (pred == PRED_LEFT)
		return above[x == 0 ? rowLen - 1 : x - 1];
	if (pred == PRED_RIGHT)
		return above[x + 1 == rowLen ? 0 : x + 1];
	return above[x];
}

static void PredictRow(UInt16 *v, UInt16 rowLen, UInt32 row, UInt8 pred, Boolean virt)
{
	UInt16 x;

	/* A row is predicted from the one above, never itself, so filling in place is fine. */
	for (x = 0; x < rowLen; x++)
		v[row * rowLen + x] = Predicted(v, rowLen, row, x, pred, virt);
}

static UInt16 Value(Rd *r, UInt8 bits, UInt16 max)
{
	UInt32 v = Bits(r, bits);

	if (v > max) {
		FAIL(r);
		return 0;
	}
	return (UInt16)v;
}

/* rowDelta: values (bits wide, at most max) into v[n], rows of rowLen. */
static void RowDelta(Dec *d, UInt16 *v, UInt32 n, UInt16 rowLen, UInt8 bits, UInt16 max)
{
	Rd *r = &d->r;
	Boolean virt, shifts;
	UInt32 row, rows, k, repeat;
	UInt16 x, i, changes, pos;
	Int32 prev, segEnd;
	UInt8 op, pred, pbits;

	if (rowLen == 0 || n % rowLen) {
		FAIL(r);
		return;
	}
	virt = Bits(r, 1) != 0;
	shifts = Bits(r, 1) != 0;
	Fill(v, n, 0);
	if (!virt)
		for (x = 0; x < rowLen; x++)
			v[x] = Value(r, bits, max);
	rows = n / rowLen;
	pbits = BitLength(rowLen - 1);
	row = virt ? 0 : 1;
	while (row < rows && !r->err) {
		k = row * rowLen;
		op = (UInt8)Bits(r, 2);
		if (op == 0) {                          /* raw row */
			for (x = 0; x < rowLen; x++)
				v[k + x] = Value(r, bits, max);
			row++;
			continue;
		}
		if (op == 1) {                          /* repeat the row above */
			PredictRow(v, rowLen, row, PRED_SAME, virt);
			row++;
			continue;
		}
		if (op == 2) {                          /* indexed changes */
			pred = PRED_SAME;
			if (shifts) {
				pred = Predictor(r);
				if (row == 0 && virt && pred != PRED_SAME) {
					FAIL(r);
					return;
				}
			}
			PredictRow(v, rowLen, row, pred, virt);
			changes = (UInt16)Bits(r, BitLength(rowLen));
			if (changes > rowLen) {
				FAIL(r);
				return;
			}
			prev = -1;
			for (i = 0; i < changes && !r->err; i++) {
				pos = (UInt16)Bits(r, pbits);
				if (pos >= rowLen || (Int32)pos <= prev) {
					FAIL(r);
					return;
				}
				v[k + pos] = Value(r, bits, max);
				prev = pos;
			}
			row++;
			continue;
		}
		op = (UInt8)Bits(r, 2);                 /* extended */
		if (op == 3) {                          /* repeat run */
			if (row + 2 > rows) {
				FAIL(r);
				return;
			}
			repeat = RangeUint(r, (Int32)(rows - row - 2)) + 2;
			for (i = 0; i < repeat && !r->err; i++)
				PredictRow(v, rowLen, row + i, PRED_SAME, virt);
			row += repeat;
			continue;
		}
		pred = PRED_SAME;
		if (shifts) {
			pred = Predictor(r);
			if (row == 0 && virt && pred != PRED_SAME) {
				FAIL(r);
				return;
			}
		}
		PredictRow(v, rowLen, row, pred, virt);
		if (op == 0 || op == 2) {               /* mask, or mask with one shared value */
			changes = 0;
			/* Mark the set positions with a bit above any value, then fill them. */
			for (x = 0; x < rowLen; x++)
				if (Bits(r, 1)) {
					v[k + x] |= 0x8000;
					changes++;
				}
			if (changes == 0)
				FAIL(r);
			pos = op == 2 ? Value(r, bits, max) : 0;
			for (x = 0; x < rowLen; x++)
				if (v[k + x] & 0x8000)
					v[k + x] = op == 2 ? pos : Value(r, bits, max);
		} else {                                /* segments */
			changes = (UInt16)Bits(r, pbits) + 1;
			segEnd = -1;
			for (i = 0; i < changes && !r->err; i++) {
				pos = (UInt16)Bits(r, pbits);
				x = (UInt16)Bits(r, pbits) + 1;
				if ((Int32)pos <= segEnd || (UInt32)pos + x > rowLen) {
					FAIL(r);
					return;
				}
				while (x--)
					v[k + pos++] = Value(r, bits, max);
				segEnd = pos - 1;
			}
		}
		row++;
	}
}

static UInt16 CompactValue(Rd *r, const UInt16 *v, UInt16 rowLen, UInt32 row, UInt16 x, UInt8 bits,
                           UInt8 pred, Boolean virt, Boolean residual, UInt16 max)
{
	Int32 value;
	UInt32 code;

	if (residual) {
		code = CompactUint(r) + 1;
		if (code > 0x10000UL) {
			FAIL(r);
			return 0;
		}
		value = (Int32)Predicted(v, rowLen, row, x, pred, virt) +
		        ((code & 1) ? (Int32)((code + 1) / 2) : -(Int32)(code / 2));
	} else {
		value = (Int32)Bits(r, bits);
	}
	if (value < 0 || value > max) {
		FAIL(r);
		return 0;
	}
	return (UInt16)value;
}

/* compactRowDelta (and directRowDelta, with grey residuals for grayscale profiles). */
static void CompactRowDelta(Dec *d, UInt16 *v, UInt32 n, UInt16 rowLen, UInt8 bits, Boolean grey, UInt16 max)
{
	Rd *r = &d->r;
	Boolean virt, residual;
	UInt32 row, rows, k, repeat, i, segs, gap, len;
	UInt16 x, start, span, value;
	Int32 prev, prevEnd, maxGap;
	UInt8 op, pred;

	if (rowLen == 0 || n % rowLen) {
		FAIL(r);
		return;
	}
	virt = Bits(r, 1) != 0;
	Fill(v, n, 0);
	if (!virt)
		for (x = 0; x < rowLen; x++)
			v[x] = Value(r, bits, max);
	rows = n / rowLen;
	row = virt ? 0 : 1;
	while (row < rows && !r->err) {
		k = row * rowLen;
		op = (UInt8)Bits(r, 3);
		if (op == 0 || op == 6) {               /* repeat, or a run of repeats */
			repeat = op == 0 ? 1 : RangeUint(r, (Int32)rows - (Int32)row - 2) + 2;
			if (r->err || row + repeat > rows) {
				FAIL(r);
				return;
			}
			for (i = 0; i < repeat; i++)
				PredictRow(v, rowLen, row + i, PRED_SAME, virt);
			row += repeat;
			continue;
		}
		if (op == 1) {                          /* raw row */
			for (x = 0; x < rowLen; x++)
				v[k + x] = Value(r, bits, max);
			row++;
			continue;
		}
		pred = Predictor(r);
		if (row == 0 && virt && pred != PRED_SAME) {
			FAIL(r);
			return;
		}
		PredictRow(v, rowLen, row, pred, virt);
		if (op == 7) {                          /* the prediction as it is */
			row++;
			continue;
		}
		residual = grey && Bits(r, 1) != 0;
		/* Mark the changed positions (bit 15: above any value), then read their values in order. */
		if (op == 2 || op == 3) {               /* indexed / same scalar: gap-coded positions */
			segs = RangeUint(r, rowLen - 1) + 1;
			prev = -1;
			for (i = 0; i < segs && !r->err; i++) {
				maxGap = (Int32)rowLen - prev - (Int32)(segs - i - 1) - 2;
				x = (UInt16)(prev + 1 + (Int32)RangeUint(r, maxGap));
				if (r->err || x >= rowLen) {
					FAIL(r);
					return;
				}
				v[k + x] |= 0x8000;
				prev = x;
			}
		} else if (op == 4) {                   /* segments */
			segs = RangeUint(r, rowLen - 1) + 1;
			prevEnd = 0;
			for (i = 0; i < segs && !r->err; i++) {
				gap = RangeUint(r, (Int32)rowLen - prevEnd - (Int32)(segs - i - 1) - 1);
				start = (UInt16)(prevEnd + (Int32)gap);
				len = RangeUint(r, (Int32)rowLen - start - (Int32)(segs - i - 1) - 1) + 1;
				if (r->err || start + len > rowLen) {
					FAIL(r);
					return;
				}
				for (x = start; x < start + len; x++)
					v[k + x] |= 0x8000;
				prevEnd = start + len;
			}
		} else {                                /* 5: trimmed mask */
			start = (UInt16)RangeUint(r, rowLen - 1);
			span = (UInt16)RangeUint(r, (Int32)rowLen - start - 1) + 1;
			if (r->err || start + span > rowLen) {
				FAIL(r);
				return;
			}
			i = 0;
			for (x = start; x < start + span; x++)
				if (Bits(r, 1)) {
					v[k + x] |= 0x8000;
					i++;
				}
			if (i == 0) {
				FAIL(r);
				return;
			}
		}
		if (r->err)                             /* no positions marked: nothing to fill */
			return;
		if (op == 3) {                         /* one value for all: predicted at the first position */
			for (x = 0; x < rowLen && !(v[k + x] & 0x8000); x++)
				;
			v[k + x] &= 0x7fff;
			value = CompactValue(r, v, rowLen, row, x, bits, pred, virt, residual, max);
			v[k + x] = value;
			for (x++; x < rowLen; x++)
				if (v[k + x] & 0x8000)
					v[k + x] = value;
		} else {
			for (x = 0; x < rowLen && !r->err; x++)
				if (v[k + x] & 0x8000) {
					v[k + x] &= 0x7fff;
					v[k + x] = CompactValue(r, v, rowLen, row, x, bits, pred, virt, residual, max);
				}
		}
		row++;
	}
}

static void RowRepeat(Dec *d, UInt16 *v, UInt32 n, UInt16 rowLen, UInt8 bits)
{
	Rd *r = &d->r;
	UInt32 row, rows, k;
	UInt16 x;

	if (rowLen == 0 || n % rowLen) {
		FAIL(r);
		return;
	}
	for (x = 0; x < rowLen; x++)
		v[x] = (UInt16)Bits(r, bits);
	rows = n / rowLen;
	for (row = 1; row < rows && !r->err; row++) {
		k = row * rowLen;
		if (Bits(r, 1))
			for (x = 0; x < rowLen; x++)
				v[k + x] = v[k - rowLen + x];
		else
			for (x = 0; x < rowLen; x++)
				v[k + x] = (UInt16)Bits(r, bits);
	}
}

/* Algorithms that don't depend on the scan: always horizontal, and only in compact containers. */
static Boolean CompactHeader(UInt8 alg)
{
	return alg == A_RAW_GLOBAL || alg == A_RAW_LOCAL || alg == A_BICOLOR;
}

static UInt16 RowLength(UInt8 scan, UInt16 w, UInt16 h)
{
	return scan == SCAN_H || scan == SCAN_S ? w : h;
}

/*
 * One block of w x h pixels into px, in scan order. The background comes from
 * the container when inherited, else from the block (or implicit white). With
 * a shared palette (nshared > 0) the block has no palette of its own.
 */
static void Block(Dec *d, UInt16 *px, UInt16 w, UInt16 h, UInt8 alg, UInt8 scan, Boolean white,
                  Boolean inherited, UInt16 bg, const UInt16 *shared, UInt16 nshared)
{
	Rd *r = &d->r;
	UInt32 n = (UInt32)w * h, pos, len, dist, segs, i, j;
	UInt16 *pal = d->w->pal, npal, c, fg;
	UInt8 bits;
	Boolean isVar;

	if (r->err)
		return;
	/* Algorithms with a background get it before their palette. */
	if (alg == A_COMPACT_SPARSE || alg == A_VAR_SPARSE || alg == A_BICOLOR) {
		if (!inherited)
			bg = Background(d, white);
	}
	if (nshared) {
		if (alg == A_RAW_GLOBAL || alg == A_DIRECT_BITPLANES || alg == A_DIRECT_ROW_DELTA || alg > A_VAR_SPARSE) {
			FAIL(r);
			return;
		}
		pal = (UInt16 *)shared;
		npal = nshared;
	} else if (alg == A_RAW_GLOBAL || alg == A_BICOLOR || alg == A_DIRECT_BITPLANES || alg == A_DIRECT_ROW_DELTA) {
		npal = 0;
	} else if (alg > A_VAR_SPARSE) {
		FAIL(r);
		return;
	} else {
		npal = Palette(d, pal);
		if (r->err)
			return;
	}
	bits = LocalBits(npal);

	switch (alg) {
	case A_RAW_GLOBAL:
		for (i = 0; i < n && !r->err; i++)
			px[i] = ColorRef(d);
		break;
	case A_RAW_LOCAL:
		for (i = 0; i < n; i++)
			px[i] = (UInt16)Bits(r, bits);
		MapLocal(d, px, n, pal, npal);
		break;
	case A_COMPACT_RLE:
	case A_VAR_RLE:
		for (pos = 0; pos < n && !r->err; pos += len) {
			c = (UInt16)Bits(r, bits);
			len = alg == A_VAR_RLE ? VarUint(r) : BoundedUint(r, (Int32)(n - pos - 1)) + 1;
			if (r->err || c >= npal || len == 0 || len > n - pos) {
				FAIL(r);
				return;
			}
			Fill(px + pos, len, pal[c]);
		}
		break;
	case A_LZ:
		for (pos = 0; pos < n && !r->err; pos += len) {
			if (Bits(r, 1)) {
				if (pos == 0 || n - pos < 3) {
					FAIL(r);
					return;
				}
				dist = RangeUint(r, (Int32)pos - 1) + 1;
				len = RangeUint(r, (Int32)(n - pos) - 3) + 3;
				if (r->err || dist > pos || len > n - pos) {
					FAIL(r);
					return;
				}
				for (i = 0; i < len; i++)
					px[pos + i] = px[pos + i - dist];
			} else {
				len = RangeUint(r, (Int32)(n - pos - 1)) + 1;
				if (r->err || len > n - pos) {
					FAIL(r);
					return;
				}
				for (i = 0; i < len; i++) {
					c = (UInt16)Bits(r, bits);
					if (c >= npal) {
						FAIL(r);
						return;
					}
					px[pos + i] = pal[c];
				}
			}
		}
		break;
	case A_QUADTREE:
		if (scan != SCAN_H) {
			FAIL(r);
			return;
		}
		Fill(px, n, pal[0]);
		Quadtree(d, px, w, 0, 0, w, h, pal, npal, bits);
		break;
	case A_BITPLANES:
		Fill(px, n, 0);
		Bitplanes(d, px, n, bits);
		MapLocal(d, px, n, pal, npal);
		break;
	case A_ADAPTIVE:
		Fill(px, n, 0);
		Adaptive(d, px, n, bits);
		MapLocal(d, px, n, pal, npal);
		break;
	case A_DIRECT_BITPLANES:            /* profile references directly: grayscale and dynamic only */
		if (d->profile < 6) {
			FAIL(r);
			return;
		}
		Fill(px, n, 0);
		Adaptive(d, px, n, d->gbits);
		break;
	case A_ROW_DELTA:
		RowDelta(d, px, n, RowLength(scan, w, h), bits, npal - 1);
		MapLocal(d, px, n, pal, npal);
		break;
	case A_COMPACT_ROW_DELTA:
		CompactRowDelta(d, px, n, RowLength(scan, w, h), bits, false, npal - 1);
		MapLocal(d, px, n, pal, npal);
		break;
	case A_DIRECT_ROW_DELTA:
		if (d->profile < 6) {
			FAIL(r);
			return;
		}
		/* Grey residuals for the grayscale profiles (6-8), plain values for the dynamic ones. */
		CompactRowDelta(d, px, n, RowLength(scan, w, h), d->gbits, d->profile <= 8, d->psize - 1);
		break;
	case A_COMPACT_SPARSE:
	case A_VAR_SPARSE:
		isVar = alg == A_VAR_SPARSE;
		if (!nshared)
			for (i = 0; i < npal; i++)
				if (pal[i] == bg) {
					FAIL(r);
					return;
				}
		Fill(px, n, bg);
		segs = isVar ? VarUint(r) : BoundedUint(r, (Int32)n - 1) + 1;
		if (r->err || segs == 0 || segs > n) {
			FAIL(r);
			return;
		}
		pos = 0;
		for (i = 0; i < segs && !r->err; i++) {
			if (isVar) {
				len = VarUint(r);
				if (len > n - pos || pos + len >= n) {
					FAIL(r);
					return;
				}
				pos += len;
			} else {
				if (pos >= n) {
					FAIL(r);
					return;
				}
				pos += BoundedUint(r, (Int32)(n - pos - 1));
			}
			c = (UInt16)Bits(r, bits);
			if (c >= npal || (nshared && pal[c] == bg)) {
				FAIL(r);
				return;
			}
			len = isVar ? VarUint(r) : BoundedUint(r, (Int32)n - (Int32)pos - 1) + 1;
			if (r->err || len == 0 || pos > n || len > n - pos) {
				FAIL(r);
				return;
			}
			for (j = 0; j < len; j++)
				px[pos + j] = pal[c];
			pos += len;
		}
		break;
	case A_BICOLOR:
		if (nshared) {
			c = (UInt16)Bits(r, bits);
			if (c >= npal || pal[c] == bg) {
				FAIL(r);
				return;
			}
			fg = pal[c];
		} else {
			fg = ColorRef(d);
		}
		for (i = 0; i < n; i++)
			px[i] = Bits(r, 1) ? fg : bg;
		break;
	case A_ROW_REPEAT:
		RowRepeat(d, px, n, RowLength(scan, w, h), bits);
		MapLocal(d, px, n, pal, npal);
		break;
	}
}

/* Puts a block decoded in scan order at (x0, y0) of a W-wide row-major image. */
static void Scatter(const UInt16 *src, UInt16 w, UInt16 h, UInt8 scan, UInt16 *dst, UInt16 W, UInt16 x0, UInt16 y0)
{
	UInt16 a, b, x, y;
	UInt32 i = 0;

	if (scan == SCAN_H || scan == SCAN_S) {
		for (a = 0; a < h; a++)
			for (b = 0; b < w; b++) {
				x = (scan == SCAN_S && (a & 1)) ? w - 1 - b : b;
				dst[(UInt32)(y0 + a) * W + x0 + x] = src[i++];
			}
	} else {
		for (a = 0; a < w; a++)
			for (b = 0; b < h; b++) {
				y = (scan == SCAN_SV && (a & 1)) ? h - 1 - b : b;
				dst[(UInt32)(y0 + y) * W + x0 + a] = src[i++];
			}
	}
}

static void Fill(UInt16 *px, UInt32 n, UInt16 v)
{
	while (n--)
		*px++ = v;
}

/* ---- containers ---- */

static void BoundsBlock(Dec *d, UInt16 *px, UInt16 *tmp, UInt16 W, UInt16 H, UInt8 alg, UInt8 scan,
                        Boolean compact, Boolean white)
{
	UInt16 bg = Background(d, white);
	Box b;

	if (!Geometry(d, W, H, compact, &b))
		return;
	Block(d, tmp, (UInt16)b.w, (UInt16)b.h, alg, scan, white, true, bg, NULL, 0);
	if (d->r.err)
		return;
	Fill(px, (UInt32)W * H, bg);
	Scatter(tmp, (UInt16)b.w, (UInt16)b.h, scan, px, W, (UInt16)b.x, (UInt16)b.y);
}

static void Regions(Dec *d, UInt16 *px, UInt16 *tmp, UInt16 W, UInt16 H, UInt8 context, Boolean compact, Boolean white)
{
	Rd *r = &d->r;
	UInt16 bg = Background(d, white), nshared = 0, count = context + 1, i;
	Boolean common = false, delta = false, sharedPal = false, hybrid = false, own;
	UInt8 commonAlg = 0, commonScan = SCAN_H, alg, scan, id;
	Box b, prev = { 0, 0, 0, 0 };

	if (compact) {
		common = Bits(r, 1) != 0;
		delta = Bits(r, 1) != 0;
		sharedPal = Bits(r, 1) != 0;
	}
	if (common) {
		id = (UInt8)Bits(r, 5);
		hybrid = id == 31;
		commonAlg = hybrid ? (UInt8)Bits(r, 5) : id;
		if (commonAlg > A_VAR_SPARSE) {
			FAIL(r);
			return;
		}
		commonScan = CompactHeader(commonAlg) ? SCAN_H : (UInt8)Bits(r, 2);
	}
	if (sharedPal) {
		nshared = Palette(d, d->w->shared);
		if (r->err)
			return;
	}
	Fill(px, (UInt32)W * H, bg);
	for (i = 0; i < count && !r->err; i++) {
		if (delta && i > 0) {
			b.x = prev.x + SignedCompact(r);
			b.y = prev.y + SignedCompact(r);
			b.w = prev.w + SignedCompact(r);
			b.h = prev.h + SignedCompact(r);
			if (r->err || b.x < 0 || b.y < 0 || b.w <= 0 || b.h <= 0 || b.x + b.w > W || b.y + b.h > H) {
				FAIL(r);
				return;
			}
		} else if (!Geometry(d, W, H, compact, &b)) {
			return;
		}
		prev = b;
		own = hybrid ? Bits(r, 1) != 0 : !common;
		if (own) {
			alg = (UInt8)Bits(r, 5);
			if (alg > A_VAR_SPARSE) {
				FAIL(r);
				return;
			}
			scan = CompactHeader(alg) ? SCAN_H : (UInt8)Bits(r, 2);
		} else {
			alg = commonAlg;
			scan = commonScan;
		}
		Block(d, tmp, (UInt16)b.w, (UInt16)b.h, alg, scan, white, true, bg, d->w->shared, nshared);
		if (!r->err)
			Scatter(tmp, (UInt16)b.w, (UInt16)b.h, scan, px, W, (UInt16)b.x, (UInt16)b.y);
	}
}

static void SolidRects(Dec *d, UInt16 *px, UInt16 W, UInt16 H, UInt8 context, Boolean white)
{
	Rd *r = &d->r;
	UInt16 bg = Background(d, white), *pal = d->w->pal, npal, count, i, c;
	Int32 x, y;
	Box b;
	UInt8 bits;

	npal = Palette(d, pal);
	if (r->err)
		return;
	bits = LocalBits(npal);
	count = context + ((UInt16)Bits(r, 1) << 5) + 1;
	Fill(px, (UInt32)W * H, bg);
	for (i = 0; i < count && !r->err; i++) {
		if (!Geometry(d, W, H, true, &b))
			return;
		c = (UInt16)Bits(r, bits);
		if (c >= npal) {
			FAIL(r);
			return;
		}
		for (y = b.y; y < b.y + b.h; y++)
			for (x = b.x; x < b.x + b.w; x++)
				px[(UInt32)y * W + x] = pal[c];
	}
}

/* ---- the image ---- */

/* The text's bytes into work: their count, or 0 with *kind saying why not. */
static UInt16 Load(Dec *d, const Char *text, UInt16 len, UInt8 *kind)
{
	UInt16 s, e, n;
	Boolean ok;

	*kind = McoKind(text, len);
	if (*kind != MCO_OK)
		return 0;
	s = BodyStart(text, len, &e);
	n = Base91Decode(text + s + 4, e - s - 4, d->w->bytes, sizeof(d->w->bytes), &ok);
	if (!ok || n == 0) {
		*kind = MCO_INVALID;
		return 0;
	}
	return n;
}

/* The header in work's n bytes, up to the container body. MCO_OK, or why not. */
static UInt8 Preamble(Dec *d, UInt16 n, McoInfo *info, UInt8 *container,
                      UInt8 *context, UInt8 *scan, Boolean *white)
{
	Rd *r = &d->r;
	UInt8 header, mode, alg, byte;

	/* 0x13 (MCOimg, version 3), the nonce, the header, at least a byte of dimensions and the container */
	if (n < 5 || d->w->bytes[0] != 0x13)
		return MCO_INVALID;
	header = d->w->bytes[2];
	d->profile = header & 0x0f;
	d->gbits = d->profile <= 5 ? d->profile + 1 :
	           d->profile == 6 ? 4 : d->profile == 7 ? 5 : d->profile == 8 ? 3 : d->profile - 6;
	d->psize = 1 << d->gbits;
	*scan = (header >> 4) & 3;
	*white = (header & IMPLICIT_WHITE) != 0;
	r->b = d->w->bytes;
	r->len = n;
	r->pos = 3;
	r->bit = 0;
	r->err = false;

	mode = (UInt8)Bits(r, 2);
	switch (mode) {
	case 0:
		info->width = info->height = (UInt16)Bits(r, 6) + 1;
		break;
	case 1:
		info->width = (UInt16)Bits(r, 5) + 1;
		info->height = (UInt16)Bits(r, 5) + 1;
		if (info->width == info->height)
			FAIL(r);
		break;
	case 2:
		info->width = (UInt16)Bits(r, 6) + 1;
		info->height = (UInt16)Bits(r, 6) + 1;
		if (info->width == info->height || (info->width <= 32 && info->height <= 32))
			FAIL(r);
		break;
	default:
		if (Bits(r, 1) == 0) {
			info->width = info->height = (UInt16)Bits(r, 8) + 1;
			if (info->width <= 64)
				FAIL(r);
		} else {
			info->width = (UInt16)Bits(r, 8) + 1;
			info->height = (UInt16)Bits(r, 8) + 1;
			if (info->width == info->height || (info->width <= 64 && info->height <= 64))
				FAIL(r);
		}
		break;
	}
	byte = (UInt8)Bits(r, 8);
	*container = byte >> 5;
	*context = byte & 0x1f;
	if (r->err)
		return MCO_INVALID;

	alg = *container <= C_COMPACT_BOUNDS ? *context : A_RAW_GLOBAL;
	if (alg > A_VAR_SPARSE)
		return MCO_INVALID;
	if (*container == C_BLOCK && CompactHeader(alg))
		return MCO_INVALID;
	if (*container == C_COMPACT_BLOCK && !CompactHeader(alg))
		return MCO_INVALID;
	if (*scan != SCAN_H) {
		if (*container == C_COMPACT_BLOCK || *container >= C_REGIONS ||
		    (*container == C_COMPACT_BOUNDS && CompactHeader(alg)) || alg == A_QUADTREE)
			return MCO_INVALID;
	}
	/* Implicit white needs a background to stand for. */
	if (*white && *container <= C_COMPACT_BLOCK &&
	    alg != A_COMPACT_SPARSE && alg != A_VAR_SPARSE && alg != A_BICOLOR)
		return MCO_INVALID;

	info->profile = d->profile;
	info->hasTransparent = (header & TRANSPARENT_FLAG) != 0;
	info->transparent = info->hasTransparent ? ColorRef(d) : 0;
	if (r->err)
		return MCO_INVALID;
	if (info->width > MCO_MAX_SIDE || info->height > MCO_MAX_SIDE)
		return MCO_TOO_BIG;
	return MCO_OK;
}

UInt8 McoProbe(const Char *text, UInt16 len, McoInfo *info, McoWork *work)
{
	Dec d;
	UInt8 container, context, scan, kind;
	Boolean white;
	UInt16 n;

	d.w = work;
	n = Load(&d, text, len, &kind);
	return n ? Preamble(&d, n, info, &container, &context, &scan, &white) : kind;
}

UInt8 McoDecode(const Char *text, UInt16 len, McoInfo *info, UInt16 *pixels, UInt16 *tmp, UInt16 max, McoWork *work)
{
	Dec d;
	UInt8 kind;
	UInt16 n;

	d.w = work;
	n = Load(&d, text, len, &kind);
	return n ? Body(&d, n, info, pixels, tmp, max) : kind;
}

/* Bytes already in work: the header, then the container. */
static UInt8 Body(Dec *d, UInt16 n, McoInfo *info, UInt16 *pixels, UInt16 *tmp, UInt16 max)
{
	Rd *r = &d->r;
	UInt8 container, context, scan, kind, lowBits;
	Boolean white;
	UInt16 W, H, color;

	kind = Preamble(d, n, info, &container, &context, &scan, &white);
	if (kind != MCO_OK)
		return kind;
	W = info->width;
	H = info->height;
	if ((UInt32)W * H > max)
		return MCO_TOO_BIG;

	switch (container) {
	case C_BLOCK:
	case C_COMPACT_BLOCK:
		if (container == C_COMPACT_BLOCK)
			scan = SCAN_H;
		Block(d, tmp, W, H, context, scan, white, false, 0, NULL, 0);
		if (!r->err)
			Scatter(tmp, W, H, scan, pixels, W, 0, 0);
		break;
	case C_BOUNDS:
	case C_COMPACT_BOUNDS:
		BoundsBlock(d, pixels, tmp, W, H, context, scan, container == C_COMPACT_BOUNDS, white);
		break;
	case C_REGIONS:
	case C_COMPACT_REGIONS:
		Regions(d, pixels, tmp, W, H, context, container == C_COMPACT_REGIONS, white);
		break;
	case C_SOLID:
		if (white) {
			if (context != 0)
				FAIL(r);
			color = 0;
		} else {
			/* The colour's low 5 bits are the context, the rest follow. */
			lowBits = d->gbits < 5 ? d->gbits : 5;
			if (context >> lowBits)
				FAIL(r);
			color = context | (d->gbits > 5 ? (UInt16)Bits(r, d->gbits - 5) << 5 : 0);
			if (color >= d->psize)
				FAIL(r);
		}
		Fill(pixels, (UInt32)W * H, color);
		break;
	default:
		SolidRects(d, pixels, W, H, context, white);
		break;
	}
	return Finish(r) ? MCO_OK : MCO_INVALID;
}

/* Copies bytes into work for the decoder; false if they don't fit. */
static Boolean Take(Dec *d, const UInt8 *bytes, UInt16 n)
{
	UInt16 i;

	if (n > sizeof(d->w->bytes))
		return false;
	for (i = 0; i < n; i++)
		d->w->bytes[i] = bytes[i];
	return true;
}

UInt8 McoProbeData(const UInt8 *bytes, UInt16 n, McoInfo *info, McoWork *work)
{
	Dec d;
	UInt8 container, context, scan;
	Boolean white;

	d.w = work;
	if (!Take(&d, bytes, n))
		return MCO_INVALID;
	return Preamble(&d, n, info, &container, &context, &scan, &white);
}

UInt8 McoDecodeData(const UInt8 *bytes, UInt16 n, McoInfo *info, UInt16 *pixels, UInt16 *tmp, UInt16 max,
                    McoWork *work)
{
	Dec d;

	d.w = work;
	if (!Take(&d, bytes, n))
		return MCO_INVALID;
	return Body(&d, n, info, pixels, tmp, max);
}

UInt8 McoGrey(UInt8 profile, UInt16 ref)
{
	UInt16 start = kMcoGreyStart[profile & 15];
	UInt16 end = (profile & 15) == 15 ? sizeof(kMcoGrey) : kMcoGreyStart[(profile & 15) + 1];

	return start + ref < end ? kMcoGrey[start + ref] : 15;
}

UInt16 McoWhite(UInt8 profile)
{
	return kMcoWhite[profile & 15];
}

UInt16 McoBlack(UInt8 profile)
{
	return kMcoBlack[profile & 15];
}

UInt16 McoBase91(const Char *s, UInt16 n, UInt8 *out, UInt16 max, Boolean *ok)
{
	return Base91Decode(s, n, out, max, ok);
}
