#include <PalmOS.h>
#include "resources.h"
#include "app.h"
#include "contacts.h"
#include "convos.h"
#include "messages.h"
#include "screen_fmt.h"
#include "sq1_roll.h"
#include "sq1_view.h"
#include "song_strip.h"
#include "song_form.h"
#include "ui/draw.h"
#include "ui/text.h"
#include "ui/title.h"

#define ROWS_MAX   (SQ1_VOICES + 1)
#define ROW_H_MAX  24
#define STATUS_Y   17
#define BOTTOM     144        /* the buttons are under it */
#define LABEL_X    7          /* a mark goes before it */
#define ROLL_X     (gTxtLarge ? 84 : 68)
#define ROLL_W     (158 - ROLL_X)

typedef struct {
	Sq1Notes work;
	Sq1Song  song;
	UInt8    bytes[SQ1_MAX_BYTES];
	UInt32   uid;
	UInt16   seconds;
	UInt8    rows;            /* the voices, then the drums */
	Coord    top, rowH;
	BitmapType *bmp;          /* every row's notes */
	Boolean  lit[ROWS_MAX];   /* the marks drawn */
	Char     msg[SQ1_MESSAGE_MAX];
	Char     title[VM_NAME_SIZE + 10];
	UInt16   len;
	Char     text[1];         /* the message, to play it: it may move in the database meanwhile */
} Song;

static void RollOf(UInt8 row, Sq1Roll *r) VM_SECT8;
static void Layout(void) VM_SECT8;
static void DrawStatusLine(void) VM_SECT8;
static void DrawLabels(void) VM_SECT8;
static void DrawNotes(void) VM_SECT8;
static void DrawAll(FormType *form) VM_SECT8;
static void SetButton(FormType *form) VM_SECT8;
static void Toggle(FormType *form) VM_SECT8;

static Song   *gS = NULL;
static Boolean gBack = false;

void SongFormOpen(UInt16 msg)
{
	const VmMsgHeader *h = MessagesLock(msg);
	Char name[VM_NAME_SIZE];
	UInt16 at, n;

	if (!h)
		return;
	gS = MemPtrNew(sizeof(Song) + h->textLen);
	if (gS) {
		MemSet(gS, sizeof(Song), 0);
		gS->len = h->textLen;
		MemMove(gS->text, h + 1, h->textLen);
		gS->uid = MessagesUniqueId(msg);
		StrCopy(gS->title, "Song");
		if (h->dir == VM_DIR_IN) {
			if (h->sender[0])
				StrCopy(name, h->sender);
			else
				ContactNameForPrefix(h->conv.key, name, sizeof(name));
			StrCat(gS->title, " from ");
			StrCat(gS->title, name);
		}
		if (!Sq1Find(gS->text, gS->len, gS->bytes, sizeof(gS->bytes), &gS->song, &gS->work.v, &at, &n)) {
			MemPtrFree(gS);
			gS = NULL;
		}
	}
	MessagesRelease(msg);
	if (gS)
		FrmGotoForm(SongForm);
	else
		FrmCustomAlert(NoteAlert, "There isn't enough memory to show this song.", "", "");
}

Boolean SongFormOpening(void)
{
	return gS != NULL;
}

Boolean SongFormBack(void)
{
	Boolean back = gBack;

	gBack = false;
	return back;
}

/* Where a row's notes are in the bitmap. */
static void RollOf(UInt8 row, Sq1Roll *r)
{
	r->bits = BmpGetBits(gS->bmp);
	r->rowBytes = gS->bmp->rowBytes;
	r->x = 0;
	r->y = (Int16)(row * gS->rowH + 1);
	r->w = ROLL_W;
	r->h = gS->rowH - 3;
}

/* Places the rows and draws their notes into the bitmap. */
static void Layout(void)
{
	Sq1Song *s = &gS->song;
	UInt32 per = (UInt32)s->bpm * s->grid;
	UInt16 err;
	UInt8 k;
	Sq1Roll r;

	gS->seconds = (UInt16)((s->length * 60 + per - 1) / per);
	TxtUtf8ToPalm((const UInt8 *)s->message, StrLen(s->message), gS->msg, sizeof(gS->msg));
	gS->rows = s->nParts + (s->drums ? 1 : 0);
	gS->top = STATUS_Y + VM_ROW_H * (gS->msg[0] ? 2 : 1) + 2;
	gS->rowH = (BOTTOM - gS->top) / gS->rows;
	if (gS->rowH > ROW_H_MAX)
		gS->rowH = ROW_H_MAX;
	if (gS->bmp)
		BmpDelete(gS->bmp);
	gS->bmp = BmpCreate(ROLL_W, gS->rows * gS->rowH, 1, NULL, &err);
	if (!gS->bmp)
		return;
	MemSet(BmpGetBits(gS->bmp), (UInt32)gS->bmp->rowBytes * (gS->rows * gS->rowH), 0);
	for (k = 0; k < gS->rows; k++) {
		RollOf(k, &r);
		if (k < s->nParts)
			Sq1RollPart(s, k, &gS->work, &r);
		else
			Sq1RollDrums(s, &r);
	}
}

static void DrawStatusLine(void)
{
	Char line[SCR_LINE];
	const Sq1Song *s = &gS->song;
	RectangleType r;
	FontID old = FntSetFont(vmSmallFont);

	RctSetRectangle(&r, 0, STATUS_Y, 160, VM_ROW_H);
	WinEraseRectangle(&r, 0);
	ScrSong(line, Sq1ViewPlaying(gS->uid) ? (Int16)Sq1ViewSeconds() : -1, gS->seconds, s->bpm, s->barSteps, s->grid, s->loop);
	DrawCut(line, 3, STATUS_Y, 154);
	FntSetFont(old);
}

/* Each voice's number and instrument, the one the Visor plays inverted. */
static void DrawLabels(void)
{
	const Sq1Song *s = &gS->song;
	Char label[24];
	RectangleType r;
	Coord y, w;
	UInt8 k;
	FontID old = FntSetFont(vmSmallFont);

	RctSetRectangle(&r, LABEL_X - 1, gS->top, ROLL_X - LABEL_X, gS->rows * gS->rowH);
	WinEraseRectangle(&r, 0);
	for (k = 0; k < gS->rows; k++) {
		y = gS->top + k * gS->rowH + (gS->rowH - (Coord)gUiFontHeight) / 2;
		if (k < s->nParts)
			StrPrintF(label, "%u %s", s->parts[k].number, Sq1Instrument(s->parts[k].instrument));
		else
			StrCopy(label, "Drums");
		w = DrawCut(label, LABEL_X, y, ROLL_X - LABEL_X - 3);
		if (k < s->nParts && s->parts[k].number == s->voice) {
			RctSetRectangle(&r, LABEL_X - 1, y - 1, w + 1, gUiFontHeight + 1);
			WinInvertRectangle(&r, 0);
		}
	}
	FntSetFont(old);
}

/* The notes, the playhead, and a mark by each row that sounds under it. */
static void DrawNotes(void)
{
	UInt32 at, pass;
	Boolean on, playing = Sq1ViewAt(gS->uid, &at, &pass);
	Sq1Roll r;
	RectangleType mark;
	UInt8 k;

	if (!gS->bmp)
		return;
	WinDrawBitmap(gS->bmp, ROLL_X, gS->top);
	SongHead(gS->uid, ROLL_X, gS->top, ROLL_W, gS->rows * gS->rowH);
	for (k = 0; k < gS->rows; k++) {
		RollOf(k, &r);
		on = playing && Sq1RollSounds(&r, (Int16)(at * (UInt16)(ROLL_W - 1) / pass));
		if (on == gS->lit[k])
			continue;
		gS->lit[k] = on;
		RctSetRectangle(&mark, 1, gS->top + k * gS->rowH + gS->rowH / 2 - 2, 4, 4);
		if (on)
			WinDrawRectangle(&mark, 0);
		else
			WinEraseRectangle(&mark, 0);
	}
}

static void DrawAll(FormType *form)
{
	FontID old;

	FrmDrawForm(form);
	TitleNameDraw(form, false);
	DrawStatusLine();
	old = FntSetFont(vmSmallFont);
	DrawCut(gS->msg, 3, STATUS_Y + VM_ROW_H, 154);
	FntSetFont(old);
	DrawLabels();
	MemSet(gS->lit, sizeof(gS->lit), 0);
	DrawNotes();
}

static void SetButton(FormType *form)
{
	CtlSetLabel(FrmGetObjectPtr(form, FrmGetObjectIndex(form, SongPlayButton)),
	            Sq1ViewPlaying(gS->uid) ? "Stop" : "Play");
}

static void Toggle(FormType *form)
{
	Sq1ViewToggle(gS->uid, gS->text, gS->len);
	SetButton(form);
	DrawStatusLine();
	DrawNotes();
}

void SongFormMoved(Boolean seconds)
{
	if (!gS)
		return;
	DrawNotes();
	if (seconds)
		DrawStatusLine();
}

Boolean SongFormHandleEvent(EventType *event)
{
	FormType *form = FrmGetActiveForm();
	UInt16 row;

	if (!gS)
		return false;
	switch (event->eType) {
	case frmOpenEvent:
		Sq1ViewPicked(gS->uid, &gS->song);
		Layout();
		TitleName(form, gS->title, false);
		if (!gS->song.voice)
			FrmHideObject(form, FrmGetObjectIndex(form, SongPlayButton));   /* drums only: nothing the speaker can play */
		SetButton(form);
		DrawAll(form);
		return true;

	case frmUpdateEvent:
		if (event->data.frmUpdate.updateCode == frmRedrawUpdateCode) {
			DrawAll(form);
		} else {
			/* the song may have ended */
			SetButton(form);
			DrawStatusLine();
			DrawNotes();
		}
		return true;

	case frmCloseEvent:
		if (!gBack)
			Sq1ViewStop();
		if (gS->bmp)
			BmpDelete(gS->bmp);
		MemPtrFree(gS);
		gS = NULL;
		return false;

	case penDownEvent:
		if (event->screenY < gS->top)
			return false;
		row = (UInt16)((event->screenY - gS->top) / gS->rowH);
		if (row >= gS->song.nParts)
			return false;
		Sq1ViewUse(gS->uid, gS->song.parts[row].number);
		Sq1ViewPicked(gS->uid, &gS->song);
		DrawLabels();
		if (!Sq1ViewPlaying(gS->uid))
			Toggle(form);
		return true;

	case ctlSelectEvent:
		switch (event->data.ctlSelect.controlID) {
		case SongDoneButton:
			gBack = true;
			gAppFoundMsg = gS->uid;
			FrmGotoForm(ConvoForm);
			return true;
		case SongPlayButton:
			Toggle(form);
			return true;
		}
		break;
	default:
		break;
	}
	return false;
}
