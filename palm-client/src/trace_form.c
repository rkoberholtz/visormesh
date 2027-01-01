/*
 * Trace Path: sends a trace through the repeaters typed as hop codes (or
 * picked with Add), out and, with Round trip, back the same way, and lists
 * the SNR each hop heard it at and the time it took. Until then the list
 * names the hops in the field. Opened for a contact
 * (More > Trace / Route), it starts from the contact's route, and Set Route
 * makes the hops (out only) the contact's route. Find asks the mesh for a
 * route to the contact, and puts it in the hops for Set Route. Ping is a trace
 * to a repeater one hop away and back.
 */
#include <PalmOS.h>
#include "resources.h"
#include "session.h"
#include "contacts.h"
#include "contact_form.h"
#include "protocol2.h"
#include "info_fmt.h"
#include "app.h"
#include "ui/draw.h"
#include "ui/text.h"
#include "ui/rowlist.h"
#include "ui/glyphs.h"
#include "ui/title.h"
#include "screen_fmt.h"
#include "trace_form.h"

static void   *GetObject(FormType *form, UInt16 id) VM_SECT8;
static void    Note(const Char *msg) VM_SECT8;
static UInt8   TraceSize(void) VM_SECT8;
static void    FillFromRoute(FormType *form) VM_SECT8;
static void    FillHops(FormType *form) VM_SECT8;
static void    ShowHops(FormType *form) VM_SECT8;
static void    DrawHop(UInt16 row, Coord x, Coord y, Coord right) VM_SECT8;
static Int16   ParseHops(FormType *form, UInt8 *hops, UInt8 *size) VM_SECT8;
static Boolean RouteText(Char *text, UInt16 size) VM_SECT8;
static void    DrawRow(UInt16 row, const RectangleType *b, void *ctx) VM_SECT8;
static Int16   ReadHops(FormType *form, UInt8 *hops, UInt8 *size) VM_SECT8;
static void    Run(FormType *form) VM_SECT8;
static void    FindRoute(FormType *form) VM_SECT8;
static void    DrawFound(UInt16 row, Coord x, Coord y, Coord w) VM_SECT8;
static void    AddHop(FormType *form) VM_SECT8;
static void    SetRoute(FormType *form) VM_SECT8;
static Boolean IsSelf(const UInt8 *hash, UInt8 size) VM_SECT8;

#define LABEL_MAX     32
#define FIELD_TEXT    61      /* the hops field holds 60 */
#define HOPS_MAX      (VM_MAX_PATH_SIZE + 4)   /* bytes: a whole route, and a repeater's own code */

static VmContact gContact;
static Boolean   gForContact;
static Char      gLabel[64];      /* cut to LABEL_MAX for the form's label */
static VmTrace   gTrace;
static UInt32    gTripMs;
static Err       gErr;
static UInt8     gSent[VM_TRACE_MAX];   /* the path traced, for naming the hops */
static RowList   gList;
static VmFoundPath gFound;
/* What the list shows */
#define LIST_HOPS  0      /* the hops in the field, by name */
#define LIST_TRACE 1
#define LIST_FOUND 2
static UInt8     gListed;
static UInt8     gHops[HOPS_MAX], gHopSize;      /* LIST_HOPS: what DrawHop names */
static UInt8     gPathLen;              /* the route FillHops put in the field; VM_PATH_UNKNOWN for none */
static UInt8     gPath[VM_MAX_PATH_SIZE];

void TraceFormOpen(const VmContact *c)
{
	gForContact = c != NULL;
	if (c)
		gContact = *c;
	FrmGotoForm(TraceForm);
}

static void *GetObject(FormType *form, UInt16 id)
{
	return FrmGetObjectPtr(form, FrmGetObjectIndex(form, id));
}

static void Note(const Char *msg)
{
	FrmCustomAlert(SettingsErrorAlert, msg, "", "");
}

/* Hop codes as long as the radio's path hashes (a 3-byte one is traced as 4: keys match either way). */
static UInt8 TraceSize(void)
{
	UInt8 mode = SessionDevice()->hasPathHashMode ? SessionDevice()->pathHashMode : 0;

	return mode == 0 ? 1 : mode == 1 ? 2 : 4;
}

/* The route gPath holds as hop codes; a repeater's own code goes last, as the trace's far end. */
static Boolean RouteText(Char *text, UInt16 size)
{
	return VmHopsText(text, size, gPathLen, gPath, gContact.type == VM_ADV_TYPE_REPEATER ? gContact.pubKey : NULL);
}

static void FillHops(FormType *form)
{
	FieldType *f = GetObject(form, TraceField);
	MemHandle h = MemHandleNew(FIELD_TEXT), old = FldGetTextHandle(f);

	if (!h)
		return;
	if (gPathLen == VM_PATH_UNKNOWN) {
		gPathLen = (UInt8)((TraceSize() > 3 ? 2 : TraceSize() - 1) << 6);      /* no hops, for its own code */
		RouteText(MemHandleLock(h), FIELD_TEXT);
		gPathLen = VM_PATH_UNKNOWN;
	} else {
		RouteText(MemHandleLock(h), FIELD_TEXT);
	}
	MemHandleUnlock(h);
	FldSetTextHandle(f, h);
	if (old)
		MemHandleFree(old);
	if (FrmVisible(form))
		FldDrawField(f);
}

/* One of the field's hops: the repeater's name, with its code at the right; the code alone if it's nobody we know. */
static void DrawHop(UInt16 row, Coord x, Coord y, Coord right)
{
	const UInt8 *hash = gHops + row * gHopSize;
	VmContact c;
	Char hex[10], name[VM_NAME_SIZE + 3];
	Coord left;

	TxtHex(hash, gHopSize, hex);
	left = DrawRight(hex, right, y);
	StrPrintF(name, "%u ", row + 1);
	StrCat(name, ContactsFindByPrefixN(hash, gHopSize, &c) ? c.name : "not in Contacts");
	DrawCut(name, x, y, left - 4 - x);
}

/* Lists the field's hops by name: when they change, in place of the last trace. */
static void ShowHops(FormType *form)
{
	Int16 n = ParseHops(form, gHops, &gHopSize);
	const Char *t;
	Char whole[FIELD_TEXT];
	UInt16 len;

	if (n < 0) {
		/* the last one may be half typed */
		t = FldGetTextPtr(GetObject(form, TraceField));
		StrNCopy(whole, t ? t : "", sizeof(whole) - 1);
		whole[sizeof(whole) - 1] = 0;
		for (len = StrLen(whole); len > 0 && whole[len - 1] != ' ' && whole[len - 1] != ','; len--)
			;
		whole[len] = 0;
		n = VmParseHopCodes(whole, gHops, HOPS_MAX, &gHopSize);
	}

	gListed = LIST_HOPS;
	RowListSetCount(&gList, n < 0 ? 0 : n);
	RowListDraw(&gList);
}

/* The contact's route from the radio into gPath, the field and the label. */
static void FillFromRoute(FormType *form)
{
	UInt8 frame[VM_HEADER_LEN + 1 + VM_PUB_KEY_SIZE], reply[VM_CONTACT_FRAME_LEN];
	UInt16 len, got, hops;

	StrPrintF(gLabel, "%s: ", gContact.name);
	gPathLen = VM_PATH_UNKNOWN;
	len = VmBuildGetContactByKey(frame, sizeof(frame), gContact.pubKey);
	if (SessionQuery(frame, len, VM_RESP_CONTACT, reply, sizeof(reply), &got) == errNone &&
	    VmContactPath(reply, got, &gPathLen, gPath)) {
		hops = VM_PATH_HOPS(gPathLen);
		if (gPathLen != VM_PATH_UNKNOWN && hops * VM_PATH_HASH_BYTES(gPathLen) > VM_MAX_PATH_SIZE)
			gPathLen = VM_PATH_UNKNOWN;
		if (gPathLen == VM_PATH_UNKNOWN)
			StrCat(gLabel, "no route (flood)");
		else if (hops == 0)
			StrCat(gLabel, "direct, no repeaters");
		else
			StrPrintF(gLabel + StrLen(gLabel), "route of %u hop%s", hops, hops == 1 ? "" : "s");
	} else {
		StrCat(gLabel, "route unknown");
	}
	FillHops(form);
}

/* Find's rows: the outcome, then the hops there and the hops back, each under a line of its own. */
static void DrawFound(UInt16 row, Coord x, Coord y, Coord w)
{
	UInt16 there = VM_PATH_HOPS(gFound.outLen);
	const UInt8 *path = gFound.out;
	UInt8 size = VM_PATH_HASH_BYTES(gFound.outLen);
	Char line[48], msg[48];

	if (row == 0) {
		if (gErr == vmErrNoReply) {
			StrCopy(line, "No answer.");
		} else if (gErr != errNone) {
			AppErrorText(gErr, msg);
			StrCopy(line, msg);
		} else {
			StrPrintF(line, "Found in %lu.%lu s.", gTripMs / 1000, gTripMs % 1000 / 100);
		}
		DrawCut(line, x, y, w);
		return;
	}
	if (gErr != errNone) {
		/* who does answer: the radio's request is for telemetry */
		if (gContact.type == VM_ADV_TYPE_CHAT)
			DrawCut(row == 1 ? "People only answer if they" : "share telemetry with you.", x, y, w);
		else
			DrawCut(row == 1 ? "It only answers once you've" : "logged in to it.", x, y, w);
		return;
	}
	row--;
	if (row > there) {
		row -= there + 1;
		path = gFound.back;
		size = VM_PATH_HASH_BYTES(gFound.backLen);
		there = VM_PATH_HOPS(gFound.backLen);
		if (row == 0) {
			StrPrintF(line, there ? "Back, %u hop%s:" : "Back: direct", there, there == 1 ? "" : "s");
			DrawCut(line, x, y, w);
			return;
		}
	} else if (row == 0) {
		StrPrintF(line, there ? "There, %u hop%s:" : "There: direct", there, there == 1 ? "" : "s");
		DrawCut(line, x, y, w);
		return;
	}
	line[0] = GLYPH_FORWARD;
	line[1] = ' ';
	line[2] = 0;
	InfoHop(line, sizeof(line), path + (row - 1) * size, size);
	DrawCut(line, x, y, w);
}

/*
 * Row 0: the outcome; then one per hop: who heard it and at what SNR, the
 * last being us.
 */
static void DrawRow(UInt16 row, const RectangleType *b, void *ctx)
{
	FontID old = FntSetFont(vmSmallFont);
	Coord x = b->topLeft.x + 1, y = b->topLeft.y, right = b->topLeft.x + b->extent.x - 1;
	Char line[48], snr[8], msg[48];

	if (gListed == LIST_HOPS) {
		DrawHop(row, x, y, right);
	} else if (gListed == LIST_FOUND) {
		DrawFound(row, x, y, b->extent.x - 2);
	} else if (row == 0) {
		if (gErr == vmErrNoReply)
			StrCopy(line, "No answer: a hop missed it.");
		else if (gErr != errNone) {
			AppErrorText(gErr, msg);
			StrCopy(line, msg);
		} else
			ScrTraceBack(line, gTripMs, gTrace.hops);
		DrawCut(line, x, y, b->extent.x - 2);
	} else {
		line[0] = GLYPH_FORWARD;
		line[1] = ' ';
		line[2] = 0;
		if (row - 1 < gTrace.hops)
			InfoHop(line, sizeof(line), gSent + (row - 1) * gTrace.hashSize, gTrace.hashSize);
		else
			StrCat(line, "you");
		DrawCut(line, x, y, right - 30 - x);
		TxtFormatSnr(snr, gTrace.snrQ[row - 1]);
		DrawRight(snr, right, y);
	}
	FntSetFont(old);
}

/*
 * The hops in the field, up to HOPS_MAX bytes; -1 if they don't parse. While it's still the route FillHops put there, they come from
 * gPath: a long one is cut in the field.
 */
static Int16 ParseHops(FormType *form, UInt8 *hops, UInt8 *size)
{
	const Char *t = FldGetTextPtr(GetObject(form, TraceField));
	Char was[FIELD_TEXT];
	Int16 n;

	if (!t)
		t = "";
	if (gForContact && gPathLen != VM_PATH_UNKNOWN) {
		RouteText(was, sizeof(was));
		if (StrCompare(t, was) == 0) {
			n = VM_PATH_HOPS(gPathLen);
			*size = VM_PATH_HASH_BYTES(gPathLen);
			MemMove(hops, gPath, n * *size);
			if (gContact.type == VM_ADV_TYPE_REPEATER)
				MemMove(hops + n++ * *size, gContact.pubKey, *size);
			return n;
		}
	}
	return VmParseHopCodes(t, hops, HOPS_MAX, size);
}

/* The same, saying why if they don't parse. */
static Int16 ReadHops(FormType *form, UInt8 *hops, UInt8 *size)
{
	Int16 n = ParseHops(form, hops, size);

	if (n < 0)
		Note("Hops are hex codes of 2, 4, 6 or 8 digits, all the same length, separated by spaces.");
	return n;
}

static void Run(FormType *form)
{
	UInt8 hops[HOPS_MAX], size;
	Int16 n = ReadHops(form, hops, &size), i, total;

	if (n < 0)
		return;
	if (n == 0) {
		Note("Add a hop first: the repeaters to trace through.");
		return;
	}
	if (!SessionIsConnected()) {
		Note("Connect to the radio first (Node).");
		return;
	}
	/* a trace has no 3-byte codes: 2 of them match as well */
	if (size == 3) {
		for (i = 1; i < n; i++)
			MemMove(hops + i * 2, hops + i * 3, 2);
		size = 2;
	}
	if (n * size > VM_TRACE_MAX) {
		Note("That's too many hops for a trace.");
		return;
	}
	total = n;
	if (CtlGetValue(GetObject(form, TraceRoundCheck))) {
		/* back the same way: A B C -> A B C B A */
		for (i = n - 2; i >= 0 && (total + 1) * size <= VM_TRACE_MAX; i--, total++)
			MemMove(hops + total * size, hops + i * size, size);
		if (i >= 0) {
			Note("That's too many hops for a round trip.");
			return;
		}
	}
	gListed = LIST_TRACE;
	MemMove(gSent, hops, total * size);
	TitleStatus("tracing...");
	gErr = SessionTrace(hops, total * size, size, &gTrace, &gTripMs);
	TitleStatus("");
	if (gErr != errNone)
		gTrace.hops = 0;
	RowListSetCount(&gList, gErr == errNone ? 2 + gTrace.hops : 1);
	RowListScrollTo(&gList, 0);
	RowListDraw(&gList);
}

/* Asks the mesh for a route, which goes in the hops field: Set Route takes it from there. */
static void FindRoute(FormType *form)
{
	if (!SessionIsConnected()) {
		Note("Connect to the radio first (Node).");
		return;
	}
	if (FrmCustomAlert(FindRouteAlert, gContact.name, gContact.type == VM_ADV_TYPE_CHAT ?
	                   "if it shares telemetry with you" : "once you've logged in to it", "") != 0)
		return;
	TitleStatus("finding...");
	gErr = SessionFindPath(gContact.pubKey, &gFound, &gTripMs);
	TitleStatus("");
	gListed = LIST_FOUND;
	if (gErr == errNone) {
		gPathLen = gFound.outLen;
		MemMove(gPath, gFound.out, sizeof(gPath));
		FillHops(form);
		RowListSetCount(&gList, 3 + VM_PATH_HOPS(gFound.outLen) + VM_PATH_HOPS(gFound.backLen));
	} else {
		RowListSetCount(&gList, gErr == vmErrNoReply ? 3 : 1);
	}
	RowListScrollTo(&gList, 0);
	RowListDraw(&gList);
}

/* Appends a repeater's code, picked from the contacts by name. */
static void AddHop(FormType *form)
{
	ListType *list = GetObject(form, TraceHopList);
	FieldType *f = GetObject(form, TraceField);
	Char **names;
	UInt8 (*keys)[4];
	UInt16 i, n = 0, max = 0, count = ContactsCount();
	UInt8 size = TraceSize();
	VmContact c;
	Char hex[10];
	Int16 pick;

	for (i = 0; i < count; i++)
		if (ContactsGet(i, &c) && c.type == VM_ADV_TYPE_REPEATER)
			max++;
	if (max == 0) {
		Note("No repeaters in the contacts yet. Type a hop's code instead.");
		return;
	}
	names = MemPtrNew((UInt32)max * (sizeof(Char *) + VM_NAME_SIZE));
	keys = MemPtrNew((UInt32)max * 4);
	if (!names || !keys) {
		if (names)
			MemPtrFree(names);
		if (keys)
			MemPtrFree(keys);
		Note("There isn't enough memory for the list. Type the hop's code instead.");
		return;
	}
	for (i = 0; i < count && n < max; i++) {
		if (!ContactsGet(i, &c) || c.type != VM_ADV_TYPE_REPEATER)
			continue;
		names[n] = (Char *)(names + max) + n * VM_NAME_SIZE;
		StrCopy(names[n], c.name);
		MemMove(keys[n], c.pubKey, 4);
		n++;
	}
	if (n) {
		LstSetListChoices(list, names, n);
		LstSetHeight(list, n < 10 ? n : 10);
		pick = LstPopupList(list);
		if (pick >= 0) {
			/* the size of the codes already typed, if any */
			const Char *t = FldGetTextPtr(f);
			UInt8 typed[HOPS_MAX], tsize;

			if (t && *t && VmParseHopCodes(t, typed, sizeof(typed), &tsize) > 0)
				size = tsize;
			TxtHex(keys[pick], size, hex);
			FldSetInsertionPoint(f, FldGetTextLength(f));
			if (FldGetTextLength(f) && t[FldGetTextLength(f) - 1] != ' ')
				FldInsert(f, " ", 1);
			FldInsert(f, hex, StrLen(hex));
		}
	}
	LstSetListChoices(list, NULL, 0);
	MemPtrFree(keys);
	MemPtrFree(names);
}

static Boolean IsSelf(const UInt8 *hash, UInt8 size)
{
	return MemCmp(hash, gContact.pubKey, size) == 0;
}

/* The typed hops (out only; a repeater's own code at the end dropped) become the contact's route. */
static void SetRoute(FormType *form)
{
	UInt8 hops[HOPS_MAX], frame[VM_HEADER_LEN + VM_CONTACT_FRAME_LEN], reply[VM_CONTACT_FRAME_LEN];
	UInt8 size, pathSize = SessionDevice()->hasPathHashMode ? SessionDevice()->pathHashMode + 1 : 1, i;
	Int16 n = ReadHops(form, hops, &size);
	Char how[80], hex[10];
	UInt16 len, got;
	Err err;

	if (n < 0)
		return;
	if (!SessionIsConnected()) {
		Note("Connect to the radio first (Node).");
		return;
	}
	if (n > 0 && IsSelf(hops + (n - 1) * size, size))
		n--;
	if (n > 0 && size < pathSize) {
		StrPrintF(how, "Routes use %u-byte codes (%u hex digits) on this radio.", pathSize, pathSize * 2);
		Note(how);
		return;
	}
	/* stored at the radio's path hash size: longer codes are cut */
	for (i = 1; i < n && size > pathSize; i++)
		MemMove(hops + i * pathSize, hops + i * size, pathSize);
	if (n == 0) {
		StrCopy(how, "directly, with no repeaters");
	} else {
		StrCopy(how, "through");
		for (i = 0; i < n && StrLen(how) + 10 < sizeof(how); i++) {
			TxtHex(hops + i * pathSize, pathSize, hex);
			StrCat(how, " ");
			StrCat(how, hex);
		}
	}
	if (FrmCustomAlert(TraceRouteAlert, gContact.name, how, "") != 0)
		return;
	len = VmBuildGetContactByKey(frame, sizeof(frame), gContact.pubKey);
	err = SessionQuery(frame, len, VM_RESP_CONTACT, reply, sizeof(reply), &got);
	if (err == errNone) {
		len = VmBuildContactRoute(frame, sizeof(frame), reply, got, pathSize, hops, (UInt8)n);
		err = len ? SessionCommand(frame, len) : vmErrBadReply;
	}
	if (err == errNone)
		err = ContactsUpdate();
	if (err != errNone) {
		AppErrorText(err, how);
		Note(how);
		return;
	}
	ContactsFindByPrefixN(gContact.pubKey, VM_PUB_KEY_SIZE, &gContact);
	FillFromRoute(form);
	gLabel[LABEL_MAX] = 0;
	FrmCopyLabel(form, TraceForLabel, gLabel);
	ShowHops(form);
}

void TracePing(const VmContact *c)
{
	UInt8 size = TraceSize();
	VmTrace t;
	UInt32 ms;
	Char text[120], there[8], back[8], msg[48];
	Err err;

	if (!SessionIsConnected()) {
		Note("Connect to the radio first (Node).");
		return;
	}
	if (c->type != VM_ADV_TYPE_REPEATER) {
		Note("Only repeaters answer a ping (they pass traces on).");
		return;
	}
	err = SessionTrace(c->pubKey, size, size, &t, &ms);
	if (err == errNone && t.hops >= 1) {
		TxtFormatSnr(there, t.snrQ[0]);
		TxtFormatSnr(back, t.snrQ[t.hops]);
		StrPrintF(text, "%s answered in %lu.%lu s.\nIt heard us at %s, we heard it at %s.", c->name,
		          ms / 1000, ms % 1000 / 100, there, back);
	} else if (err == vmErrNoReply) {
		StrPrintF(text, "No answer from %s: it may be out of direct range. Trace Path reaches it through other repeaters.", c->name);
	} else {
		AppErrorText(err, msg);
		StrCopy(text, msg);
	}
	FrmCustomAlert(PingAlert, text, "", "");
}

Boolean TraceFormHandleEvent(EventType *event)
{
	FormType *form = FrmGetActiveForm();
	Int16 tapped = -1;

	switch (event->eType) {
	case frmOpenEvent:
		gErr = errNone;
		gListed = LIST_HOPS;
		gPathLen = VM_PATH_UNKNOWN;
		TitleStatusReset();
		RowListInit(&gList, TraceGadget, TraceScroll, VM_ROW_H, DrawRow, NULL, NULL);
		CtlSetValue(GetObject(form, TraceRoundCheck), 1);
		gLabel[0] = 0;
		if (gForContact && SessionIsConnected())
			FillFromRoute(form);
		else if (gForContact)
			StrPrintF(gLabel, "%s: connect to read its route", gContact.name);
		else
			StrCopy(gLabel, "Repeaters to trace through:");
		gLabel[LABEL_MAX] = 0;
		FrmCopyLabel(form, TraceForLabel, gLabel);
		if (!gForContact) {
			FrmHideObject(form, FrmGetObjectIndex(form, TraceRouteButton));
			FrmHideObject(form, FrmGetObjectIndex(form, TraceFindButton));
		}
		FrmDrawForm(form);
		ShowHops(form);
		FrmSetFocus(form, FrmGetObjectIndex(form, TraceField));
		return true;
	case frmUpdateEvent:
		if (event->data.frmUpdate.updateCode == frmRedrawUpdateCode) {
			FrmDrawForm(form);
			RowListDraw(&gList);
		}
		return true;
	case fldChangedEvent:
		ShowHops(form);
		return false;
	case keyDownEvent:
		if (event->data.keyDown.chr == linefeedChr) {
			Run(form);
			return true;
		}
		if (event->data.keyDown.modifiers & commandKeyMask)
			return false;           /* a button or the menu, not text */
		/* typing sends no fldChangedEvent: let the field take the key first */
		FrmHandleEvent(form, event);
		ShowHops(form);
		return true;
	case ctlSelectEvent:
		switch (event->data.ctlSelect.controlID) {
		case TraceGoButton:
			Run(form);
			return true;
		case TraceFindButton:
			FindRoute(form);
			return true;
		case TraceAddButton:
			AddHop(form);
			return true;
		case TraceRouteButton:
			SetRoute(form);
			return true;
		case TraceDoneButton:
			if (gForContact)
				ContactFormOpen(&gContact);
			else
				FrmGotoForm(HomeForm);
			return true;
		}
		break;
	default:
		break;
	}
	return RowListHandleEvent(&gList, event, &tapped);
}
