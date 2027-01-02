/*
 * A song's notes as a picture: time across, higher notes higher, as MeshTerm
 * shows them. Draws into a one-bit bitmap the caller keeps, which a screen
 * then shows as often as it likes. Plain C with no Palm OS calls, so it also
 * builds on the host for tests.
 */
#ifndef VM_SQ1_ROLL_H
#define VM_SQ1_ROLL_H

#include "sections.h"   /* this module is in the eighth code segment */
#include "sq1.h"

/* Where to draw: w x h pixels from (x, y) in bits, rowBytes to a row, the high bit leftmost. */
typedef struct {
	UInt8 *bits;
	UInt16 rowBytes;
	Int16  x, y, w, h;
} Sq1Roll;

/* One voice (an index into song->parts) on its own range. work is scratch. */
void    Sq1RollPart(const Sq1Song *song, UInt8 part, Sq1Notes *work, const Sq1Roll *r) VM_SECT8;

/* The drums: cymbals at the top, the kick at the bottom. */
void    Sq1RollDrums(const Sq1Song *song, const Sq1Roll *r) VM_SECT8;

/* Every voice on one range: the one played solid, the others dotted. The drums if no voice has notes. */
void    Sq1RollAll(const Sq1Song *song, Sq1Notes *work, const Sq1Roll *r) VM_SECT8;

/* Whether something is drawn in column x (of the roll): that voice sounds then. */
Boolean Sq1RollSounds(const Sq1Roll *r, Int16 x) VM_SECT8;

/* The General MIDI instrument's short name. */
const Char *Sq1Instrument(UInt8 program) VM_SECT8;

#endif
