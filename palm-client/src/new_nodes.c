#include "new_nodes.h"

static Boolean SameKey(const UInt8 *a, const UInt8 *b, UInt16 n) VM_SECT5;
static void    Remove(UInt16 i) VM_SECT5;

#define SEEN_KEY 4

static VmContact gNodes[VM_NEW_NODES_MAX];      /* oldest heard first */
static UInt16    gCount = 0;
static UInt8     gSeen[VM_NEW_NODES_SEEN][SEEN_KEY];
static UInt16    gSeenN = 0, gSeenAt = 0;

static Boolean SameKey(const UInt8 *a, const UInt8 *b, UInt16 n)
{
	while (n--)
		if (*a++ != *b++)
			return 0;
	return 1;
}

static void Remove(UInt16 i)
{
	for (gCount--; i < gCount; i++)
		gNodes[i] = gNodes[i + 1];
}

void NewNodesDrop(const UInt8 *pubKey)
{
	UInt16 i;

	for (i = 0; i < gCount; i++)
		if (SameKey(gNodes[i].pubKey, pubKey, VM_PUB_KEY_SIZE)) {
			Remove(i);
			return;
		}
}

Boolean NewNodesNote(const VmContact *c)
{
	UInt16 i;

	NewNodesDrop(c->pubKey);
	if (gCount == VM_NEW_NODES_MAX)
		Remove(0);
	gNodes[gCount++] = *c;
	for (i = 0; i < gSeenN; i++)
		if (SameKey(gSeen[i], c->pubKey, SEEN_KEY))
			return 0;
	for (i = 0; i < SEEN_KEY; i++)
		gSeen[gSeenAt][i] = c->pubKey[i];
	gSeenAt = (gSeenAt + 1) % VM_NEW_NODES_SEEN;
	if (gSeenN < VM_NEW_NODES_SEEN)
		gSeenN++;
	return 1;
}

UInt16 NewNodesCount(void)
{
	return gCount;
}

const VmContact *NewNodesGet(UInt16 i)
{
	return i < gCount ? &gNodes[gCount - 1 - i] : 0;
}
