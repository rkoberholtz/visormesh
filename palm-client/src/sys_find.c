#include <PalmOS.h>
#include "messages.h"
#include "text_find.h"
#include "sys_find.h"

#define LINE_MAX  64
#define LEAD      10      /* characters shown before a match further along */

static void DrawResult(FindParamsPtr p, const VmMsgHeader *h, UInt16 pos);

/* "Bob: text", cut to the results' width. The font has none of the app's symbols, so they're left out. */
static void DrawResult(FindParamsPtr p, const VmMsgHeader *h, UInt16 pos)
{
	const Char *text = (const Char *)(h + 1);
	Char line[LINE_MAX + VM_NAME_SIZE + 4];
	RectangleType r;
	UInt16 n, i, end;
	Int16 w, len;
	Boolean fits;
	UInt8 c;

	StrCopy(line, h->dir == VM_DIR_OUT ? "You" : h->sender[0] ? h->sender : "DM");
	StrCat(line, ": ");
	n = StrLen(line);
	i = pos > LEAD ? pos - LEAD : 0;
	for (end = n + LINE_MAX - 1; i < h->textLen && n < end; i++) {
		c = (UInt8)text[i];
		line[n++] = c < ' ' || (c >= 0x7F && c < 0xA0) ? ' ' : (Char)c;
	}
	FindGetLineBounds(p, &r);
	w = r.extent.x - 2;
	len = (Int16)n;
	FntCharsInWidth(line, &w, &len, &fits);
	WinEraseRectangle(&r, 0);
	WinDrawChars(line, len, r.topLeft.x + 1, r.topLeft.y);
}

/*
 * recordNum counts from the newest message, and is only ever read back here:
 * the system calls again with it after a full page or an interruption.
 */
void SysFind(FindParamsPtr p)
{
	LocalID id = DmFindDatabase(0, VM_MESSAGES_NAME);
	DmOpenRef db;
	const VmMsgHeader *h;
	MemHandle rec;
	UInt16 i, n, pos, at, skip;
	UInt32 uid;
	Boolean found, full;

	p->more = false;
	db = id ? DmOpenDatabase(0, id, p->dbAccesMode) : 0;
	if (!db)
		return;
	if (FindDrawHeader(p, "VisorMesh Messages")) {
		p->more = true;
		DmCloseDatabase(db);
		return;
	}
	n = DmNumRecords(db);
	for (i = p->recordNum; i < n; i++) {
		/* a tap (Stop, Cancel) or key ends it for now */
		if ((i & 0x0F) == 0 && EvtSysEventAvail(true)) {
			p->recordNum = i;
			p->more = true;
			break;
		}
		rec = DmQueryRecord(db, n - 1 - i);
		if (!rec)
			continue;
		h = MemHandleLock(rec);
		full = false;
		/* a channel that was left has no conversation to open */
		if (!(h->conv.type == VM_CONV_CHANNEL && h->conv.channel == VM_SLOT_GONE)) {
			skip = TextReadable((const Char *)(h + 1), h->textLen);
			found = FindStrInStr((const Char *)(h + 1) + skip, p->strToFind, &pos);
			pos = found ? pos + skip : 0;       /* found by its sender: from the start */
			if (!found)
				found = h->sender[0] && FindStrInStr(h->sender, p->strToFind, &at);
			if (found) {
				DmRecordInfo(db, n - 1 - i, NULL, &uid, NULL);
				full = FindSaveMatch(p, i, pos, 0, uid, 0, id);
				if (!full) {
					DrawResult(p, h, pos);
					p->lineNumber++;
				}
			}
		}
		MemHandleUnlock(rec);
		if (full) {
			p->more = true;
			break;
		}
	}
	DmCloseDatabase(db);
}
