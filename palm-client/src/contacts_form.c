/*
 * Contacts, MeshTerm style: our node pinned first (star), then the stored
 * contacts by name, each with its type mark, name, when it was last heard and
 * its route. Refresh downloads the list, Add adds one by key; tap a contact
 * for its details. Writing in Find narrows the list to names with that text,
 * and the picker beside it to favourites or one type; both last until Done, so coming back
 * from a contact finds the same list.
 */
#include <PalmOS.h>
#include "resources.h"
#include "protocol.h"
#include "session.h"
#include "contacts.h"
#include "convos.h"
#include "app.h"
#include "ui/draw.h"
#include "ui/text.h"
#include "ui/rowlist.h"
#include "contacts_form.h"
#include "contact_form.h"
#include "contact_find.h"
#include "screen_fmt.h"

/* In the second code segment: see sections.h for the rules. */
static UInt16 SelfRows(void) VM_SECT2;
static void DrawRow(UInt16 row, const RectangleType *b, void *ctx) VM_SECT2;
static void Load(Boolean draw) VM_SECT2;
static UInt8 PickedType(void) VM_SECT3;
static Boolean Filtering(void) VM_SECT3;
static void FreeShown(void) VM_SECT3;
static void FindShown(void) VM_SECT3;
static Boolean ReadFind(FormType *form) VM_SECT3;
static void ShowFind(FormType *form) VM_SECT3;
static UInt16 ShownCount(void) VM_SECT2;
static Boolean GetShown(UInt16 row, VmContact *c) VM_SECT2;
static void SetTitle(FormType *form) VM_SECT2;
static void Refresh(void) VM_SECT2;
static void ShowDetails(UInt16 row) VM_SECT2;

#define NAME_X   8
#define NAME_W   82

static RowList gList;

static Char    gFind[16];         /* Find's text; the field's MAXCHARS + 1 */
static UInt8   gPick = 0;         /* ContactsTypeList's selection */
static UInt16 *gShown = NULL;     /* while narrowed: the contacts to show; NULL: all of them */
static UInt16  gShownN = 0;

Char ContactTypeGlyph(UInt8 type)
{
	switch (type) {
	case VM_ADV_TYPE_CHAT:     return GLYPH_COMPANION;
	case VM_ADV_TYPE_REPEATER: return GLYPH_REPEATER;
	case VM_ADV_TYPE_ROOM:     return GLYPH_ROOM;
	case VM_ADV_TYPE_SENSOR:   return GLYPH_SENSOR;
	default:                   return GLYPH_UNKNOWN;
	}
}

const Char *ContactTypeName(UInt8 type)
{
	switch (type) {
	case VM_ADV_TYPE_CHAT:     return "Companion";
	case VM_ADV_TYPE_REPEATER: return "Repeater";
	case VM_ADV_TYPE_ROOM:     return "Room";
	case VM_ADV_TYPE_SENSOR:   return "Sensor";
	default:                   return "Unknown";
	}
}

/* "direct", "2 hops", or "flood" (no known path). */
void ContactFormatRoute(Char *out, UInt8 pathLen)
{
	UInt8 hops = VM_PATH_HOPS(pathLen);

	if (pathLen == VM_PATH_UNKNOWN)
		StrCopy(out, "flood");
	else if (hops == 0)
		StrCopy(out, "direct");
	else
		StrPrintF(out, "%u hop%s", hops, hops == 1 ? "" : "s");
}

#define PICK_FAVOURITES 1

/* ContactsTypeList's order: All, Favourites, then the types */
static UInt8 PickedType(void)
{
	switch (gPick) {
	case 2:  return VM_ADV_TYPE_CHAT;
	case 3:  return VM_ADV_TYPE_REPEATER;
	case 4:  return VM_ADV_TYPE_ROOM;
	case 5:  return VM_ADV_TYPE_SENSOR;
	default: return VM_FIND_ANY;
	}
}

static Boolean Filtering(void)
{
	return gFind[0] || gPick;
}

static void FreeShown(void)
{
	if (gShown)
		MemPtrFree(gShown);
	gShown = NULL;
	gShownN = 0;
}

/* Lists the contacts Find and the picker ask for. Without the memory for it, all are shown. */
static void FindShown(void)
{
	UInt16 i, n = ContactsCount();
	UInt8 type = PickedType();
	VmContact c;

	FreeShown();
	if (!Filtering())
		return;
	gShown = MemPtrNew((n + 1) * sizeof(UInt16));
	if (!gShown)
		return;
	for (i = 0; i < n; i++)
		if (ContactsGet(i, &c) && (gPick != PICK_FAVOURITES || c.flags & VM_CONTACT_FAVOURITE) &&
		    ContactMatches(c.name, c.type, gFind, type))
			gShown[gShownN++] = i;
}

/* Takes Find's text; true if it changed. */
static Boolean ReadFind(FormType *form)
{
	const Char *text = FldGetTextPtr(FrmGetObjectPtr(form, FrmGetObjectIndex(form, ContactsFindField)));

	if (!text)
		text = "";
	if (StrCompare(text, gFind) == 0)
		return false;
	StrNCopy(gFind, text, sizeof(gFind) - 1);
	gFind[sizeof(gFind) - 1] = 0;
	return true;
}

/* On opening: Find and the picker as they were left, ready to write in. */
static void ShowFind(FormType *form)
{
	ListType *list = FrmGetObjectPtr(form, FrmGetObjectIndex(form, ContactsTypeList));

	LstSetSelection(list, gPick);
	CtlSetLabel(FrmGetObjectPtr(form, FrmGetObjectIndex(form, ContactsTypeTrigger)), LstGetSelectionText(list, gPick));
	FrmSetFocus(form, FrmGetObjectIndex(form, ContactsFindField));
	if (gFind[0])
		FldInsert(FrmGetObjectPtr(form, FrmGetObjectIndex(form, ContactsFindField)), gFind, StrLen(gFind));
}

static UInt16 ShownCount(void)
{
	return gShown ? gShownN : ContactsCount();
}

static Boolean GetShown(UInt16 row, VmContact *c)
{
	if (!gShown)
		return ContactsGet(row, c);
	return row < gShownN && ContactsGet(gShown[row], c);
}

/* Row 0 is our own node when connected and the list isn't narrowed; the stored contacts follow. */
static UInt16 SelfRows(void)
{
	return SessionIsConnected() && !gShown ? 1 : 0;
}

static void DrawRow(UInt16 row, const RectangleType *b, void *ctx)
{
	FontID old = FntSetFont(vmSmallFont);
	Coord x = b->topLeft.x, y = b->topLeft.y, right = x + b->extent.x, end;
	Char mark, buf[16];
	VmContact c;

	if (row < SelfRows()) {
		mark = GLYPH_SELF;
		WinDrawChars(&mark, 1, x + 1, y);
		DrawCut(SessionSelf()->name, x + NAME_X, y, NAME_W);
		DrawRight("you", right - 1, y);
		FntSetFont(old);
		return;
	}
	if (!GetShown(row - SelfRows(), &c)) {
		FntSetFont(old);
		return;
	}
	mark = ContactTypeGlyph(c.type);
	WinDrawChars(&mark, 1, x + 1, y);
	/* age at the right; the route only when known (most are flood), so names get the room */
	if (c.lastAdvert) {
		UInt32 now = SessionNow();

		TxtFormatAge(buf, now > c.lastAdvert ? now - c.lastAdvert : 0);
		DrawRight(buf, right - 1, y);
	}
	end = right - 1 - FntCharsWidth("000d", 4) - 4;
	if (c.outPathLen != VM_PATH_UNKNOWN) {
		ContactFormatRoute(buf, c.outPathLen);
		DrawRight(buf, end, y);
		end -= FntCharsWidth(buf, StrLen(buf)) + 4;
	}
	x += NAME_X;
	if (c.flags & VM_CONTACT_FAVOURITE) {
		mark = GLYPH_HEART;
		WinDrawChars(&mark, 1, x, y);
		x += FntCharWidth(mark) + 1;
	}
	DrawCut(c.name, x, y, end - x);
	FntSetFont(old);
}

static void Load(Boolean draw)
{
	ContactsOpen();
	FindShown();
	RowListSetCount(&gList, (UInt16)(ShownCount() + SelfRows()));
	SetTitle(FrmGetActiveForm());
	if (!draw)
		return;
	RowListDraw(&gList);
	if (gShown && !gShownN)
		DrawCut("No contacts match.", NAME_X, 18, 140);
}

/* Title: "Contacts (n)", counting the ones shown; all of them, near the radio's limit, "n of max". */
static void SetTitle(FormType *form)
{
	static Char title[SCR_CONTACTS_TITLE];

	ScrContactsTitle(title, ShownCount(), gShown || !SessionIsConnected() ? 0 : SessionDevice()->maxContacts);
	FrmCopyTitle(form, title);
}

static void Refresh(void)
{
	Char msg[48];
	Err err;

	if (!SessionIsConnected()) {
		FrmCustomAlert(SettingsErrorAlert, "Connect to the radio first (Node).", "", "");
		return;
	}
	err = ContactsRefresh(NULL);
	Load(true);
	if (err != errNone) {
		AppErrorText(err, msg);
		FrmCustomAlert(SettingsErrorAlert, msg, "", "");
	}
}

static void ShowDetails(UInt16 row)
{
	VmContact c;

	if (row >= SelfRows() && GetShown(row - SelfRows(), &c))
		ContactFormOpen(&c);
}

Boolean ContactsFormHandleEvent(EventType *event)
{
	FormType *form = FrmGetActiveForm();
	Int16 tapped = -1;

	switch (event->eType) {
	case frmOpenEvent:
		RowListInit(&gList, ContactsGadget, ContactsScroll, VM_ROW_H, DrawRow, NULL, NULL);
		Load(false);
		FrmDrawForm(form);
		ShowFind(form);
		Load(true);
		return true;

	case frmCloseEvent:
		FreeShown();
		return false;

	case frmUpdateEvent:
		ReadFind(form);     /* the on-screen keyboard changes it without key events */
		if (event->data.frmUpdate.updateCode == frmRedrawUpdateCode)
			FrmDrawForm(form);
		Load(true);
		return true;

	case ctlSelectEvent:
		switch (event->data.ctlSelect.controlID) {
		case ContactsRefreshButton:
			Refresh();
			return true;
		case ContactsDoneButton:
			gFind[0] = 0;
			gPick = 0;
			FrmGotoForm(HomeForm);
			return true;
		case ContactsAddButton:
			if (SessionIsConnected())
				FrmGotoForm(ContactAddForm);
			else
				FrmCustomAlert(SettingsErrorAlert, "Connect to the radio first (Node).", "", "");
			return true;
		}
		break;

	case popSelectEvent:
		if (event->data.popSelect.controlID == ContactsTypeTrigger && event->data.popSelect.selection >= 0) {
			gPick = (UInt8)event->data.popSelect.selection;
			gList.top = 0;
			Load(true);
		}
		return false;       /* the form sets the picker's label */

	case keyDownEvent:
		if (event->data.keyDown.modifiers & commandKeyMask || event->data.keyDown.chr == pageUpChr ||
		    event->data.keyDown.chr == pageDownChr)
			break;
		FldHandleEvent(FrmGetObjectPtr(form, FrmGetObjectIndex(form, ContactsFindField)), event);
		if (ReadFind(form)) {
			gList.top = 0;
			Load(true);
		}
		return true;

	default:
		break;
	}

	if (RowListHandleEvent(&gList, event, &tapped)) {
		if (tapped >= 0)
			ShowDetails((UInt16)tapped);
		return true;
	}
	return false;
}
