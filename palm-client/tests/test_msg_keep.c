/*
 * Host-side tests for what the message store drops when it's full
 * (src/msg_keep.c), on a fake store. Run with `make test`.
 */
#include <stdio.h>
#include <string.h>
#include "../src/msg_keep.h"

#define MAX 500             /* VM_MAX_MESSAGES (messages.h, which needs the Palm SDK) */

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } \
} while (0)

static struct { Boolean direct; int id; } store[MAX];
static UInt16 n, known;
static int nextId, looks;

static Boolean IsDirect(UInt16 i)
{
	looks++;
	return store[i].direct;
}

/* As messages.c Append does. */
static void Add(Boolean direct)
{
	while (n >= MAX) {
		UInt16 v = KeepVictim(n, &known, IsDirect);

		memmove(&store[v], &store[v + 1], (size_t)(n - v - 1) * sizeof(store[0]));
		n--;
	}
	store[n].direct = direct;
	store[n++].id = nextId++;
	if (direct && known != VM_KEEP_UNKNOWN)
		known++;
}

static void Many(int count, Boolean direct)
{
	while (count--)
		Add(direct);
}

static int Count(Boolean direct)
{
	int i, c = 0;

	for (i = 0; i < n; i++)
		c += store[i].direct == direct;
	return c;
}

/* The oldest of a kind still held; -1 if none. */
static int Oldest(Boolean direct)
{
	int i;

	for (i = 0; i < n; i++)
		if (store[i].direct == direct)
			return store[i].id;
	return -1;
}

static Boolean InOrder(void)
{
	int i;

	for (i = 1; i < n; i++)
		if (store[i].id <= store[i - 1].id)
			return 0;
	return 1;
}

static void Reset(void)
{
	n = 0;
	nextId = 0;
	known = VM_KEEP_UNKNOWN;
}

int main(void)
{
	unsigned r = 1;
	int i, before;

	/* a busy channel leaves every direct message there is */
	Reset();
	Many(50, 1);
	Many(5000, 0);
	CHECK(n == MAX && Count(1) == 50 && Oldest(1) == 0 && Count(0) == MAX - 50 && InOrder());

	/* ... up to the newest VM_KEEP_DIRECT: older ones give way */
	Reset();
	Many(450, 1);
	Many(5000, 0);
	CHECK(Count(1) == VM_KEEP_DIRECT && Oldest(1) == 450 - VM_KEEP_DIRECT && InOrder());

	/* direct messages can't take over from channels either */
	Reset();
	Many(400, 0);
	Many(5000, 1);
	CHECK(Count(0) >= MAX - VM_KEEP_DIRECT - 1 && Count(1) >= VM_KEEP_DIRECT);

	/* nothing but direct messages: the oldest goes, so there's always room */
	Reset();
	Many(600, 1);
	CHECK(n == MAX && Count(1) == MAX && Oldest(1) == 100 && InOrder());

	/* nothing but channel messages: as before */
	Reset();
	Many(600, 0);
	CHECK(n == MAX && Oldest(0) == 100 && InOrder());

	/* any mix, with the app reopened now and then: the newest direct ones are all there */
	Reset();
	for (i = 0; i < 20000; i++) {
		int newest[VM_KEEP_DIRECT], k = 0, j;

		r = r * 1103515245u + 12345u;
		if (r >> 16 & 0x100 && i % 997 == 0)
			known = VM_KEEP_UNKNOWN;
		for (j = n; j-- > 0 && k < VM_KEEP_DIRECT; )
			if (store[j].direct)
				newest[k++] = store[j].id;
		before = k;
		Add((r >> 16) % 7 == 0);
		/* all of them, but for the oldest once a newer one has taken its place */
		for (j = n; j-- > 0 && k > 0; )
			if (store[j].direct && store[j].id == newest[before - k])
				k--;
		if (k != 0) {
			CHECK(!"a protected direct message was dropped");
			break;
		}
	}
	CHECK(InOrder() && n == MAX);
	if (known != VM_KEEP_UNKNOWN)
		CHECK(known == Count(1));

	/* a wrong count still names a record, and is counted again next time */
	Reset();
	Many(MAX, 0);
	known = VM_KEEP_DIRECT + 5;
	CHECK(KeepVictim(n, &known, IsDirect) == 0 && known == VM_KEEP_UNKNOWN);

	/* the full count is made once, not for each message */
	Reset();
	Many(MAX, 0);
	Add(0);
	looks = 0;
	Many(100, 0);
	CHECK(looks <= 200);

	if (failures) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	printf("msg_keep: all tests passed\n");
	return 0;
}
