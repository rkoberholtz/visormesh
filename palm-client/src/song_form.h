/*
 * A song's player: each voice on a row with its instrument and notes, the
 * drums under them, a mark by each that sounds, and a playhead. The Visor has
 * one voice, so a tap on a row plays that one. Opens from a conversation and
 * goes back to it at the same message; a song that's playing plays on.
 */
#ifndef VM_SONG_FORM_H
#define VM_SONG_FORM_H

#include <PalmOS.h>
#include "sections.h"   /* this module is in the eighth code segment */

/* For a message of the open conversation that holds a song. */
void    SongFormOpen(UInt16 msg) VM_SECT8;
/* Whether the player is opening: the conversation leaves the song playing. */
Boolean SongFormOpening(void) VM_SECT8;
/* Once after Done: the conversation opens at a message that it needn't mark as found. */
Boolean SongFormBack(void) VM_SECT8;

/* Moves the playhead; seconds: the time shown changed too. */
void    SongFormMoved(Boolean seconds) VM_SECT8;
Boolean SongFormHandleEvent(EventType *event) VM_SECT8;

#endif
