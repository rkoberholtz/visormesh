#include "sb_pins.h"

void SbPinsReset(SbPins *p)
{
	UInt16 i;

	for (i = 0; i < SB_PIN_BYTES; i++)
		p->onSet[i] = p->onClear[i] = p->offSet[i] = p->offClear[i] = 0xFF;
}

void SbPinsAdd(SbPins *p, Boolean on, const UInt8 seen[SB_PIN_BYTES])
{
	UInt16 i;

	for (i = 0; i < SB_PIN_BYTES; i++) {
		if (on) {
			p->onSet[i] &= seen[i];
			p->onClear[i] &= (UInt8)~seen[i];
		} else {
			p->offSet[i] &= seen[i];
			p->offClear[i] &= (UInt8)~seen[i];
		}
	}
}

UInt8 SbPinsFollow(const SbPins *p, UInt16 i)
{
	return (UInt8)((p->onSet[i] & p->offClear[i]) | (p->onClear[i] & p->offSet[i]));
}

Boolean SbPinsPort(const SbPins *p, Char *port, UInt16 *bit)
{
	UInt16 i, b;
	UInt8 f;

	for (i = 0; i < SB_PIN_PORTS; i++) {
		f = SbPinsFollow(p, i);
		for (b = 0; b < 8; b++) {
			if (f & (1 << b)) {
				*port = i < 7 ? (Char)('A' + i) : i == 7 ? 'J' : i == 8 ? 'K' : 'M';
				*bit = b;
				return true;
			}
		}
	}
	return false;
}
