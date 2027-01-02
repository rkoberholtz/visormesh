/*
 * sq1 decoder (sq1.h). Follows meshseq's SPEC.md, revision 4, and its
 * reference decoder (decodeBytes in site/sq1-player.js) wherever the spec
 * leaves a detail open: a known block counts toward "twice" even when empty,
 * and the drums count toward the length only if a pattern the running order
 * plays has a hit.
 */
#include "sq1.h"
#include "mcoimg.h"     /* McoBase91, McoBase91Encode */

#ifndef __palmos__
#include <stddef.h>
#ifndef true
#define true  1
#define false 0
#endif
#endif

static Boolean ReadCount(const UInt8 *p, UInt16 end, UInt16 *i, UInt16 *n) VM_SECT6;
static void    VoiceStart(Sq1Voice *v, const UInt8 *p, UInt16 off, UInt16 len) VM_SECT6;
static Int8    VoiceNext(Sq1Voice *v, UInt8 *ev) VM_SECT6;
static Boolean ReadVoice(const UInt8 *p, UInt16 end, UInt16 *i, Sq1Voice *work, UInt8 k, Sq1Song *song,
                         UInt32 *longest) VM_SECT6;
static Boolean ReadPattern(const UInt8 *p, UInt16 end, UInt16 *i, UInt16 P, Boolean *hits) VM_SECT6;
static UInt32  NextCp(const UInt8 *p, UInt16 n, UInt16 *i) VM_SECT6;
static Boolean TrimCp(UInt32 cp) VM_SECT6;
static UInt16  PutCp(UInt32 cp, Char *out) VM_SECT6;
static void    CleanMessage(const UInt8 *p, UInt16 n, Char *out) VM_SECT6;
static Boolean TokenSpace(Char c) VM_SECT6;

#define SPAN        29
#define CODE_REP    30
#define CODE_TIE    31
#define MAX_EVENTS  65535UL
#define MAX_SECONDS 600UL
#define MESSAGE_CPS 40
#define NAME_MAX    32         /* datagram sender names are shown cut to this */
#define TEXT_MAX    300        /* the longest sq1 text taken: more than any message holds */

static const UInt8 kSteps[8] = { 1, 2, 3, 4, 6, 8, 12, 16 };

static Char gClean[TEXT_MAX];  /* Sq1TextBytes: the cleaned text */
static Char gEnc[TEXT_MAX];    /* ...and its bytes encoded back */

/* A 1-2 byte count (voices, blocks); false if it runs past end or is damaged. */
static Boolean ReadCount(const UInt8 *p, UInt16 end, UInt16 *i, UInt16 *n)
{
	UInt8 b;

	if (*i >= end)
		return false;
	b = p[(*i)++];
	if (!(b & 0x80)) {
		*n = b;
		return true;
	}
	if (*i >= end || (p[*i] & 0x80))
		return false;
	*n = (UInt16)((b & 0x7F) | ((UInt16)p[(*i)++] << 7));
	return true;
}

static void VoiceStart(Sq1Voice *v, const UInt8 *p, UInt16 off, UInt16 len)
{
	v->p = p;
	v->i = off;
	v->end = off + len;
	v->repLeft = 0;
	v->total = 0;
}

/* The voice's next event byte (never a repeat): 1, 0 at the end, -1 if damaged. */
static Int8 VoiceNext(Sq1Voice *v, UInt8 *ev)
{
	UInt8 b, b1, b2;
	UInt16 count, dist;

	if (!v->repLeft) {
		if (v->i >= v->end)
			return 0;
		b = v->p[v->i++];
		if ((b >> 3) != CODE_REP) {
			*ev = b;
			goto put;
		}
		if (v->i >= v->end)
			return -1;                   /* a repeat cut off */
		b1 = v->p[v->i++];
		if (!(b1 & 0x80)) {
			count = (UInt16)((((b & 7) << 1) | ((b1 >> 6) & 1)) + 2);
			dist = (UInt16)((b1 & 63) + 1);
		} else {
			if (v->i >= v->end)
				return -1;
			b2 = v->p[v->i++];
			count = (UInt16)((((b & 7) << 6) | ((b1 >> 1) & 63)) + 2);
			dist = (UInt16)((((UInt16)b1 & 1) << 8 | b2) + 1);
		}
		if (dist > v->total)
			return -1;                   /* reaches before the start */
		v->repLeft = count;
		v->repDist = dist;
	}
	*ev = v->ring[(UInt16)(v->total - v->repDist) & 511];
	v->repLeft--;
put:
	if (v->total >= MAX_EVENTS)
		return -1;
	v->ring[(UInt16)v->total & 511] = *ev;
	v->total++;
	return 1;
}

/*
 * A voice at *i (lowest, instrument, count, events): checked and expanded
 * to find its length, which raises *longest. The first voice with a note
 * becomes the one played.
 */
static Boolean ReadVoice(const UInt8 *p, UInt16 end, UInt16 *i, Sq1Voice *work, UInt8 k, Sq1Song *song,
                         UInt32 *longest)
{
	UInt16 n, off, off0 = *i;
	UInt8 lowest, ev;
	UInt32 steps = 0;
	Boolean notes = false;
	Int8 r;

	if (*i + 3 > end)
		return false;
	lowest = p[*i];
	if (lowest > 128 - SPAN)
		return false;
	*i += 2;
	if (!ReadCount(p, end, i, &n) || n > end - *i)
		return false;
	off = *i;
	*i += n;
	VoiceStart(work, p, off, n);
	while ((r = VoiceNext(work, &ev)) > 0) {
		steps += kSteps[ev & 7];
		if ((ev >> 3) && (ev >> 3) != CODE_TIE)
			notes = true;
	}
	if (r < 0)
		return false;
	if (steps > *longest)
		*longest = steps;
	if (notes && song->nParts < SQ1_VOICES) {
		Sq1Part *part = &song->parts[song->nParts++];

		part->number = k;
		part->instrument = p[off0 + 1] & 127;
		part->lowest = lowest;
		part->off = off;
		part->len = n;
		if (!song->voice)
			Sq1UseVoice(song, k);
	}
	return true;
}

Boolean Sq1UseVoice(Sq1Song *song, UInt8 number)
{
	UInt8 k;

	for (k = 0; k < song->nParts; k++) {
		if (song->parts[k].number != number)
			continue;
		song->voice = number;
		song->vOff = song->parts[k].off;
		song->vLen = song->parts[k].len;
		song->vLowest = song->parts[k].lowest;
		return true;
	}
	return false;
}

/* A drum pattern (sound mask, bitmaps of P steps); *hits is set if it has any hit. */
static Boolean ReadPattern(const UInt8 *p, UInt16 end, UInt16 *i, UInt16 P, Boolean *hits)
{
	UInt16 nb = (UInt16)((P + 7) / 8), s, k;
	UInt8 mask;

	if (*i >= end)
		return false;
	mask = p[(*i)++];
	for (k = 0; k < 8; k++) {
		if (!(mask & (1 << k)))
			continue;
		if (nb > end - *i)
			return false;
		for (s = 0; s < P; s++)
			if (p[*i + (s >> 3)] & (1 << (s & 7)))
				*hits = true;
		*i += nb;
	}
	return true;
}

Boolean Sq1Parse(const UInt8 *p, UInt16 n, Sq1Song *song, Sq1Voice *work)
{
	UInt16 i = 3, P, end, len, k;
	UInt32 longest = 0, slots = 0, seconds;
	UInt16 seen = 0;
	UInt8 type, kExtra = 0, played = 0, j;
	Boolean hits[8], arranged = false;

	for (k = 0; k < sizeof(*song); k++)
		((UInt8 *)song)[k] = 0;
	for (k = 0; k < 8; k++)
		hits[k] = false;
	if (n < 3 || n > SQ1_MAX_BYTES || (p[0] >> 4) != 4 || !(p[0] & 0x0F))
		return false;
	song->p = p;
	song->n = n;
	song->grid = p[0] & 0x0F;
	song->bpm = (UInt16)(p[1] + 40);
	song->barSteps = (UInt16)(4 * song->grid);
	if (p[2] & 8) {
		if (n < 4 || !p[3])
			return false;
		song->barSteps = p[i++];
	}
	P = (UInt16)((((p[2] >> 5) & 3) + 1) * song->barSteps);
	for (k = 0; k < 2; k++)
		if ((p[2] & (1 << k)) && !ReadVoice(p, n, &i, work, (UInt8)(k + 1), song, &longest))
			return false;
	song->patSteps = P;
	if (p[2] & 4) {
		song->pats[0] = (UInt8)i;
		song->nPats = 1;
		if (!ReadPattern(p, n, &i, P, &hits[0]))
			return false;
	}
	if (!(p[2] & 16) && i < n)
		return false;                        /* bytes after a core-only sequence */
	while ((p[2] & 16) && i < n) {
		if (i + 2 > n)
			return false;
		type = p[i++];
		if (type >= 1 && type <= 10) {
			if (seen & (1 << type))
				return false;
			seen |= 1 << type;
		}
		if (!ReadCount(p, n, &i, &len) || len > n - i)
			return false;
		end = i + len;
		if (type == 1 && len) {
			kExtra = p[i++];
			if (kExtra > 7)
				return false;
			for (j = 1; j <= kExtra; j++) {
				song->pats[j] = (UInt8)i;
				song->nPats = j + 1;
				if (!ReadPattern(p, end, &i, P, &hits[j]))
					return false;
			}
			song->orderOff = i;
			song->orderEnd = end;
			for (; i < end; i++) {
				j = p[i] >> 5;
				if (j > kExtra)
					j = 0;
				slots += (p[i] & 31) + 1;
				played |= 1 << j;
			}
			arranged = slots > 0;
		} else if (type == 2 && len) {
			UInt8 mask = p[i++];

			for (j = 0; j < 8; j++)
				if ((mask & (1 << j)) && !ReadVoice(p, end, &i, work, (UInt8)(j + 3), song, &longest))
					return false;
		} else if (type == 4) {
			while (i < end) {
				Boolean ignored = false;

				i++;                         /* which pattern */
				if (!ReadPattern(p, end, &i, P, &ignored))
					return false;
			}
		} else if (type == 5 && len) {
			if (p[i] >= 1 && p[i] < song->barSteps)
				song->pickup = p[i];
		} else if (type == 7) {
			CleanMessage(p + i, len, song->message);
		} else if (type == 8 && len) {
			if (p[i]) {
				song->swing = p[i] > 100 ? 100 : p[i];
				song->swing16 = len >= 2 && p[i + 1] == 1;
			}
		}
		i = end;                             /* unknown blocks, and data past what a type defines */
	}
	if (!arranged) {
		slots = 1;
		played = 1;
	}
	song->slots = slots;
	for (j = 0; j < 8; j++) {
		if (!(played & (1 << j)) || !hits[j])
			continue;
		song->drums = true;
		if ((UInt32)P * slots > longest)
			longest = (UInt32)P * slots;
	}
	song->length = longest;
	if (!longest || longest > MAX_SECONDS * song->bpm * song->grid / 60)
		return false;
	/* a pass under a second plays once, loop bit or not */
	seconds = longest * 60;
	song->loop = (p[2] & 128) && seconds >= (UInt32)song->bpm * song->grid;
	return true;
}

void Sq1NotesStart(const Sq1Song *song, Sq1Notes *it)
{
	VoiceStart(&it->v, song->p, song->vOff, song->vLen);
	it->step = 0;
	it->lowest = song->vLowest;
	it->havePend = false;
}

void Sq1PartStart(const Sq1Song *song, UInt8 part, Sq1Notes *it)
{
	VoiceStart(&it->v, song->p, song->parts[part].off, song->parts[part].len);
	it->step = 0;
	it->lowest = song->parts[part].lowest;
	it->havePend = false;
}

Boolean Sq1NextNote(Sq1Notes *it, UInt32 *start, UInt32 *len, UInt8 *pitch)
{
	UInt8 ev, code;

	for (;;) {
		if (it->havePend) {
			ev = it->pend;
			it->havePend = false;
		} else if (VoiceNext(&it->v, &ev) <= 0) {
			return false;
		}
		code = ev >> 3;
		if (!code || code == CODE_TIE) {     /* a rest, or a tie with nothing sounding */
			it->step += kSteps[ev & 7];
			continue;
		}
		*start = it->step;
		*pitch = (UInt8)(it->lowest + code - 1);
		*len = kSteps[ev & 7];
		it->step += *len;
		/* its ties: the note goes on */
		while (VoiceNext(&it->v, &ev) > 0) {
			if ((ev >> 3) != CODE_TIE) {
				it->pend = ev;
				it->havePend = true;
				break;
			}
			*len += kSteps[ev & 7];
			it->step += kSteps[ev & 7];
		}
		return true;
	}
}

UInt32 Sq1SwungTime(const Sq1Song *song, UInt32 step)
{
	UInt16 u, w = song->swing, lead = 0;
	UInt32 x;

	/* none on a triplet grid, or one coarser than what swings */
	if (!w || song->grid % 3 == 0 || song->grid % (song->swing16 ? 4 : 2))
		return step * 300;
	u = song->grid / (song->swing16 ? 4 : 2);
	if (song->pickup)
		lead = song->barSteps - song->pickup;   /* pairs count from the bar lines */
	x = (step + lead) % (2 * u);
	/* the second half of each pair starts w/300 of a half late and is squeezed to fit: x w or (2u - x) w later */
	return step * 300 + (x <= u ? x * w : (2 * u - x) * w);
}

/* ---- text ---- */

/* One code point of UTF-8 at *i, as WHATWG decodes: U+FFFD for each maximal bad sequence. */
static UInt32 NextCp(const UInt8 *p, UInt16 n, UInt16 *i)
{
	UInt8 b = p[(*i)++], lo = 0x80, hi = 0xBF;
	UInt16 need;
	UInt32 cp;

	if (b < 0x80)
		return b;
	if (b >= 0xC2 && b <= 0xDF) {
		need = 1;
		cp = b & 0x1F;
	} else if (b >= 0xE0 && b <= 0xEF) {
		need = 2;
		cp = b & 0x0F;
		if (b == 0xE0) lo = 0xA0;
		if (b == 0xED) hi = 0x9F;
	} else if (b >= 0xF0 && b <= 0xF4) {
		need = 3;
		cp = b & 0x07;
		if (b == 0xF0) lo = 0x90;
		if (b == 0xF4) hi = 0x8F;
	} else {
		return 0xFFFD;
	}
	while (need--) {
		if (*i >= n || p[*i] < lo || p[*i] > hi)
			return 0xFFFD;               /* the byte that broke it starts the next one */
		cp = (cp << 6) | (p[(*i)++] & 0x3F);
		lo = 0x80;
		hi = 0xBF;
	}
	return cp;
}

/* What the message's trim removes (what's left of JavaScript's after cleaning). */
static Boolean TrimCp(UInt32 cp)
{
	return cp == 0x20 || cp == 0xA0 || cp == 0x1680 || (cp >= 0x2000 && cp <= 0x200A) || cp == 0x202F ||
	       cp == 0x205F || cp == 0x3000;
}

static UInt16 PutCp(UInt32 cp, Char *out)
{
	if (cp < 0x80) {
		out[0] = (Char)cp;
		return 1;
	}
	if (cp < 0x800) {
		out[0] = (Char)(0xC0 | (cp >> 6));
		out[1] = (Char)(0x80 | (cp & 0x3F));
		return 2;
	}
	if (cp < 0x10000) {
		out[0] = (Char)(0xE0 | (cp >> 12));
		out[1] = (Char)(0x80 | ((cp >> 6) & 0x3F));
		out[2] = (Char)(0x80 | (cp & 0x3F));
		return 3;
	}
	out[0] = (Char)(0xF0 | (cp >> 18));
	out[1] = (Char)(0x80 | ((cp >> 12) & 0x3F));
	out[2] = (Char)(0x80 | ((cp >> 6) & 0x3F));
	out[3] = (Char)(0x80 | (cp & 0x3F));
	return 4;
}

/*
 * The type 7 message cleaned as the spec says: breaks become spaces, controls
 * and direction marks go, runs of spaces become one, trimmed, 40 code points.
 * Done in one pass: the cut at 40 and the trim at the end give the same result.
 */
static void CleanMessage(const UInt8 *p, UInt16 n, Char *out)
{
	UInt16 i = 0, o = 0, keep = 0, cps = 0;
	UInt32 cp, last = 0;

	while (i < n && cps < MESSAGE_CPS) {
		cp = NextCp(p, n, &i);
		if ((cp >= 0x09 && cp <= 0x0D) || cp == 0x2028 || cp == 0x2029)
			cp = 0x20;
		else if (cp < 0x20 || (cp >= 0x7F && cp <= 0x9F) || cp == 0x061C || cp == 0x200E || cp == 0x200F ||
		         (cp >= 0x202A && cp <= 0x202E) || (cp >= 0x2066 && cp <= 0x2069) || cp == 0xFEFF)
			continue;
		if (cp == 0x20 && last == 0x20)
			continue;
		if (!o && TrimCp(cp))
			continue;
		o += PutCp(cp, out + o);
		cps++;
		last = cp;
		if (!TrimCp(cp))
			keep = o;
	}
	out[keep] = 0;
}

/* What ends an sq1 string in a message, in the Visor's character set (0xA0: no-break space). */
static Boolean TokenSpace(Char c)
{
	UInt8 u = (UInt8)c;

	return (u >= 0x09 && u <= 0x0D) || u == 0x20 || u == 0xA0;
}

UInt16 Sq1TextBytes(const Char *text, UInt16 len, UInt8 *out, UInt16 max)
{
	UInt16 i, o = 0, n, e;
	UInt8 u;
	Boolean ok;

	/* what keyboards and chat apps do, as it arrives in Windows-1252: curly quotes, "...", spaces */
	for (i = 0; i < len; i++) {
		u = (UInt8)text[i];
		if ((u >= 0x09 && u <= 0x0D) || (u >= 0x1C && u <= 0x20) || u == 0xA0)
			continue;
		if (o + 3 > TEXT_MAX)
			return 0;
		if (u == 0x84 || u == 0x93 || u == 0x94) {
			gClean[o++] = '"';
		} else if (u == 0x85) {
			gClean[o++] = '.';
			gClean[o++] = '.';
			gClean[o++] = '.';
		} else {
			gClean[o++] = (Char)u;
		}
	}
	if (o <= 4 || gClean[0] != 's' || gClean[1] != 'q' || gClean[2] != '1' || gClean[3] != ':')
		return 0;
	n = McoBase91(gClean + 4, o - 4, out, max, &ok);
	if (!ok || !n)
		return 0;
	/* canonical: the bytes must encode back to exactly this text */
	e = McoBase91Encode(out, n, gEnc, TEXT_MAX);
	if (e != o - 4)
		return 0;
	for (i = 0; i < e; i++)
		if (gEnc[i] != gClean[4 + i])
			return 0;
	return n;
}

Boolean Sq1Find(const Char *text, UInt16 len, UInt8 *out, UInt16 max, Sq1Song *song, Sq1Voice *work,
                UInt16 *tokStart, UInt16 *tokLen)
{
	UInt16 i, e, n, t;
	Char c;

	for (i = 0; i + 4 <= len; i++) {
		if (i && !TokenSpace(text[i - 1]))
			continue;
		if (text[i] != 's' || text[i + 1] != 'q' || text[i + 2] != '1' || text[i + 3] != ':')
			continue;
		for (e = i; e < len && !TokenSpace(text[e]); e++)
			;
		/* as it is, then without a sentence's punctuation */
		for (t = 0; t < 2; t++) {
			if (t) {
				c = text[e - 1];
				if (c != '.' && c != ',' && c != ')' && c != '!' && c != '?' && c != ':' && c != '"')
					break;
				e--;
			}
			n = Sq1TextBytes(text + i, e - i, out, max);
			if (n && Sq1Parse(out, n, song, work)) {
				*tokStart = i;
				*tokLen = e - i;
				return true;
			}
		}
	}
	return false;
}

UInt16 Sq1TextFromData(const UInt8 *data, UInt16 len, Char *out, UInt16 max)
{
	UInt16 i = 1, nameLen, keep, o = 0, n;
	UInt8 fmt;

	if (!len)
		return 0;
	nameLen = data[0] & 0x7F;
	if (data[0] & 0x80) {
		if (len < 2 || (data[1] & 0x80) || !data[1])
			return 0;
		nameLen |= (UInt16)data[1] << 7;
		i = 2;
	}
	if (nameLen > 64 || i + nameLen >= len)
		return 0;
	fmt = data[i + nameLen];
	if ((fmt >> 4) != 4 || len < i + nameLen + 1 + 4 + 1)
		return 0;                            /* another app's format, or cut off */
	if ((data[i + nameLen + 5] >> 4) != (fmt & 0x0F))
		return 0;
	/* the name, cut to 32 bytes on a character boundary, as "Name: " */
	keep = nameLen > NAME_MAX ? NAME_MAX : nameLen;
	if (keep < nameLen)
		while (keep && (data[i + keep] & 0xC0) == 0x80)
			keep--;
	if (keep + 2 + 4 > max)
		return 0;
	if (keep) {
		for (; o < keep; o++)
			out[o] = (Char)data[i + o];
		out[o++] = ':';
		out[o++] = ' ';
	}
	out[o++] = 's';
	out[o++] = 'q';
	out[o++] = '1';
	out[o++] = ':';
	i += nameLen + 5;                        /* the format byte and the time */
	n = McoBase91Encode(data + i, len - i, out + o, max - o);
	return n ? o + n : 0;
}
