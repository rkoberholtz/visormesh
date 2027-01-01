#include <PalmOS.h>
#include "resources.h"
#include "session.h"
#include "contact_form.h"
#include "ui/draw.h"
#include "ui/text.h"
#include "ui/title.h"
#include "batt_log.h"
#include "batt_form.h"

static void Load(void) VM_SECT8;
static void Date(Char *out, UInt32 utc, Boolean time) VM_SECT8;
static void Draw(void) VM_SECT8;

#define GRAPH_X  4
#define GRAPH_W  124        /* the scale is to its right: tests/test_screens.c */
#define GRAPH_Y  38
#define GRAPH_H  94
#define RIGHT    157

static VmContact     gContact;
static VmBattSample *gSamples = NULL;
static UInt16        gCount;

static void Load(void)
{
	if (!gSamples)
		gSamples = MemPtrNew(VM_BATT_SAMPLES * sizeof(VmBattSample));
	gCount = gSamples ? BattLogGet(gContact.pubKey, gSamples) : 0;
}

void BattFormOpen(const VmContact *c)
{
	gContact = *c;
	Load();
	if (gCount) {
		FrmGotoForm(BattForm);
		return;
	}
	if (gSamples) {
		MemPtrFree(gSamples);
		gSamples = NULL;
	}
	FrmCustomAlert(NoteAlert, "No readings yet. Each Status you ask for in the admin console adds one.", "", "");
}

/* "12-28", or "12-28 18:06" */
static void Date(Char *out, UInt32 utc, Boolean time)
{
	DateTimeType dt;

	TimSecondsToDateTime(SessionLocalPalm(utc), &dt);
	StrPrintF(out, "%02u-%02u", dt.month, dt.day);
	if (time)
		StrPrintF(out + StrLen(out), " %02u:%02u", dt.hour, dt.minute);
}

static void Draw(void)
{
	FontID old = FntSetFont(vmSmallFont);
	Char line[48], when[16];
	UInt16 lo, hi, mv, i;
	Int16 x, y, lastX = 0, lastY = 0;
	RectangleType r;

	if (!gCount) {
		FntSetFont(old);
		return;
	}
	BattVolts(line, gSamples[gCount - 1].mv);
	Date(when, gSamples[gCount - 1].when, true);
	StrCat(line, " V on ");
	StrCat(line, when);
	DrawCut(line, 3, 17, 154);
	BattSummary(line, gSamples, gCount);
	DrawCut(line, 3, 17 + VM_ROW_H, 154);

	BattRange(gSamples, gCount, &lo, &hi);
	for (i = 0; i < 3; i++) {        /* top, middle, bottom */
		mv = (UInt16)(hi - (hi - lo) / 2 * i);
		y = (Int16)(GRAPH_Y + (GRAPH_H - 1) * i / 2);
		if (i < 2)
			WinDrawGrayLine(GRAPH_X, y, GRAPH_X + GRAPH_W - 1, y);
		else
			WinDrawLine(GRAPH_X, y, GRAPH_X + GRAPH_W - 1, y);
		BattVolts(line, mv);
		DrawRight(line, RIGHT, y - gUiFontHeight / 2);
	}
	for (i = 0; i < gCount; i++) {
		BattPoint(gSamples, gCount, i, lo, hi, GRAPH_W - 2, GRAPH_H - 2, &x, &y);
		x += GRAPH_X;
		y += GRAPH_Y;
		if (i)
			WinDrawLine(lastX, lastY, x, y);
		RctSetRectangle(&r, x - 1, y - 1, 3, 3);
		WinDrawRectangle(&r, 0);
		lastX = x;
		lastY = y;
	}
	Date(when, gSamples[0].when, false);
	WinDrawChars(when, StrLen(when), GRAPH_X, GRAPH_Y + GRAPH_H + 2);
	Date(when, gSamples[gCount - 1].when, false);
	if (gCount > 1)
		DrawRight(when, GRAPH_X + GRAPH_W, GRAPH_Y + GRAPH_H + 2);
	FntSetFont(old);
}

Boolean BattFormHandleEvent(EventType *event)
{
	FormType *form = FrmGetActiveForm();

	switch (event->eType) {
	case frmOpenEvent:
		Load();
		TitleName(form, gContact.name, false);
		FrmDrawForm(form);
		TitleNameDraw(form, false);
		Draw();
		return true;
	case frmUpdateEvent:
		if (event->data.frmUpdate.updateCode == frmRedrawUpdateCode) {
			FrmDrawForm(form);
			TitleNameDraw(form, false);
			Draw();
		}
		return true;
	case frmCloseEvent:
		if (gSamples) {
			MemPtrFree(gSamples);
			gSamples = NULL;
		}
		return false;
	case ctlSelectEvent:
		if (event->data.ctlSelect.controlID == BattDoneButton) {
			ContactFormOpen(&gContact);
			return true;
		}
		break;
	default:
		break;
	}
	return false;
}
