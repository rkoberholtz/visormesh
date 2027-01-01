/*
 * The radio's own position: typed in or tapped on the map, and whether the
 * radio's adverts carry it. Both are saved on the radio. Nothing is sent over
 * the air here: others see a new position with the next advert.
 */
#ifndef VM_POSITION_H
#define VM_POSITION_H

#include <PalmOS.h>
#include "sections.h"

/*
 * My Position: a modal dialog; needs a connected radio. at is a tapped {lat,
 * lon} in degrees * 1e6, or NULL for the radio's. Its Tap on Map goes to the
 * Map screen, which asks for a tap while PositionPicking and calls this again.
 */
void    PositionDialog(const Int32 *at) VM_SECT6;
Boolean PositionPicking(void) VM_SECT6;
void    PositionPickEnd(void) VM_SECT6;

#endif
