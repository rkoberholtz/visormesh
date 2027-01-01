/*
 * The battery voltage of repeaters and rooms, kept from each Status reading
 * asked for in the console: the last VM_BATT_SAMPLES of each of 24 nodes.
 */
#ifndef VM_BATT_LOG_H
#define VM_BATT_LOG_H

#include <PalmOS.h>
#include "sections.h"
#include "batt_graph.h"

void   BattLogNote(const UInt8 *prefix6, UInt16 mv, UInt32 now) VM_SECT8;
/* s needs VM_BATT_SAMPLES; returns how many, oldest first. */
UInt16 BattLogGet(const UInt8 *prefix6, VmBattSample *s) VM_SECT8;
void   BattLogClose(void) VM_SECT8;

#endif
