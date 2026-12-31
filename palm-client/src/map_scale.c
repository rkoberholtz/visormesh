#include "map_scale.h"

static Int32 TableY(const VmMapHeader *h, UInt16 i) VM_SECT7;

static Int32 TableY(const VmMapHeader *h, UInt16 i)
{
	const UInt8 *p = h->latTable + 4UL * i;

	return (Int32)((UInt32)p[0] << 24 | (UInt32)p[1] << 16 | (UInt32)p[2] << 8 | p[3]);
}

UInt16 VmMapScale(const VmMapHeader *h, UInt8 zi, Int32 wy, UInt16 maxPx, Boolean miles, Char *label)
{
	UInt16 lo = 0, hi = h->latCount - 1, mid, px, best = 0, digits, i;
	UInt32 per100, dist, n, tenth, pow, bestN = 0, metres;
	UInt8 k;
	Char s[12];
	const Char *unit;
	Int32 dy;

	/* the table's row there: y goes down as the latitude goes up */
	while (hi - lo > 1) {
		mid = (lo + hi) / 2;
		if (TableY(h, mid) > wy)
			lo = mid;
		else
			hi = mid;
	}
	lo = lo > 2 ? lo - 2 : 0;                  /* a few rows, as they're rounded to pixels */
	hi = hi + 2 < h->latCount ? hi + 2 : h->latCount - 1;
	dy = TableY(h, lo) - TableY(h, hi);
	if (dy <= 0)
		return 0;
	/* a degree of latitude is 111,320 m; the most is 5 rows of a quarter */
	metres = h->step / 100 * (hi - lo) * 1113 / 100;
	per100 = (metres * 100 / (UInt32)dy) << (h->zooms[h->zoomCount - 1].z - h->zooms[zi].z);
	if (!per100)
		return 0;

	/* 1, 2, 5, 10 ... metres, or tenths of a mile */
	for (pow = 1; pow <= 1000000UL; pow *= 10) {
		for (k = 1; k <= 5; k += k == 1 ? 1 : 3) {
			n = pow * k;
			dist = miles ? n * 161 : n;        /* most is 5,000,000 */
			if (dist > 20000000UL)
				break;
			dist = dist * 100 / per100;
			if (dist > maxPx)
				break;
			px = (UInt16)dist;
			if (px) {
				best = px;
				bestN = n;
			}
		}
	}
	if (!best)
		return 0;
	unit = miles ? " mi" : " m";
	tenth = 0;
	if (miles) {
		tenth = bestN % 10;
		bestN /= 10;
	} else if (bestN >= 1000) {
		bestN /= 1000;
		unit = " km";
	}
	digits = 0;
	do {
		s[digits++] = (Char)('0' + bestN % 10);
		bestN /= 10;
	} while (bestN);
	for (i = 0; digits; i++)
		label[i] = s[--digits];
	if (tenth) {
		label[i++] = '.';
		label[i++] = (Char)('0' + tenth);
	}
	while (*unit)
		label[i++] = *unit++;
	label[i] = 0;
	return best;
}
