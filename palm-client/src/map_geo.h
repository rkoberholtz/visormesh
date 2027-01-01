/*
 * The basemap database (tools/make_map.py and make_world_map.py write it; the
 * layout is in their docstrings): reading the header, placing a position on the
 * map, and unpacking make_map.py's tiles. Positions are Web Mercator pixels; the tool stores world y
 * and x at the max zoom every step (0.01 degree, 0.25 for the world) across the
 * map, and lower zooms are that shifted right, so no floating point is needed here.
 *
 * Plain C with no Palm OS calls, so it also builds on the host for tests.
 */
#ifndef VM_MAP_GEO_H
#define VM_MAP_GEO_H

#include "protocol.h"

#define VM_MAP_TILE      160
#define VM_MAP_MAX_ZOOMS 12
#define VM_MAP_MAX_LEVELS 4
#define VM_MAP_ATTR_SIZE 32

typedef struct {
	UInt8  z;
	UInt16 cols, rows;
	UInt16 first;          /* record of tile (0, 0) */
	Int32  ox, oy;         /* world pixels at z of tile (0, 0)'s top-left */
} VmMapZoom;

/* The world map's lines as simplified for one zoom, in cells of VM_MAP_TILE pixels (map_vec.h). */
typedef struct {
	UInt8  z;
	UInt16 cols, rows;
	UInt16 first;          /* record of row 0 */
	Int32  col0, row0;     /* cell (0, 0), counted from the world's top left */
} VmMapLevel;

typedef struct {
	UInt8     bpp;
	UInt8     zoomCount;
	Int32     latS, lonW, latN, lonE;     /* degrees * 1e6 */
	UInt32    step;                       /* table step, degrees * 1e6 */
	UInt16    latCount, lonCount;
	Char      attribution[VM_MAP_ATTR_SIZE + 1];
	VmMapZoom zooms[VM_MAP_MAX_ZOOMS];    /* lowest zoom first */
	const UInt8 *latTable, *lonTable;     /* big-endian Int32s, in the header record */
	/* the basic world map: lines, not tiles (its zooms' first is 0). levelCount is 0 for other maps */
	UInt8      levelCount;
	VmMapLevel levels[VM_MAP_MAX_LEVELS]; /* coarsest first */
	UInt16     firstCity;
} VmMapHeader;

/* The header record; the tables point into p, which must stay valid. */
Boolean VmMapParseHeader(const UInt8 *p, UInt32 len, VmMapHeader *h) VM_SECT4;

/* World pixels at the map's max zoom; false outside the map's area. */
Boolean VmMapWorld(const VmMapHeader *h, Int32 latE6, Int32 lonE6, Int32 *wx, Int32 *wy) VM_SECT4;

/* The other way: the position of a world pixel; false outside the map's area. */
Boolean VmMapPosition(const VmMapHeader *h, Int32 wx, Int32 wy, Int32 *latE6, Int32 *lonE6) VM_SECT4;

/* World pixels at the max zoom to pixels at zoom index zi, from the zoom's tile (0, 0). */
void    VmMapToZoom(const VmMapHeader *h, UInt8 zi, Int32 wx, Int32 wy, Int32 *x, Int32 *y) VM_SECT4;

/* The record holding tile (col, row) at zoom index zi, or 0 if outside the grid. */
UInt16  VmMapTileRecord(const VmMapHeader *h, UInt8 zi, Int32 col, Int32 row) VM_SECT4;

/* PackBits: false if src runs out or overflows dst before dstLen bytes. */
Boolean VmUnpackBits(const UInt8 *src, UInt32 srcLen, UInt8 *dst, UInt32 dstLen) VM_SECT4;

#endif
