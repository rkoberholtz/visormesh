/* Battery History: a repeater's or room's battery voltage over time (batt_log.h), as a graph. */
#ifndef VM_BATT_FORM_H
#define VM_BATT_FORM_H

#include <PalmOS.h>
#include "sections.h"
#include "protocol.h"

/* Says so instead if there are no readings yet. */
void    BattFormOpen(const VmContact *c) VM_SECT8;
Boolean BattFormHandleEvent(EventType *event) VM_SECT8;

#endif
