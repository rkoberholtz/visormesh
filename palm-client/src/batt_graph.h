/*
 * Battery readings of a repeater or room over days: keeping them in order,
 * and where they go on a graph. Pure C (tests/test_batt_log.c); batt_log.h
 * stores them, batt_form.c draws them.
 */
#ifndef VM_BATT_GRAPH_H
#define VM_BATT_GRAPH_H

#include "protocol.h"
#include "sections.h"

#define VM_BATT_SAMPLES   64
#define VM_BATT_SAME_SECS 600       /* a reading this soon after another replaces it */
#define VM_BATT_MIN_MV    1000      /* less is a board that can't measure */

typedef struct {
	UInt32 when;       /* Unix seconds */
	UInt16 mv;
} VmBattSample;

/* Adds a reading to n in time order; the oldest goes when full. Returns how many there are now. */
UInt16 BattAdd(VmBattSample *s, UInt16 n, UInt32 when, UInt16 mv) VM_SECT8;
/* The graph's bottom and top in mV: whole tenths of a volt around the readings, 200 mV apart at least. */
void   BattRange(const VmBattSample *s, UInt16 n, UInt16 *lo, UInt16 *hi) VM_SECT8;
/* A reading's place in a graph w by h: x from the left, y from the top. */
void   BattPoint(const VmBattSample *s, UInt16 n, UInt16 i, UInt16 lo, UInt16 hi, Int16 w, Int16 h, Int16 *x, Int16 *y) VM_SECT8;
/* "3.92", at most 5 characters */
void   BattVolts(Char *out, UInt16 mv) VM_SECT8;
/* "3.61 to 4.10 V, 23 readings" */
void   BattSummary(Char *out, const VmBattSample *s, UInt16 n) VM_SECT8;

#endif
