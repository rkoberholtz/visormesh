/*
 * Map screen: the basemap (the VisorMeshMap database from tools/make_map.py,
 * or without one the basic world map, VisorMeshWorld from make_world_map.py)
 * with the contacts that advertise a position plotted on it. Nodes without a
 * position aren't shown.
 */
#ifndef VM_MAP_FORM_H
#define VM_MAP_FORM_H

#include <PalmOS.h>
#include "sections.h"

Boolean MapFormHandleEvent(EventType *event) VM_SECT4;

#endif
