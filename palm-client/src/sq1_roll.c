#include "sq1_roll.h"

#ifndef __palmos__
#ifndef true
#define true  1
#define false 0
#endif
#endif

#define THICK 2       /* a note's height */

typedef struct { UInt8 lo, hi; } Range;

static void Dot(const Sq1Roll *r, Int16 x, Int16 y) VM_SECT8;
static void Bar(const Sq1Roll *r, Int16 x0, Int16 x1, Int16 y, Boolean dotted) VM_SECT8;
static void Widen(const Sq1Song *song, UInt8 part, Sq1Notes *work, Range *range) VM_SECT8;
static void Notes(const Sq1Song *song, UInt8 part, Sq1Notes *work, const Sq1Roll *r, const Range *range,
                  Boolean dotted) VM_SECT8;
static UInt8 PatternAt(const Sq1Song *song, UInt32 slot) VM_SECT8;

/* Each drum sound's place, 0 at the top to 3: cymbals and the clap, toms, snare, kick. */
static const UInt8 kDrumRow[8] = { 3, 2, 0, 0, 0, 1, 1, 0 };

const Char *Sq1Instrument(UInt8 program)
{
	/* One string: a table of pointers would need relocating. In here, or it's put in the first code segment. */
	const Char *s =
		"Grand piano\0Bright piano\0Electric grand\0Honky-tonk\0E.piano 1\0E.piano 2\0Harpsichord\0Clavinet\0"
		"Celesta\0Glockenspiel\0Music box\0Vibraphone\0Marimba\0Xylophone\0Tubular bells\0Dulcimer\0"
		"Drawbar organ\0Perc. organ\0Rock organ\0Church organ\0Reed organ\0Accordion\0Harmonica\0Bandoneon\0"
		"Nylon guitar\0Steel guitar\0Jazz guitar\0Clean guitar\0Muted guitar\0Overdrive gtr\0Distortion gtr\0Harmonics\0"
		"Acoustic bass\0Finger bass\0Pick bass\0Fretless bass\0Slap bass 1\0Slap bass 2\0Synth bass 1\0Synth bass 2\0"
		"Violin\0Viola\0Cello\0Contrabass\0Tremolo strings\0Pizzicato\0Harp\0Timpani\0"
		"Strings 1\0Strings 2\0Synth strings 1\0Synth strings 2\0Choir aahs\0Voice oohs\0Synth voice\0Orchestra hit\0"
		"Trumpet\0Trombone\0Tuba\0Muted trumpet\0French horn\0Brass section\0Synth brass 1\0Synth brass 2\0"
		"Soprano sax\0Alto sax\0Tenor sax\0Baritone sax\0Oboe\0English horn\0Bassoon\0Clarinet\0"
		"Piccolo\0Flute\0Recorder\0Pan flute\0Blown bottle\0Shakuhachi\0Whistle\0Ocarina\0"
		"Square lead\0Saw lead\0Calliope lead\0Chiff lead\0Charang lead\0Voice lead\0Fifths lead\0Bass + lead\0"
		"New age pad\0Warm pad\0Polysynth pad\0Choir pad\0Bowed pad\0Metallic pad\0Halo pad\0Sweep pad\0"
		"Rain\0Soundtrack\0Crystal\0Atmosphere\0Brightness\0Goblins\0Echoes\0Sci-fi\0"
		"Sitar\0Banjo\0Shamisen\0Koto\0Kalimba\0Bagpipe\0Fiddle\0Shanai\0"
		"Tinkle bell\0Agogo\0Steel drums\0Woodblock\0Taiko drum\0Melodic tom\0Synth drum\0Reverse cymbal\0"
		"Fret noise\0Breath noise\0Seashore\0Bird tweet\0Telephone\0Helicopter\0Applause\0Gunshot";

	for (program &= 127; program; program--) {
		while (*s)
			s++;
		s++;
	}
	return s;
}

static void Dot(const Sq1Roll *r, Int16 x, Int16 y)
{
	if (x < 0 || y < 0 || x >= r->w || y >= r->h)
		return;
	x += r->x;
	y += r->y;
	r->bits[(UInt16)y * r->rowBytes + (x >> 3)] |= (UInt8)(0x80 >> (x & 7));
}

static void Bar(const Sq1Roll *r, Int16 x0, Int16 x1, Int16 y, Boolean dotted)
{
	Int16 x, k;

	for (k = 0; k < THICK; k++)
		for (x = x0; x <= x1; x++)
			if (!dotted || !((x + y + k) & 1))
				Dot(r, x, (Int16)(y + k));
}

static void Widen(const Sq1Song *song, UInt8 part, Sq1Notes *work, Range *range)
{
	UInt32 start, len;
	UInt8 pitch;

	Sq1PartStart(song, part, work);
	while (Sq1NextNote(work, &start, &len, &pitch)) {
		if (pitch < range->lo)
			range->lo = pitch;
		if (pitch > range->hi)
			range->hi = pitch;
	}
}

static void Notes(const Sq1Song *song, UInt8 part, Sq1Notes *work, const Sq1Roll *r, const Range *range,
                  Boolean dotted)
{
	UInt32 start, len;
	UInt8 pitch;
	Int16 x0, x1, span = range->hi > range->lo ? range->hi - range->lo : 1;

	Sq1PartStart(song, part, work);
	while (Sq1NextNote(work, &start, &len, &pitch)) {
		x0 = (Int16)(start * (UInt16)r->w / song->length);
		x1 = (Int16)(((start + len) * (UInt16)r->w - 1) / song->length);
		if (x1 > x0)
			x1--;                  /* a gap, so a repeated note shows */
		Bar(r, x0, x1, (Int16)(r->h - THICK - (pitch - range->lo) * (r->h - THICK) / span), dotted);
	}
}

void Sq1RollPart(const Sq1Song *song, UInt8 part, Sq1Notes *work, const Sq1Roll *r)
{
	Range range;

	range.lo = 127;
	range.hi = 0;
	Widen(song, part, work, &range);
	Notes(song, part, work, r, &range, false);
}

/* Which pattern the running order has in that place, counting on past its end. */
static UInt8 PatternAt(const Sq1Song *song, UInt32 slot)
{
	UInt16 i;
	UInt8 run, k;

	if (song->orderOff >= song->orderEnd)
		return 0;
	slot %= song->slots;
	for (i = song->orderOff; i < song->orderEnd; i++) {
		run = (UInt8)((song->p[i] & 31) + 1);
		if (slot < run) {
			k = song->p[i] >> 5;
			return k < song->nPats ? k : 0;
		}
		slot -= run;
	}
	return 0;
}

void Sq1RollDrums(const Sq1Song *song, const Sq1Roll *r)
{
	UInt32 slot, at, step;
	UInt16 s, nb = (UInt16)((song->patSteps + 7) / 8);
	const UInt8 *map;
	UInt8 mask, k, pat;
	Int16 x, y;

	if (!song->drums)
		return;
	for (slot = 0, at = 0; at < song->length; slot++, at += song->patSteps) {
		pat = PatternAt(song, slot);
		if (!song->pats[pat])
			continue;              /* an order naming a main pattern that isn't there */
		map = song->p + song->pats[pat];
		mask = *map++;
		for (k = 0; k < 8; k++) {
			if (!(mask & (1 << k)))
				continue;
			y = (Int16)(kDrumRow[k] * (r->h - THICK) / 3);
			for (s = 0; s < song->patSteps && (step = at + s) < song->length; s++) {
				if (!(map[s >> 3] & (1 << (s & 7))))
					continue;
				x = (Int16)(step * (UInt16)r->w / song->length);
				Bar(r, x, x, y, false);
			}
			map += nb;
		}
	}
}

void Sq1RollAll(const Sq1Song *song, Sq1Notes *work, const Sq1Roll *r)
{
	Range range;
	UInt8 k;

	range.lo = 127;
	range.hi = 0;
	for (k = 0; k < song->nParts; k++)
		Widen(song, k, work, &range);
	for (k = 0; k < song->nParts; k++)
		Notes(song, k, work, r, &range, song->parts[k].number != song->voice);
	if (!song->nParts)
		Sq1RollDrums(song, r);
}

Boolean Sq1RollSounds(const Sq1Roll *r, Int16 x)
{
	Int16 y;

	if (x < 0 || x >= r->w)
		return false;
	x += r->x;
	for (y = r->y; y < r->y + r->h; y++)
		if (r->bits[(UInt16)y * r->rowBytes + (x >> 3)] & (0x80 >> (x & 7)))
			return true;
	return false;
}
