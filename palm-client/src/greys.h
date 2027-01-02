/*
 * The screen's 16 greys, for a form that shows pictures. The app runs in the
 * system's black and white, which is faster and takes less memory. A form
 * that turns greys on turns them off in its frmCloseEvent.
 */
#ifndef VM_GREYS_H
#define VM_GREYS_H

#include <PalmOS.h>
#include "sections.h"   /* this module is in the eighth code segment */

/*
 * True if the screen changed: it's blank then, so draw the whole form. False
 * if it was in greys already, or there's no memory for them (pictures are
 * drawn in black and white).
 */
Boolean GreysOn(void) VM_SECT8;

/* Back to what the screen was. Does nothing if GreysOn didn't change it. */
void    GreysOff(void) VM_SECT8;

#endif
