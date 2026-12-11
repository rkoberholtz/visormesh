/*
 * sq1 songs in a conversation (sq1.h decodes them): a one-line label for a
 * message that is just a song, and playing one on the Visor's speaker, the
 * first voice as beeps (the spec's "minimal" level).
 *
 * A song plays in the background while the app runs: the main loop calls
 * Sq1ViewTick on every pass and sleeps no longer than Sq1ViewWait. Only one
 * plays at a time; it stops when it ends (or after a few minutes of looping),
 * when the same message is played again, or on Sq1ViewStop.
 */
#ifndef VM_SQ1_VIEW_H
#define VM_SQ1_VIEW_H

#include <PalmOS.h>
#include "sections.h"   /* this module is in the sixth code segment */

#define SQ1_NONE   0    /* no song */
#define SQ1_ONLY   1    /* the message is one song and nothing else: show its label */
#define SQ1_MIXED  2    /* a song in other text: show the text */

/* What the message (in the Visor's character set) holds. */
UInt8   Sq1ViewKind(const Char *text, UInt16 len) VM_SECT6;

/* "[song 0:12] its message" (or "[playing ...]" while message uid plays) into out. */
void    Sq1ViewLabel(UInt32 uid, const Char *text, UInt16 len, Char *out, UInt16 size) VM_SECT6;

/* Plays the message's song, or stops it if it's the one playing. */
void    Sq1ViewToggle(UInt32 uid, const Char *text, UInt16 len) VM_SECT6;

/* Whether message uid's song is playing. */
Boolean Sq1ViewPlaying(UInt32 uid) VM_SECT6;

/* Plays what's due; true when a song has just stopped by itself (redraw its label). */
Boolean Sq1ViewTick(void) VM_SECT6;

/* Ticks until the next note is due, or -1 if nothing plays. */
Int32   Sq1ViewWait(void) VM_SECT6;

void    Sq1ViewStop(void) VM_SECT6;

#endif
