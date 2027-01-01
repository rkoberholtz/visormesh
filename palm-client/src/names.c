#include <PalmOS.h>
#include "db.h"
#include "protocol.h"
#include "ui/text.h"
#include "name_fmt.h"
#include "names.h"

#define NAMES_MAX 128       /* the oldest goes first; contacts' come back with the next download */

typedef struct {
	Char  shown[VM_NAME_SIZE];      /* as the Visor has it */
	UInt8 len;
	UInt8 name[VM_NAME_SIZE - 1];
} NameRec;

static Boolean Open(void) VM_SECT5;
static Int16   FindShown(const Char *shown, NameRec *out) VM_SECT5;
static UInt16  Original(const Char *shown, UInt8 *out) VM_SECT5;

static Char DB_NAME[] = "VisorMeshNames";
#define DB_TYPE 'name'

static DmOpenRef gDb = 0;

static Boolean Open(void)
{
	return gDb || DbOpen(DB_NAME, DB_TYPE, &gDb) == errNone;
}

void NamesClose(void)
{
	if (gDb) {
		DmCloseDatabase(gDb);
		gDb = 0;
	}
}

/* The record of a name as shown, or -1. */
static Int16 FindShown(const Char *shown, NameRec *out)
{
	UInt16 i, n;
	MemHandle h;
	const NameRec *p;
	Boolean found;

	if (!Open())
		return -1;
	n = DmNumRecords(gDb);
	for (i = 0; i < n; i++) {
		h = DmQueryRecord(gDb, i);
		if (!h)
			continue;
		p = (const NameRec *)MemHandleLock(h);
		found = StrCompare(p->shown, shown) == 0;
		if (found)
			*out = *p;
		MemHandleUnlock(h);
		if (found)
			return (Int16)i;
	}
	return -1;
}

void NamesNote(const UInt8 *name, UInt16 len, Boolean heard)
{
	NameRec r, was;
	UInt16 at = dmMaxRecordIndex;
	MemHandle h;
	Boolean lossy;
	Int16 i;

	if (len == 0 || len > sizeof(r.name))
		return;
	MemSet(&r, sizeof(r), 0);
	lossy = VmNameLossy(name, len, r.shown);
	if (!lossy && !heard)
		return;
	i = FindShown(r.shown, &was);
	if (i >= 0) {
		if (!heard || (lossy && was.len == len && MemCmp(was.name, name, len) == 0))
			return;
		DmRemoveRecord(gDb, (UInt16)i);
	}
	if (!lossy || !gDb)
		return;                 /* someone's name really is what the other one looks like */
	r.len = (UInt8)len;
	MemMove(r.name, name, len);
	while (DmNumRecords(gDb) >= NAMES_MAX)
		DmRemoveRecord(gDb, 0);
	h = DmNewRecord(gDb, &at, sizeof(r));
	if (!h)
		return;
	DmWrite(MemHandleLock(h), 0, &r, sizeof(r));
	MemHandleUnlock(h);
	DmReleaseRecord(gDb, at, true);
}

/* VmNameFn */
static UInt16 Original(const Char *shown, UInt8 *out)
{
	NameRec r;

	if (FindShown(shown, &r) < 0)
		return 0;
	MemMove(out, r.name, r.len);
	return r.len;
}

UInt16 NamesTextToUtf8(const Char *in, UInt16 inLen, UInt8 *out, UInt16 outSize)
{
	return VmTextToUtf8(in, inLen, out, outSize, Original);
}

UInt16 NamesToUtf8(const Char *name, UInt8 *out, UInt16 outSize)
{
	UInt8 known[VM_NAME_SIZE];
	UInt16 n = Original(name, known);

	if (n == 0)
		return TxtPalmToUtf8(name, StrLen(name), out, outSize);
	if (n > outSize)
		return 0;
	MemMove(out, known, n);
	return n;
}
