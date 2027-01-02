#include <PalmOS.h>
#include "resources.h"
#include "app.h"
#include "session.h"
#include "convos.h"
#include "protocol2.h"
#include "mcoimg.h"
#include "mco4.h"
#include "mco_view.h"
#include "greys.h"
#include "outbox.h"
#include "ui/title.h"
#include "sketch_form.h"

#define CELLS_W   75           /* the picture, in cells */
#define CELLS_H   55
#define CELL      2            /* pixels a cell */
#define CANVAS_X  5            /* its top left on the screen, inside the gadget's frame */
#define CANVAS_Y  17
#define MAX_FIGS  96
#define MAX_PTS   600
#define PROFILE   8            /* grayscale8: 0 white .. 7 black */
#define DM_BODY   118          /* bytes whose Base91, after "im4:", always fits a DM's 150 */
#define TOL       3            /* a freehand stroke is kept to within 3/4 of a cell */

enum { T_PEN, T_LINE, T_BOX, T_OVAL };

typedef struct {
	Mco4Doc    doc;
	Mco4Figure figs[MAX_FIGS];
	Mco4Point  pts[MAX_PTS];
	Mco4Point  stroke[MCO4_SIMPLIFY_MAX];
	UInt16     strokeN;
	Mco4Fit    fit;
	UInt8      grey[CELLS_W * CELLS_H];
	UInt16     size, max;      /* the encoded picture's bytes, and what the conversation takes */
	Boolean    drawing;
	Mco4Point  start, last;    /* cells: where the pen went down, and where it is */
	Boolean    shown;          /* a rubber band is on the screen */
	UInt8      body[VM_MAX_CHANNEL_DATA], data[VM_MAX_CHANNEL_DATA];   /* sending: off the small stack */
	Char       text[4 + MCO_DATA_TEXT];
} Sketch;

static Sketch *gS;
static UInt8   gTool = T_PEN, gColour = 0, gWidth = 0;   /* kept while the app runs */

static Int16   ColourRef(void) VM_SECT3;
static void    Render(void) VM_SECT3;
static void    DrawCanvas(void) VM_SECT3;
static void    DrawMeter(void) VM_SECT3;
static Boolean ToCell(Coord x, Coord y, Mco4Point *c, Boolean clamp) VM_SECT3;
static void    Band(void) VM_SECT3;
static void    PenLine(Mco4Point a, Mco4Point b) VM_SECT3;
static Boolean AddFigure(UInt8 kind, UInt8 flag, const Mco4Point *p, UInt16 n, Boolean filled) VM_SECT3;
static void    Finish(void) VM_SECT3;
static UInt16  Budget(void) VM_SECT3;
static void    Send(void) VM_SECT3;
static Boolean Discard(void) VM_SECT3;
static void    SetControls(FormType *form) VM_SECT3;

/* grayscale8 references for Black, Grey, Light and White */
static Int16 ColourRef(void)
{
	switch (gColour) {
	case 1:  return 4;
	case 2:  return 2;
	case 3:  return 0;
	default: return 7;
	}
}

/* The picture's greys, drawn as the receiver will draw them. */
static void Render(void)
{
	MemSet(gS->grey, sizeof(gS->grey), 0);
	Mco4Render(&gS->doc, gS->grey, CELLS_W, CELLS_H, NULL);
}

static void DrawCanvas(void)
{
	RectangleType r;

	RctSetRectangle(&r, CANVAS_X, CANVAS_Y, CELLS_W * CELL, CELLS_H * CELL);
	WinDrawRectangleFrame(simpleFrame, &r);
	McoViewDrawGreys(gS->grey, CELLS_W, CELLS_H, CELL, CANVAS_X, CANVAS_Y, 0, CELLS_H * CELL);
	gS->shown = false;
}

/* "112/158 bytes" at the title bar's right end: what the picture takes of what one message carries */
static void DrawMeter(void)
{
	Char s[24];

	StrPrintF(s, "%u/%u bytes", gS->size, gS->max);
	TitleStatus(s);
}

/* The cell under (x, y), or the nearest one with clamp; false if it's off the canvas. */
static Boolean ToCell(Coord x, Coord y, Mco4Point *c, Boolean clamp)
{
	Coord cx = (x - CANVAS_X) / CELL, cy = (y - CANVAS_Y) / CELL;

	if (x < CANVAS_X || y < CANVAS_Y || cx >= CELLS_W || cy >= CELLS_H) {
		if (!clamp)
			return false;
		cx = x < CANVAS_X ? 0 : (cx >= CELLS_W ? CELLS_W - 1 : cx);
		cy = y < CANVAS_Y ? 0 : (cy >= CELLS_H ? CELLS_H - 1 : cy);
	}
	c->x = cx;
	c->y = cy;
	return true;
}

/* The line, box or oval being dragged, inverted on (or back off) the screen. */
static void Band(void)
{
	Coord ax = CANVAS_X + gS->start.x * CELL + 1, ay = CANVAS_Y + gS->start.y * CELL + 1;
	Coord bx = CANVAS_X + gS->last.x * CELL + 1, by = CANVAS_Y + gS->last.y * CELL + 1;
	RectangleType r;

	if (gTool == T_LINE) {
		WinInvertLine(ax, ay, bx, by);
	} else {
		RctSetRectangle(&r, ax < bx ? ax : bx, ay < by ? ay : by, (ax < bx ? bx - ax : ax - bx) + 1,
		                (ay < by ? by - ay : ay - by) + 1);
		WinInvertRectangleFrame(simpleFrame, &r);
	}
	gS->shown = !gS->shown;
}

/* A freehand stroke as it's drawn (the picture is drawn properly at the end). */
static void PenLine(Mco4Point a, Mco4Point b)
{
	RGBColorType rgb;

	WinPushDrawState();
	rgb.index = 0;
	rgb.r = rgb.g = rgb.b = (UInt8)(255 - ColourRef() * 36);
	WinSetForeColor(WinRGBToIndex(&rgb));
	WinDrawLine(CANVAS_X + a.x * CELL, CANVAS_Y + a.y * CELL, CANVAS_X + b.x * CELL, CANVAS_Y + b.y * CELL);
	WinDrawLine(CANVAS_X + a.x * CELL + 1, CANVAS_Y + a.y * CELL + 1, CANVAS_X + b.x * CELL + 1,
	            CANVAS_Y + b.y * CELL + 1);
	WinPopDrawState();
}

/* The bytes one message to this conversation carries, for the picture body. */
static UInt16 Budget(void)
{
	UInt16 n;

	if (gAppConv.type != VM_CONV_CHANNEL)
		return DM_BODY;
	/* the envelope: the name's length (one byte up to 127), the name, 0x14; before the first connection, room for any name */
	n = StrLen(SessionSelfUtf8());
	if (!n)
		n = VM_NAME_SIZE;
	return VM_MAX_CHANNEL_DATA - (n > 127 ? 2 : 1) - n - 1;
}

/* Adds a figure in the current style; false (and nothing added) if the picture would be too big. */
static Boolean AddFigure(UInt8 kind, UInt8 flag, const Mco4Point *p, UInt16 n, Boolean filled)
{
	Mco4Doc *d = &gS->doc;
	Mco4Figure *f;
	UInt16 i, size;

	if (d->nFigures >= MAX_FIGS || d->nPoints + n > MAX_PTS)
		return false;
	f = &d->figures[d->nFigures];
	MemSet(f, sizeof(*f), 0);
	f->kind = kind;
	f->flag = flag;
	f->first = d->nPoints;
	f->count = n;
	f->style.stroke = ColourRef();
	f->style.fill = filled ? ColourRef() : MCO4_NONE;
	f->style.width = gWidth + 1;
	for (i = 0; i < n; i++)
		d->points[d->nPoints + i] = p[i];
	d->nFigures++;
	d->nPoints += n;
	size = Mco4Encode(d, 0, NULL, gS->max);
	if (size == 0) {
		d->nFigures--;
		d->nPoints -= n;
		return false;
	}
	gS->size = size;
	return true;
}

/* The pen came up: the stroke or shape becomes a figure. */
static void Finish(void)
{
	Mco4Point q[3], a = gS->start, b = gS->last;
	Boolean ok = true, filled;
	FormType *form = FrmGetActiveForm();
	Int16 x0, x1, y0, y1;

	filled = CtlGetValue(FrmGetObjectPtr(form, FrmGetObjectIndex(form, SketchFillCheck))) != 0;
	if (gS->shown)
		Band();
	if (gTool == T_PEN) {
		gS->strokeN = Mco4Simplify(gS->stroke, gS->strokeN, TOL, &gS->doc, &gS->fit);
		if (gS->strokeN == 1)
			ok = AddFigure(MCO4_DOT, 0, gS->stroke, 1, false);
		else if (gS->strokeN == 2)
			ok = AddFigure(MCO4_LINE, 0, gS->stroke, 2, false);
		else
			ok = AddFigure(MCO4_PATH, 0, gS->stroke, gS->strokeN, false);
	} else if (a.x == b.x && a.y == b.y) {
		ok = AddFigure(MCO4_DOT, 0, &a, 1, false);
	} else if (gTool == T_LINE || a.x == b.x || a.y == b.y) {
		q[0] = a;                         /* a box or oval with no width or height is a line */
		q[1] = b;
		ok = AddFigure(MCO4_LINE, 0, q, 2, false);
	} else {
		x0 = a.x < b.x ? a.x : b.x;
		x1 = a.x < b.x ? b.x : a.x;
		y0 = a.y < b.y ? a.y : b.y;
		y1 = a.y < b.y ? b.y : a.y;
		if (gTool == T_BOX) {
			/* opposite corners, then a corner next to the first: the short axis form */
			q[0].x = x0; q[0].y = y0;
			q[1].x = x1; q[1].y = y1;
			q[2].x = x0; q[2].y = y1;
			ok = AddFigure(MCO4_RECT, 0, q, 3, filled);
		} else {
			/* the ends of the across axis, then the top: the minor radius */
			q[0].x = x0; q[0].y = (y0 + y1) / 2;
			q[1].x = x1; q[1].y = q[0].y;
			q[2].x = (x0 + x1) / 2; q[2].y = y0;
			if (q[2].y == q[0].y)
				q[2].y = y1;             /* two cells tall: the top is on the axis, so the bottom */
			ok = AddFigure(MCO4_ELLIPSE, 0, q, 3, filled);
		}
	}
	Render();
	DrawCanvas();
	DrawMeter();
	if (!ok)
		FrmCustomAlert(NoteAlert, "That would make the picture too big to send in one message. "
		               "Undo something, or draw with fewer, simpler strokes.", "", "");
}

/* Asks, then sends the picture and goes back to the conversation with it in. */
static void Send(void)
{
	UInt8 *body = gS->body, *data = gS->data;
	Char *text = gS->text, name[VM_NAME_SIZE * 2], msg[48];
	const Char *self = SessionSelfUtf8();
	UInt16 n, len, index, when = 0;
	Err err;

	if (gS->doc.nFigures == 0)
		return;
	if (!SessionIsConnected()) {
		when = FrmAlert(OfflineSendAlert);       /* 0 connect, 1 later, 2 cancel */
		if (when == 2)
			return;
		err = when == 0 ? AppConnect(TitleStatus, false) : errNone;
		DrawMeter();
		if (err != errNone)
			return;
	} else {
		ConvName(&gAppConv, name, sizeof(name));
		if (FrmCustomAlert(SketchSendAlert, name, "", "") != 0)
			return;
	}
	n = Mco4Encode(&gS->doc, (UInt8)SysRandom(0), body, gS->max);
	StrCopy(text, "im4:");
	len = n ? McoBase91Encode(body, n, text + 4, MCO_DATA_TEXT - 1) : 0;
	if (len == 0)
		return;
	text[4 + len] = 0;
	if (when == 1) {
		err = OutboxAdd(&gAppConv, text);
		if (err != errNone) {
			AppErrorText(err, msg);         /* not stored: the drawing stays here */
			FrmCustomAlert(SettingsErrorAlert, msg, "", "");
			return;
		}
		FrmGotoForm(ConvoForm);
		return;
	}
	if (gAppConv.type == VM_CONV_CHANNEL) {
		len = McoDataFromBody(self, StrLen(self), 4, body, n, data, VM_MAX_CHANNEL_DATA);
		err = len ? SessionSendChannelData(&gAppConv, VM_DATA_TYPE_MCO, data, len, text, &index) : vmErrTooLong;
	} else {
		err = SessionSend(&gAppConv, text, &index);
	}
	/* a channel picture the radio didn't take isn't kept: stay, so it can be sent again */
	if (err != errNone && (gAppConv.type == VM_CONV_CHANNEL || err != vmErrRadio)) {
		AppErrorText(err, msg);
		FrmCustomAlert(SettingsErrorAlert, msg, "", "");
		if (gAppConv.type == VM_CONV_CHANNEL)
			return;
	}
	FrmGotoForm(ConvoForm);           /* a DM is kept either way, failed ones to Retry */
}

static void SetControls(FormType *form)
{
	ListType *list;

	FrmSetControlGroupSelection(form, SketchToolGroup, SketchPenButton + gTool);
	list = FrmGetObjectPtr(form, FrmGetObjectIndex(form, SketchColourList));
	LstSetSelection(list, gColour);
	CtlSetLabel(FrmGetObjectPtr(form, FrmGetObjectIndex(form, SketchColourTrigger)), LstGetSelectionText(list, gColour));
	list = FrmGetObjectPtr(form, FrmGetObjectIndex(form, SketchWidthList));
	LstSetSelection(list, gWidth);
	CtlSetLabel(FrmGetObjectPtr(form, FrmGetObjectIndex(form, SketchWidthTrigger)), LstGetSelectionText(list, gWidth));
}

/* True if the drawing may go: nothing drawn, or the user says so. Undo can't bring it back. */
static Boolean Discard(void)
{
	return !gS || gS->doc.nFigures == 0 || FrmAlert(SketchDiscardAlert) == 0;
}

Boolean SketchFormHandleEvent(EventType *event)
{
	FormType *form = FrmGetActiveForm();
	Mco4Point c;

	switch (event->eType) {
	case frmOpenEvent:
		gS = MemPtrNew(sizeof(Sketch));
		if (!gS) {
			FrmCustomAlert(NoteAlert, "There isn't enough memory to draw a picture.", "", "");
			FrmGotoForm(ConvoForm);
			return true;
		}
		MemSet(gS, sizeof(Sketch), 0);
		gS->doc.profile = PROFILE;
		gS->doc.width = CELLS_W;
		gS->doc.height = CELLS_H;
		gS->doc.background = (Int16)McoWhite(PROFILE);
		gS->doc.figures = gS->figs;
		gS->doc.points = gS->pts;
		gS->max = Budget();
		gS->size = Mco4Encode(&gS->doc, 0, NULL, gS->max);
		SetControls(form);
		GreysOn();
		FrmDrawForm(form);
		TitleStatusReset();
		Render();
		DrawCanvas();
		DrawMeter();
		return true;

	case frmCloseEvent:
		if (gS) {
			MemPtrFree(gS);
			gS = NULL;
		}
		GreysOff();
		return false;

	case frmUpdateEvent:
		if (!gS)
			return false;
		FrmDrawForm(form);
		TitleStatusReset();
		DrawCanvas();
		DrawMeter();
		return true;

	case penDownEvent:
		if (!gS || !ToCell(event->screenX, event->screenY, &c, false))
			return false;
		gS->drawing = true;
		gS->start = gS->last = c;
		gS->stroke[0] = c;
		gS->strokeN = 1;
		if (gTool != T_PEN)
			Band();
		else
			PenLine(c, c);
		return true;

	case penMoveEvent:
		if (!gS || !gS->drawing)
			return false;
		ToCell(event->screenX, event->screenY, &c, true);
		if (c.x == gS->last.x && c.y == gS->last.y)
			return true;
		if (gTool == T_PEN) {
			if (gS->strokeN >= MCO4_SIMPLIFY_MAX)
				return true;             /* a long stroke ends where the room does */
			PenLine(gS->last, c);
			gS->stroke[gS->strokeN++] = c;
			gS->last = c;
		} else {
			if (gS->shown)
				Band();
			gS->last = c;
			Band();
		}
		return true;

	case penUpEvent:
		if (!gS || !gS->drawing)
			return false;
		gS->drawing = false;
		Finish();
		return true;

	case ctlSelectEvent:
		switch (event->data.ctlSelect.controlID) {
		case SketchPenButton:
		case SketchLineButton:
		case SketchBoxButton:
		case SketchOvalButton:
			gTool = (UInt8)(event->data.ctlSelect.controlID - SketchPenButton);
			return true;
		case SketchSendButton:
			Send();
			return true;
		case SketchCancelButton:
			if (Discard())
				FrmGotoForm(ConvoForm);
			return true;
		}
		break;

	case popSelectEvent:
		if (event->data.popSelect.listID == SketchColourList)
			gColour = (UInt8)event->data.popSelect.selection;
		else if (event->data.popSelect.listID == SketchWidthList)
			gWidth = (UInt8)event->data.popSelect.selection;
		return false;                    /* the trigger takes the choice's name */

	case menuEvent:
		if (!gS)
			return false;
		switch (event->data.menu.itemID) {
		case SketchMenuUndo:
			if (gS->doc.nFigures) {
				gS->doc.nFigures--;
				gS->doc.nPoints = gS->doc.figures[gS->doc.nFigures].first;
			}
			break;
		case SketchMenuClear:
			if (!Discard())
				return true;
			gS->doc.nFigures = gS->doc.nPoints = 0;
			break;
		case SketchMenuSend:
			Send();
			return true;
		default:
			return false;
		}
		gS->size = Mco4Encode(&gS->doc, 0, NULL, gS->max);
		Render();
		DrawCanvas();
		DrawMeter();
		return true;

	default:
		break;
	}
	return false;
}
