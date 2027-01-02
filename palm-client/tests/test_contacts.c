/* Host-side tests for storing the contact list (src/contacts.c), with databases in memory. Run with `make test`. */
#include "palm/dm_fake.h"
#include "../src/contacts.h"
#include "../src/session.h"

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } \
} while (0)

#define N 340

/* the radio: what it sends for the next download */
static VmContact gSend[N + 8];
static int gSendN, gStopAt = -1;
static UInt32 gSince, gSendMod;

Err SessionGetContacts(UInt32 since, SessionContactFn fn, void *ctx, UInt32 *count, UInt32 *lastMod)
{
	Err err = errNone;
	int i;

	gSince = since;
	*count = (UInt32)gSendN;
	*lastMod = gSendMod;
	for (i = 0; err == errNone && i < gSendN; i++)
		err = i == gStopAt ? vmErrCancelled : fn(&gSend[i], ctx);
	return err;
}

void NamesNote(const UInt8 *name, UInt16 len, Boolean heard) { (void)name; (void)len; (void)heard; }

/* Every key starts with the same byte, and the second repeats, so prefixes clash. */
static VmContact contact(int n, const char *name)
{
	VmContact c;

	memset(&c, 0, sizeof(c));
	c.pubKey[0] = 0x42;
	c.pubKey[1] = (UInt8)(n % 100);
	c.pubKey[30] = (UInt8)(n >> 8);
	c.pubKey[31] = (UInt8)n;
	c.type = VM_ADV_TYPE_CHAT;
	if (name)
		strcpy(c.name, name);
	else
		sprintf(c.name, "node %03d", n);
	return c;
}

static void send(int n, UInt32 mod)
{
	int i;

	for (i = 0; i < n; i++)
		gSend[i] = contact(i, NULL);
	gSendN = n;
	gSendMod = mod;
	gStopAt = -1;
}

/* Whether the list is sorted, and holds contact n once, with this name. */
static int holds(int n, const char *name)
{
	VmContact c, want = contact(n, name);
	char last[VM_NAME_SIZE] = "";
	int i, found = 0;

	for (i = 0; i < ContactsCount(); i++) {
		if (!ContactsGet((UInt16)i, &c) || strcasecmp(last, c.name) > 0)
			return 0;
		strcpy(last, c.name);
		if (memcmp(c.pubKey, want.pubKey, VM_PUB_KEY_SIZE) == 0)
			found += strcmp(c.name, want.name) == 0 ? 1 : 100;
	}
	return found == 1;
}

int main(void)
{
	long locks;

	/* the first download of a run is a full one */
	send(N, 1000);
	CHECK(ContactsUpdate() == errNone && gSince == 0);
	CHECK(ContactsCount() == N && holds(0, NULL) && holds(N - 1, NULL));

	/* nothing changed: nothing read */
	send(0, 1000);
	locks = gDmTotal;
	CHECK(ContactsUpdate() == errNone && gSince == 1000);
	CHECK(gDmTotal == locks);

	/*
	 * All of them changed. Looking each up by reading through the list froze the
	 * Visor for 16 s: each record is read a few times at most, however many there are.
	 */
	send(N, 2000);
	strcpy(gSend[7].name, "zebra");
	locks = gDmTotal;
	CHECK(ContactsUpdate() == errNone);
	CHECK(gDmTotal - locks <= 6L * N);
	CHECK(ContactsCount() == N && holds(7, "zebra") && holds(107, NULL) && holds(6, NULL));

	/* one that's new, twice in the same download, and its prefix is another's */
	gSend[0] = contact(N, "newcomer");
	gSend[1] = contact(3, "renamed");
	gSend[2] = contact(N, "newcomer 2");
	gSendN = 3;
	gSendMod = 3000;
	CHECK(ContactsUpdate() == errNone && gSince == 2000);
	CHECK(ContactsCount() == N + 1 && holds(N, "newcomer 2") && holds(3, "renamed") && holds(40, NULL));

	/* stopped by a tap: what came is kept, and the next update asks for the same again */
	gSend[0] = contact(4, "four");
	gSend[1] = contact(5, "five");
	gSendN = 2;
	gSendMod = 4000;
	gStopAt = 1;
	CHECK(ContactsUpdate() == vmErrCancelled && gSince == 3000);
	CHECK(ContactsCount() == N + 1 && holds(4, "four") && holds(5, NULL));
	gStopAt = -1;
	CHECK(ContactsUpdate() == errNone && gSince == 3000);
	CHECK(holds(5, "five"));

	/* one removed since the last update: the index isn't left over from then */
	ContactsNoteGone(contact(10, NULL).pubKey);
	CHECK(ContactsDropGone() && ContactsCount() == N);
	gSend[0] = contact(11, "eleven");
	gSendN = 1;
	CHECK(ContactsUpdate() == errNone && ContactsCount() == N && holds(11, "eleven"));

	/* no memory for the index: slower, but it works */
	gMemFull = 1;
	gSend[0] = contact(200, "two hundred");
	gSend[1] = contact(201, "two hundred and one");
	gSendN = 2;
	CHECK(ContactsUpdate() == errNone && ContactsCount() == N);
	CHECK(holds(200, "two hundred") && holds(201, "two hundred and one"));
	gMemFull = 0;

	CHECK(gDmLocks == 0);
	printf(failures ? "%d contact tests failed\n" : "contact tests passed\n", failures);
	return failures != 0;
}
