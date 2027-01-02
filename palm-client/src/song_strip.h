/*
 * A song message's rows in a conversation: its label, a strip of its notes
 * (sq1_roll.h) with a playhead while it plays, and its line of text. Strips
 * are kept for the last few songs drawn; SongStripFlush drops them.
 */
#ifndef VM_SONG_STRIP_H
#define VM_SONG_STRIP_H

#include <PalmOS.h>
#include "sections.h"   /* this module is in the eighth code segment */

#define SONG_LABEL   0           /* the first row: tap it to play */
#define SONG_STRIP   1           /* ...and the strip's */
#define SONG_STRIPS  2
#define SONG_END     (SONG_STRIP + SONG_STRIPS)   /* the song's text, and the SNR / mark */

/* Draws one of those rows at (x, y), w wide and rowH high. suffix is the SNR / mark. */
void    SongDrawRow(UInt32 uid, const Char *text, UInt16 len, UInt16 row, Coord x, Coord y, Coord w, Coord rowH,
                    const Char *suffix) VM_SECT8;

/* The main loop calls this while a song plays: has the screen in front move its playhead when it's time. */
void    SongMoved(void) VM_SECT8;

void    SongStripFlush(void) VM_SECT8;

/* The playhead: a line at how far message uid's song is, over notes w wide from x. Nothing if it isn't playing. */
void    SongHead(UInt32 uid, Coord x, Coord y, Coord w, Coord h) VM_SECT8;

#endif
