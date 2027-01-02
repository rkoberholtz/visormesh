#include <PalmOS.h>
#include "messages.h"
#include "fresh.h"

static UInt32 gSeen = 0;      /* the newest message's ID at the last look; 0: there were none */

void FreshSeen(void)
{
	UInt16 n = MessagesCount();

	gSeen = n ? MessagesUniqueId(n - 1) : 0;
}

UInt16 FreshMark(VmConvRow *rows, UInt16 n)
{
	UInt16 i, k, fresh = 0;
	const VmMsgHeader *h;

	for (i = MessagesCount(); i > 0 && MessagesUniqueId(i - 1) != gSeen; i--) {
		h = MessagesLock(i - 1);
		if (!h)
			continue;
		for (k = 0; k < n; k++)
			if (rows[k].kind == VM_ROW_CONV && ConvEqual(&rows[k].conv, &h->conv))
				break;
		if (k < n && h->dir == VM_DIR_IN && h->unread && !rows[k].muted && !rows[k].fresh) {
			rows[k].fresh = true;
			fresh++;
		}
		MessagesRelease(i - 1);
	}
	FreshSeen();
	return fresh;
}
