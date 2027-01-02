/*
 * sq1 songs in a conversation (sq1.h decodes them): a one-line label for a
 * message that is just a song, and playing one on the Visor's speaker, one
 * voice as beeps (the spec's "minimal" level): the first, or the one picked.
 *
 * A song plays in the background while the app runs: the main loop calls
 * Sq1ViewTick on every pass and sleeps no longer than Sq1ViewWait. Only one
 * plays at a time; it stops when it ends (or after a few minutes of looping),
 * when the same message is played again, or on Sq1ViewStop.
 */
#ifndef VM_SQ1_VIEW_H
#define VM_SQ1_VIEW_H

#include <PalmOS.h>
#include "sections.h"   /* this module is in the third code segment */
#include "sq1.h"

#define SQ1_LABEL  48   /* room for Sq1ViewLabel */

#define SQ1_NONE   0    /* no song */
#define SQ1_ONLY   1    /* the message is one song and nothing else: show its label */
#define SQ1_MIXED  2    /* a song in other text: show the text */

/* What the message (in the Visor's character set) holds. */
UInt8   Sq1ViewKind(const Char *text, UInt16 len) VM_SECT3;

/* "[song 0:12] 3 voices 120 bpm" (no bpm in large text), or "[playing 0:03/0:12]" while message uid plays, into out. */
void    Sq1ViewLabel(UInt32 uid, const Char *text, UInt16 len, Char *out, UInt16 size) VM_SECT3;

/* The line of text in the song, or NULL. */
const Char *Sq1ViewMessage(const Char *text, UInt16 len) VM_SECT3;

/* Plays voice number of that message's song from now on, also if it's playing. Remembered for one message. */
void    Sq1ViewUse(UInt32 uid, UInt8 number) VM_SECT3;
/* The voice picked for that message, or 0. */
UInt8   Sq1ViewPick(UInt32 uid) VM_SECT3;
/* Has song play the voice picked for message uid, if one was. */
void    Sq1ViewPicked(UInt32 uid, Sq1Song *song) VM_SECT3;

/* How far message uid's song is, and how long one pass takes, in ticks; false if it isn't playing. */
Boolean Sq1ViewAt(UInt32 uid, UInt32 *at, UInt32 *pass) VM_SECT3;

/* The same in whole seconds, for the song that's playing; 0 if none is. */
UInt16  Sq1ViewSeconds(void) VM_SECT3;

/* Plays the message's song, or stops it if it's the one playing. */
void    Sq1ViewToggle(UInt32 uid, const Char *text, UInt16 len) VM_SECT3;

/* Whether message uid's song is playing. */
Boolean Sq1ViewPlaying(UInt32 uid) VM_SECT3;

/* Plays what's due; true when a song has just stopped by itself (redraw its label). */
Boolean Sq1ViewTick(void) VM_SECT3;

/* Ticks until the next note is due or the playhead moves, or -1 if nothing plays. */
Int32   Sq1ViewWait(void) VM_SECT3;

void    Sq1ViewStop(void) VM_SECT3;

#endif
