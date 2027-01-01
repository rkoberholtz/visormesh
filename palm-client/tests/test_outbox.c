/* Host-side tests for messages written offline (src/outbox.c, src/messages.c) against a pretend session. */
#include <PalmOS.h>
#include "palm/dm_fake.h"
#include "../src/session.h"
#include "../src/channels.h"
#include "../src/contacts.h"
#include "../src/outbox.h"

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } \
} while (0)

static Boolean gOn;
static UInt16  gConns, gSends, gTries;
static UInt32  gTicks = 5;
static Char    gOut[400];
static int     gFail;          /* 1: can't be tried; 2: sent without an answer */

UInt32  TimGetTicks(void) { return gTicks; }
UInt32  SessionNow(void) { return 1798000000UL + gTicks / 100; }
Boolean SessionIsConnected(void) { return gOn; }
UInt16  SessionConnects(void) { return gConns; }
Boolean ChannelsFindSlot(UInt8 slot, VmChannel *c) { memset(c, slot + 1, sizeof(*c)); return 1; }
Boolean ContactsFindByPrefixN(const UInt8 *p, UInt16 n, VmContact *c) { (void)p; (void)n; (void)c; return 0; }
/* as session.c does it: no longer waiting before it's sent */
Err SessionSendWaiting(UInt16 i)
{
	const VmMsgHeader *h = MessagesLock(i);

	CHECK(gOn && h->status == VM_ST_WAITING);
	gTries++;
	if (gFail != 1) {
		strcat(gOut, (const char *)(h + 1));
		strcat(gOut, " ");
		gSends++;
	}
	MessagesRelease(i);
	if (gFail == 1)
		return vmErrPending;
	MessagesRestamp(i, SessionNow());
	MessagesSetStatus(i, gFail ? VM_ST_FAILED : VM_ST_SENT, 0, 0);
	if (gFail)
		gOn = 0;
	return gFail ? vmErrNoReply : errNone;
}

/* seconds of the app's poll loop, 4 polls a second */
static void Run(int secs)
{
	int i;

	for (i = 0; i < secs * 4; i++, gTicks += 25) {
		OutboxTick();
		CHECK(gDmLocks == 0);
	}
}

static UInt8 Status(const char *text)
{
	UInt16 i;
	UInt8 s = 99;

	for (i = 0; i < MessagesCount(); i++) {
		const VmMsgHeader *h = MessagesLock(i);

		if (strcmp((const char *)(h + 1), text) == 0)
			s = h->status;
		MessagesRelease(i);
	}
	return s;
}

int main(void)
{
	VmConv ann, chan;
	VmMsgExtra ex;
	VmEcho e;
	UInt16 i, one, two;
	const VmMsgHeader *h;
	long total;

	memset(&ann, 7, sizeof(ann));
	ann.type = VM_CONV_DIRECT;
	memset(&chan, 0, sizeof(chan));
	chan.channel = 3;

	/* offline: nothing goes out */
	CHECK(OutboxAdd(&ann, "one") == errNone && OutboxAdd(&chan, "two") == errNone && OutboxAdd(&ann, "three") == errNone);
	Run(30);
	CHECK(gSends == 0 && Status("one") == VM_ST_WAITING);
	/* a restart, then connected: in order, once each, apart */
	MessagesClose();
	MessagesOpen();
	gOn = 1;
	gConns++;
	OutboxTick();
	CHECK(gSends == 1);
	Run(1);
	CHECK(gSends == 1);
	Run(20);
	CHECK(strcmp(gOut, "one two three ") == 0 && Status("two") == VM_ST_SENT);
	h = MessagesLock(0);
	one = (UInt16)(h->timestamp - h->received);
	MessagesRelease(0);
	h = MessagesLock(1);
	two = (UInt16)(h->timestamp - h->received);
	MessagesRelease(1);
	CHECK(one >= 30 && two >= one + 2);      /* the time sent, each its own */

	/* nothing waiting: nothing more goes, and the store isn't searched on every poll */
	Run(3);
	total = gDmTotal;
	Run(60);
	CHECK(gSends == 3 && gDmTotal == total);

	/* couldn't be tried: waits for the next connection, without trying again on this one */
	gOn = 0;
	CHECK(OutboxAdd(&chan, "four") == errNone && OutboxAdd(&ann, "five") == errNone);
	gOn = 1;
	gConns++;
	gFail = 1;
	gTries = 0;
	Run(20);
	CHECK(gTries == 1 && gSends == 3 && Status("four") == VM_ST_WAITING && Status("five") == VM_ST_WAITING);
	/* no answer: shown as failed and never sent again by itself; the rest wait for the next connection */
	gConns++;
	gFail = 2;
	Run(20);
	CHECK(gSends == 4 && Status("four") == VM_ST_FAILED && Status("five") == VM_ST_WAITING);
	gFail = 0;
	gOn = 1;
	gConns++;
	Run(20);
	CHECK(gSends == 5 && Status("four") == VM_ST_FAILED && Status("five") == VM_ST_SENT);

	/* deleted before the connection: doesn't go */
	gOn = 0;
	OutboxAdd(&ann, "six");
	CHECK(MessagesDelete((UInt16)(MessagesCount() - 1)));
	gOn = 1;
	gConns++;
	Run(10);
	CHECK(gSends == 5);
	/* no memory: says so */
	gDmFull = 1;
	CHECK(OutboxAdd(&ann, "seven") != errNone);
	gDmFull = 0;

	/* repeaters heard passing on a channel message go with it; a direct message has no room for them */
	memset(&e, 0, sizeof(e));
	e.count = 7;
	e.hashSize = 3;
	e.pathBytes = 15;
	memset(e.path, 0xAB, 15);
	for (i = 0; i < 2; i++)
		MessagesSetEcho(i, &e);
	CHECK(!MessagesExtra(0, &ex) && MessagesExtra(1, &ex) && ex.hasPath && !ex.hasHash && ex.hops == 7 && ex.path[14] == 0xAB);
	h = MessagesLock(1);
	CHECK(h->pathLen == 7 && strcmp((const char *)(h + 1), "two") == 0);
	MessagesRelease(1);
	/* one that seemed to fail did go out */
	for (i = 0; i < MessagesCount(); i++) {
		h = MessagesLock(i);
		one = h->status == VM_ST_FAILED;
		MessagesRelease(i);
		if (one)
			MessagesSetEcho(i, &e);
	}
	CHECK(Status("four") == VM_ST_SENT);

	if (failures) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	printf("outbox: all tests passed\n");
	return 0;
}
