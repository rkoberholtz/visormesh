/*
 * Deleting messages from the Visor, after asking: one (its actions popup) or
 * a whole conversation (Edit > Clear Messages, or tap and hold on Home). Only
 * the Visor's copy goes: nothing is sent.
 */
#ifndef VM_MSG_DELETE_H
#define VM_MSG_DELETE_H

#include <PalmOS.h>
#include "sections.h"
#include "messages.h"

/* Each returns true if anything was deleted: record indexes have moved, so rebuild the list. */
Boolean MsgDeleteAsk(UInt16 index) VM_SECT6;
Boolean ConvClearAsk(const VmConv *conv) VM_SECT6;

#endif
