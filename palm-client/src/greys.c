#include <PalmOS.h>
#include "greys.h"

#define GREY_BITS 4

static UInt32 gWas = 0;      /* the depth to go back to; 0 if it wasn't changed */

Boolean GreysOn(void)
{
	UInt32 depth, depths, want = GREY_BITS;

	if (gWas || WinScreenMode(winScreenModeGet, NULL, NULL, &depth, NULL) != errNone || depth >= want ||
	    WinScreenMode(winScreenModeGetSupportedDepths, NULL, NULL, &depths, NULL) != errNone ||
	    !(depths & (1UL << (want - 1))) || WinScreenMode(winScreenModeSet, NULL, NULL, &want, NULL) != errNone)
		return false;
	gWas = depth;
	WinEraseWindow();
	return true;
}

void GreysOff(void)
{
	if (gWas)
		WinScreenMode(winScreenModeSet, NULL, NULL, &gWas, NULL);
	gWas = 0;
}
