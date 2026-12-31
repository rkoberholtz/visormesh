/*
 * Which nodes the radio adds to its contacts by itself when it hears them,
 * adding the others by hand, and the notice that its list is full. The
 * settings are the radio's own; nothing here is sent over the air.
 */
#ifndef VM_AUTO_ADD_H
#define VM_AUTO_ADD_H

#include <PalmOS.h>
#include "sections.h"

/* Contacts > Adding Contacts: a modal dialog; needs a connected radio. */
void    AutoAddDialog(void) VM_SECT7;
/*
 * Contacts > Not Added: the nodes heard that aren't contacts in a popup
 * (listId on the active form); picking one adds it. True if one was.
 */
Boolean AutoAddPick(UInt16 listId) VM_SECT7;
/*
 * On idle events: drops contacts the radio replaced, and says once when its
 * list is full and new nodes don't fit. True if the stored contacts changed.
 */
Boolean AutoAddTick(void) VM_SECT7;

#endif
