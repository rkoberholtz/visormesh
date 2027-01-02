/*
 * Home: the conversation list, MeshTerm's chat picker. Channels in slot
 * order, then direct conversations (most recent first). Each row: marker,
 * name, unread badge or failed mark, age, preview. Tap to open; tap and hold
 * for its actions: pin, then a channel's mute, scope and leave, or a DM's
 * contact info, reset path and remove, and clearing its messages.
 */
#include <PalmOS.h>
#include "resources.h"
#include "session.h"
#include "convos.h"
#include "app.h"
#include "ui/draw.h"
#include "ui/text.h"
#include "ui/rowlist.h"
#include "ui/title.h"
#include "screen_fmt.h"
#include "home_form.h"
#include "mutes.h"
#include "scopes.h"
#include "channel_form.h"
#include "contacts.h"
#include "contact_form.h"
#include "pins.h"
#include "channels.h"
#include "msg_delete.h"
#include "fresh.h"
#include "ui/rowflash.h"

/* In the second code segment: see sections.h for the rules. */
static void DrawRow(UInt16 row, const RectangleType *b, void *ctx) VM_SECT2;
static Boolean Selectable(UInt16 row, void *ctx) VM_SECT2;
static void DrawTitleStatus(void) VM_SECT2;
static void Rebuild(Boolean draw) VM_SECT2;
static Boolean Fresh(UInt16 row, void *ctx) VM_SECT2;
static Int16 PopupActions(const RectangleType *b, Char **items, UInt16 n) VM_SECT2;
static Boolean HoldChannel(const VmConvRow *r, const RectangleType *b) VM_SECT2;
static Boolean HoldDirect(const VmConvRow *r, const RectangleType *b) VM_SECT2;
static Boolean Hold(UInt16 row, const RectangleType *b, void *ctx) VM_SECT2;

#define HOME_MAX_ROWS 64

static VmConvRow *gRows = NULL;
static UInt16     gCount = 0;
static RowList    gList;

static void DrawRow(UInt16 row, const RectangleType *b, void *ctx)
{
	const VmConvRow *r = &gRows[row];
	FontID old = FntSetFont(vmSmallFont);
	Coord x = b->topLeft.x, y = b->topLeft.y, right = x + b->extent.x;
	Char badge[8], age[12];
	Int16 badgeR, nameW;

	if (r->kind == VM_ROW_SECTION) {
		FntSetFont(old);
		DrawSection(r->name, x, y, b->extent.x);
		return;
	}
	WinDrawChars(&r->marker, 1, x + 1, y);
	badge[0] = age[0] = 0;
	if (r->failed) {
		badge[0] = GLYPH_FAILED;
		badge[1] = 0;
	} else if (r->unread) {
		/* @: we're mentioned; open circle: a muted channel's unread */
		badge[0] = r->mention ? '@' : r->muted ? GLYPH_UNKNOWN : GLYPH_COMPANION;
		StrPrintF(badge + 1, "%u", r->unread);
	} else if (r->waiting) {
		badge[0] = GLYPH_ELLIPSIS;
		badge[1] = 0;
	}
	if (r->last) {
		UInt32 now = SessionNow();

		TxtFormatAge(age, now > r->last ? now - r->last : 0);
	}
	ScrHomeRow(FntCharsWidth(age, StrLen(age)), FntCharsWidth(badge, StrLen(badge)), &badgeR, &nameW);
	DrawCut(r->name, x + SCR_HOME_NAME_X, y, nameW);
	DrawRight(badge, x + badgeR, y);
	if (r->last) {
		DrawRight(age, x + SCR_HOME_AGE_R, y);
		DrawCut(r->preview, x + SCR_HOME_PREVIEW_X, y, right - (x + SCR_HOME_PREVIEW_X));
	}
	FntSetFont(old);
}

#define HOLD_MAX     5
#define HOLD_LIST_X  28
#define HOLD_LIST_H(n) ((n) * 11 + 2)   /* stdFont rows and the frame */

/* Shows the popup beside the row (below it, or above near the bottom of the list); returns the pick. */
static Int16 PopupActions(const RectangleType *b, Char **items, UInt16 n)
{
	FormType *form = FrmGetActiveForm();
	ListType *list = FrmGetObjectPtr(form, FrmGetObjectIndex(form, HomeActionList));
	RectangleType area;
	Coord y;

	FrmGetObjectBounds(form, FrmGetObjectIndex(form, HomeGadget), &area);
	y = ScrPopupTop(b->topLeft.y, b->topLeft.y + b->extent.y, area.topLeft.y + area.extent.y, HOLD_LIST_H(n));
	LstSetListChoices(list, items, n);
	LstSetHeight(list, n);
	LstSetPosition(list, HOLD_LIST_X, y);
	LstSetSelection(list, noListSelection);
	return LstPopupList(list);
}

static Boolean HoldChannel(const VmConvRow *r, const RectangleType *b)
{
	Char *items[HOLD_MAX];
	UInt8 slot = r->conv.channel;
	VmChannel ch;

	if (!ChannelsFindSlot(slot, &ch))
		return false;
	items[0] = r->pinned ? "Unpin" : "Pin";
	items[1] = r->muted ? "Unmute" : "Mute";
	items[2] = "Channel Scope...";
	items[3] = "Leave Channel";
	items[4] = "Clear Messages";
	switch (PopupActions(b, items, r->last ? 5 : 4)) {
	case 0:
		if (PinToggle(VM_CONV_CHANNEL, ch.secret))
			Rebuild(true);
		break;
	case 1:
		ChannelMuteToggle(slot);
		Rebuild(true);
		break;
	case 2:
		ChannelScopeChoose(slot);
		break;
	case 3:
		ChannelLeave(slot);
		break;
	case 4:
		if (ConvClearAsk(&r->conv))
			Rebuild(true);
		break;
	}
	return true;
}

/* A sender we have no contact for only gets Pin and Clear Messages. */
static Boolean HoldDirect(const VmConvRow *r, const RectangleType *b)
{
	Char *items[HOLD_MAX];
	VmContact c;
	Boolean known = ContactsFindByPrefix(r->conv.key, &c);
	UInt16 n = known ? 4 : 1;
	Int16 pick;

	items[0] = r->pinned ? "Unpin" : "Pin";
	items[1] = "Contact Info";
	items[2] = "Reset Path";
	items[3] = "Remove Contact";
	items[n] = "Clear Messages";
	pick = PopupActions(b, items, r->last ? n + 1 : n);
	if (pick == (Int16)n) {
		if (ConvClearAsk(&r->conv))
			Rebuild(true);
		return true;
	}
	switch (pick) {
	case 0:
		if (PinToggle(VM_CONV_DIRECT, r->conv.key))
			Rebuild(true);
		break;
	case 1:
		ContactFormOpen(&c);
		break;
	case 2:
		ContactResetPath(&c);
		break;
	case 3:
		if (ContactRemove(&c))
			Rebuild(true);
		break;
	}
	return true;
}

static Boolean Hold(UInt16 row, const RectangleType *b, void *ctx)
{
	const VmConvRow *r = &gRows[row];

	if (r->kind != VM_ROW_CONV)
		return false;
	return r->conv.type == VM_CONV_CHANNEL ? HoldChannel(r, b) : HoldDirect(r, b);
}

static Boolean Selectable(UInt16 row, void *ctx)
{
	return gRows[row].kind == VM_ROW_CONV;
}

static void DrawTitleStatus(void)
{
	Char buf[8];
	UInt16 unread = ConvosUnread(gRows, gCount);

	buf[0] = 0;
	if (unread)
		StrPrintF(buf, "%c%u ", GLYPH_COMPANION, unread);
	TitleConnState(buf);
}

static Boolean Fresh(UInt16 row, void *ctx)
{
	return gRows[row].fresh;
}

static void Rebuild(Boolean draw)
{
	gCount = ConvosBuild(gRows, HOME_MAX_ROWS);
	RowListSetCount(&gList, gCount);
	if (draw) {
		RowListDraw(&gList);
		DrawTitleStatus();
	}
	FreshSeen();
}

Boolean HomeFormHandleEvent(EventType *event)
{
	Int16 tapped = -1;
	UInt16 n;

	switch (event->eType) {
	case frmOpenEvent:
		if (!gRows)
			gRows = MemPtrNew(sizeof(VmConvRow) * HOME_MAX_ROWS);
		if (!gRows)
			return false;
		RowListInit(&gList, HomeGadget, HomeScroll, VM_ROW_H, DrawRow, Selectable, NULL);
		gList.hold = Hold;
		Rebuild(false);
		TitleStatusReset();
		FrmDrawForm(FrmGetActiveForm());
		RowListDraw(&gList);
		DrawTitleStatus();
		if (!gAppAutoConnectTried && !SessionIsConnected()) {
			gAppAutoConnectTried = true;
			AppConnect(TitleStatus, true);
			Rebuild(true);
		}
		return true;

	case frmCloseEvent:
		if (gRows) {
			MemPtrFree(gRows);
			gRows = NULL;
		}
		return false;

	case frmUpdateEvent:
		if (!gRows)
			return false;
		if (event->data.frmUpdate.updateCode == frmRedrawUpdateCode) {
			FrmDrawForm(FrmGetActiveForm());
			RowListDraw(&gList);
			DrawTitleStatus();
			return true;
		}
		gCount = ConvosBuild(gRows, HOME_MAX_ROWS);
		n = FreshMark(gRows, gCount);
		RowListSetCount(&gList, gCount);
		RowListDraw(&gList);
		DrawTitleStatus();
		if (n)
			RowListFlash(&gList, Fresh);
		return true;

	case ctlSelectEvent:
		switch (event->data.ctlSelect.controlID) {
		case HomeContactsButton:
			FrmGotoForm(ContactsForm);
			return true;
		case HomeFindButton:
			FrmGotoForm(SearchForm);
			return true;
		case HomeNodeButton:
			FrmGotoForm(MainForm);
			return true;
		}
		break;

	case penDownEvent:
		if (TitleStatusTapped(event))
			return true;
		break;

	default:
		break;
	}

	if (gRows && RowListHandleEvent(&gList, event, &tapped)) {
		if (tapped >= 0)
			AppOpenConversation(&gRows[tapped].conv);
		return true;
	}
	return false;
}
