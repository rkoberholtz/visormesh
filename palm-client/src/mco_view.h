/*
 * MCOimg pictures in a conversation (mcoimg.h decodes them): how many
 * transcript rows one takes, drawing one row's slice of it, and the enlarged
 * view. A message is known by its unique ID, which outlives record indexes.
 *
 * What each message turned out to be is remembered (McoViewFlush forgets),
 * and the greys of the last few pictures drawn are kept, so scrolling doesn't
 * decode them again. Text that starts "im3:" but doesn't decode is shown as
 * text (0 rows), as upstream's clients do.
 */
#ifndef VM_MCO_VIEW_H
#define VM_MCO_VIEW_H

#include <PalmOS.h>
#include "sections.h"   /* this module is in the sixth code segment */

/*
 * Rows of rowH pixels the message's picture takes in a transcript maxW
 * wide: 0 if it isn't a picture (draw its text), 1 for a picture that can
 * only be named (a v4 feature not drawn here, damaged, too big, out of
 * memory). v3 pictures are scaled by whole pixels; v4 ones are drawn to fit.
 */
UInt16  McoViewRows(UInt32 uid, const Char *text, UInt16 len, Coord maxW, Coord rowH) VM_SECT6;

/* Whether the message is a picture that can be shown (for menus). */
Boolean McoViewIsPicture(UInt32 uid, const Char *text, UInt16 len) VM_SECT6;

/* Draws row `slice` of the picture at (x, y), the row's top left. */
void    McoViewDrawSlice(UInt32 uid, const Char *text, UInt16 len, UInt16 slice, Coord x, Coord y,
                         Coord maxW, Coord rowH) VM_SECT6;

/* The picture as large as the screen allows, until a tap or key; false if it can't be shown. */
Boolean McoViewShow(UInt32 uid, const Char *text, UInt16 len) VM_SECT6;

/*
 * Draws greys (w x h, 0 white .. 15 black, as Mco4Render makes them) at
 * scale s with the top left at (x, y): rows top..bottom-1 of the scaled
 * picture. For the sketch screen.
 */
void    McoViewDrawGreys(const UInt8 *grey, UInt16 w, UInt16 h, UInt16 s, Coord x, Coord y, Coord top,
                         Coord bottom) VM_SECT6;

/* Forgets every message (the transcript closed). */
void    McoViewFlush(void) VM_SECT6;

/* A short stand-in for a picture message's text in one-line previews; NULL for ordinary text. */
const Char *McoViewLabel(const Char *text, UInt16 len) VM_SECT6;

#endif
