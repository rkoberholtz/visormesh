/* Asks for the UTC offset (utc.h), in a dialog over the screen in front. */
#ifndef VM_UTC_FORM_H
#define VM_UTC_FORM_H

#include <PalmOS.h>
#include "sections.h"   /* this module is in the third code segment */

/* True once the offset is known: asks, and saves the answer, if it isn't. False if the user cancels. */
Boolean UtcEnsure(void) VM_SECT3;

#endif
