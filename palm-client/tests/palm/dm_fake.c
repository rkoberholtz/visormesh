/* Palm OS's Data Manager in memory: databases stay when closed, as on the Visor. */
#include "dm_fake.h"
#include "../../src/db.h"

#define DBS  4
#define RECS 600

typedef struct { UInt32 size, id; UInt8 data[700]; } Rec;
struct Db { Char name[32]; UInt16 attrs, n; Rec *r[RECS]; };

static struct Db gDbs[DBS];
static UInt32 gNextId = 100;
static Rec gLast;
int gDmFull, gDmLocks, gMemFull;
long gDmTotal;

static struct Db *Named(const Char *name)
{
	int i;

	for (i = 0; i < DBS; i++)
		if (strcmp(gDbs[i].name, name) == 0)
			return &gDbs[i];
	return 0;
}

Err DbOpen(const Char *name, UInt32 type, DmOpenRef *db)
{
	(void)type;
	*db = Named(name);
	if (!*db && (*db = Named("")) != 0) {
		strcpy((*db)->name, name);
		(*db)->attrs = dmHdrAttrBackup;
	}
	return *db ? errNone : 1;
}

static int In(const Rec *r, const void *b, UInt16 n)
{
	UInt32 i;

	for (i = 0; i + n <= r->size; i++)
		if (memcmp(r->data + i, b, n) == 0)
			return 1;
	return 0;
}

UInt16 DmFakeAttrs(const Char *name) { return Named(name)->attrs; }
int DmFakeDropped(const void *bytes, UInt16 n) { return In(&gLast, bytes, n); }
int DmFakeHolds(const Char *name, const void *bytes, UInt16 n)
{
	struct Db *db = Named(name);
	UInt16 i;

	for (i = 0; db && i < db->n; i++)
		if (In(db->r[i], bytes, n))
			return 1;
	return 0;
}

UInt16 DmNumRecords(DmOpenRef db) { return db->n; }
MemHandle DmQueryRecord(DmOpenRef db, UInt16 i) { return i < db->n ? db->r[i] : 0; }
MemHandle DmGetRecord(DmOpenRef db, UInt16 i) { return DmQueryRecord(db, i); }
MemHandle DmNewRecord(DmOpenRef db, UInt16 *at, UInt32 size)
{
	Rec *r;

	if (gDmFull || db->n == RECS || size > sizeof(r->data))
		return 0;
	r = calloc(1, sizeof(*r));
	r->size = size;
	r->id = gNextId++;
	*at = db->n;
	db->r[db->n++] = r;
	return r;
}
Err DmRemoveRecord(DmOpenRef db, UInt16 i)
{
	if (i >= db->n)
		return 1;
	gLast = *db->r[i];
	free(db->r[i]);
	for (db->n--; i < db->n; i++)
		db->r[i] = db->r[i + 1];
	return errNone;
}
Err DmQuickSort(DmOpenRef db, DmComparF *compare, Int16 other)
{
	UInt16 i, j;
	Rec *r;

	for (i = 1; i < db->n; i++) {
		r = db->r[i];
		for (j = i; j > 0 && compare(db->r[j - 1]->data, r->data, other, 0, 0, 0) > 0; j--)
			db->r[j] = db->r[j - 1];
		db->r[j] = r;
	}
	return errNone;
}
Err DmReleaseRecord(DmOpenRef db, UInt16 i, Boolean dirty) { (void)db; (void)i; (void)dirty; return errNone; }
Err DmRecordInfo(DmOpenRef db, UInt16 i, UInt16 *attr, UInt32 *id, LocalID *chunk)
{
	(void)attr; (void)chunk;
	if (i >= db->n)
		return 1;
	*id = db->r[i]->id;
	return errNone;
}
static UInt32 SizeOf(const void *rec) { return ((const Rec *)((const UInt8 *)rec - offsetof(Rec, data)))->size; }
Err DmWrite(void *rec, UInt32 off, const void *src, UInt32 n)
{
	if (off + n > SizeOf(rec)) {
		printf("DmWrite past the end of a record\n");
		exit(1);            /* a fatal alert on the Visor */
	}
	memmove((UInt8 *)rec + off, src, n);
	return errNone;
}
Err DmSet(void *rec, UInt32 off, UInt32 n, UInt8 value)
{
	if (off + n > SizeOf(rec))
		exit(1);
	memset((UInt8 *)rec + off, value, n);
	return errNone;
}
Err DmGetLastErr(void) { return 0x0201; }
Err DmCloseDatabase(DmOpenRef db) { (void)db; return errNone; }
Err DmOpenDatabaseInfo(DmOpenRef db, LocalID *id, UInt16 *count, UInt16 *mode, UInt16 *card, Boolean *resDb)
{
	(void)count; (void)mode; (void)resDb;
	*id = (LocalID)(db - gDbs);
	*card = 0;
	return errNone;
}
Err DmDatabaseInfo(UInt16 card, LocalID id, Char *name, UInt16 *attrs, UInt16 *v, UInt32 *c, UInt32 *m, UInt32 *b, UInt32 *n, LocalID *a, LocalID *s, UInt32 *t, UInt32 *cr)
{
	(void)card; (void)name; (void)v; (void)c; (void)m; (void)b; (void)n; (void)a; (void)s; (void)t; (void)cr;
	*attrs = gDbs[id].attrs;
	return errNone;
}
Err DmSetDatabaseInfo(UInt16 card, LocalID id, const Char *name, UInt16 *attrs, UInt16 *v, UInt32 *c, UInt32 *m, UInt32 *b, UInt32 *n, LocalID *a, LocalID *s, UInt32 *t, UInt32 *cr)
{
	(void)card; (void)name; (void)v; (void)c; (void)m; (void)b; (void)n; (void)a; (void)s; (void)t; (void)cr;
	gDbs[id].attrs = *attrs;
	return errNone;
}
void *MemHandleLock(MemHandle h) { gDmTotal++; gDmLocks++; return ((Rec *)h)->data; }
Err MemHandleUnlock(MemHandle h) { (void)h; gDmLocks--; return errNone; }
UInt32 MemHandleSize(MemHandle h) { return ((Rec *)h)->size; }
