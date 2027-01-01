/*
 * The font for text fields and lists that hold names or messages: Palm's own
 * standard font with the app's emoji added, as fields only draw in one font.
 * Made from the two at launch (draw.c's UiFontInit). Plain C: tests/test_field_font.c.
 */
#ifndef VM_FIELD_FONT_H
#define VM_FIELD_FONT_H

#include "../protocol.h"

/*
 * Palm's font std with app's emoji glyphs (gEmojiGlyphs, and the plain smiley) in place of its own
 * at those codes, on the same baseline. Both and out are NFNT resources as
 * the Visor has them (big-endian). Returns the size; out may be NULL to ask
 * for it. 0 if it's over outSize.
 */
UInt16 VmFieldFont(const UInt8 *std, const UInt8 *app, UInt8 *out, UInt16 outSize) VM_SECT3;

#endif
