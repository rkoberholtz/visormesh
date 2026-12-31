/* Host-side tests for the nodes heard but not added (src/new_nodes.c). Run with `make test`. */
#include <stdio.h>
#include <string.h>
#include "../src/new_nodes.h"

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } \
} while (0)

static VmContact node(int n)
{
	VmContact c;

	memset(&c, 0, sizeof(c));
	c.pubKey[0] = (UInt8)n;
	c.pubKey[31] = 7;
	sprintf(c.name, "node %d", n);
	return c;
}

int main(void)
{
	VmContact c = node(1);
	int i;

	CHECK(NewNodesCount() == 0 && !NewNodesGet(0));
	CHECK(NewNodesNote(&c));
	CHECK(!NewNodesNote(&c));                      /* its next advert isn't news */
	CHECK(NewNodesCount() == 1);
	c = node(2);
	CHECK(NewNodesNote(&c));
	CHECK(strcmp(NewNodesGet(0)->name, "node 2") == 0 && strcmp(NewNodesGet(1)->name, "node 1") == 0);
	c = node(1);
	strcpy(c.name, "renamed");
	CHECK(!NewNodesNote(&c));                      /* heard again: first in the list, as it is now */
	CHECK(NewNodesCount() == 2 && strcmp(NewNodesGet(0)->name, "renamed") == 0);
	NewNodesDrop(c.pubKey);
	CHECK(NewNodesCount() == 1 && strcmp(NewNodesGet(0)->name, "node 2") == 0);
	CHECK(!NewNodesNote(&c));                      /* removed from the contacts later: still not news */

	/* more than it keeps: the latest stay, and those pushed out still aren't news */
	for (i = 3; i < 3 + VM_NEW_NODES_MAX; i++) {
		c = node(i);
		CHECK(NewNodesNote(&c));
	}
	CHECK(NewNodesCount() == VM_NEW_NODES_MAX);
	CHECK(NewNodesGet(0)->pubKey[0] == 2 + VM_NEW_NODES_MAX);
	CHECK(NewNodesGet(VM_NEW_NODES_MAX - 1)->pubKey[0] == 3);
	CHECK(!NewNodesGet(VM_NEW_NODES_MAX));
	c = node(2);
	CHECK(!NewNodesNote(&c));
	/* until as many others have been heard */
	for (i = 100; i < 100 + VM_NEW_NODES_SEEN; i++) {
		c = node(i);
		CHECK(NewNodesNote(&c));
	}
	c = node(2);
	CHECK(NewNodesNote(&c));

	if (failures) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	printf("new_nodes: all tests passed\n");
	return 0;
}
