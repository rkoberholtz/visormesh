/*
 * The Map screen's scale bar: how long, and what it says. It works from the
 * map's own latitude table, so it's right for the middle of the view.
 *
 * Plain C with no Palm OS calls: tests/test_map.c.
 */
#ifndef VM_MAP_SCALE_H
#define VM_MAP_SCALE_H

#include "map_geo.h"
#include "sections.h"

#define VM_MAP_SCALE_LABEL 12

/*
 * The longest round distance that fits in maxPx pixels at zoom index zi, around
 * world y wy (at the max zoom): its length in pixels, and "50 km" or "500 m",
 * or in miles "0.2 mi". 0 if none fits.
 */
UInt16 VmMapScale(const VmMapHeader *h, UInt8 zi, Int32 wy, UInt16 maxPx, Boolean miles, Char *label) VM_SECT7;

#endif
