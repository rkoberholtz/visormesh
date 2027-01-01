/* What a test can ask of or do to the databases in dm_fake.c. */
#ifndef DM_FAKE_H
#define DM_FAKE_H
#include <PalmOS.h>

extern long gDmTotal;     /* records locked so far */
extern int gDmFull;       /* no memory for new records */
extern int gDmLocks;      /* records locked now: 0 whenever a module returns */
UInt16 DmFakeAttrs(const Char *name);
/* Whether a run of bytes is anywhere in the records, or was in one when it was removed. */
int    DmFakeHolds(const Char *name, const void *bytes, UInt16 n);
int    DmFakeDropped(const void *bytes, UInt16 n);

#endif
