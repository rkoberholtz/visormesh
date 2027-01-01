/*
 * Emoji reactions received and sent (reaction_fmt.h has the format), in
 * their own database so they never show as chat or count as unread. Each
 * names its message by hash, plus the sender's name in a channel; the
 * message may arrive after its reaction, so matching happens when a
 * conversation is drawn. Keeps the newest VM_MAX_REACTIONS, and any of ours
 * still waiting to go out (outbox.h).
 */
#ifndef VM_REACTIONS_H
#define VM_REACTIONS_H

#include <PalmOS.h>
#include "sections.h"   /* this module is in the eighth code segment */
#include "messages.h"

#define VM_MAX_REACTIONS 200

#define VM_REACT_SENT    1
#define VM_REACT_WAITING 2          /* goes out at the next connection */
#define VM_REACT_UNSENT  3          /* the radio didn't take it; reacting again sends it again */

typedef struct {
	VmConv conv;                    /* a channel's: its slot and secret prefix, like stored messages */
	UInt8  hash[5];                 /* the message reacted to (VM_REACT_HASH_BYTES) */
	UInt8  mine;                    /* VM_REACT_*; 0: someone else's */
	Char   glyph;                   /* the emoji in the Visor's set (GLYPH_EMOJI if it has none) */
	Char   target[VM_NAME_SIZE];    /* channel: whose message it is */
	Char   from[VM_NAME_SIZE];      /* channel: who reacted; a DM's is the contact (empty) */
	UInt32 time;
} VmReact;

void    ReactionsClose(void) VM_SECT8;
/* If a synced message is a reaction, stores it (once) and returns true: it isn't chat. */
Boolean ReactionsTake(const VmMessage *m, UInt32 now) VM_SECT8;
/*
 * Stores a reaction of ours as state, in place of the same one in another
 * state; one that was sent doesn't go back to waiting. False if there's no room.
 */
Boolean ReactionsAddMine(const VmConv *conv, const UInt8 *hash, const Char *target, Char glyph, UInt32 now, UInt8 state) VM_SECT8;
/* The oldest of ours that's waiting, if any. Its conv has the slot it was written for: go by the key. */
Boolean ReactionsNextWaiting(VmReact *out) VM_SECT8;
/* Changes the state of a stored one of ours. */
void    ReactionsSetState(const VmReact *r, UInt8 state) VM_SECT8;
/* Deletes ours that are waiting for the message with this hash; true if there were any. */
Boolean ReactionsTakeBack(const VmConv *conv, const UInt8 *hash) VM_SECT8;
/* A conversation's reactions, oldest first: fills up to max, returns how many. */
UInt16  ReactionsFor(const VmConv *conv, VmReact *out, UInt16 max) VM_SECT8;
/* Deletes a conversation's reactions, when its messages are cleared. */
void    ReactionsClear(const VmConv *conv) VM_SECT8;

/* What's kept after a synced message's text: its hash and, if the RX log showed it, its path. */
void    MessageExtraFor(const VmMessage *m, UInt32 now, VmMsgExtra *ex) VM_SECT8;
/* A message's hash: from its trailer when received, else from its text (ours: what was sent). */
Boolean MessageHash(UInt16 index, UInt8 *hash) VM_SECT8;

#endif
