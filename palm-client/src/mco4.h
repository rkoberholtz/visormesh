/*
 * MCOimg v4 ("im4:"), the vector form of MCOimg: a canvas of up to 256 x 256
 * cells with dots, lines, rectangles, ellipses, paths, waves, text, groups and
 * (in a "mixed" document) v3 raster layers, drawn in order. Ported from
 * HDDen/meshcore-open's Dart codec (lib/helpers/mcoimg_v4_codec.dart, MIT
 * License, Copyright (c) 2025 zjs81); where this file and that code disagree,
 * that code is right.
 *
 * Mco4Decode reads a message's text into a Mco4Doc: plain C, no Palm calls
 * but MemPtrNew/MemPtrFree for raster layers, so it's tested on the host.
 * Mco4Render draws a document into a buffer of greys at any size.
 *
 * Text figures are decoded (mcotxt.h) and drawn in the app's own bitmap
 * fonts, magnified to suit the line, or as a grey bar where no font fits.
 */
#ifndef VM_MCO4_H
#define VM_MCO4_H

#include "mcoimg.h"     /* this module is in the seventh code segment */

#define MCO4_MAX_FIGURES  384      /* records, a group's children included */
#define MCO4_MAX_POINTS   1536
#define MCO4_MAX_LAYERS   4
#define MCO4_MAX_LAYER_PX 16384U   /* pixels of all raster layers together */
#define MCO4_MAX_NEST     6        /* groups in groups (each level costs stack) */

/* Mco4Decode returns MCO_OK, MCO_INVALID, MCO_TOO_BIG (over the limits above),
   MCO_NOT_IMAGE, or MCO_IM4: a v4 feature this port doesn't have (a raster-only
   document, a newer command), which upstream also shows as a placeholder. */

#define MCO4_DOT      'D'
#define MCO4_LINE     'L'
#define MCO4_RECT     'R'
#define MCO4_ELLIPSE  'E'
#define MCO4_PATH     'P'
#define MCO4_WAVE     'W'
#define MCO4_TEXT     'T'
#define MCO4_LAYER    'I'
#define MCO4_GROUP    'G'

#define MCO4_NONE     (-1)         /* no colour: not filled, not stroked, no background */

typedef struct {
	Int16 x, y;
} Mco4Point;

typedef struct {
	Int16  fill, stroke;     /* profile references, or MCO4_NONE */
	UInt16 width;            /* stroke width in cells, 1.. */
} Mco4Style;

/*
 * One figure. A group is followed by its children's records, each child's
 * own children after it, so a group and everything in it are a run of
 * 1 + a records.
 */
typedef struct {
	UInt8     kind;
	UInt8     flag;          /* path, wave: closed; text: alignment (0 left, 1 centre, 2 right) */
	Mco4Style style;
	UInt16    first, count;  /* its points in Mco4Doc.points: dot 1, line 2, rect and ellipse 3
	                            (first, second, third), path n, wave 2, text 1 (origin), layer 1 */
	Int16     a;             /* wave: depth; text: area width, 0 for the default; layer: which;
	                            group: records in it */
	Int16     b;             /* text: font size in cells; group: children */
	UInt16    text, textBits; /* text: its MCOtxt stream, at bit text after the nonce in bytes */
} Mco4Figure;

typedef struct {
	UInt16  w, h;
	Boolean hasTransparent;
	UInt16  transparent;
	UInt16 *pixels;          /* w * h profile references (MemPtrNew'd) */
} Mco4Layer;

typedef struct {
	UInt8       mode;        /* 0 vector, 1 mixed */
	UInt8       profile;     /* MCOimg palette profile, as v3's */
	UInt16      width, height;
	Int16       background;  /* profile reference, or MCO4_NONE */
	UInt16      nFigures, nPoints, nLayers;
	Mco4Figure *figures;     /* the caller's: MCO4_MAX_FIGURES of them */
	Mco4Point  *points;      /* the caller's: MCO4_MAX_POINTS */
	Mco4Layer   layers[MCO4_MAX_LAYERS];
	McoWork    *work;        /* the caller's: v3 scratch, for raster layers */
	UInt8       bytes[(MCO_MAX_TEXT * 14) / 16 + 2];
} Mco4Doc;

/* Set figures, points and work first. Mco4Free gives back the layers either way. */
UInt8   Mco4Decode(const Char *text, UInt16 len, Mco4Doc *doc) VM_SECT7;
void    Mco4Free(Mco4Doc *doc) VM_SECT7;

/*
 * Draws the document scaled to w x h pixels (the caller keeps the aspect)
 * into grey, one byte a pixel, 0 white .. 15 black, MCO_CLEAR where nothing
 * is drawn (no background). fonts is two NFNT fonts (the app's small and
 * large) for text, either may be NULL, or fonts NULL for none. Returns false
 * if it ran out of memory.
 */
#define MCO_CLEAR 0xFF
Boolean Mco4Render(const Mco4Doc *doc, UInt8 *grey, UInt16 w, UInt16 h, const UInt8 *const *fonts) VM_SECT7;

/*
 * Encodes a vector document of dots, lines, rectangles, ellipses and paths
 * (what the sketch screen makes; mco4_enc.c) as a v4 body: nonce, then the
 * document, no tail. Writes at most max bytes to out, or with out NULL only
 * measures. Returns the body's length, or 0 if it doesn't fit max or holds
 * something this doesn't write or upstream wouldn't take.
 */
UInt16  Mco4Encode(const Mco4Doc *doc, UInt8 nonce, UInt8 *out, UInt16 max) VM_SECT7;

/*
 * A freehand stroke's points, simplified in place: repeats dropped, then
 * Douglas-Peucker, keeping every point more than tol/4 cells off the line
 * between its kept neighbours. With doc (its size is used) and work, the
 * points kept are instead those that take the fewest bits as a PATH and leave
 * none further off than that; never more bits than without. At most MCO4_SIMPLIFY_MAX points, all within
 * 128 cells of each other; returns how many are left (the ends always stay).
 */
#define MCO4_SIMPLIFY_MAX 256
/* Scratch for the choice of points: for each delta width, the fewest bits to each point and where from. */
typedef struct {
	UInt16 cost[5][MCO4_SIMPLIFY_MAX];
	UInt8  prev[5][MCO4_SIMPLIFY_MAX];
} Mco4Fit;
UInt16  Mco4Simplify(Mco4Point *p, UInt16 n, UInt16 tol, const Mco4Doc *doc, Mco4Fit *work) VM_SECT7;

#endif
