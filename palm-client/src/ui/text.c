#include "text.h"
#include "fontmetrics.h"
#include "glyphs.h"

/* In the second code segment: see sections.h for the rules. */
static Char MapUnicode(UInt32 cp) VM_SECT2;
static UInt16 Alike(UInt32 cp) VM_SECT5;
static UInt32 EmojiCodepoint(UInt8 c) VM_SECT2;
static UInt16 WasSmiley(const Char *s, UInt16 smileys) VM_SECT2;
static Boolean PutUtf8(UInt32 cp, UInt8 *out, UInt16 *o, UInt16 outSize) VM_SECT2;

Boolean gTxtLarge = 0;

Int16 TxtSmallWidth(Char c)
{
	return gTxtLarge ? gLargeFontWidths[(UInt8)c] : gSmallFontWidths[(UInt8)c];
}

Int16 TxtWidth(const Char *s, UInt16 len, TxtWidthFn w)
{
	Int16 total = 0;
	UInt16 i;

	for (i = 0; i < len; i++)
		total += w(s[i]);
	return total;
}

UInt16 TxtFit(const Char *s, UInt16 len, Int16 maxW, TxtWidthFn w)
{
	Int16 used = 0;
	UInt16 i;

	for (i = 0; i < len; i++) {
		used += w(s[i]);
		if (used > maxW)
			break;
	}
	return i;
}

UInt16 TxtWrap(const Char *s, UInt16 len, Int16 maxW, TxtWidthFn w, UInt16 *consumed)
{
	UInt16 fit, brk, end, nl, i, any;
	Boolean inMention;

	/* a line break in the text ends the line there, if it comes before the wrap point */
	for (nl = 0; nl < len && s[nl] != '\n' && s[nl] != '\r'; nl++)
		;
	fit = TxtFit(s, nl, maxW, w);
	if (fit >= nl && nl < len) {
		*consumed = nl + 1;
		if (s[nl] == '\r' && nl + 1 < len && s[nl + 1] == '\n')
			(*consumed)++;              /* \r\n counts as one break */
		return nl;
	}

	if (fit >= len) {
		*consumed = len;
		return len;
	}
	if (fit == 0)
		fit = 1;    /* always make progress, even if one character is too wide */
	/*
	 * Break at the last space in the part that fits, but not inside a
	 * @[Name] mention (drawn as one chip) unless it's longer than the line.
	 */
	for (i = 0, any = 0, brk = 0, inMention = 0; i <= fit; i++) {
		if (s[i] == ' ' && i > 0) {
			any = i;
			if (!inMention)
				brk = i;
		} else if (s[i] == '@' && i + 1 < len && s[i + 1] == '[') {
			inMention = 1;
		} else if (s[i] == ']') {
			inMention = 0;
		}
	}
	if (brk == 0)
		brk = any;
	if (brk == 0)
		brk = fit;  /* one word longer than the line: break it */
	end = brk;
	while (end > 0 && s[end - 1] == ' ')
		end--;
	while (brk < len && s[brk] == ' ')
		brk++;
	*consumed = brk;
	return end;
}

void TxtFormatAge(Char *out, UInt32 seconds)
{
	UInt32 v;
	Char unit;
	Char digits[12];
	UInt16 n = 0, i = 0;

	if (seconds < 60) {
		out[0] = 'n'; out[1] = 'o'; out[2] = 'w'; out[3] = 0;
		return;
	}
	if (seconds < 3600UL)            { v = seconds / 60;        unit = 'm'; }
	else if (seconds < 86400UL)      { v = seconds / 3600;      unit = 'h'; }
	else if (seconds < 31536000UL)   { v = seconds / 86400;     unit = 'd'; }
	else                             { v = seconds / 31536000UL; unit = 'y'; }
	do {
		digits[n++] = (Char)('0' + v % 10);
		v /= 10;
	} while (v);
	while (n)
		out[i++] = digits[--n];
	out[i++] = unit;
	out[i] = 0;
}

void TxtFormatSnr(Char *out, Int8 quarterDb)
{
	Int16 q = quarterDb;
	Int16 db = (q >= 0 ? q + 2 : q - 2) / 4;     /* round half away from zero */
	UInt16 i = 0, n = 0;
	Char digits[4];
	Int16 a = db < 0 ? -db : db;

	if (db > 0)
		out[i++] = '+';
	else if (db < 0)
		out[i++] = '-';
	do {
		digits[n++] = (Char)('0' + a % 10);
		a /= 10;
	} while (a);
	while (n)
		out[i++] = digits[--n];
	out[i++] = 'd';
	out[i++] = 'B';
	out[i] = 0;
}

UInt16 TxtSplitSender(const Char *text, UInt16 len)
{
	UInt16 i;

	for (i = 0; i < len && i <= VM_NAME_MAX; i++) {
		if (text[i] == ':')
			return (i > 0 && i + 1 < len && text[i + 1] == ' ') ? i : 0;
	}
	return 0;
}

/*
 * Unicode beyond Latin-1 to what the small font can show: the UI symbols it
 * has (arrows, check marks, node-type marks), ASCII for typographic quotes and
 * dashes, a smiley for any emoji. Returns 0 for characters to drop and '?' for
 * anything else. Alike is asked first.
 */
static Char MapUnicode(UInt32 cp)
{
	UInt16 i;

	if (cp >= 0x1F3FB && cp <= 0x1F3FF)
		return 0;                                       /* skin tones: the plain emoji */
	if (cp == 0x20E3 || cp == 0x2640 || cp == 0x2642 || (cp >= 0xE0020 && cp <= 0xE007F))
		return 0;                                       /* keycap: just the digit; the gender of a person; flag tags */
	if (cp >= 0x1F1E6 && cp <= 0x1F1FF)
		return (Char)('A' + (cp - 0x1F1E6));            /* a flag is its country's two letters */
	/* the emoji with their own glyph (tools/gen_font.py); the rest get GLYPH_EMOJI */
	if (cp < 0x10000 || (cp >> 16) == 1)
		for (i = 0; i < VM_EMOJI_CPS; i++)
			if (gEmojiCps[i] == (UInt16)cp && (cp >= 0x10000) == (gEmojiCps[i] >= 0xF000))
				return (Char)gEmojiGlyphs[i];
	if ((cp >= 0x1F000 && cp <= 0x1FAFF) || (cp >= 0x2600 && cp <= 0x27BF && cp != 0x2605 &&
	     cp != 0x2713 && cp != 0x2714 && cp != 0x2717 && cp != 0x2718 && cp != 0x2705 && cp != 0x274C))
		return GLYPH_EMOJI;
	switch (cp) {
	case 0x2018: case 0x2019: case 0x201A: case 0x2032: return '\'';
	case 0x201C: case 0x201D: case 0x201E: case 0x2033: return '"';
	case 0x2010: case 0x2011: case 0x2012: case 0x2013: case 0x2014: case 0x2015: case 0x2212: return '-';
	case 0x2022: case 0x25CF: case 0x26AB: return GLYPH_COMPANION;
	case 0x2026: return GLYPH_ELLIPSIS;
	case 0x2190: return GLYPH_LEFT;
	case 0x2192: return GLYPH_RIGHT;
	case 0x2191: return GLYPH_UP;
	case 0x2193: return GLYPH_DOWN;
	case 0x2039: return GLYPH_BACK;
	case 0x203A: return GLYPH_FORWARD;
	case 0x2605: case 0x2B50: return GLYPH_SELF;
	case 0x2713: case 0x2714: case 0x2705: return GLYPH_ACKED;
	case 0x2717: case 0x2718: case 0x274C: return GLYPH_FAILED;
	case 0x25B2: case 0x25B3: return GLYPH_REPEATER;
	case 0x25A0: case 0x25A1: return GLYPH_ROOM;
	case 0x25C9: return GLYPH_SENSOR;
	case 0x25CB: return GLYPH_UNKNOWN;
	case 0x2500: case 0x2501: return GLYPH_RULE;
	case 0x2502: case 0x2503: return '|';
	default: return '?';
	}
}

#define DROP       0xFFFF
#define ONE(c)     ((UInt16)(UInt8)(c))
#define TWO(a, b)  ((UInt16)(((UInt16)(UInt8)(a) << 8) | (UInt8)(b)))

/*
 * What people write for its looks, as the nearest the font has: one character,
 * or two (the first in the high byte). DROP if it isn't meant to be seen; 0 if
 * it isn't one of these.
 */
static UInt16 Alike(UInt32 cp)
{
	UInt16 c;

	/* variation selectors (some app hides data in them), joiners, text direction, accents to put on a letter */
	if ((cp >= 0xFE00 && cp <= 0xFE0F) || (cp >= 0xE0100 && cp <= 0xE01EF) || (cp >= 0x200B && cp <= 0x200F) ||
	    (cp >= 0x202A && cp <= 0x202E) || (cp >= 0x2060 && cp <= 0x206F) || cp == 0xFEFF ||
	    (cp >= 0x0300 && cp <= 0x036F))
		return DROP;
	/* bold, script and other letters made for mathematics: the alphabet over and over, then the digits */
	if (cp >= 0x1D400 && cp <= 0x1D6A3) {
		c = (UInt16)(cp - 0x1D400) % 52;
		return ONE(c < 26 ? 'A' + c : 'a' + (c - 26));
	}
	if (cp >= 0x1D7CE && cp <= 0x1D7FF)
		return ONE('0' + (UInt16)(cp - 0x1D7CE) % 10);
	if (cp == 0x1F31F)
		return ONE(GLYPH_SELF);
	if (cp > 0xFFFF)
		return 0;
	c = (UInt16)cp;
	if (c >= 0xFF01 && c <= 0xFF5E)
		return ONE(c - 0xFEE0);                         /* full width */
	if (c == 0x3000 || (c >= 0x2000 && c <= 0x200A) || c == 0x202F || c == 0x205F)
		return ONE(' ');
	switch (c) {
	case 0x2606: case 0x22C6: case 0x2B51: case 0x2B52: case 0x2726: case 0x2727: return ONE(GLYPH_SELF);
	case 0x2122: return TWO('T', 'M');
	case 0x203C: return TWO('!', '!');
	case 0x2047: return TWO('?', '?');
	case 0x2048: return TWO('?', '!');
	case 0x2049: return TWO('!', '?');
	case 0x2194: return TWO(GLYPH_LEFT, GLYPH_RIGHT);
	case 0x2195: return TWO(GLYPH_UP, GLYPH_DOWN);
	case 0x2B05: return ONE(GLYPH_LEFT);
	case 0x2B06: return ONE(GLYPH_UP);
	case 0x2B07: case 0x25BC: case 0x25BE: return ONE(GLYPH_DOWN);
	case 0x27A1: case 0x2B95: return ONE(GLYPH_RIGHT);
	case 0x25B6: case 0x25B8: case 0x25BA: return ONE(GLYPH_FORWARD);
	case 0x25C0: case 0x25C2: case 0x25C4: return ONE(GLYPH_BACK);
	case 0x25D0: case 0x25D1: case 0x25D2: case 0x25D3: case 0x25D4: case 0x25D5: case 0x2B24: return ONE(GLYPH_COMPANION);
	case 0x25EF: case 0x2B55: return ONE(GLYPH_UNKNOWN);
	case 0x25CE: case 0x2299: return ONE(GLYPH_SENSOR);
	case 0x25AA: case 0x25AB: case 0x25FB: case 0x25FC: case 0x25FD: case 0x25FE: case 0x2B1B: case 0x2B1C:
		return ONE(GLYPH_ROOM);
	case 0x23FE: return ONE(GLYPH_MOON);
	case 0x3030: case 0xFE35: return ONE('~');
	case 0x256D: case 0x256F: return ONE('/');
	case 0x256E: case 0x2570: return ONE('\\');
	}
	if (c == 0x231A || c == 0x231B || (c >= 0x23E9 && c <= 0x23FA))
		return ONE(GLYPH_EMOJI);                        /* watches, clocks, a player's buttons */
	if (c >= 0x250C && c <= 0x254B)
		return ONE('+');                                /* the corners and crossings of line drawings */
	return 0;
}

UInt16 TxtUtf8ToPalm(const UInt8 *in, UInt16 inLen, Char *out, UInt16 outSize)
{
	UInt16 i = 0, o = 0;
	Boolean emoji = 0, joined = 0;          /* after an emoji; after an emoji and a joiner */

	if (outSize == 0)
		return 0;
	while (i < inLen && o + 1 < outSize) {
		UInt8 b = in[i];
		UInt32 cp;
		UInt16 extra, k;

		if (b < 0x80) {
			if (!TxtIsSymbol((Char)b))      /* the control characters' codes are emoji in the fonts */
				out[o++] = (Char)b;
			emoji = joined = 0;
			i++;
			continue;
		}
		if ((b & 0xE0) == 0xC0)      { cp = b & 0x1F; extra = 1; }
		else if ((b & 0xF0) == 0xE0) { cp = b & 0x0F; extra = 2; }
		else if ((b & 0xF8) == 0xF0) { cp = b & 0x07; extra = 3; }
		else {                          /* stray continuation or invalid byte */
			out[o++] = '?';
			i++;
			continue;
		}
		for (k = 1; k <= extra; k++) {
			if (i + k >= inLen || (in[i + k] & 0xC0) != 0x80)
				break;
			cp = (cp << 6) | (in[i + k] & 0x3F);
		}
		if (k <= extra) {               /* truncated sequence */
			out[o++] = '?';
			i += k;
			continue;
		}
		i += 1 + extra;
		if (cp >= 0xA0 && cp <= 0xFF) {
			out[o++] = (Char)cp;
			emoji = joined = 0;
		} else {
			UInt16 like = Alike(cp);
			Char c = like == DROP ? 0 : like ? (Char)like : MapUnicode(cp);

			if (like != DROP && like > 0xFF && !joined && o + 2 < outSize)
				out[o++] = (Char)(like >> 8);
			else if (like != DROP && like > 0xFF)
				c = (Char)(like >> 8);

			/* emoji joined into one (a person and a laptop, say): the first stands for it */
			if (c && !joined)
				out[o++] = c;
			if (cp == 0x200D)
				joined = emoji;
			else if (c) {
				emoji = TxtIsEmoji(c);
				joined = 0;
			}
		}
	}
	out[o] = 0;
	return o;
}

void TxtUtf8NameToPalm(Char *name, UInt16 size)
{
	Char tmp[48];
	UInt16 len = 0;

	if (size > sizeof(tmp))
		size = sizeof(tmp);
	while (len < size - 1 && name[len])
		len++;
	TxtUtf8ToPalm((const UInt8 *)name, len, tmp, size);
	for (len = 0; len < size && (name[len] = tmp[len]) != 0; len++)
		;
}

/* Windows-1252 0x80-0x9F to Unicode (0 = unused slot). */
static UInt16 kCp1252[32] = {   /* not const: sections.h */
	0x20AC, 0, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021,
	0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0, 0x017D, 0,
	0, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
	0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0, 0x017E, 0x0178
};

/* The code point an emoji glyph is sent as, 0 if c isn't one. */
static UInt32 EmojiCodepoint(UInt8 c)
{
	UInt16 i;

	for (i = 0; i < VM_EMOJI_CPS; i++)
		if (gEmojiGlyphs[i] == c)
			return gEmojiCps[i] >= 0xF000 ? 0x10000UL + gEmojiCps[i] : gEmojiCps[i];
	return 0;
}

Boolean TxtIsSymbol(Char c)
{
	UInt8 u = (UInt8)c;

	return (u >= 0x7F && u < 0xA0) || (u < ' ' && u != 0 && u != '\t' && u != '\n' && u != '\r');
}

Boolean TxtIsEmoji(Char c)
{
	return c == GLYPH_EMOJI || EmojiCodepoint((UInt8)c) != 0;
}

#define ELLIPSIS ((Char)0x85)

Int16 TxtTitle(const Char *name, Int16 maxW, TxtWidthFn text, TxtWidthFn emoji, Char *out, UInt16 size,
               TxtMark *marks, UInt16 max, UInt16 *count)
{
	Int16 space = text(' '), dots = text(ELLIPSIS), w, x = 0, endX = 0;
	UInt16 n = 0, chars, k, end = 0, endMarks = 0;

	*count = 0;
	/* end: the last place the ellipsis would fit, should the rest not */
	for (; *name; name++) {
		if (x + dots <= maxW && n + 2 <= size) {
			end = n;
			endX = x;
			endMarks = *count;
		}
		if (TxtIsEmoji(*name)) {
			w = emoji(*name);
			chars = (UInt16)((w + space - 1) / space);
		} else {
			w = text(*name);
			chars = 1;
		}
		if (x + (TxtIsEmoji(*name) ? (Int16)chars * space : w) > maxW || n + chars + 1 > size ||
		    (TxtIsEmoji(*name) && *count == max)) {
			out[end] = ELLIPSIS;
			out[end + 1] = 0;
			*count = endMarks;
			return endX + dots;
		}
		if (TxtIsEmoji(*name)) {
			marks[*count].c = *name;
			marks[(*count)++].x = x + ((Int16)chars * space - w) / 2;
			for (k = 0; k < chars; k++)
				out[n++] = ' ';
			x += (Int16)chars * space;
		} else {
			out[n++] = *name;
			x += w;
		}
	}
	out[n] = 0;
	return x;
}

/* One emoji of a name, or its country's two letters for a flag: what one or two GLYPH_EMOJI stood for. */
static UInt16 WasSmiley(const Char *s, UInt16 smileys)
{
	if (EmojiCodepoint((UInt8)s[0]))
		return 1;
	return smileys >= 2 && s[0] >= 'A' && s[0] <= 'Z' && s[1] >= 'A' && s[1] <= 'Z' ? 2 : 0;
}

Boolean TxtSameName(const Char *was, const Char *now)
{
	UInt16 n;

	while (*was) {
		if (*was == *now) {
			was++;
			now++;
			continue;
		}
		if (*was != GLYPH_EMOJI)
			return 0;
		n = WasSmiley(now, was[1] == GLYPH_EMOJI ? 2 : 1);
		if (!n)
			return 0;
		was += n;
		now += n;
	}
	return *now == 0;
}

/* Appends cp as UTF-8; false if it doesn't fit. */
static Boolean PutUtf8(UInt32 cp, UInt8 *out, UInt16 *o, UInt16 outSize)
{
	UInt16 n = cp < 0x80 ? 1 : cp < 0x800 ? 2 : cp < 0x10000 ? 3 : 4, k;

	if (*o + n > outSize)
		return 0;
	if (n == 1) {
		out[(*o)++] = (UInt8)cp;
		return 1;
	}
	/* lead byte: 110xxxxx, 1110xxxx or 11110xxx */
	out[(*o)++] = (UInt8)((0xF00 >> n) | (cp >> (6 * (n - 1))));
	for (k = n - 1; k > 0; k--)
		out[(*o)++] = (UInt8)(0x80 | ((cp >> (6 * (k - 1))) & 0x3F));
	return 1;
}

UInt16 TxtPalmToUtf8(const Char *in, UInt16 inLen, UInt8 *out, UInt16 outSize)
{
	UInt16 i, o = 0;

	for (i = 0; i < inLen; i++) {
		UInt8 c = (UInt8)in[i];
		UInt32 cp = c;

		if (TxtIsSymbol((Char)c)) {
			cp = EmojiCodepoint(c);
			if (!cp)
				cp = c < 0x80 ? '?' : kCp1252[c - 0x80] ? kCp1252[c - 0x80] : '?';
		}
		if (!PutUtf8(cp, out, &o, outSize))
			return 0;
		/* these are text symbols without the selector: the red heart is U+2764 U+FE0F */
		if ((cp == 0x2764 || cp == 0x2600 || cp == 0x2601 || cp == 0x2618 || cp == 0x26A0 || cp == 0x2744 ||
		     cp == 0x1F327) && !PutUtf8(0xFE0F, out, &o, outSize))
			return 0;
	}
	return o;
}

/* Arithmetic, not a digit table: a static table here sits outside vmcode2
 * and read as garbage on the Visor (sections.h). */
static Char HexDigit(UInt8 d) VM_SECT2;
static Char HexDigit(UInt8 d)
{
	return (Char)(d < 10 ? '0' + d : 'a' + d - 10);
}

void TxtHex(const UInt8 *bytes, UInt16 n, Char *out)
{
	UInt16 i;

	for (i = 0; i < n; i++) {
		*out++ = HexDigit(bytes[i] >> 4);
		*out++ = HexDigit(bytes[i] & 15);
	}
	*out = 0;
}
