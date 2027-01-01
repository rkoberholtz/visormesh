/* A few Palm OS names for the host, so modules that use them can be tested (test_convos.c). */
#ifndef TEST_PALMOS_H
#define TEST_PALMOS_H

#include <stdio.h>
#include <string.h>
#include "../../src/protocol.h"

typedef uint16_t Err;
typedef int16_t  Coord;
typedef void    *MemHandle;
typedef struct { int unused; } EventType;
typedef struct { int unused; } FormType;
typedef struct { Coord x, y; } PointType;
typedef struct { PointType topLeft, extent; } RectangleType;

#define true  1
#define false 0
#define errNone 0
#define noPreferenceFound (-1)

#define MemSet(p, n, v)     memset(p, v, n)
#define MemMove(d, s, n)    memmove(d, s, n)
#define MemCmp(a, b, n)     memcmp(a, b, n)
#define StrCopy(d, s)       strcpy(d, s)
#define StrNCopy(d, s, n)   strncpy(d, s, n)
#define StrLen(s)           strlen(s)
#define StrPrintF           sprintf

Int16  PrefGetAppPreferences(UInt32 creator, UInt16 id, void *p, UInt16 *size, Boolean saved);
void   PrefSetAppPreferences(UInt32 creator, UInt16 id, Int16 version, void *p, UInt16 size, Boolean saved);
UInt16 FrmCustomAlert(UInt16 id, const Char *a, const Char *b, const Char *c);

#endif
