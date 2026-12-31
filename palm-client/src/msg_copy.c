#include <PalmOS.h>
#include "resources.h"
#include "session.h"
#include "messages.h"
#include "convos.h"
#include "ui/emoji.h"
#include "ui/glyphs.h"
#include "msg_copy.h"

static void   Add(Char *out, UInt16 *n, const Char *s, UInt16 len) VM_SECT6;
static UInt16 MemoText(const VmMsgHeader *h, Char *out) VM_SECT6;
static UInt16 MemoPlace(DmOpenRef db, const Char *text) VM_SECT6;
static Err    MemoWrite(DmOpenRef db, const Char *text, UInt16 len) VM_SECT6;

#define MEMO_TYPE  'DATA'
#define MEMO_MAX   1000        /* a message, with its emoji written out */

void MsgCopyText(UInt16 index)
{
	const VmMsgHeader *h = MessagesLock(index);

	if (!h)
		return;
	ClipboardAddItem(clipboardText, h + 1, h->textLen);
	MessagesRelease(index);
}

/* Appends s; Memo Pad's fonts have none of the app's symbols, so emoji go in by name. */
static void Add(Char *out, UInt16 *n, const Char *s, UInt16 len)
{
	Char name[EMOJI_NAME_SIZE + 2], one[2];
	const Char *put;
	UInt16 i, k;

	one[1] = 0;
	for (i = 0; i < len; i++) {
		put = one;
		one[0] = s[i];
		if (s[i] == GLYPH_RIGHT) {
			put = "->";
		} else if (s[i] == GLYPH_LEFT) {
			put = "<-";
		} else if (s[i] != GLYPH_ELLIPSIS && (UInt8)s[i] >= 0x80 && (UInt8)s[i] < 0xA0) {
			name[0] = '(';
			if (EmojiName(s[i], name + 1)) {
				StrCat(name, ")");
				put = name;
			} else {
				put = s[i] == GLYPH_EMOJI ? "(emoji)" : "*";
			}
		}
		k = StrLen(put);
		if (*n + k >= MEMO_MAX)
			break;
		MemMove(out + *n, put, k);
		*n += k;
	}
	out[*n] = 0;
}

/* The text first, as Memo Pad lists a memo by its first line; then "Bob, Test" and the date. */
static UInt16 MemoText(const VmMsgHeader *h, Char *out)
{
	Char who[VM_NAME_SIZE], when[dateStringLength + timeStringLength + 2];
	UInt16 n = 0;
	DateTimeType dt;

	Add(out, &n, (const Char *)(h + 1), h->textLen);
	Add(out, &n, "\n\n", 2);
	ConvName(&h->conv, who, sizeof(who));
	if (h->dir == VM_DIR_OUT)
		Add(out, &n, "Me, to ", 7);
	else if (h->sender[0]) {
		Add(out, &n, h->sender, StrLen(h->sender));
		Add(out, &n, ", in ", 5);
	}
	Add(out, &n, who, StrLen(who));
	Add(out, &n, "\n", 1);
	TimSecondsToDateTime(SessionLocalPalm(h->received), &dt);
	DateToAscii((UInt8)dt.month, (UInt8)dt.day, (UInt16)dt.year, (DateFormatType)PrefGetPreference(prefDateFormat), when);
	StrCat(when, " ");
	TimeToAscii((UInt8)dt.hour, (UInt8)dt.minute, (TimeFormatType)PrefGetPreference(prefTimeFormat), when + StrLen(when));
	Add(out, &n, when, StrLen(when));
	return n;
}

/*
 * Where the memo goes: in its place if the memos are in alphabetical order
 * (a Memo Pad preference, which expects them to stay so), else at the end.
 */
static UInt16 MemoPlace(DmOpenRef db, const Char *text)
{
	UInt16 i, n = DmNumRecords(db), attr, at = dmMaxRecordIndex;
	MemHandle h, last = NULL;
	Boolean sorted = true;

	for (i = 0; i < n && sorted; i++) {
		if (DmRecordInfo(db, i, &attr, NULL, NULL) != errNone || attr & dmRecAttrDelete)
			continue;       /* deleted ones wait at the end for HotSync */
		h = DmQueryRecord(db, i);
		if (!h)
			continue;
		if (last) {
			sorted = StrCompare(MemHandleLock(last), MemHandleLock(h)) <= 0;
			MemHandleUnlock(last);
			MemHandleUnlock(h);
		}
		if (at == dmMaxRecordIndex) {
			if (StrCompare(MemHandleLock(h), text) > 0)
				at = i;
			MemHandleUnlock(h);
		}
		last = h;
	}
	return sorted ? at : dmMaxRecordIndex;
}

static Err MemoWrite(DmOpenRef db, const Char *text, UInt16 len)
{
	UInt16 at = MemoPlace(db, text);
	MemHandle h = DmNewRecord(db, &at, (UInt32)len + 1);
	Err err;

	if (!h)
		return DmGetLastErr();
	err = DmWrite(MemHandleLock(h), 0, text, (UInt32)len + 1);
	MemHandleUnlock(h);
	DmReleaseRecord(db, at, true);
	return err;
}

void MsgSaveMemo(UInt16 index)
{
	const VmMsgHeader *h;
	Char *text = MemPtrNew(MEMO_MAX);
	DmOpenRef db;
	UInt16 len = 0;
	Err err = memErrNotEnoughSpace;

	if (text && (h = MessagesLock(index)) != NULL) {
		len = MemoText(h, text);
		MessagesRelease(index);
	}
	if (len) {
		db = DmOpenDatabaseByTypeCreator(MEMO_TYPE, sysFileCMemo, dmModeReadWrite);
		if (db) {
			err = MemoWrite(db, text, len);
			DmCloseDatabase(db);
		} else {
			err = dmErrCantOpen;
		}
	}
	if (text)
		MemPtrFree(text);
	FrmCustomAlert(NoteAlert, err == errNone ? "Saved to Memo Pad." :
	               err == dmErrCantOpen ? "Memo Pad has no memos database yet. Open Memo Pad once, then try again." :
	               "There isn't enough memory to save it.", "", "");
}
