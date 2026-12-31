/*
 * Unpacks the basic world map's tiles (tools/make_world_map.py, whose
 * docstring has the format): each pixel is coded by how often each grey
 * follows its neighbours, about a quarter of the size PackBits gives.
 *
 * Plain C with no Palm OS calls: tests/test_map.c.
 */
#ifndef VM_MAP_CTX_H
#define VM_MAP_CTX_H

#include "protocol.h"
#include "sections.h"

#define VM_MAP_CTX_COUNT 1024                       /* neighbourhoods */
#define VM_MAP_CTX_BYTES (VM_MAP_CTX_COUNT * 8UL)   /* four big-endian u16s for each */

/*
 * One tile: VM_MAP_TILE rows of 2-bit pixels into dst (6400 bytes). freq: the
 * map's counts, at an even address. False if the data is damaged; dst is then
 * part drawn, and nothing past it or src was touched.
 */
Boolean VmMapUnpackCtx(const UInt8 *src, UInt32 srcLen, const UInt8 *freq, UInt8 *dst) VM_SECT7;

#endif
