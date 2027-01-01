/*
 * The original UTF-8 of names the Visor can't show exactly (name_fmt.h), kept
 * in a small database as people are heard and contacts downloaded. Where two
 * names look the same on the Visor, the one heard last is used.
 */
#ifndef VM_NAMES_H
#define VM_NAMES_H

#include <PalmOS.h>
#include "sections.h"

/* Notes a name as it came from the radio. heard: in a message, which beats one from the contacts. */
void   NamesNote(const UInt8 *name, UInt16 len, Boolean heard) VM_SECT5;
/* Text to send, with the names it mentions as their owners write them; 0 if it doesn't fit. */
UInt16 NamesTextToUtf8(const Char *in, UInt16 inLen, UInt8 *out, UInt16 outSize) VM_SECT5;
/* A name on its own. */
UInt16 NamesToUtf8(const Char *name, UInt8 *out, UInt16 outSize) VM_SECT5;
void   NamesClose(void) VM_SECT5;

#endif
