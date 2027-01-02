/*
 * The conversation list: pinned conversations (pins.h), channels (slot
 * order), then direct conversations (most recent first), with unread counts, last activity and a preview,
 * built from the channel cache, the contacts and one pass over the messages.
 */
#ifndef VM_CONVOS_H
#define VM_CONVOS_H

#include <PalmOS.h>
#include "sections.h"   /* this module is in the second code segment */
#include "messages.h"

#define VM_ROW_SECTION 0
#define VM_ROW_CONV    1
#define VM_PREVIEW_LEN 40

typedef struct {
	UInt8   kind;                 /* VM_ROW_SECTION (name is the label) or VM_ROW_CONV */
	Char    marker;               /* glyph before the name */
	VmConv  conv;
	Char    name[VM_NAME_SIZE];
	UInt16  unread;
	Boolean mention;              /* one of them mentions us */
	UInt32  last;                 /* Unix seconds of the newest message, 0 = none */
	Boolean failed;               /* the newest outgoing message here wasn't delivered */
	Boolean waiting;              /* it's waiting for a connection (outbox.h) */
	UInt32  lastOut;              /* when that message was stored (Unix seconds) */
	Boolean muted;                /* a muted channel (mutes.h) */
	Boolean pinned;               /* pinned (pins.h): listed in the Pinned section */
	Boolean fresh;                /* a message just came: see fresh.h */
	Char    preview[VM_PREVIEW_LEN];
} VmConvRow;

/*
 * Fills rows (sections included, empty ones left out); returns how many. With
 * more than max, people without messages are left out first, then the
 * conversations longest without one.
 */
UInt16 ConvosBuild(VmConvRow *rows, UInt16 max) VM_SECT2;
/* Total unread messages across conversations. */
UInt16 ConvosUnread(const VmConvRow *rows, UInt16 n) VM_SECT2;

/* Display name for a conversation (channel name, contact name, or key prefix in hex). */
void   ConvName(const VmConv *conv, Char *out, UInt16 size) VM_SECT2;
/* Display name for a DM sender / contact key prefix. */
void   ContactNameForPrefix(const UInt8 *prefix, Char *out, UInt16 size) VM_SECT2;

#endif
