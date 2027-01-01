/*
 * Text written in a conversation and not sent: kept when you leave it and put
 * back when you return, also after the app or the Visor restarts. A channel's
 * draft goes by its secret, so it follows the channel if its slot changes;
 * one for a channel that has been left isn't saved.
 */
#ifndef VM_DRAFTS_H
#define VM_DRAFTS_H

#include <PalmOS.h>
#include "sections.h"
#include "messages.h"

#define VM_DRAFT_MAX 256     /* bytes, with the NUL */

/* text NULL or empty: there's no draft any more. */
void    DraftSave(const VmConv *conv, const Char *text) VM_SECT8;
/* out needs VM_DRAFT_MAX; false (and "") if there's none. */
Boolean DraftLoad(const VmConv *conv, Char *out) VM_SECT8;
void    DraftsClose(void) VM_SECT8;

#endif
