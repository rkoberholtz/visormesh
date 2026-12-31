/*
 * Draws the basic world map (tools/make_world_map.py, whose docstring has the
 * format): lines, with the water shaded, into 160 x 160 tiles for the Map
 * screen. A tile is one of the map's cells, part of one drawn larger, or four
 * drawn half size.
 *
 * Plain C with no Palm OS calls: tests/test_map.c.
 */
#ifndef VM_MAP_VEC_H
#define VM_MAP_VEC_H

#include "map_geo.h"
#include "sections.h"

#define VM_MAP_TILE_BYTES  (VM_MAP_TILE / 4 * VM_MAP_TILE)   /* 2-bit pixels */
#define VM_MAP_CITY_SLICES 16
#define VM_MAP_CITY_ZOOM   8
#define VM_MAP_CITY_NAME   31

/* The cells that make up a tile: n x n of them from (col, row) in the level. */
typedef struct {
	const VmMapLevel *level;
	UInt16 col, row;
	UInt8  n;              /* 1 or 2 */
	UInt8  shift;          /* n == 1: drawn 1 << shift times the size */
	Int16  x, y;           /* ... from this pixel of the drawing */
} VmMapCells;

typedef struct {
	Int32   x, y;          /* world pixels at zoom VM_MAP_CITY_ZOOM */
	UInt8   zoom;          /* first shown at */
	Boolean big;
	UInt8   len;
	const Char *name;      /* in the record; not terminated */
} VmMapCity;

/* Which cells to draw for tile (col, row) at zoom index zi; false outside the map. */
Boolean VmMapVecCells(const VmMapHeader *h, UInt8 zi, Int32 col, Int32 row, VmMapCells *out) VM_SECT7;

/*
 * Draws cell (i, j) of those, each 0 or 1, into the tile at dst, which must
 * start out all 0. rec: record level->first + row + j. False if its data is
 * damaged; what came before the damage is drawn, and nothing past dst or rec
 * was touched.
 */
Boolean VmMapVecDraw(const VmMapCells *c, UInt8 i, UInt8 j, UInt8 z, const UInt8 *rec, UInt32 len, UInt8 *dst) VM_SECT7;

/*
 * The next city in a slice's record from *at (0 to start) that's shown at zoom
 * z and has its x from left to right; false when there are no more.
 */
Boolean VmMapVecCity(const UInt8 *rec, UInt32 len, UInt32 *at, UInt8 z, UInt16 left, UInt16 right, VmMapCity *out) VM_SECT7;

#endif
