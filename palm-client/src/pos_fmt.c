/* The radio's position as text and as a command (pos_fmt.h). */
#include "pos_fmt.h"

static void PutLE(UInt8 *p, Int32 v) VM_SECT6;

void VmPosFormat(Char *out, Int32 e6)
{
	UInt32 v = e6 < 0 ? 0 - (UInt32)e6 : (UInt32)e6, whole, frac, d;
	UInt16 i = 0;

	v = (v + 5) / 10;
	whole = v / 100000UL;
	frac = v % 100000UL;
	if (e6 < 0 && v)
		out[i++] = '-';
	for (d = 100; d > 1 && whole < d; d /= 10)
		;
	for (; d; d /= 10)
		out[i++] = (Char)('0' + whole / d % 10);
	out[i++] = '.';
	/* no zeros at the end, but one decimal at least */
	d = 10000;
	do {
		out[i++] = (Char)('0' + frac / d);
		frac %= d;
		d /= 10;
	} while (frac);
	out[i] = 0;
}

Boolean VmPosParse(const Char *s, Int32 max, Int32 *e6)
{
	UInt32 v = 0, unit = 1000000UL;
	Boolean neg = 0, digits = 0, point = 0;

	while (*s == ' ')
		s++;
	if (*s == '-' || *s == '+')
		neg = *s++ == '-';
	for (; (*s >= '0' && *s <= '9') || ((*s == '.' || *s == ',') && !point); s++) {
		if (*s == '.' || *s == ',') {
			point = 1;
			continue;
		}
		digits = 1;
		if (!point) {
			v = v * 10 + (UInt32)(*s - '0');
			if (v > 180)
				return 0;
		} else {
			unit /= 10;
			v = v * 10 + (UInt32)(*s - '0');
			if (unit == 0)
				v /= 10;            /* past the sixth decimal */
		}
	}
	while (*s == ' ')
		s++;
	if (!digits || *s)
		return 0;
	if (unit)
		v *= unit;
	if (v > (UInt32)max)
		return 0;
	*e6 = neg ? -(Int32)v : (Int32)v;
	return 1;
}

static void PutLE(UInt8 *p, Int32 v)
{
	UInt32 u = (UInt32)v;

	p[0] = (UInt8)u;
	p[1] = (UInt8)(u >> 8);
	p[2] = (UInt8)(u >> 16);
	p[3] = (UInt8)(u >> 24);
}

/* CMD_SET_ADVERT_LATLON: code, lat, lon. */
UInt16 VmBuildSetPosition(UInt8 *out, UInt16 outSize, Int32 latE6, Int32 lonE6)
{
	UInt8 p[9];

	p[0] = VM_CMD_SET_ADVERT_LATLON;
	PutLE(p + 1, latE6);
	PutLE(p + 5, lonE6);
	return VmEncodeFrame(out, outSize, p, sizeof(p));
}
