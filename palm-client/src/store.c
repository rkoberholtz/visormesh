#include <PalmOS.h>
#include "db.h"
#include "store.h"

static Boolean Open(VmStore *s) VM_SECT8;
static Int16   FindKey(VmStore *s, const UInt8 *key, UInt16 from) VM_SECT8;
static Boolean Remove(VmStore *s, UInt16 i) VM_SECT8;

static Boolean Open(VmStore *s)
{
	LocalID id;
	UInt16 card, attrs;

	if (s->db)
		return true;
	if (DbOpen(s->name, s->type, &s->db) != errNone)
		return false;
	if (s->secret && DmOpenDatabaseInfo(s->db, &id, NULL, NULL, &card, NULL) == errNone &&
	    DmDatabaseInfo(card, id, NULL, &attrs, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL) == errNone &&
	    (attrs & dmHdrAttrBackup)) {
		attrs &= ~dmHdrAttrBackup;
		DmSetDatabaseInfo(card, id, NULL, &attrs, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL);
	}
	return true;
}

void StoreClose(VmStore *s)
{
	if (s->db) {
		DmCloseDatabase(s->db);
		s->db = 0;
	}
}

/* The record of a key, from record 'from' on, or -1. */
static Int16 FindKey(VmStore *s, const UInt8 *key, UInt16 from)
{
	UInt16 i, n = DmNumRecords(s->db);
	MemHandle h;
	Boolean found;

	for (i = from; i < n; i++) {
		h = DmQueryRecord(s->db, i);
		if (!h)
			continue;
		found = MemHandleSize(h) >= s->keyLen && MemCmp(MemHandleLock(h), key, s->keyLen) == 0;
		if (MemHandleSize(h) >= s->keyLen)
			MemHandleUnlock(h);
		if (found)
			return (Int16)i;
	}
	return -1;
}

static Boolean Remove(VmStore *s, UInt16 i)
{
	MemHandle h;

	if (s->secret && (h = DmGetRecord(s->db, i)) != NULL) {
		DmSet(MemHandleLock(h), 0, MemHandleSize(h), 0);
		MemHandleUnlock(h);
		DmReleaseRecord(s->db, i, true);
	}
	return DmRemoveRecord(s->db, i) == errNone;
}

Int16 StoreGet(VmStore *s, const UInt8 *key, void *out, UInt16 size)
{
	MemHandle h;
	UInt16 len;
	Int16 i;

	if (!Open(s) || (i = FindKey(s, key, 0)) < 0)
		return -1;
	h = DmQueryRecord(s->db, (UInt16)i);
	len = (UInt16)(MemHandleSize(h) - s->keyLen);
	if (len > size)
		len = size;
	MemMove(out, (const UInt8 *)MemHandleLock(h) + s->keyLen, len);
	MemHandleUnlock(h);
	return (Int16)len;
}

Boolean StorePut(VmStore *s, const UInt8 *key, const void *data, UInt16 len)
{
	UInt16 at = dmMaxRecordIndex;
	MemHandle h;
	UInt8 *p;
	Int16 i;

	if (!Open(s))
		return false;
	h = DmNewRecord(s->db, &at, (UInt32)s->keyLen + len);
	if (!h)
		return false;
	p = MemHandleLock(h);
	DmWrite(p, 0, key, s->keyLen);
	if (len)
		DmWrite(p, s->keyLen, data, len);
	MemHandleUnlock(h);
	DmReleaseRecord(s->db, at, true);
	i = FindKey(s, key, 0);
	if (i >= 0 && (UInt16)i != at)
		Remove(s, (UInt16)i);
	while (DmNumRecords(s->db) > s->max && Remove(s, 0))
		;
	return true;
}

Boolean StoreDelete(VmStore *s, const UInt8 *key)
{
	Int16 i;

	if (!Open(s))
		return false;
	while ((i = FindKey(s, key, 0)) >= 0)
		if (!Remove(s, (UInt16)i))
			return false;
	return true;
}
