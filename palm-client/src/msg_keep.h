/*
 * Which message to drop when the store is full, so a busy channel or room
 * can't push out direct messages:
 *
 *   - the newest VM_KEEP_DIRECT direct messages are never dropped for others;
 *   - channel messages and room posts have the rest of the store, and direct
 *     messages beyond VM_KEEP_DIRECT give way to them;
 *   - within each of the two kinds, the oldest goes first.
 *
 * Pure C: messages.c supplies the store, tests/test_msg_keep.c a fake one.
 */
#ifndef VM_MSG_KEEP_H
#define VM_MSG_KEEP_H

#include "protocol.h"
#include "sections.h"

#define VM_KEEP_DIRECT   200
#define VM_KEEP_UNKNOWN  0xFFFF    /* *direct: count them first */

/* Whether record i is a direct message: not a channel's, nor a room post. */
typedef Boolean (*KeepDirectFn)(UInt16 i);

/*
 * The record to drop from a store of count, oldest first (count > 0). *direct
 * is how many direct messages it holds, or VM_KEEP_UNKNOWN; on return, how
 * many are left once the record is gone.
 */
UInt16 KeepVictim(UInt16 count, UInt16 *direct, KeepDirectFn isDirect) VM_SECT3;

#endif
