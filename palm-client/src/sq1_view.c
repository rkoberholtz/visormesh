#include <PalmOS.h>
#include "sq1.h"
#include "sq1_view.h"
#include "ui/text.h"

static Boolean HasPrefix(const Char *text, UInt16 len) VM_SECT6;
static UInt16  Hash(const Char *text, UInt16 len) VM_SECT6;
static UInt8   Probe(const Char *text, UInt16 len) VM_SECT6;
static UInt32  TickAt(const Sq1Song *song, UInt32 swung) VM_SECT6;
static void    NextNote(void) VM_SECT6;

#define CACHE      4
#define MSG_CHARS  41         /* type 7 messages are at most 40 characters */
#define LOOP_SECS  180        /* a looping song stops after this */

/* What a message turned out to hold, for the last few looked at (labels are drawn often). */
typedef struct {
	UInt16 len, hash;
	UInt8  kind;              /* SQ1_* */
	Boolean drums;            /* no voice with notes: nothing the speaker can play */
	UInt16 seconds;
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
	Char head[24];
	UInt16 n;
	const Probed *p;

	out[0] = 0;
	if (k >= CACHE || size < sizeof(head))
		return;
	p = &gProbed[k];
	StrPrintF(head, "[%s %u:%02u]", Sq1ViewPlaying(uid) ? "playing" : p->drums ? "drums" : "song",
	          p->seconds / 60, p->seconds % 60);
	StrCopy(out, head);
	n = StrLen(out);
	if (p->msg[0] && n + 2 < size) {
		out[n++] = ' ';
		StrNCopy(out + n, p->msg, size - n - 1);
		out[size - 1] = 0;
	}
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
	return d > 1 ? d : 1;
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
