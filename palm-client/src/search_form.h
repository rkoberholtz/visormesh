/*
 * Find Messages: the messages with some text in them, or in their sender's
 * name, newest first and narrowed as you write. Tapping one opens its
 * conversation there, and Back returns to the results. Also the way in from
 * the Visor's own Find (sys_find.h).
 */
#ifndef VM_SEARCH_FORM_H
#define VM_SEARCH_FORM_H

#include <PalmOS.h>
#include "sections.h"

Boolean SearchFormHandleEvent(EventType *event) VM_SECT3;

/*
 * Opens the conversation of the message with this unique ID, scrolled to it;
 * its Back button goes to backForm. False (and nothing opened) if it's gone.
 */
Boolean SearchOpenMessage(UInt32 uid, UInt16 backForm) VM_SECT3;

#endif
