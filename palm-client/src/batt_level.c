#include "batt_level.h"

#define MV_MIN 2500     /* below the cell's own cut-off: not a real reading */

UInt8 BattBar(UInt16 mv)
{
	if (mv < MV_MIN)
		return VM_BATT_UNKNOWN;
	/* a LiPo's curve is flat in the middle, so the steps aren't even */
	if (mv >= 4080) return 7;
	if (mv >= 3960) return 6;
	if (mv >= 3870) return 5;
	if (mv >= 3800) return 4;
	if (mv >= VM_BATT_REARM_MV) return 3;
	if (mv >= 3680) return 2;
	if (mv >= VM_BATT_EMPTY_MV) return 1;
	return 0;
}

UInt8 BattNote(VmBattWatch *w, UInt16 mv)
{
	UInt8 level = mv < VM_BATT_EMPTY_MV ? VM_BATT_EMPTY : mv < VM_BATT_LOW_MV ? VM_BATT_LOW : VM_BATT_OK;

	if (mv < MV_MIN) {
		w->pending = 0;
		return VM_BATT_OK;
	}
	if (mv >= VM_BATT_REARM_MV)
		w->warned = VM_BATT_OK;
	if (level <= w->warned) {
		w->pending = 0;
		return VM_BATT_OK;
	}
	if (!w->pending) {
		w->pending = level;
		return VM_BATT_CHECK;
	}
	if (w->pending < level)
		level = w->pending;
	w->pending = 0;
	w->warned = level;
	return level;
}
