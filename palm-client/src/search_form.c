#include <PalmOS.h>
#include "resources.h"
#include "session.h"
#include "messages.h"
#include "channels.h"
#include "contacts.h"
#include "convos.h"
#include "app.h"
#include "text_find.h"
#include "ui/draw.h"
#include "ui/text.h"
#include "ui/title.h"
#include "ui/rowlist.h"
#include "search_form.h"

static UInt16 MatchAt(const VmMsgHeader *h, Boolean *inText) VM_SECT3;
static void DrawRow(UInt16 row, const RectangleType *b, void *ctx) VM_SECT3;
static void Search(void) VM_SECT3;
static void DrawAll(void) VM_SECT3;
static Boolean ReadFind(FormType *form) VM_SECT3;

#define ROW_H       (VM_CHIP_H + VM_ROW_H + 1)     /* the conversation's chip, then the text */
#define NAME_CHARS  16
#define TEXT_X      6

static RowList gList;
static Char    gFind[21];          /* the field's MAXCHARS + 1; kept until Done, for Back from a result */
static UInt16  gTop = 0;           /* the list's scroll position, likewise */
static UInt16 *gHits = NULL;       /* the matching records, newest first; NULL: the form isn't open */
static UInt16  gHitN = 0;
static Boolean gDone;              /* closing by Done: forget the search */

/* Where the text is in the message (inText), or TEXT_NOT_FOUND; also looks in the sender's name. */
static UInt16 MatchAt(const VmMsgHeader *h, Boolean *inText)
{
	const Char *text = (const Char *)(h + 1);
	UInt16 skip = TextReadable(text, h->textLen), pos;

	*inText = true;
	pos = TextFind(text + skip, h->textLen - skip, gFind);
	if (pos != TEXT_NOT_FOUND)
		return pos + skip;
	*inText = false;
	return TextFind(h->sender, StrLen(h->sender), gFind);
}

/* Finds the messages again: they may have changed as well as the text. */
static void Search(void)
{
	UInt16 i;
	const VmMsgHeader *h;
	Boolean inText;

	gHitN = 0;
	if (gFind[0]) {
		for (i = MessagesCount(); i > 0 && gHitN < VM_MAX_MESSAGES; i--) {
			h = MessagesLock(i - 1);
			if (!h)
				continue;
			/* a channel that was left has no conversation to open */
			if (!(h->conv.type == VM_CONV_CHANNEL && h->conv.channel == VM_SLOT_GONE) &&
			    MatchAt(h, &inText) != TEXT_NOT_FOUND)
				gHits[gHitN++] = i - 1;
			MessagesRelease(i - 1);
		}
	}
	RowListSetCount(&gList, gHitN);
}

static void DrawRow(UInt16 row, const RectangleType *b, void *ctx)
{
	const VmMsgHeader *h = MessagesLock(gHits[row]);
	FontID old;
	Coord x = b->topLeft.x + 1, y = b->topLeft.y, right = b->topLeft.x + b->extent.x - 1, ageX;
	Char name[VM_NAME_SIZE], line[TEXT_SNIPPET], age[12];
	const Char *text;
	UInt16 pos, skip;
	UInt32 now;
	Boolean inText;

	if (!h)
		return;
	old = FntSetFont(vmSmallFont);
	ConvName(&h->conv, name, sizeof(name));
	name[NAME_CHARS] = 0;
	x += DrawChip(name, x, y) + 4;
	now = SessionNow();
	TxtFormatAge(age, now > h->received ? now - h->received : 0);
	ageX = DrawRight(age, right, y + 1);
	DrawCut(h->dir == VM_DIR_OUT ? "you" : h->sender, x, y + 1, ageX - 4 - x);

	text = (const Char *)(h + 1);
	skip = TextReadable(text, h->textLen);
	pos = MatchAt(h, &inText);
	if (skip && skip >= h->textLen)          /* found by its sender: a picture or song has no text to show */
		StrCopy(line, text[0] == 'i' ? "[image]" : "[song]");
	else
		TextSnippet(line, text + skip, h->textLen - skip, inText && pos != TEXT_NOT_FOUND ? pos - skip : 0);
	DrawCut(line, b->topLeft.x + TEXT_X, y + VM_CHIP_H, right - (b->topLeft.x + TEXT_X));
	MessagesRelease(gHits[row]);
	FntSetFont(old);
}

static void DrawAll(void)
{
	Char s[16];
	FontID old;

	RowListDraw(&gList);
	s[0] = 0;
	if (gFind[0])
		StrPrintF(s, "%u found", gHitN);
	TitleStatus(s);
	if (gHitN)
		return;
	old = FntSetFont(vmSmallFont);
	if (gFind[0])
		DrawWrap("No messages match.", 4, 20, 146);
	else
		DrawWrap("Write part of a message, or of its sender's name.", 4, 20, 146);
	FntSetFont(old);
}

/* Takes the field's text; true if it changed. */
static Boolean ReadFind(FormType *form)
{
	const Char *text = FldGetTextPtr(FrmGetObjectPtr(form, FrmGetObjectIndex(form, SearchField)));

	if (!text)
		text = "";
	if (StrCompare(text, gFind) == 0)
		return false;
	StrNCopy(gFind, text, sizeof(gFind) - 1);
	gFind[sizeof(gFind) - 1] = 0;
	return true;
}

Boolean SearchOpenMessage(UInt32 uid, UInt16 backForm)
{
	const VmMsgHeader *h;
	VmConv conv;
	UInt16 i;

	/* from the Visor's Find, no screen has opened these yet */
	ChannelsOpen();
	ContactsOpen();
	if (!uid || MessagesOpen() != errNone)
		return false;
	for (i = MessagesCount(); i > 0; i--)
		if (MessagesUniqueId(i - 1) == uid)
			break;
	if (!i || !(h = MessagesLock(i - 1)))
		return false;
	conv = h->conv;
	MessagesRelease(i - 1);
	AppOpenConversation(&conv);
	gAppFoundMsg = uid;
	gAppBackForm = backForm;
	return true;
}

Boolean SearchFormHandleEvent(EventType *event)
{
	FormType *form = FrmGetActiveForm();
	FieldType *field = FrmGetObjectPtr(form, FrmGetObjectIndex(form, SearchField));
	Int16 tapped = -1;

	switch (event->eType) {
	case frmOpenEvent:
		if (!gHits)
			gHits = MemPtrNew(VM_MAX_MESSAGES * sizeof(UInt16));
		if (!gHits)
			return false;
		gDone = false;
		ChannelsOpen();
		ContactsOpen();
		MessagesOpen();
		RowListInit(&gList, SearchGadget, SearchScroll, ROW_H, DrawRow, NULL, NULL);
		TitleStatusReset();
		Search();
		RowListScrollTo(&gList, gTop);
		FrmDrawForm(form);
		FrmSetFocus(form, FrmGetObjectIndex(form, SearchField));
		if (gFind[0])
			FldInsert(field, gFind, StrLen(gFind));
		DrawAll();
		return true;

	case frmCloseEvent:
		if (gHits)
			MemPtrFree(gHits);
		gHits = NULL;
		gTop = gList.top;
		if (gDone) {
			gFind[0] = 0;
			gTop = 0;
		}
		return false;

	case frmUpdateEvent:
		if (!gHits)
			return false;
		if (event->data.frmUpdate.updateCode == frmRedrawUpdateCode) {
			FrmDrawForm(form);
			TitleStatusReset();
		}
		ReadFind(form);
		Search();
		DrawAll();
		return true;

	case ctlSelectEvent:
		if (event->data.ctlSelect.controlID == SearchDoneButton) {
			gDone = true;
			FrmGotoForm(HomeForm);
			return true;
		}
		break;

	case keyDownEvent:
		if (!gHits || event->data.keyDown.modifiers & commandKeyMask || event->data.keyDown.chr == pageUpChr ||
		    event->data.keyDown.chr == pageDownChr)
			break;
		FldHandleEvent(field, event);
		break;

	default:
		break;
	}

	/* written, pasted or cut: whichever way the text changed */
	if (gHits && event->eType != ctlSelectEvent && ReadFind(form)) {
		gList.top = 0;
		Search();
		DrawAll();
	}
	if (event->eType == keyDownEvent && !(event->data.keyDown.modifiers & commandKeyMask) &&
	    event->data.keyDown.chr != pageUpChr && event->data.keyDown.chr != pageDownChr)
		return true;
	if (gHits && RowListHandleEvent(&gList, event, &tapped)) {
		if (tapped >= 0)
			SearchOpenMessage(MessagesUniqueId(gHits[tapped]), SearchForm);
		return true;
	}
	return false;
}
