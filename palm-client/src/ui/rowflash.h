/*
 * Flashes rows of a list (rowlist.h) twice, about half a second in all. A tap
 * or key ends it at once, and stays queued for the form.
 */
#ifndef VM_ROWFLASH_H
#define VM_ROWFLASH_H

#include <PalmOS.h>
#include "rowlist.h"

/* Those flash returns true for, if they're in view. Nothing while a menu is open over the list. */
void RowListFlash(const RowList *list, RowSelectableFn flash) VM_SECT8;

#endif
