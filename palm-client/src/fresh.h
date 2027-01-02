/*
 * Which of Home's rows have messages that came since it was last drawn, so it
 * can flash them (ui/rowflash.h). Goes by the newest message's ID, not the
 * unread counts: with the store full, one comes as an older one goes.
 */
#ifndef VM_FRESH_H
#define VM_FRESH_H

#include <PalmOS.h>
#include "sections.h"   /* this module is in the eighth code segment */
#include "convos.h"

/* Everything stored so far has been seen: when Home opens, or redraws after something the user did. */
void   FreshSeen(void) VM_SECT8;
/* Sets fresh on the rows with a message received since the last call of either; muted ones are left out. How many. */
UInt16 FreshMark(VmConvRow *rows, UInt16 n) VM_SECT8;

#endif
