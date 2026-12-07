/*
 * MCOtxt v1 decoding (mcotxt.h): MCOtxtCodec.decode.
 */
#include "mcotxt.h"
#include "mcotxt_tab.h"

#ifndef __palmos__
#ifndef true
#define true  1
#define false 0
#endif
#endif

#define NONE_LANG   0xFF
#define CTX_START   0
#define CTX_PUNCT   1
#define CTX_SYMBOL  2

typedef struct {
	const UInt8 *b;
	UInt32 pos, end;
	UInt8  why;              /* the first failure, or 0 */
	UInt32 *runes;
	UInt16 max, count;
} Txt;

static UInt32  TBits(Txt *t, UInt16 n) VM_SECT7;
static UInt16  HeaderField(Txt *t) VM_SECT7;
static void    Put(Txt *t, UInt32 rune) VM_SECT7;
static void    Utf8(Txt *t, UInt16 n, Boolean all) VM_SECT7;
static Int16   SymbolIndex(UInt8 lang, UInt16 rune) VM_SECT7;

/* MSB first within the stream, each bit where v4 put it (LSB first in its byte). */
static UInt32 TBits(Txt *t, UInt16 n)
{
	UInt32 v = 0;

	if (t->why)
		return 0;
	if (t->end - t->pos < n) {
		t->why = MCO_INVALID;            /* unexpectedEnd */
		return 0;
	}
	while (n--) {
		v = (v << 1) | ((t->b[t->pos >> 3] >> (t->pos & 7)) & 1);
		t->pos++;
	}
	return v;
}

/* Three bits, or 7 and eight more bits of value - 7. */
static UInt16 HeaderField(Txt *t)
{
	UInt16 v = (UInt16)TBits(t, 3);

	return v == 7 ? (UInt16)(7 + TBits(t, 8)) : v;
}

static void Put(Txt *t, UInt32 rune)
{
	if (t->runes && t->count < t->max)
		t->runes[t->count] = rune;
	if (t->count < 0xFFFF)
		t->count++;
}

/*
 * n bytes of strict UTF-8 (Dart's utf8.decode: no overlong forms, surrogates
 * or truncation, and a byte order mark at the start dropped), or with all,
 * every byte left in the stream.
 */
static void Utf8(Txt *t, UInt16 n, Boolean all)
{
	UInt32 cp = 0, min = 0;
	UInt16 need = 0;
	Boolean first = true;
	UInt8 c;

	if (all)
		n = (UInt16)((t->end - t->pos) / 8);
	while (n-- && !t->why) {
		c = (UInt8)TBits(t, 8);
		if (t->why)
			return;
		if (need) {
			if ((c & 0xC0) != 0x80)
				break;
			cp = (cp << 6) | (c & 0x3F);
			/* the second byte decides overlong forms, surrogates and the top */
			if (--need == 0) {
				if (cp < min || (cp >= 0xD800 && cp <= 0xDFFF) || cp > 0x10FFFF)
					break;
				if (cp != 0xFEFF || !first)
					Put(t, cp);
				first = false;
			}
			continue;
		}
		if (c < 0x80) {
			Put(t, c);
			first = false;
		} else if (c >= 0xC2 && c <= 0xDF) {
			cp = c & 0x1F;
			need = 1;
			min = 0x80;
		} else if (c >= 0xE0 && c <= 0xEF) {
			cp = c & 0x0F;
			need = 2;
			min = 0x800;
		} else if (c >= 0xF0 && c <= 0xF4) {
			cp = c & 0x07;
			need = 3;
			min = 0x10000;
		} else {
			break;
		}
	}
	if (!t->why && (need || n != 0xFFFF))
		t->why = MCO_INVALID;            /* invalidUtf8Fallback / invalidRawUtf8 */
}

static Int16 SymbolIndex(UInt8 lang, UInt16 rune)
{
	UInt16 i, n = kTxtCount[lang][0] + kTxtCount[lang][1];

	for (i = 0; i < n; i++)
		if (kTxtSymbol[kTxtBase[lang] + i] == rune)
			return (Int16)i;
	return -1;
}

UInt8 McoTxtDecode(const UInt8 *bytes, UInt32 pos, UInt32 bitLen, UInt32 *runes, UInt16 max, UInt16 *count)
{
	Txt t;
	UInt8 langA, langB, cur, ctx = CTX_START, a, b;
	UInt16 prev = 0, rank, id, sym = 0;
	Int16 idx;
	Boolean shift = false, caps = false, symbol;
	const UInt8 *row;

	t.b = bytes;
	t.pos = pos;
	t.end = pos + bitLen;
	t.why = 0;
	t.runes = runes;
	t.max = max;
	t.count = 0;
	*count = 0;

	if (HeaderField(&t) != 1)
		return t.why ? t.why : MCO_IM4;             /* unknownVersion */
	id = HeaderField(&t);                            /* model generation */
	a = (UInt8)TBits(&t, 3);
	b = (UInt8)TBits(&t, 3);
	if (t.why)
		return t.why;
	if (a != 7) {
		langA = a;
		langB = b == 7 ? NONE_LANG : b;
	} else if (b == 1) {
		/* RAW_UTF8: no tables, so any generation */
		if (TBits(&t, 4) != 0 || (t.end - t.pos) % 8)
			return MCO_INVALID;
		Utf8(&t, 0, true);
		*count = t.count;
		return t.why ? t.why : MCO_OK;
	} else if (b != 0) {
		return MCO_INVALID;                              /* unsupportedExtendedHeader */
	} else {
		langA = (UInt8)TBits(&t, 8);
		langB = (UInt8)TBits(&t, 8);
		if (t.why)
			return t.why;
		if (langA >= TXT_LANGS || (langB != 255 && langB >= TXT_LANGS))
			return MCO_INVALID;                          /* unknownLanguage */
		if (langB == 255)
			langB = NONE_LANG;
	}
	if (id != 0)
		return MCO_IM4;                                  /* unsupportedModelGeneration */
	cur = langA;

	while (t.pos < t.end && !t.why) {
		symbol = false;
		if (TBits(&t, 1) == 0) {
			/* TOP4: 00, 010, 0110, 0111 */
			rank = TBits(&t, 1) == 0 ? 0 : (TBits(&t, 1) == 0 ? 1 : (TBits(&t, 1) == 0 ? 2 : 3));
			if (t.why)
				break;
			if (ctx == CTX_START)
				row = kTxtStart[cur];
			else if (ctx == CTX_PUNCT)
				row = kTxtPunctStart[cur];
			else if ((idx = SymbolIndex(cur, prev)) >= 0)
				row = &kTxtTop4[(kTxtBase[cur] + idx) * 4];
			else {
				t.why = MCO_INVALID;
				break;
			}
			sym = kTxtSymbol[kTxtBase[cur] + row[rank]];
			symbol = true;
		} else if (TBits(&t, 1) == 0) {
			id = (UInt16)TBits(&t, 5);
			if (!t.why && id >= kTxtCount[cur][0])
				t.why = MCO_INVALID;
			sym = kTxtSymbol[kTxtBase[cur] + (id < kTxtCount[cur][0] ? id : 0)];
			symbol = true;
		} else if (TBits(&t, 1) == 0) {
			if (shift) {
				t.why = MCO_INVALID;
				break;
			}
			id = (UInt16)TBits(&t, 5);
			if (t.why)
				break;
			sym = kTxtPunct[id];
			Put(&t, sym);
			/* _contextAfterPunctuationRune */
			if (sym == 0x20) {
				if (ctx != CTX_SYMBOL)
					ctx = CTX_START;
			} else if (sym == 0x0A) {
				ctx = CTX_START;
			} else {
				ctx = CTX_PUNCT;
			}
		} else if (TBits(&t, 1) == 0) {
			id = (UInt16)TBits(&t, 5);
			if (!t.why && id >= kTxtCount[cur][1])
				t.why = MCO_INVALID;
			sym = kTxtSymbol[kTxtBase[cur] + kTxtCount[cur][0] + (id < kTxtCount[cur][1] ? id : 0)];
			symbol = true;
		} else if (TBits(&t, 1) == 0) {
			if (shift)
				t.why = MCO_INVALID;
			shift = true;
		} else if (TBits(&t, 1) == 0) {
			if (shift || langB == NONE_LANG || (cur != langA && cur != langB)) {
				t.why = MCO_INVALID;
				break;
			}
			cur = cur == langA ? langB : langA;
			ctx = CTX_START;
		} else {
			if (shift) {
				t.why = MCO_INVALID;
				break;
			}
			switch (TBits(&t, 3)) {
			case 0:                                      /* SWITCH_OTHER_LANGUAGE */
				id = (UInt16)TBits(&t, 8);
				if (!t.why && id >= TXT_LANGS)
					t.why = MCO_INVALID;
				cur = (UInt8)id;
				ctx = CTX_START;
				break;
			case 1:                                      /* RESET_CONTEXT */
				ctx = CTX_START;
				break;
			case 2:                                      /* UTF8_RUN */
				id = (UInt16)(TBits(&t, 5) + 1);
				Utf8(&t, id, false);
				ctx = CTX_START;
				break;
			case 3:                                      /* TOGGLE_CASE_MODE */
				caps = !caps;
				break;
			default:
				t.why = MCO_INVALID;
				break;
			}
		}
		if (symbol && !t.why) {
			/* emitLanguageRune: SHIFT inverts one symbol's case, CAPS_MODE all of them */
			UInt16 up = kTxtUpper[kTxtBase[cur] + SymbolIndex(cur, sym)];

			if (shift && !up) {
				t.why = MCO_INVALID;
				break;
			}
			Put(&t, up && caps != shift ? up : sym);
			ctx = CTX_SYMBOL;
			prev = sym;
			shift = false;
		}
	}
	if (!t.why && shift)
		t.why = MCO_INVALID;                             /* ends after SHIFT */
	*count = t.count;
	return t.why ? t.why : MCO_OK;
}
