#include <PalmOS.h>
#include "channels.h"
#include "store.h"
#include "drafts.h"

static Boolean KeyOf(const VmConv *conv, UInt8 *key) VM_SECT8;

static VmStore gStore = { "VisorMeshDrafts", 'drft', 7, 40, false, 0 };

static Boolean KeyOf(const VmConv *conv, UInt8 *key)
{
	VmChannel c;

	key[0] = conv->type;
	if (conv->type == VM_CONV_CHANNEL) {
		if (!ChannelsFindSlot(conv->channel, &c))
			return false;
		MemMove(key + 1, c.secret, 6);
	} else {
		MemMove(key + 1, conv->key, 6);
	}
	return true;
}

void DraftSave(const VmConv *conv, const Char *text)
{
	UInt8 key[7];
	UInt16 len = text ? StrLen(text) : 0;

	if (!KeyOf(conv, key))
		return;
	if (len > VM_DRAFT_MAX - 1)
		len = VM_DRAFT_MAX - 1;
	if (len)
		StorePut(&gStore, key, text, len);
	else
		StoreDelete(&gStore, key);
}

Boolean DraftLoad(const VmConv *conv, Char *out)
{
	UInt8 key[7];
	Int16 len;

	out[0] = 0;
	if (!KeyOf(conv, key) || (len = StoreGet(&gStore, key, out, VM_DRAFT_MAX - 1)) <= 0)
		return false;
	out[len] = 0;
	return true;
}

void DraftsClose(void)
{
	StoreClose(&gStore);
}
