#include <PalmOS.h>
#include "sq1.h"
#include "sq1_view.h"
#include "ui/text.h"

static Boolean HasPrefix(const Char *text, UInt16 len) VM_SECT3;
static UInt16  Hash(const Char *text, UInt16 len) VM_SECT3;
static UInt8   Probe(const Char *text, UInt16 len) VM_SECT3;
static UInt32  TickAt(const Sq1Song *song, UInt32 swung) VM_SECT3;
static void    NextNote(void) VM_SECT3;

#define CACHE      4
#define MSG_CHARS  41         /* type 7 messages are at most 40 characters */
#define LOOP_SECS  180        /* a looping song stops after this */
#define HEAD_TICKS 10         /* the playhead is moved this often */

/* What a message turned out to hold, for the last few looked at (labels are drawn often). */
typedef struct {
	UInt16 len, hash;
	UInt8  kind;              /* SQ1_* */
	Boolean drums;            /* no voice with notes: nothing the speaker can play */
	UInt16 seconds, bpm;
	UInt8  voices;
	Char   msg[MSG_CHARS];
} Probed;

typedef struct {
	Sq1Notes notes;           /* its voice doubles as Sq1Find's scratch */
	Sq1Song  song;
	UInt8    bytes[SQ1_MAX_BYTES];
} Decoded;

typedef struct {
	Decoded d;
	UInt32 uid;
	UInt32 base;              /* the tick this pass started */
	UInt32 pass;              /* a pass, in ticks */
	UInt32 stopAt;            /* a looping song stops here */
	Boolean have;             /* the next note: */
	UInt32 at, end;           /* ...in ticks from base */
	UInt8  pitch;
	UInt8  velocity;
} Player;

static Probed  gProbed[CACHE];
static UInt8   gProbedNext;
static Player *gPlay;
static UInt32  gPickedUid;     /* the message a voice was picked for */
static UInt8   gPicked;

static Boolean HasPrefix(const Char *text, UInt16 len)
{
	UInt16 i;

	for (i = 0; i + 4 <= len; i++)
		if (text[i] == 's' && text[i + 1] == 'q' && text[i + 2] == '1' && text[i + 3] == ':')
			return true;
	return false;
}

static UInt16 Hash(const Char *text, UInt16 len)
{
	UInt16 h = 0, i;

	for (i = 0; i < len; i++)
		h = (UInt16)(h * 31 + (UInt8)text[i]);
	return h;
}

/* The message decoded once and remembered: its gProbed index, or CACHE if it holds no song. */
static UInt8 Probe(const Char *text, UInt16 len)
{
	UInt16 hash, at, n, first, last;
	UInt8 k;
	Decoded *d;
	Probed *p;

	if (!HasPrefix(text, len))
		return CACHE;
	hash = Hash(text, len);
	for (k = 0; k < CACHE; k++)
		if (gProbed[k].kind != SQ1_NONE && gProbed[k].len == len && gProbed[k].hash == hash)
			return k;
	d = MemPtrNew(sizeof(Decoded));
	if (!d)
		return CACHE;
	k = gProbedNext;
	gProbedNext = (UInt8)((gProbedNext + 1) % CACHE);
	p = &gProbed[k];
	p->len = len;
	p->hash = hash;
	p->kind = SQ1_NONE;
	if (Sq1Find(text, len, d->bytes, sizeof(d->bytes), &d->song, &d->notes.v, &at, &n)) {
		for (first = 0; first < len && (UInt8)text[first] <= ' '; first++)
			;
		for (last = len; last > first && (UInt8)text[last - 1] <= ' '; last--)
			;
		p->kind = at == first && at + n == last ? SQ1_ONLY : SQ1_MIXED;
		p->drums = !d->song.voice;
		p->voices = d->song.nParts;
		p->bpm = d->song.bpm;
		p->seconds = (UInt16)((d->song.length * 60 + (UInt32)d->song.bpm * d->song.grid - 1) /
		                      ((UInt32)d->song.bpm * d->song.grid));
		TxtUtf8ToPalm((const UInt8 *)d->song.message, StrLen(d->song.message), p->msg, MSG_CHARS);
	}
	MemPtrFree(d);
	return p->kind == SQ1_NONE ? CACHE : k;
}

UInt8 Sq1ViewKind(const Char *text, UInt16 len)
{
	UInt8 k = Probe(text, len);

	return k < CACHE ? gProbed[k].kind : SQ1_NONE;
}

void Sq1ViewLabel(UInt32 uid, const Char *text, UInt16 len, Char *out, UInt16 size)
{
	UInt8 k = Probe(text, len);
	UInt16 s;
	const Probed *p;

	out[0] = 0;
	if (k >= CACHE || size < SQ1_LABEL)
		return;
	p = &gProbed[k];
	if (Sq1ViewPlaying(uid)) {
		s = Sq1ViewSeconds();
		StrPrintF(out, "[playing %u:%02u/%u:%02u]", s / 60, s % 60, p->seconds / 60, p->seconds % 60);
		return;
	}
	StrPrintF(out, "[%s %u:%02u] ", p->drums ? "drums" : "song", p->seconds / 60, p->seconds % 60);
	if (p->voices)
		StrPrintF(out + StrLen(out), p->voices == 1 ? "%u voice " : "%u voices ", p->voices);
	if (!gTxtLarge || !p->voices)          /* there's no room for both in large text */
		StrPrintF(out + StrLen(out), "%u bpm", p->bpm);
}

const Char *Sq1ViewMessage(const Char *text, UInt16 len)
{
	UInt8 k = Probe(text, len);

	return k < CACHE && gProbed[k].msg[0] ? gProbed[k].msg : NULL;
}

UInt8 Sq1ViewPick(UInt32 uid)
{
	return gPickedUid == uid ? gPicked : 0;
}

void Sq1ViewPicked(UInt32 uid, Sq1Song *song)
{
	if (Sq1ViewPick(uid))
		Sq1UseVoice(song, gPicked);
}

UInt16 Sq1ViewSeconds(void)
{
	UInt32 at, pass;

	return gPlay && Sq1ViewAt(gPlay->uid, &at, &pass) ? (UInt16)(at / SysTicksPerSecond()) : 0;
}

void Sq1ViewUse(UInt32 uid, UInt8 number)
{
	gPickedUid = uid;
	gPicked = number;
	if (!Sq1ViewPlaying(uid))
		return;
	/* from the start of the pass: Sq1ViewTick skips what's over */
	Sq1ViewPicked(uid, &gPlay->d.song);
	Sq1NotesStart(&gPlay->d.song, &gPlay->d.notes);
	NextNote();
}

Boolean Sq1ViewAt(UInt32 uid, UInt32 *at, UInt32 *pass)
{
	Int32 t;

	if (!Sq1ViewPlaying(uid))
		return false;
	t = (Int32)(TimGetTicks() - gPlay->base);
	*pass = gPlay->pass ? gPlay->pass : 1;
	*at = t < 0 ? 0 : (UInt32)t >= *pass ? *pass - 1 : (UInt32)t;
	return true;
}

Boolean Sq1ViewPlaying(UInt32 uid)
{
	return gPlay && gPlay->uid == uid;
}

/* swung (1/300 steps) in ticks, without overflowing for the longest song allowed. */
static UInt32 TickAt(const Sq1Song *song, UInt32 swung)
{
	UInt32 per = 5UL * song->bpm * song->grid, tps = SysTicksPerSecond();

	return swung / per * tps + swung % per * tps / per;
}

static void NextNote(void)
{
	UInt32 start, len;
	const Sq1Song *s = &gPlay->d.song;

	gPlay->have = Sq1NextNote(&gPlay->d.notes, &start, &len, &gPlay->pitch);
	if (gPlay->have) {
		gPlay->at = TickAt(s, Sq1SwungTime(s, start));
		gPlay->end = TickAt(s, Sq1SwungTime(s, start + len));
	}
}

void Sq1ViewToggle(UInt32 uid, const Char *text, UInt16 len)
{
	UInt16 at, n, amp;
	Player *pl;

	if (Sq1ViewPlaying(uid)) {
		Sq1ViewStop();
		return;
	}
	Sq1ViewStop();
	pl = MemPtrNew(sizeof(Player));
	if (!pl)
		return;
	if (!Sq1Find(text, len, pl->d.bytes, sizeof(pl->d.bytes), &pl->d.song, &pl->d.notes.v, &at, &n) ||
	    !pl->d.song.voice) {
		MemPtrFree(pl);
		SndPlaySystemSound(sndError);      /* drums only, or damaged */
		return;
	}
	Sq1ViewPicked(uid, &pl->d.song);
	gPlay = pl;
	amp = (UInt16)PrefGetPreference(prefAlarmSoundVolume);   /* as the notification sounds */
	pl->velocity = (UInt8)(amp * 2 > 127 ? 127 : amp * 2);
	pl->uid = uid;
	pl->base = TimGetTicks() + 1;
	pl->pass = TickAt(&pl->d.song, pl->d.song.length * 300);
	pl->stopAt = pl->base + LOOP_SECS * SysTicksPerSecond();
	Sq1NotesStart(&pl->d.song, &pl->d.notes);
	NextNote();
}

Boolean Sq1ViewTick(void)
{
	UInt32 now, ms, tps;
	SndCommandType cmd;

	if (!gPlay)
		return false;
	now = TimGetTicks();
	tps = SysTicksPerSecond();
	for (;;) {
		if (gPlay->have) {
			if ((Int32)(now - (gPlay->base + gPlay->at)) < 0)
				return false;
			/* late (the loop was busy, or the Visor slept): what's left of it, or skip it */
			if ((Int32)(now - (gPlay->base + gPlay->end)) < 0) {
				ms = (gPlay->base + gPlay->end - now) * 1000 / tps;
				ms = ms > 40 ? ms - 10 : ms * 3 / 4;   /* a gap, so repeated notes stay separate */
				if (ms) {
					cmd.cmd = sndCmdNoteOn;
					cmd.param1 = gPlay->pitch;
					cmd.param2 = (UInt16)(ms > 60000UL ? 60000UL : ms);
					cmd.param3 = gPlay->velocity;
					SndDoCmd(NULL, &cmd, true);
				}
				EvtResetAutoOffTimer();
			}
			NextNote();
			continue;
		}
		if ((Int32)(now - (gPlay->base + gPlay->pass)) < 0)
			return false;                   /* the pass's last rest */
		if (!gPlay->d.song.loop || (Int32)(now - gPlay->stopAt) >= 0 || !gPlay->pass) {
			Sq1ViewStop();
			return true;
		}
		gPlay->base += gPlay->pass;
		Sq1NotesStart(&gPlay->d.song, &gPlay->d.notes);
		NextNote();
	}
}

Int32 Sq1ViewWait(void)
{
	Int32 d;

	if (!gPlay)
		return -1;
	d = (Int32)(gPlay->base + (gPlay->have ? gPlay->at : gPlay->pass) - TimGetTicks());
	return d < 1 ? 1 : d > HEAD_TICKS ? HEAD_TICKS : d;
}

void Sq1ViewStop(void)
{
	SndCommandType cmd;

	if (!gPlay)
		return;
	cmd.cmd = sndCmdQuiet;
	cmd.param1 = 0;
	cmd.param2 = 0;
	cmd.param3 = 0;
	SndDoCmd(NULL, &cmd, true);
	MemPtrFree(gPlay);
	gPlay = NULL;
}
