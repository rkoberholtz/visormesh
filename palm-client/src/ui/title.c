#include <PalmOS.h>
#include "resources.h"
#include "session.h"
#include "battery.h"
#include "messages.h"
#include "ui/draw.h"
#include "ui/text.h"
#include "ui/title.h"

#define TITLE_PAD 8      /* the tab's width past its text */
#define TITLE_X    3     /* where the system starts a title's text, */
#define TITLE_BASE 11    /* and its baseline */
#define NAME_SIZE  80    /* the titles' room in visormesh.rcp: an emoji takes several spaces */
#define MARKS      16

#define BATT_W    12      /* an 11 px body with room for the bar, and the terminal */
#define BATT_H    7
#define BATT_GAP  3       /* to the text after it */

#define AT_PAD    2       /* either side of the @ */
#define AT_GAP    3       /* to what follows it */

static void Status(const Char *text, UInt8 bar, Boolean at) VM_SECT3;
static Coord AtWidth(void) VM_SECT3;
static void DrawBattery(Coord x, Coord y, UInt8 bar) VM_SECT3;

static Int16 BoldWidth(Char c) VM_SECT3;
static Int16 EmojiWidth(Char c) VM_SECT3;

static Coord   gLeft = 160;
static Char    gName[NAME_SIZE];       /* the title, spaces for its emoji */
static TxtMark gMarks[MARKS];
static UInt16  gMarkCount;

void TitleStatusReset(void)
{
	gLeft = 160;
}

/* An outline with a bar of up to VM_BATT_BAR_MAX px in it. */
static void DrawBattery(Coord x, Coord y, UInt8 bar)
{
	Coord right = x + VM_BATT_BAR_MAX + 3, bottom = y + BATT_H - 1, i;

	WinDrawLine(x, y, right, y);
	WinDrawLine(x, bottom, right, bottom);
	WinDrawLine(x, y, x, bottom);
	WinDrawLine(right, y, right, bottom);
	WinDrawLine(right + 1, y + 2, right + 1, bottom - 2);
	for (i = 0; i < bar; i++)
		WinDrawLine(x + 2 + i, y + 2, x + 2 + i, bottom - 2);
}

/*
 * Erases back to where the previous text started, so a shorter one doesn't
 * leave the start of a longer one behind ("Connecting..." is 65 px in the
 * large font). Rows 2-10: above the title line, so the large font draws a row
 * higher.
 */
static void Status(const Char *text, UInt8 bar, Boolean at)
{
	RectangleType r;
	FontID old = FntSetFont(vmSmallFont);
	Coord y = gUiFontHeight > 6 ? 3 : 4, battX;
	Coord left = 158 - FntCharsWidth(text, StrLen(text));

	if (bar != VM_BATT_UNKNOWN)
		left -= BATT_W + BATT_GAP;
	battX = left;
	if (at)
		left -= AtWidth();
	if (left < gLeft)
		gLeft = left;
	RctSetRectangle(&r, gLeft - 1, 2, 160 - (gLeft - 1), 9);
	WinEraseRectangle(&r, 0);
	DrawRight(text, 158, y);
	if (bar != VM_BATT_UNKNOWN)
		DrawBattery(battX, 3, bar);
	if (at) {
		RctSetRectangle(&r, left, 2, AtWidth() - AT_GAP, 9);
		WinDrawRectangle(&r, 2);
		WinDrawInvertedChars("@", 1, left + AT_PAD, y);
	}
	gLeft = left;
	FntSetFont(old);
}

/* The @ and the gap after it, in the UI font. */
static Coord AtWidth(void)
{
	return FntCharWidth('@') + 2 * AT_PAD + AT_GAP;
}

void TitleStatus(const Char *text)
{
	Status(text, VM_BATT_UNKNOWN, false);
}

void TitleConnState(const Char *prefix)
{
	Char buf[24];

	StrCopy(buf, prefix);
	StrCat(buf, SessionIsConnected() ? "online" : SessionConnecting() ? "connecting" : "offline");
	Status(buf, BatteryBar(), MessagesMention());
}

Coord TitleStatusLeft(void)
{
	return gLeft;
}

Boolean TitleStatusTapped(const EventType *event)
{
	EventType e;

	if (event->eType != penDownEvent || SessionIsConnected() || SessionConnecting() ||
	    event->screenY > 12 || event->screenX < gLeft - 4)
		return false;
	MemSet(&e, sizeof(e), 0);
	e.eType = menuEvent;
	e.data.menu.itemID = MainMenuConnect;
	EvtAddEventToQueue(&e);
	return true;
}

/* Widths in the font the system draws titles in, and the emoji's */
static Int16 BoldWidth(Char c)
{
	FontID old = FntSetFont(boldFont);
	Int16 w = FntCharWidth(c);

	FntSetFont(old);
	return w;
}

static Int16 EmojiWidth(Char c)
{
	FontID old = FntSetFont(UiFieldFont());
	Int16 w = FntCharWidth(c);

	FntSetFont(old);
	return w;
}

Coord TitleName(FormType *form, const Char *name, Boolean status)
{
	FontID old = FntSetFont(vmSmallFont);
	Int16 maxW = (status ? 158 - FntCharsWidth("connecting", 10) - AtWidth() - 4 : 160) - TITLE_PAD, w;

	FntSetFont(old);
	w = TxtTitle(name, maxW, BoldWidth, EmojiWidth, gName, sizeof(gName), gMarks, MARKS, &gMarkCount);
	FrmCopyTitle(form, gName);
	return w + TITLE_PAD;
}

void TitleNameDraw(FormType *form, Boolean text)
{
	FontID old;
	UInt16 i;

	if (text)
		FrmCopyTitle(form, gName);
	old = FntSetFont(UiFieldFont());
	for (i = 0; i < gMarkCount; i++)
		WinDrawInvertedChars(&gMarks[i].c, 1, TITLE_X + gMarks[i].x, TITLE_BASE - FntBaseLine());
	FntSetFont(old);
}
