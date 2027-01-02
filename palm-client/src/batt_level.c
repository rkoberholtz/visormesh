#include "batt_level.h"

#define MV_MIN 2500     /* below the cell's own cut-off: not a real reading */

typedef struct {
	UInt16 mv;
	UInt8  pct;
} Point;

/* A LiPo's voltage at rest against what's left: flat in the middle, so straight lines between points. */
static const Point kCurve[] = {
	{ VM_BATT_EMPTY_MV, 0 }, { 3610, 5 }, { 3690, 10 }, { 3730, 20 }, { 3770, 30 }, { 3800, 40 },
	{ 3840, 50 }, { 3870, 60 }, { 3950, 70 }, { 4020, 80 }, { 4110, 90 }, { 4200, 100 }
};
#define POINTS (sizeof(kCurve) / sizeof(kCurve[0]))

UInt8 BattPercent(UInt16 mv)
{
	UInt16 i;

	if (mv < MV_MIN)
		return VM_BATT_UNKNOWN;
	if (mv <= kCurve[0].mv)
		return 0;
	for (i = 1; i < POINTS; i++)
		if (mv < kCurve[i].mv)
			return (UInt8)(kCurve[i - 1].pct + (UInt16)(mv - kCurve[i - 1].mv) *
			               (kCurve[i].pct - kCurve[i - 1].pct) / (kCurve[i].mv - kCurve[i - 1].mv));
	return 100;
}

UInt8 BattBar(UInt16 mv)
{
	UInt8 pct = BattPercent(mv), bar;

	if (pct == VM_BATT_UNKNOWN)
		return VM_BATT_UNKNOWN;
	bar = (UInt8)((pct * VM_BATT_BAR_MAX + 50) / 100);
	return bar || mv < VM_BATT_EMPTY_MV ? bar : 1;       /* empty only once it nearly is */
}

Boolean BattDue(UInt32 now, UInt32 last, UInt16 every)
{
	return now - last >= every;     /* unsigned: a clock set back gives a huge age */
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
