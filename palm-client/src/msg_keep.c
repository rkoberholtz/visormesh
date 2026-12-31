#include "msg_keep.h"

UInt16 KeepVictim(UInt16 count, UInt16 *direct, KeepDirectFn isDirect)
{
	UInt16 i;
	Boolean want;

	if (*direct == VM_KEEP_UNKNOWN) {
		*direct = 0;
		for (i = 0; i < count; i++)
			if (isDirect(i))
				(*direct)++;
	}
	want = *direct > VM_KEEP_DIRECT || *direct >= count;
	for (i = 0; i < count; i++)
		if (!isDirect(i) == !want) {
			if (want)
				(*direct)--;
			return i;
		}
	*direct = VM_KEEP_UNKNOWN;     /* the count was wrong: the oldest, and count again */
	return 0;
}
