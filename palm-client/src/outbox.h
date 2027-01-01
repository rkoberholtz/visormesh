/*
 * Messages and pictures written while offline (VM_ST_WAITING), then reactions
 * (VM_REACT_WAITING): they go out, oldest first, once the app is connected.
 *
 *   - Each is sent at most once: it stops waiting before it goes to the
 *     radio, and a send that fails shows as not delivered, to retry by hand.
 *   - One that couldn't be tried (the link went, the channel couldn't be
 *     checked) keeps waiting for the next connection.
 *   - A channel message only goes if the radio still has that channel in its
 *     slot; otherwise it shows as not delivered.
 *   - It carries the time it was sent, not written.
 *   - The background check doesn't send them: nobody would be there for the
 *     delivery confirmation.
 */
#ifndef VM_OUTBOX_H
#define VM_OUTBOX_H

#include <PalmOS.h>
#include "sections.h"
#include "messages.h"

#define VM_OUTBOX_GAP_SECS 2     /* between two, so each has its own timestamp */

/* Stores a message (or a picture, as its "im4:" text) to send later. */
Err     OutboxAdd(const VmConv *conv, const Char *text) VM_SECT8;
/* Stores a reaction to send later; the arguments are SessionSendReaction's. */
Err     OutboxAddReaction(const VmConv *conv, const UInt8 *hash, const Char *target, Char glyph) VM_SECT8;
/* From the poll loop: sends the next one if it's time. True if a message changed. */
Boolean OutboxTick(void) VM_SECT8;

#endif
