/*
 * sq1 songs (meshseq, github.com/gurton-thego/meshseq, MIT, (c) 2026
 * gurton-thego): short tunes sent as "sq1:" + basE91 text, or as a channel
 * datagram (data type 0x0180). The decoder follows SPEC.md codec revision 4.
 *
 * The Visor plays at the spec's "minimal" level: one voice as beeps, on the
 * one tone its speaker has. The whole payload is still checked as the spec
 * asks (every voice, the drums and every extension block's framing), so a
 * song is either valid or refused, as it is in other players.
 *
 * Nothing is expanded ahead of time: a voice can expand to 65,535 events, so
 * voices are read through Sq1Voice, which keeps only the last 512 events
 * (a repeat reaches back no further). Plain C with no Palm OS calls, so it
 * also builds on the host for tests.
 */
#ifndef VM_SQ1_H
#define VM_SQ1_H

#include "sections.h"   /* this module is in the sixth code segment */
#include "protocol.h"   /* Palm types, or their host stand-ins */

#define SQ1_MAX_BYTES     200      /* payloads longer than any message or datagram carries are refused */
#define SQ1_MESSAGE_MAX   161      /* type 7: 40 code points of UTF-8, and a terminator */

/* One voice's events, expanded as they're read. */
typedef struct {
	const UInt8 *p;
	UInt16 i, end;            /* the event bytes left */
	UInt16 repLeft, repDist;  /* a repeat being copied */
	UInt32 total;             /* events produced */
	UInt8  ring[512];         /* the last 512 events */
} Sq1Voice;

/* A voice's notes, with ties joined (Sq1NextNote). */
typedef struct {
	Sq1Voice v;
	UInt32 step;              /* where the next event starts */
	UInt8  lowest;
	Boolean havePend;
	UInt8  pend;
} Sq1Notes;

/* A voice with notes: where it is in the payload. */
#define SQ1_VOICES 10
typedef struct {
	UInt8  number;            /* 1..10 */
	UInt8  instrument;        /* General MIDI program, 0..127 */
	UInt8  lowest;
	UInt16 off, len;          /* its event bytes */
} Sq1Part;

typedef struct {
	const UInt8 *p;
	UInt16 n;
	UInt8  grid;              /* steps per quarter note */
	UInt16 bpm;
	UInt16 barSteps;
	Boolean loop;             /* header bit 7, and a pass of a second or more */
	UInt32 length;            /* the sequence, in steps */
	UInt8  voice;             /* the voice played (1..10): the first with notes until Sq1UseVoice; 0 if none has any */
	UInt16 vOff, vLen;        /* its event bytes */
	UInt8  vLowest;
	UInt8  nParts;            /* the voices with notes, in order */
	Sq1Part parts[SQ1_VOICES];
	Boolean drums;            /* a pattern that's played has a hit */
	UInt16 patSteps;          /* a drum pattern's length */
	UInt8  nPats;             /* patterns there are, and where each is in p; 0: none */
	UInt8  pats[8];
	UInt16 orderOff, orderEnd;   /* the running order's bytes; none: pattern 0 over and over */
	UInt32 slots;             /* patterns in one pass of the order */
	UInt8  pickup;            /* type 5, or 0 */
	UInt8  swing;             /* type 8: 0..100 */
	Boolean swing16;
	Char   message[SQ1_MESSAGE_MAX];   /* type 7, cleaned, UTF-8; empty if none */
} Sq1Song;

/*
 * The payload's bytes (n of them) checked and read into song, which keeps
 * a pointer to them. work is scratch for the voices. False if it's damaged
 * or breaks a decoding limit.
 */
Boolean Sq1Parse(const UInt8 *p, UInt16 n, Sq1Song *song, Sq1Voice *work) VM_SECT6;

/* Plays voice number instead; false (and no change) if it has no notes. */
Boolean Sq1UseVoice(Sq1Song *song, UInt8 number) VM_SECT6;

/* Starts reading the played voice's notes. */
void    Sq1NotesStart(const Sq1Song *song, Sq1Notes *it) VM_SECT6;

/* ...or any voice's: one of song->parts. */
void    Sq1PartStart(const Sq1Song *song, UInt8 part, Sq1Notes *it) VM_SECT6;

/* The next note: its start and length in steps, and MIDI pitch. False at the end. */
Boolean Sq1NextNote(Sq1Notes *it, UInt32 *start, UInt32 *len, UInt8 *pitch) VM_SECT6;

/* A stored step's time with swing, in 1/300 steps (step * 300 without it). */
UInt32  Sq1SwungTime(const Sq1Song *song, UInt32 step) VM_SECT6;

/*
 * Text that should be one sq1 string (with or without "sq1:" taken off
 * already is the caller's choice: pass it with the prefix) into its payload
 * bytes: cleaned of what keyboards and chat apps add, basE91, then the
 * canonical check. The count, or 0 if it isn't a valid string.
 */
UInt16  Sq1TextBytes(const Char *text, UInt16 len, UInt8 *out, UInt16 max) VM_SECT6;

/*
 * The first sq1 string in a chat message that decodes and parses: its
 * payload into out (and song), and where the token is in text. False if
 * there's none. The message is in the Visor's character set.
 */
Boolean Sq1Find(const Char *text, UInt16 len, UInt8 *out, UInt16 max, Sq1Song *song, Sq1Voice *work,
                UInt16 *tokStart, UInt16 *tokLen) VM_SECT6;

/*
 * An sq1 channel datagram's application data as the text it would be sent
 * as, "Name: sq1:<basE91>", so the rest of the app treats both alike. Its
 * length, or 0 if the envelope is damaged, it isn't sq1, or it won't fit.
 * The name is cut to 32 bytes, so a datagram (at most 163 bytes) always
 * fits MCO_DATA_TEXT.
 */
UInt16  Sq1TextFromData(const UInt8 *data, UInt16 len, Char *out, UInt16 max) VM_SECT6;

#endif
