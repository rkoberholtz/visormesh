/*
 * The radio's own position: degrees as text and back, and the command that
 * sets it. Positions are degrees * 1e6, as the radio has them; 0, 0 is none.
 *
 * Plain C with no Palm OS calls: tests/test_pos.c.
 */
#ifndef VM_POS_FMT_H
#define VM_POS_FMT_H

#include "protocol.h"

#define VM_CMD_SET_ADVERT_LATLON 14
#define VM_POS_TEXT     12          /* "-180.00000", and a byte spare */
#define VM_LAT_MAX      90000000L
#define VM_LON_MAX      180000000L

/* To 5 decimals, about a metre: the radio's own rounding can be 1 off in the sixth. */
void    VmPosFormat(Char *out, Int32 e6) VM_SECT6;
/* "-75.1652", also with a comma or spaces around it. False if it isn't a number, or is past max either way. */
Boolean VmPosParse(const Char *s, Int32 max, Int32 *e6) VM_SECT6;
UInt16  VmBuildSetPosition(UInt8 *out, UInt16 outSize, Int32 latE6, Int32 lonE6) VM_SECT6;

#endif
