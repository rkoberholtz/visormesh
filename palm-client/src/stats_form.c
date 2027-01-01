/*
 * Radio Stats: what the companion radio reports about itself (battery,
 * storage, uptime, queue, last signal, a table of its traffic) and a graph
 * of its noise floor, read every few seconds while the screen is open. The
 * noise samples are kept for the session, so the graph carries on when the
 * screen is opened again.
 */
#include <PalmOS.h>
#include "resources.h"
#include "session.h"
#include "protocol2.h"
#include "ui/draw.h"
#include "ui/text.h"
#include "screen_fmt.h"
#include "batt_level.h"
#include "stats_form.h"

static void Read(void) VM_SECT2;
static void DrawGraph(const RectangleType *g) VM_SECT2;
static void DrawGauge(Coord y, UInt16 part, UInt16 whole) VM_SECT2;
static Coord DrawPair(const Char *label, const Char *value, Coord x, Coord y) VM_SECT2;
static Coord DrawTable(Coord y) VM_SECT2;
static void Draw(void) VM_SECT2;

#define STATS_EVERY  (5 * SysTicksPerSecond())
#define NOISE_MAX    60      /* samples: 5 minutes */
#define GRAPH_BOTTOM 143     /* just above Done */
#define GRAPH_MIN_H  16
#define PITCH        (VM_ROW_H + 2)
/* tests/test_screens.c checks the longest values against these */
#define VALUE_X      58
#define GAUGE_W      30
#define GAUGE_TEXT_X (VALUE_X + GAUGE_W + 5)
#define COL_FLOOD    77      /* right edges */
#define COL_DIRECT   112
#define COL_AIR      157

static VmStats   gStats;
static VmBattery gBatt;
static Boolean   gHasBatt;
static Err       gErr;
static UInt32    gReadAt;
static Int16     gNoise[NOISE_MAX];
static UInt16    gNoiseCount = 0, gNoiseNext = 0;
static ScrStats  gText;

static void Read(void)
{
	UInt8 frame[VM_HEADER_LEN + 2], reply[32];
	UInt16 len, got, t;
	Err err;

	gReadAt = TimGetTicks();
	MemSet(&gStats, sizeof(gStats), 0);
	gErr = errNone;
	if (!SessionIsConnected()) {
		gErr = serErrNotOpen;
		return;
	}
	len = VmBuildCode(frame, sizeof(frame), VM_CMD_GET_BATT_AND_STORAGE);
	gHasBatt = SessionQuery(frame, len, VM_RESP_BATT_AND_STORAGE, reply, sizeof(reply), &got) == errNone &&
	           VmParseBattery(reply, got, &gBatt);
	for (t = VM_STATS_CORE; t <= VM_STATS_PACKETS; t++) {
		len = VmBuildGetStats(frame, sizeof(frame), (UInt8)t);
		err = SessionQuery(frame, len, VM_RESP_STATS, reply, sizeof(reply), &got);
		if (err == errNone)
			VmParseStats(reply, got, &gStats);
		else
			gErr = err;
	}
	if (gStats.hasRadio) {
		gNoise[gNoiseNext] = gStats.noiseFloor;
		gNoiseNext = (gNoiseNext + 1) % NOISE_MAX;
		if (gNoiseCount < NOISE_MAX)
			gNoiseCount++;
	}
}

/*
 * The noise floor samples, oldest at the left: a line, grey below it. The
 * scale is in steps of 5 dB around what's there, at least 10.
 */
static void DrawGraph(const RectangleType *g)
{
	Int16 lo = 0, hi = 0, v, i, k;
	Coord x, y, last = 0, left = g->topLeft.x, top = g->topLeft.y, w = g->extent.x, bottom = top + g->extent.y - 1;
	Coord step = w / NOISE_MAX;
	Char s[12];

	for (i = 0; i < (Int16)gNoiseCount; i++) {
		v = gNoise[i];
		if (i == 0 || v < lo)
			lo = v;
		if (i == 0 || v > hi)
			hi = v;
	}
	/* they're below zero, where / rounds up */
	lo = (lo - 5) / 5 * 5;
	hi = hi / 5 * 5;
	if (hi - lo < 10)
		hi = lo + 10;
	WinDrawGrayLine(left, top, left + w - 1, top);
	WinDrawLine(left, bottom, left + w - 1, bottom);
	StrPrintF(s, "%d", hi);
	DrawRight(s, 157, top - 1);
	StrPrintF(s, "%d", lo);
	DrawRight(s, 157, bottom - gUiFontHeight + 2);
	for (i = 0; i < (Int16)gNoiseCount; i++) {
		k = (Int16)((gNoiseNext + NOISE_MAX - gNoiseCount + i) % NOISE_MAX);
		x = left + w - ((Int16)gNoiseCount - i) * step;
		y = bottom - (Coord)((Int32)(gNoise[k] - lo) * (bottom - top) / (hi - lo));
		for (v = 0; v < step; v++)
			WinDrawGrayLine(x + v, y, x + v, bottom);
		WinDrawLine(x, y, x + step - 1, y);
		if (i)
			WinDrawLine(x, last, x, y);
		last = y;
	}
}

/* A bar as tall as the text, filled for part of whole. */
static void DrawGauge(Coord y, UInt16 part, UInt16 whole)
{
	RectangleType r;

	RctSetRectangle(&r, VALUE_X + 1, y + 1, GAUGE_W - 2, gUiFontHeight - 2);
	WinDrawRectangleFrame(simpleFrame, &r);
	r.topLeft.x++;
	r.topLeft.y++;
	r.extent.y -= 2;
	r.extent.x = (Coord)((GAUGE_W - 4) * part / whole);
	if (part && !r.extent.x)
		r.extent.x = 1;
	if (r.extent.x)
		WinDrawRectangle(&r, 0);
}

static Coord DrawPair(const Char *label, const Char *value, Coord x, Coord y)
{
	WinDrawChars(label, StrLen(label), 3, y);
	DrawCut(value, x, y, 158 - x);
	return y + PITCH;
}

/* What was heard and sent, by how it was routed. */
static Coord DrawTable(Coord y)
{
	UInt16 k;

	DrawRight("flood", COL_FLOOD, y);
	DrawRight("direct", COL_DIRECT, y);
	DrawRight("airtime", COL_AIR, y);
	y += VM_ROW_H;
	WinDrawGrayLine(3, y, 157, y);
	y += 2;
	for (k = 0; k < 2; k++, y += PITCH) {
		WinDrawChars(k ? "Sent" : "Heard", k ? 4 : 5, 3, y);
		DrawRight(gText.cells[k][0], COL_FLOOD, y);
		DrawRight(gText.cells[k][1], COL_DIRECT, y);
		DrawRight(gText.cells[k][2], COL_AIR, y);
	}
	return y;
}

static void Draw(void)
{
	FontID old = FntSetFont(vmSmallFont);
	RectangleType r;
	Coord y = 19;
	UInt8 bar = gHasBatt ? BattBar(gBatt.battMv) : VM_BATT_UNKNOWN;

	RctSetRectangle(&r, 0, 16, 160, 129);
	WinEraseRectangle(&r, 0);
	if (gErr == serErrNotOpen) {
		DrawWrap("Connect to the radio first (Node).", 3, y, 154);
		FntSetFont(old);
		return;
	}
	if (!gStats.hasCore && !gStats.hasRadio && !gStats.hasPackets) {
		DrawWrap(gErr == vmErrRadio ? "This firmware doesn't report stats." : "The radio didn't answer.", 3, y, 154);
		FntSetFont(old);
		return;
	}
	ScrStatsText(&gText, &gStats, &gBatt, gHasBatt);
	if (bar != VM_BATT_UNKNOWN)
		DrawGauge(y, bar, VM_BATT_BAR_MAX);
	y = DrawPair("Battery", gText.volts, bar != VM_BATT_UNKNOWN ? GAUGE_TEXT_X : VALUE_X, y);
	if (gHasBatt && gBatt.hasStorage && gBatt.totalKb) {
		DrawGauge(y, gText.storagePct, 100);
		y = DrawPair("Storage", gText.storage, GAUGE_TEXT_X, y);
	}
	y = DrawPair("Up", gText.up, VALUE_X, y);
	y = DrawPair("Last heard", gText.last, VALUE_X, y);
	if (gText.errors[0])
		y = DrawPair("Errors", gText.errors, VALUE_X, y);
	y = DrawTable(y + 2);
	y++;
	DrawSection(gText.noise, 0, y, 160);
	y += VM_ROW_H + 3;
	RctSetRectangle(&r, 3, y, 130, GRAPH_BOTTOM - y);
	if (gNoiseCount && r.extent.y >= GRAPH_MIN_H)
		DrawGraph(&r);
	FntSetFont(old);
}

void StatsFormIdle(void)
{
	if (TimGetTicks() - gReadAt >= STATS_EVERY) {
		Read();
		Draw();
	}
}

Boolean StatsFormHandleEvent(EventType *event)
{
	FormType *form = FrmGetActiveForm();

	switch (event->eType) {
	case frmOpenEvent:
		FrmDrawForm(form);
		Read();
		Draw();
		return true;
	case frmUpdateEvent:
		/* new messages and contacts don't change what's shown: the next read does */
		if (event->data.frmUpdate.updateCode == frmRedrawUpdateCode) {
			FrmDrawForm(form);
			Draw();
		}
		return true;
	case ctlSelectEvent:
		if (event->data.ctlSelect.controlID == StatsDoneButton) {
			FrmGotoForm(MainForm);
			return true;
		}
		break;
	default:
		break;
	}
	return false;
}
