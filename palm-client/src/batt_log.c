#include <PalmOS.h>
#include "store.h"
#include "batt_log.h"

static VmStore gStore = { "VisorMeshBattLog", 'batt', 6, 24, false, 0 };

UInt16 BattLogGet(const UInt8 *prefix6, VmBattSample *s)
{
	Int16 len = StoreGet(&gStore, prefix6, s, VM_BATT_SAMPLES * sizeof(VmBattSample));

	return len < 0 ? 0 : (UInt16)(len / sizeof(VmBattSample));
}

void BattLogNote(const UInt8 *prefix6, UInt16 mv, UInt32 now)
{
	VmBattSample *s;
	UInt16 n;

	if (mv < VM_BATT_MIN_MV)
		return;
	s = MemPtrNew(VM_BATT_SAMPLES * sizeof(VmBattSample));
	if (!s)
		return;
	n = BattAdd(s, BattLogGet(prefix6, s), now, mv);
	StorePut(&gStore, prefix6, s, (UInt16)(n * sizeof(VmBattSample)));
	MemPtrFree(s);
}

void BattLogClose(void)
{
	StoreClose(&gStore);
}
