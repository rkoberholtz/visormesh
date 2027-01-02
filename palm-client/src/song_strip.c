#include <PalmOS.h>
#include "resources.h"
#include "ui/draw.h"
#include "sq1_roll.h"
#include "sq1_view.h"
#include "convo_form.h"
#include "song_form.h"
#include "song_strip.h"

#define STRIPS     4
#define MOVE_TICKS 10

typedef struct {
	UInt32 uid;
	UInt8  voice;             /* the solid one */
	Coord  w, rowH;
	BitmapType *bmp;          /* NULL: free */
} Strip;

typedef struct {
	Sq1Notes work;
	Sq1Song  song;
	UInt8    bytes[SQ1_MAX_BYTES];
} Decoded;

static BitmapType *StripOf(UInt32 uid, const Char *text, UInt16 len, Coord w, Coord rowH) VM_SECT8;

static Strip  gStrips[STRIPS];
static UInt8  gNext;
static UInt32 gMovedAt;
static UInt16 gMovedSec;

/* The message's strip, drawn now if it isn't kept; NULL without the memory for it. */
static BitmapType *StripOf(UInt32 uid, const Char *text, UInt16 len, Coord w, Coord rowH)
{
	Decoded *d;
	Sq1Roll r;
	Strip *s;
	UInt16 i, at, n, err;

	for (i = 0; i < STRIPS; i++)
		if (gStrips[i].bmp && gStrips[i].uid == uid && gStrips[i].w == w && gStrips[i].rowH == rowH &&
		    gStrips[i].voice == Sq1ViewPick(uid))
			return gStrips[i].bmp;
	s = &gStrips[gNext];
	gNext = (UInt8)((gNext + 1) % STRIPS);
	if (s->bmp)
		BmpDelete(s->bmp);
	s->bmp = NULL;
	d = MemPtrNew(sizeof(Decoded));
	if (!d)
		return NULL;
	if (Sq1Find(text, len, d->bytes, sizeof(d->bytes), &d->song, &d->work.v, &at, &n))
		s->bmp = BmpCreate(w, SONG_STRIPS * rowH, 1, NULL, &err);
	if (s->bmp) {
		Sq1ViewPicked(uid, &d->song);
		r.bits = BmpGetBits(s->bmp);
		r.rowBytes = s->bmp->rowBytes;
		MemSet(r.bits, (UInt32)r.rowBytes * (SONG_STRIPS * rowH), 0);
		r.x = 0;
		r.y = 1;
		r.w = w;
		r.h = SONG_STRIPS * rowH - 2;
		Sq1RollAll(&d->song, &d->work, &r);
		s->uid = uid;
		s->w = w;
		s->rowH = rowH;
		s->voice = Sq1ViewPick(uid);
	}
	MemPtrFree(d);
	return s->bmp;
}

void SongHead(UInt32 uid, Coord x, Coord y, Coord w, Coord h)
{
	UInt32 at, pass;
	RectangleType r;

	if (!Sq1ViewAt(uid, &at, &pass))
		return;
	RctSetRectangle(&r, x + (Coord)(at * (UInt16)(w - 1) / pass), y, 2, h);
	WinDrawRectangle(&r, 0);
}

void SongDrawRow(UInt32 uid, const Char *text, UInt16 len, UInt16 row, Coord x, Coord y, Coord w, Coord rowH,
                 const Char *suffix)
{
	Char label[SQ1_LABEL];
	const Char *msg;
	BitmapType *bmp;
	RectangleType old, r, clip;
	Coord used = 0, room;

	if (row == SONG_LABEL) {
		Sq1ViewLabel(uid, text, len, label, sizeof(label));
		DrawCut(label, x, y + 1, w);
	} else if (row == SONG_END) {
		msg = Sq1ViewMessage(text, len);
		room = suffix[0] ? w - FntCharsWidth(suffix, StrLen(suffix)) - 4 : w;
		if (msg)
			used = DrawCut(msg, x, y + 1, room) + 4;
		WinDrawChars(suffix, StrLen(suffix), x + used, y + 1);
	} else {
		bmp = StripOf(uid, text, len, w, rowH);
		if (!bmp)
			return;
		WinGetClip(&old);
		RctSetRectangle(&r, x, y, w, rowH);
		RctGetIntersection(&old, &r, &clip);
		WinSetClip(&clip);
		WinDrawBitmap(bmp, x, y - (Coord)(row - SONG_STRIP) * rowH);
		SongHead(uid, x, y, w, rowH);
		WinSetClip(&old);
	}
}

void SongMoved(void)
{
	UInt32 now = TimGetTicks();
	UInt16 sec;

	if (now - gMovedAt < MOVE_TICKS)
		return;
	/* a menu is open over the form: leave it alone */
	if (WinGetActiveWindow() != FrmGetWindowHandle(FrmGetActiveForm()))
		return;
	gMovedAt = now;
	sec = (UInt16)Sq1ViewSeconds();
	switch (FrmGetActiveFormID()) {
	case ConvoForm: ConvoSongMoved(sec != gMovedSec); break;
	case SongForm:  SongFormMoved(sec != gMovedSec);  break;
	}
	gMovedSec = sec;
}

void SongStripFlush(void)
{
	UInt16 i;

	for (i = 0; i < STRIPS; i++) {
		if (gStrips[i].bmp)
			BmpDelete(gStrips[i].bmp);
		gStrips[i].bmp = NULL;
	}
}
