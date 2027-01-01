/*
 * A small keyed database: each record is a key of fixed length, then its
 * data. Putting a key again replaces its data; past max records the one put
 * longest ago goes. The new record is written before the old one is removed,
 * so running out of memory loses nothing.
 */
#ifndef VM_STORE_H
#define VM_STORE_H

#include <PalmOS.h>
#include "sections.h"

typedef struct {
	Char      name[24];
	UInt32    type;
	UInt8     keyLen;
	UInt8     max;
	Boolean   secret;     /* HotSync doesn't back it up, and a removed record is blanked first */
	DmOpenRef db;
} VmStore;

/* The data of a key into out (up to size bytes); its length, or -1 if there's none. */
Int16   StoreGet(VmStore *s, const UInt8 *key, void *out, UInt16 size) VM_SECT8;
/* False if it couldn't be saved: what was there before stays. */
Boolean StorePut(VmStore *s, const UInt8 *key, const void *data, UInt16 len) VM_SECT8;
/* True if the key has no data now. */
Boolean StoreDelete(VmStore *s, const UInt8 *key) VM_SECT8;
void    StoreClose(VmStore *s) VM_SECT8;

#endif
