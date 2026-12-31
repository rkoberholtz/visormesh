/*
 * What the radio's battery voltage means: how full to draw the icon, and when
 * to warn. For one LiPo cell, lightly loaded. Pure C (tests/test_batt.c);
 * battery.h reads the radio.
 */
#ifndef VM_BATT_LEVEL_H
#define VM_BATT_LEVEL_H

#include "protocol.h"
#include "sections.h"

#define VM_BATT_BAR_MAX   7        /* a full icon's bar, in pixels */
#define VM_BATT_UNKNOWN   0xFF     /* no reading, or one no working cell gives (a board that can't measure sends 0) */

#define VM_BATT_LOW_MV    3600     /* about a tenth left */
#define VM_BATT_EMPTY_MV  3400     /* the voltage drops quickly from here */
#define VM_BATT_REARM_MV  3750     /* charged since: warn again next time */

/* What BattNote says to do. */
#define VM_BATT_OK        0
#define VM_BATT_LOW       1        /* warn: low */
#define VM_BATT_EMPTY     2        /* warn: almost empty */
#define VM_BATT_CHECK     3        /* read again soon: one low reading may only be a transmission's dip */

typedef struct {
	UInt8 warned;      /* the worst level warned about since it was last charged */
	UInt8 pending;     /* the level of a low reading not yet confirmed; 0: none */
} VmBattWatch;

/* The icon's bar for a voltage: 0 (empty) to VM_BATT_BAR_MAX, or VM_BATT_UNKNOWN. */
UInt8 BattBar(UInt16 mv) VM_SECT6;
/* Notes a reading. Each level is warned about once, after two readings in a row at it or below. */
UInt8 BattNote(VmBattWatch *w, UInt16 mv) VM_SECT6;

#endif
