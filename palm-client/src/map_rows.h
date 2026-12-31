/*
 * Unpacks the basic world map's tiles (tools/make_world_map.py, whose
 * docstring has the format): each row is coded by where its greys change
 * compared with the row above, as in a fax. That's about a third of the size
 * PackBits gives, and the work goes by the changes, not the pixels: coding
 * each pixel was smaller still, but took the Visor over a second a tile.
 *
 * Plain C with no Palm OS calls: tests/test_map.c.
 */
#ifndef VM_MAP_ROWS_H
#define VM_MAP_ROWS_H

#include "protocol.h"
#include "sections.h"

#define VM_MAP_ROWS_TABLES 16
#define VM_MAP_ROWS_BYTES  (VM_MAP_ROWS_TABLES * 512UL)   /* 256 big-endian u16s each: symbol << 8 | bits */

/*
 * One tile: VM_MAP_TILE rows of 2-bit pixels into dst (6400 bytes). codes: the
 * map's tables, at an even address. False if the data is damaged; dst is then
 * part drawn, and nothing past it or src was touched.
 */
Boolean VmMapUnpackRows(const UInt8 *src, UInt32 srcLen, const UInt8 *codes, UInt8 *dst) VM_SECT7;

#endif
