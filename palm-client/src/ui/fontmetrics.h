#ifndef VM_FONTMETRICS_H
#define VM_FONTMETRICS_H

#include "../protocol.h"   /* integer types on both Palm and host */
#include "glyphs.h"

/* UI font character widths in pixels, indexed by (UInt8) character. */
/* Not const: see the note in fontmetrics.c (prc-tools puts const data in code). */
extern UInt8 gSmallFontWidths[256];
extern UInt8 gLargeFontWidths[256];

/* The emoji with their own glyph: a code point's low 16 bits (those past 0xFFFF are all
 * 0x1Fxxx) and its glyph. A glyph's first code point is the one it's sent as. */
extern UInt16 gEmojiCps[VM_EMOJI_CPS];
extern UInt8  gEmojiGlyphs[VM_EMOJI_CPS];

#endif
