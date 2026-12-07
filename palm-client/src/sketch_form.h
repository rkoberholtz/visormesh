/*
 * The sketch screen: a picture drawn with the stylus (pen, line, box, oval;
 * four greys, three widths, filled or not) and sent to the conversation in
 * front (gAppConv) as an MCOimg v4 picture: as channel data, the way MCO
 * Advanced sends it, on a channel; as "im4:" text in a DM. What's drawn is
 * the picture itself, decoded and drawn as the receiver will, and a figure
 * that would take it past what one message carries is refused.
 */
#ifndef VM_SKETCH_FORM_H
#define VM_SKETCH_FORM_H

#include <PalmOS.h>
#include "sections.h"   /* this module is in the third code segment */

Boolean SketchFormHandleEvent(EventType *event) VM_SECT3;

#endif
