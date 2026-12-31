#include <PalmOS.h>
#include "resources.h"
#include "session.h"
#include "battery.h"
#include "ui/draw.h"
#include "ui/title.h"

#define TITLE_PAD 8      /* the tab's width past its text */
#define ELLIPSIS  ((Char)0x85)   /* chrHorizontalEllipsis (3.1 and later ROMs) */

#define BATT_W    12      /* an 11 px body with room for the bar, and the terminal */
#define BATT_H    7
#define BATT_GAP  3       /* to the text after it */

static void Status(const Char *text, UInt8 bar) VM_SECT3;
static void DrawBattery(Coord x, Coord y, UInt8 bar) VM_SECT3;

static Coord gLeft = 160;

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
static void Status(const Char *text, UInt8 bar)
{
	RectangleType r;
	FontID old = FntSetFont(vmSmallFont);
	Coord left = 158 - FntCharsWidth(text, StrLen(text));

	if (bar != VM_BATT_UNKNOWN)
		left -= BATT_W + BATT_GAP;
	if (left < gLeft)
		gLeft = left;
	RctSetRectangle(&r, gLeft - 1, 2, 160 - (gLeft - 1), 9);
	WinEraseRectangle(&r, 0);
	DrawRight(text, 158, gUiFontHeight > 6 ? 3 : 4);
	if (bar != VM_BATT_UNKNOWN)
		DrawBattery(left, 3, bar);
	gLeft = left;
	FntSetFont(old);
}

void TitleStatus(const Char *text)
{
	Status(text, VM_BATT_UNKNOWN);
}

void TitleConnState(const Char *prefix)
{
	Char buf[24];

	StrCopy(buf, prefix);
	StrCat(buf, SessionIsConnected() ? "online" : SessionConnecting() ? "connecting" : "offline");
	Status(buf, BatteryBar());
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

Coord TitleFit(Char *title)
{
	FontID old = FntSetFont(vmSmallFont);
	Int16 maxW = 158 - FntCharsWidth("connecting", 10) - 4 - TITLE_PAD;
	Int16 w = maxW, len = StrLen(title);
	Boolean fits;

	FntSetFont(boldFont);
	if (FntCharsWidth(title, len) > maxW) {
		w = maxW - FntCharWidth(ELLIPSIS);
		FntCharsInWidth(title, &w, &len, &fits);
		title[len++] = ELLIPSIS;
		title[len] = 0;
	}
	w = FntCharsWidth(title, len) + TITLE_PAD;
	FntSetFont(old);
	return w;
}
