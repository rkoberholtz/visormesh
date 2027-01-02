#include <PalmOS.h>
#include "db.h"
#include "protocol.h"
#include "session.h"
#include "contacts.h"
#include "names.h"
#include "ui/text.h"

/* In the second code segment: see sections.h for the rules. */
static Int16 CompareContacts(void *a, void *b, Int16 other, SortRecordInfoPtr ia, SortRecordInfoPtr ib, MemHandle appInfo) VM_SECT2;
static Err AddContact(const VmContact *c, void *ctx) VM_SECT2;
static Err UpsertContact(const VmContact *c, void *ctx) VM_SECT4;
static void IndexKeys(void *ctx) VM_SECT4;

/* a data array, not a literal: this module is in the second code segment (sections.h) */
static Char DB_NAME[] = "VisorMeshContacts";
#define DB_TYPE     'cont'

static DmOpenRef gDb = 0;
#define GONE_MAX 4
static UInt8  gGone[GONE_MAX][VM_PUB_KEY_SIZE];     /* see ContactsNoteGone */
static UInt16 gGoneN = 0;
static UInt32 gLastMod = 0;    /* newest lastmod of the last download in this run; 0: none yet */

Err ContactsOpen(void)
{
	return gDb ? errNone : DbOpen(DB_NAME, DB_TYPE, &gDb);
}

void ContactsClose(void)
{
	if (gDb) {
		DmCloseDatabase(gDb);
		gDb = 0;
	}
}

UInt16 ContactsCount(void)
{
	return gDb ? DmNumRecords(gDb) : 0;
}

Boolean ContactsGet(UInt16 index, VmContact *out)
{
	MemHandle h;

	if (!gDb || index >= DmNumRecords(gDb))
		return false;
	h = DmQueryRecord(gDb, index);
	if (!h)
		return false;
	MemMove(out, MemHandleLock(h), sizeof(VmContact));
	MemHandleUnlock(h);
	return true;
}

Boolean ContactsFindByPrefix(const UInt8 *prefix6, VmContact *out)
{
	return ContactsFindByPrefixN(prefix6, 6, out);
}

Boolean ContactsFindByPrefixN(const UInt8 *prefix, UInt16 len, VmContact *out)
{
	UInt16 i, n;
	MemHandle h;
	Boolean found = false;

	if (ContactsOpen() != errNone)
		return false;
	n = DmNumRecords(gDb);
	for (i = 0; i < n && !found; i++) {
		const VmContact *c;

		h = DmQueryRecord(gDb, i);
		if (!h)
			continue;
		c = MemHandleLock(h);
		if (MemCmp(c->pubKey, prefix, len) == 0) {
			MemMove(out, c, sizeof(VmContact));
			found = true;
		}
		MemHandleUnlock(h);
	}
	return found;
}

static Int16 CompareContacts(void *a, void *b, Int16 other, SortRecordInfoPtr ia, SortRecordInfoPtr ib,
                           MemHandle appInfo)
{
	UInt8 favA = ((VmContact *)a)->flags & VM_CONTACT_FAVOURITE, favB = ((VmContact *)b)->flags & VM_CONTACT_FAVOURITE;

	if (favA != favB)
		return favA ? -1 : 1;
	return StrCaselessCompare(((VmContact *)a)->name, ((VmContact *)b)->name);
}

/* SessionGetContacts callback: appends one record. */
static Err AddContact(const VmContact *c, void *ctx)
{
	UInt16 index = dmMaxRecordIndex;
	MemHandle h = DmNewRecord(gDb, &index, sizeof(VmContact));
	VmContact copy = *c;

	if (!h)
		return DmGetLastErr();
	NamesNote((const UInt8 *)copy.name, StrLen(copy.name), false);
	TxtUtf8NameToPalm(copy.name, sizeof(copy.name));
	DmWrite(MemHandleLock(h), 0, &copy, sizeof(VmContact));
	MemHandleUnlock(h);
	DmReleaseRecord(gDb, index, true);
	return errNone;
}

Err ContactsRefresh(UInt32 *count)
{
	UInt16 oldCount, i;
	UInt32 lastMod, total;
	Err err;

	err = ContactsOpen();
	if (err != errNone)
		return err;
	oldCount = DmNumRecords(gDb);

	total = 0;
	err = SessionGetContacts(0, AddContact, NULL, &total, &lastMod);
	if (count)
		*count = total;
	if (err != errNone) {
		/* drop what this attempt added; keep the previous list */
		for (i = DmNumRecords(gDb); i > oldCount; i--)
			DmRemoveRecord(gDb, i - 1);
		return err;
	}
	for (i = 0; i < oldCount; i++)
		DmRemoveRecord(gDb, 0);
	DmQuickSort(gDb, CompareContacts, 0);
	gLastMod = lastMod;
	return errNone;
}

/*
 * An update under way. Finding each contact by reading through the list took
 * about 50 ms on a 33 MHz Visor: a night's changes froze it for many seconds.
 * So the start of every key is noted first, and only records that match are read.
 */
typedef struct {
	UInt16  changed;
	Boolean indexed;
	UInt16  n;              /* records in keys; any after them are new in this update */
	UInt16 *keys;           /* NULL: no memory, so every record is read */
} Update;

static void IndexKeys(void *ctx)
{
	Update *u = (Update *)ctx;
	UInt16 i, n = DmNumRecords(gDb);
	MemHandle h;

	u->indexed = true;
	u->keys = n ? MemPtrNew(n * sizeof(UInt16)) : NULL;
	if (!u->keys)
		return;
	for (i = 0; i < n; i++) {
		h = DmQueryRecord(gDb, i);
		u->keys[i] = 0;
		if (!h)
			continue;
		MemMove(&u->keys[i], ((const VmContact *)MemHandleLock(h))->pubKey, sizeof(UInt16));
		MemHandleUnlock(h);
	}
	u->n = n;
}

/* SessionGetContacts callback for ContactsUpdate: replaces the record with the same key, or adds one. */
static Err UpsertContact(const VmContact *c, void *ctx)
{
	Update *u = (Update *)ctx;
	UInt16 i, n = DmNumRecords(gDb), index = dmMaxRecordIndex, first;
	VmContact copy = *c;
	MemHandle h;

	if (!u->indexed)
		IndexKeys(u);
	MemMove(&first, c->pubKey, sizeof(first));
	NamesNote((const UInt8 *)copy.name, StrLen(copy.name), false);
	TxtUtf8NameToPalm(copy.name, sizeof(copy.name));
	for (i = 0; i < n; i++) {
		if (i < u->n && u->keys[i] != first)
			continue;
		h = DmQueryRecord(gDb, i);
		if (h && MemCmp(((const VmContact *)MemHandleLock(h))->pubKey, c->pubKey, VM_PUB_KEY_SIZE) == 0) {
			MemHandleUnlock(h);
			index = i;
			break;
		}
		if (h)
			MemHandleUnlock(h);
	}
	h = index == dmMaxRecordIndex ? DmNewRecord(gDb, &index, sizeof(VmContact)) : DmGetRecord(gDb, index);
	if (!h)
		return DmGetLastErr();
	DmWrite(MemHandleLock(h), 0, &copy, sizeof(VmContact));
	MemHandleUnlock(h);
	DmReleaseRecord(gDb, index, true);
	u->changed++;
	return errNone;
}

Err ContactsUpdate(void)
{
	UInt32 total, lastMod = 0;
	Update u;
	Err err;

	if (!gLastMod)
		return ContactsRefresh(NULL);
	err = ContactsOpen();
	if (err != errNone)
		return err;
	MemSet(&u, sizeof(u), 0);
	err = SessionGetContacts(gLastMod, UpsertContact, &u, &total, &lastMod);
	if (u.keys)
		MemPtrFree(u.keys);
	if (u.changed)
		DmQuickSort(gDb, CompareContacts, 0);    /* a new or renamed contact */
	if (err == errNone && lastMod > gLastMod)
		gLastMod = lastMod;
	return err;
}

Boolean ContactsFindByName(const Char *name, VmContact *out)
{
	UInt16 i, n;

	if (ContactsOpen() != errNone)
		return false;
	n = DmNumRecords(gDb);
	for (i = 0; i < n; i++)
		if (ContactsGet(i, out) && out->type == VM_ADV_TYPE_CHAT && StrCompare(out->name, name) == 0)
			return true;
	return false;
}

void ContactsNoteGone(const UInt8 *pubKey)
{
	if (gGoneN < GONE_MAX)
		MemMove(gGone[gGoneN++], pubKey, VM_PUB_KEY_SIZE);
}

Boolean ContactsDropGone(void)
{
	UInt16 i;
	VmContact c;
	Boolean changed = false;

	if (!gGoneN || ContactsOpen() != errNone)
		return false;
	for (; gGoneN > 0; gGoneN--)
		for (i = DmNumRecords(gDb); i > 0; i--)
			if (ContactsGet(i - 1, &c) && MemCmp(c.pubKey, gGone[gGoneN - 1], VM_PUB_KEY_SIZE) == 0) {
				DmRemoveRecord(gDb, i - 1);
				changed = true;
				break;
			}
	return changed;
}
