#include "map_geo.h"
#include "map_rows.h"

/* Symbols: a change up to 3 pixels either side of the one above is 0-6 (3: right under it) */
#define SYM_PASS   7      /* the change above has none here */
#define SYM_OTHER  8      /* a change spelt out: how far, then to which grey */
#define SYM_REPEAT 9      /* at a row's start: the same as the row above */
/* Tables: 0-8 after that symbol, then */
#define TAB_ROW    9      /* a row's start */
#define TAB_REPEAT 10     /* a row's start after a repeated one */
#define TAB_LEN    11
#define TAB_GREY   12     /* + the grey before the change */
#define LEN_LONG   30     /* a byte follows with the length */

#define ROW_BYTES  (VM_MAP_TILE / 4)

typedef struct {
	const UInt8 *src, *end, *codes;
	UInt32 bits;          /* the next ones, from the top */
	Int16  n;             /* how many of them there are */
	UInt16 past;          /* zero bytes added after the end */
} BitReader;

/* A row's changes: where, and to which grey. The last is at VM_MAP_TILE. */
typedef struct {
	UInt8 at[VM_MAP_TILE + 1], grey[VM_MAP_TILE + 1];
} Changes;

static void Refill(BitReader *b) VM_SECT7;
static UInt8 Symbol(BitReader *b, UInt16 table, Boolean *ok) VM_SECT7;
static void Fill(UInt8 *row, UInt16 from, UInt16 to, UInt8 grey) VM_SECT7;

static void Refill(BitReader *b)
{
	while (b->n <= 24) {
		if (b->src < b->end)
			b->bits |= (UInt32)*b->src++ << (24 - b->n);
		else
			b->past++;
		b->n += 8;
	}
}

static UInt8 Symbol(BitReader *b, UInt16 table, Boolean *ok)
{
	const UInt8 *e;

	if (b->n < 8)
		Refill(b);
	e = b->codes + (table << 9) + ((UInt16)(b->bits >> 24) << 1);
	if (!e[1])
		*ok = 0;
	b->bits <<= e[1];
	b->n -= e[1];
	return e[0];
}

/* Pixels from .. to - 1 of a row that's white so far. */
static void Fill(UInt8 *row, UInt16 from, UInt16 to, UInt8 grey)
{
	UInt8 v = (UInt8)(grey * 0x55), first, last;
	UInt8 *p = row + (from >> 2), *q = row + (to >> 2);

	first = (UInt8)(0xFF >> ((from & 3) << 1));
	last = (UInt8)~(0xFF >> ((to & 3) << 1));
	if (p == q) {
		*p |= v & first & last;
		return;
	}
	*p++ |= v & first;
	while (p < q)
		*p++ = v;
	if (last)
		*p |= v & last;
}

Boolean VmMapUnpackRows(const UInt8 *src, UInt32 srcLen, const UInt8 *codes, UInt8 *dst)
{
	Changes one, two, *above = &one, *cur = &two, *t;
	BitReader b;
	Boolean ok = 1;
	UInt16 row, i, table = TAB_ROW, n;
	UInt8 s, grey, to, *aAt, *cAt, *cGrey;
	const UInt8 *aGrey;
	Int16 a, at;

	b.src = src;
	b.end = src + srcLen;
	b.codes = codes;
	b.bits = 0;
	b.n = 0;
	b.past = 0;
	one.at[0] = VM_MAP_TILE;            /* the row above the first is white */
	one.grey[0] = 0;
	for (row = 0; row < VM_MAP_TILE; row++, dst += ROW_BYTES) {
		s = Symbol(&b, table, &ok);
		if (!ok)
			return 0;
		if (s == SYM_REPEAT) {
			if (row)
				for (i = 0; i < ROW_BYTES; i++)
					dst[i] = (dst - ROW_BYTES)[i];
			else
				for (i = 0; i < ROW_BYTES; i++)
					dst[i] = 0;
			table = TAB_REPEAT;
			continue;
		}
		for (i = 0; i < ROW_BYTES; i++)
			dst[i] = 0;
		aAt = above->at;
		aGrey = above->grey;
		cAt = cur->at;
		cGrey = cur->grey;
		a = -1;
		grey = 0;
		n = 0;
		for (;;) {
			/* the next change above that's further on, and to another grey */
			while (*aAt != VM_MAP_TILE && ((Int16)*aAt <= a || *aGrey == grey)) {
				aAt++;
				aGrey++;
			}
			if (s == SYM_PASS) {
				if (*aAt == VM_MAP_TILE)
					return 0;
				aAt++;
				aGrey++;
			} else {
				if (s < SYM_PASS) {
					at = (Int16)*aAt + s - 3;
					if (*aAt == VM_MAP_TILE) {
						if (s != 3)
							return 0;
						break;                  /* the row's end */
					}
					to = *aGrey;
				} else if (s == SYM_OTHER) {
					at = Symbol(&b, TAB_LEN, &ok);
					if (at == LEN_LONG) {
						if (b.n < 8)
							Refill(&b);
						at = (UInt8)(b.bits >> 24);
						b.bits <<= 8;
						b.n -= 8;
					}
					at += a < 0 ? 0 : a;
					to = Symbol(&b, TAB_GREY + grey, &ok);
				} else {
					return 0;
				}
				if (!ok || at <= a || at >= VM_MAP_TILE || to > 3 || to == grey)
					return 0;
				if (grey)
					Fill(dst, a, at, grey);
				*cAt++ = (UInt8)at;
				*cGrey++ = to;
				a = at;
				grey = to;
				/* changes passed over that are still ahead count again */
				while (aAt > above->at && (Int16)aAt[-1] > a) {
					aAt--;
					aGrey--;
				}
			}
			s = Symbol(&b, s, &ok);
			if (!ok)
				return 0;
		}
		if (grey)
			Fill(dst, a, VM_MAP_TILE, grey);
		*cAt = VM_MAP_TILE;
		*cGrey = 0;
		t = above;
		above = cur;
		cur = t;
		table = TAB_ROW;
	}
	n = (UInt16)(b.n - (Int16)(b.past << 3));     /* what's left over: under a byte, all of it read */
	return b.src == b.end && n < 8;
}
