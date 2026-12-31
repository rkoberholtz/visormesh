#include "map_geo.h"
#include "map_ctx.h"

#define SCALE_BITS 12           /* each neighbourhood's counts add up to 1 << SCALE_BITS */
#define LOW        0x10000UL    /* the coder's state stays from here to 256 times this */

#ifdef __palmos__
#define FREQ(p, i) (((const UInt16 *)(p))[i])     /* big-endian already */
#else
#define FREQ(p, i) ((UInt16)((p)[2 * (i)] << 8 | (p)[2 * (i) + 1]))
#endif

Boolean VmMapUnpackCtx(const UInt8 *src, UInt32 srcLen, const UInt8 *freq, UInt8 *dst)
{
	UInt8 above[VM_MAP_TILE + 2];       /* the row before, with a white pixel at each end */
	UInt8 *up, v, left, left2, corner, out = 0;
	const UInt8 *end = src + srcLen, *f;
	UInt32 x;
	UInt16 row, col, t, n, ctx;

	if (srcLen < 3)
		return 0;
	x = (UInt32)src[0] << 16 | (UInt16)(src[1] << 8) | src[2];
	src += 3;
	for (col = 0; col < VM_MAP_TILE + 2; col++)
		above[col] = 0;
	for (row = 0; row < VM_MAP_TILE; row++) {
		up = above + 1;
		left = left2 = corner = 0;
		for (col = 0; col < VM_MAP_TILE; col++, up++) {
			ctx = (UInt16)(left << 8 | corner << 6 | up[0] << 4 | up[1] << 2 | left2);
			f = freq + (ctx << 3);
			t = (UInt16)x & ((1 << SCALE_BITS) - 1);
			for (v = 0; t >= (n = FREQ(f, v)); v++) {
				t -= n;
				if (v == 3)
					return 0;
			}
			/* 16 x 16 bits: the state is under 256 * LOW */
			x = (UInt32)n * (UInt16)(x >> SCALE_BITS) + t;
			while (x < LOW) {
				if (src == end)
					return 0;
				x = x << 8 | *src++;
			}
			corner = up[0];
			up[0] = v;
			left2 = left;
			left = v;
			out = (UInt8)(out << 2 | v);
			if ((col & 3) == 3)
				*dst++ = out;
		}
	}
	return src == end && x == LOW;
}
