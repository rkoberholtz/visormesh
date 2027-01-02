/*
 * The radio's battery: read when a connection comes up and every few minutes
 * after, or on waking if the Visor slept past that, for the icon in the title bar (ui/title.h) and the low-battery
 * warning (batt_level.h). Reading it asks the radio only; nothing is sent
 * over the air.
 */
#ifndef VM_BATTERY_H
#define VM_BATTERY_H

#include <PalmOS.h>
#include "sections.h"
#include "batt_level.h"

/* On idle events: reads the battery if it's due and warns if it's low. True if the icon changed. */
Boolean BatteryTick(void) VM_SECT6;
/* The icon's bar (BattBar) for this connection's last reading; VM_BATT_UNKNOWN offline or before one. */
UInt8   BatteryBar(void) VM_SECT6;

#endif
