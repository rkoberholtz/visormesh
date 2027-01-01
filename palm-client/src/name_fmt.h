/*
 * Names the Visor can't show exactly: an emoji without a picture is a smiley,
 * a flag two letters, and similar emoji share a picture. A mention or reaction
 * only reaches someone if it has their name exactly, so names.h keeps the
 * originals and this puts them back. Pure C, tested in tests/test_names.c.
 */
#ifndef VM_NAME_FMT_H
#define VM_NAME_FMT_H

#include "protocol.h"
#include "sections.h"

/* Finds the original of a name as the Visor shows it: copies it to out (VM_NAME_SIZE) and returns its length, or 0. */
typedef UInt16 (*VmNameFn)(const Char *name, UInt8 *out);

/* Converts a UTF-8 name for the Visor (out: VM_NAME_SIZE). True if the original can't be made from that again. */
Boolean VmNameLossy(const UInt8 *name, UInt16 len, Char *out) VM_SECT5;

/*
 * Text to send as UTF-8, like TxtPalmToUtf8 (0 if it doesn't fit), with the
 * original of each name in an "@[name]" that 'find' knows.
 */
UInt16  VmTextToUtf8(const Char *in, UInt16 inLen, UInt8 *out, UInt16 outSize, VmNameFn find) VM_SECT5;

#endif
