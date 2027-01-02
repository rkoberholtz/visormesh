/* A few Palm OS names for the host, so modules that use them can be tested (test_convos.c). */
#ifndef TEST_PALMOS_H
#define TEST_PALMOS_H

#include <stdio.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "../../src/protocol.h"

typedef uint16_t Err;
typedef int16_t  Coord;
typedef void    *MemHandle;
typedef void    *MemPtr;
typedef struct Db *DmOpenRef;
typedef uint32_t LocalID;
typedef void    *SortRecordInfoPtr;
typedef Int16 DmComparF(void *a, void *b, Int16 other, SortRecordInfoPtr ia, SortRecordInfoPtr ib, MemHandle appInfo);
typedef struct { int unused; } EventType;
typedef struct { int unused; } FormType;
typedef struct { Coord x, y; } PointType;
typedef struct { PointType topLeft, extent; } RectangleType;

#define true  1
#define false 0
#define errNone 0
#define noPreferenceFound (-1)
#define dmErrMemError    0x0201
#define dmMaxRecordIndex 0xFFFF
#define dmHdrAttrBackup  0x0008
#define OffsetOf(t, m)   offsetof(t, m)
#define appErrorClass    0x8000

#define MemSet(p, n, v)     memset(p, v, n)
#define MemMove(d, s, n)    memmove(d, s, n)
#define MemCmp(a, b, n)     memcmp(a, b, n)
#define StrCopy(d, s)       strcpy(d, s)
#define StrNCopy(d, s, n)   strncpy(d, s, n)
#define StrLen(s)           strlen(s)
#define StrPrintF           sprintf
#define StrCompare(a, b)    strcmp(a, b)
#define StrCat(d, s)        strcat(d, s)
#define StrCaselessCompare(a, b) strcasecmp(a, b)
#define SysTicksPerSecond() 100
#define MemPtrNew(n)        (gMemFull ? NULL : malloc(n))
#define MemPtrFree(p)       free(p)

extern int gMemFull;       /* dm_fake.c: no memory for MemPtrNew */

Int16  PrefGetAppPreferences(UInt32 creator, UInt16 id, void *p, UInt16 *size, Boolean saved);
void   PrefSetAppPreferences(UInt32 creator, UInt16 id, Int16 version, void *p, UInt16 size, Boolean saved);
/* dm_fake.c: databases in memory */
UInt16    DmNumRecords(DmOpenRef db);
MemHandle DmQueryRecord(DmOpenRef db, UInt16 i);
MemHandle DmGetRecord(DmOpenRef db, UInt16 i);
MemHandle DmNewRecord(DmOpenRef db, UInt16 *at, UInt32 size);
Err       DmRemoveRecord(DmOpenRef db, UInt16 i);
Err       DmReleaseRecord(DmOpenRef db, UInt16 i, Boolean dirty);
Err       DmRecordInfo(DmOpenRef db, UInt16 i, UInt16 *attr, UInt32 *id, LocalID *chunk);
Err       DmQuickSort(DmOpenRef db, DmComparF *compare, Int16 other);
Err       DmWrite(void *rec, UInt32 off, const void *src, UInt32 n);
Err       DmSet(void *rec, UInt32 off, UInt32 n, UInt8 value);
Err       DmGetLastErr(void);
Err       DmCloseDatabase(DmOpenRef db);
Err       DmOpenDatabaseInfo(DmOpenRef db, LocalID *id, UInt16 *count, UInt16 *mode, UInt16 *card, Boolean *resDb);
Err       DmDatabaseInfo(UInt16 card, LocalID id, Char *name, UInt16 *attrs, UInt16 *v, UInt32 *c, UInt32 *m, UInt32 *b, UInt32 *n, LocalID *a, LocalID *s, UInt32 *t, UInt32 *cr);
Err       DmSetDatabaseInfo(UInt16 card, LocalID id, const Char *name, UInt16 *attrs, UInt16 *v, UInt32 *c, UInt32 *m, UInt32 *b, UInt32 *n, LocalID *a, LocalID *s, UInt32 *t, UInt32 *cr);
void     *MemHandleLock(MemHandle h);
Err       MemHandleUnlock(MemHandle h);
UInt32    MemHandleSize(MemHandle h);
UInt32    TimGetTicks(void);

UInt16 FrmCustomAlert(UInt16 id, const Char *a, const Char *b, const Char *c);

#endif
