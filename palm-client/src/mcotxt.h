/*
 * MCOtxt v1, the compressed text inside MCOimg v4 text figures. Ported from
 * HDDen/meshcore-open's Dart codec (lib/MCOtxt/mcotxt_codec.dart, MIT
 * License, Copyright (c) 2025 zjs81); where this file and that code
 * disagree, that code is right. Its seven language models (model generation
 * 0) are in mcotxt_tab.h, made by tools/mcotxt_tables.py.
 *
 * Plain C with no Palm calls, so it's tested on the host. A stream is read
 * where it lies in a v4 body: v4 packs its bits LSB first, and an MCOtxt
 * stream's bits follow one another there in the stream's own order.
 */
#ifndef VM_MCOTXT_H
#define VM_MCOTXT_H

#include "mcoimg.h"     /* this module is in the seventh code segment */

/*
 * Decodes the bitLen bits at bit pos of bytes. Returns MCO_OK, MCO_INVALID,
 * or MCO_IM4 for a stream this port has no tables for (another codec
 * version, model generation or language), which upstream shows as a
 * placeholder too. Stores at most max characters (Unicode code points) in
 * runes, which may be NULL to check a stream; *count is how many it has.
 */
UInt8 McoTxtDecode(const UInt8 *bytes, UInt32 pos, UInt32 bitLen, UInt32 *runes, UInt16 max, UInt16 *count) VM_SECT7;

#endif
