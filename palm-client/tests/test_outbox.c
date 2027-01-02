/* Host-side tests for messages written offline (src/outbox.c, src/messages.c) against a pretend session. */
#include <PalmOS.h>
#include "palm/dm_fake.h"
#include "../src/session.h"
#include "../src/channels.h"
#include "../src/contacts.h"
#include "../src/outbox.h"
#include "../src/reactions.h"
#include "../src/names.h"
#include "../src/rxpath.h"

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

/* as session.c does it: not waiting any more before it's sent */
Err SessionSendWaitingReaction(const VmReact *r)
{
	char t[8];

	CHECK(gOn && r->mine == VM_REACT_WAITING);
	gTries++;
	if (gFail == 1)
		return vmErrPending;
	ReactionsSetState(r, VM_REACT_UNSENT);
	sprintf(t, "r%c ", r->glyph);
	strcat(gOut, t);
	gSends++;
	if (gFail) {
		gOn = 0;
		return vmErrNoReply;
	}
	ReactionsAddMine(&r->conv, r->hash, r->target, r->glyph, SessionNow(), VM_REACT_SENT);
	return errNone;
}

/* unused here */
UInt16  NamesTextToUtf8(const Char *in, UInt16 n, UInt8 *out, UInt16 size) { (void)in; (void)n; (void)out; (void)size; return 0; }
UInt16  NamesToUtf8(const Char *name, UInt8 *out, UInt16 size) { (void)name; (void)out; (void)size; return 0; }

/* The state of ours with this emoji in a conversation; 0: not there, 99: more than one. */
static int Mine(const VmConv *c, Char glyph)
{
	static VmReact all[VM_MAX_REACTIONS];
	UInt16 i, n = ReactionsFor(c, all, VM_MAX_REACTIONS);
	int s = 0;

	for (i = 0; i < n; i++)
		if (all[i].mine && all[i].glyph == glyph)
			s = s ? 99 : all[i].mine;
	return s;
}

static void Leave(VmConv *c, void *ctx) { (void)ctx; c->channel = VM_SLOT_GONE; }

/* Mentions of us, unread: what the title bar and Home show. */
static void Mentions(void)
{
	VmConv a = { VM_CONV_CHANNEL, 1, { 0 } }, b = { VM_CONV_CHANNEL, 2, { 0 } };
	VmMessage m;
	long locks;
	UInt16 i;

	memset(&m, 0, sizeof(m));
	m.isChannel = 1;
	m.text = (const UInt8 *)"Bob: hi";
	m.textLen = 7;
	while (MessagesCount())
		MessagesDelete(0);
	CHECK(!MessagesMention());
	m.channelIdx = 1;
	CHECK(MessagesAddIncoming(&m, NULL, 1, 0) == errNone && !MessagesMention());
	m.channelIdx = 2;
	CHECK(MessagesAddIncoming(&m, NULL, 2, 1) == errNone && MessagesMention());
	CHECK(MessagesAddIncoming(&m, NULL, 3, 0) == errNone && MessagesMention());
	/* asking again doesn't read the store: the title asks each time it's drawn */
	locks = gDmTotal;
	CHECK(MessagesMention() && gDmTotal == locks);
	MessagesMarkRead(&a);
	CHECK(MessagesMention());               /* it's in the other one */
	/* kept when the app closes */
	MessagesClose();
	MessagesOpen();
	CHECK(MessagesMention());
	MessagesMarkRead(&b);
	CHECK(!MessagesMention());
	/* deleted, or pushed out by newer ones, without being read */
	CHECK(MessagesAddIncoming(&m, NULL, 4, 1) == errNone && MessagesMention());
	CHECK(MessagesDeleteIn(&b) == 3 && !MessagesMention());
	MessagesAddIncoming(&m, NULL, 5, 1);
	for (i = 0; i < VM_MAX_MESSAGES; i++)
		MessagesAddIncoming(&m, NULL, 6, 0);
	CHECK(!MessagesMention());
	/* its channel was left: there's nothing to open */
	MessagesAddIncoming(&m, NULL, 7, 1);
	CHECK(MessagesMention());
	MessagesRefileChannels(Leave, NULL);
	CHECK(!MessagesMention());
}

static void Run(int secs);
static void Reactions(const VmConv *ann, const VmConv *chan)
{
	UInt8 h1[5] = { 1, 2, 3, 4, 5 }, h2[5] = { 9, 2, 3, 4, 5 };
	VmMessage m;
	UInt16 i;
	VmReact r;

	gOn = 0;
	gFail = 0;
	gOut[0] = 0;
	gSends = 0;
	CHECK(OutboxAddReaction(chan, h1, "Bob", 'A') == errNone && OutboxAddReaction(ann, h2, "", 'B') == errNone);
	CHECK(OutboxAddReaction(ann, h2, "", 'B') == errNone);       /* the same again is one */
	CHECK(OutboxAdd(ann, "text") == errNone);
	Run(10);
	CHECK(gSends == 0 && Mine(chan, 'A') == VM_REACT_WAITING && Mine(ann, 'B') == VM_REACT_WAITING);
	/* a restart, then connected: messages first, each once, apart */
	MessagesClose();
	ReactionsClose();
	MessagesOpen();
	gOn = 1;
	gConns++;
	Run(1);
	CHECK(gSends == 1);
	Run(20);
	CHECK(strcmp(gOut, "text rA rB ") == 0 && Mine(chan, 'A') == VM_REACT_SENT && Mine(ann, 'B') == VM_REACT_SENT);
	/* one that was sent isn't queued again */
	CHECK(OutboxAddReaction(ann, h2, "", 'B') == errNone && Mine(ann, 'B') == VM_REACT_SENT);

	/* couldn't be tried: once a connection; no answer: kept as not sent, and not repeated by itself */
	OutboxAddReaction(ann, h1, "", 'C');
	gFail = 1;
	gTries = 0;
	Run(20);
	CHECK(gTries == 1 && Mine(ann, 'C') == VM_REACT_WAITING);
	gFail = 2;
	gConns++;
	Run(20);
	gFail = 0;
	gOn = 1;
	gConns++;
	Run(20);
	CHECK(gSends == 4 && Mine(ann, 'C') == VM_REACT_UNSENT);
	/* reacting again replaces it */
	CHECK(OutboxAddReaction(ann, h1, "", 'C') == errNone && Mine(ann, 'C') == VM_REACT_WAITING);
	Run(10);
	CHECK(gSends == 5 && Mine(ann, 'C') == VM_REACT_SENT);

	/* taken back: only the waiting, only that message's */
	gOn = 0;
	OutboxAddReaction(ann, h1, "", 'D');
	OutboxAddReaction(ann, h2, "", 'E');
	CHECK(ReactionsTakeBack(ann, h1) && !ReactionsTakeBack(ann, h1) && !ReactionsTakeBack(chan, h2));
	CHECK(Mine(ann, 'D') == 0 && Mine(ann, 'C') == VM_REACT_SENT && Mine(ann, 'E') == VM_REACT_WAITING);

	/* 300 from others don't push out the one waiting */
	memset(&m, 0, sizeof(m));
	memset(m.senderPrefix, 7, 6);
	for (i = 0; i < 300; i++) {
		char t[32];

		sprintf(t, "\xF0\x9F\x91\x8D\n0000%c%c%c%c", "0123456789abcdef"[i >> 8], "0123456789abcdef"[i >> 4 & 15], "0123456789abcdef"[i & 15], '0');
		m.text = (const UInt8 *)t;
		m.textLen = (UInt16)strlen(t);
		CHECK(ReactionsTake(&m, 1));
	}
	CHECK(Mine(ann, 'E') == VM_REACT_WAITING && Mine(ann, 'C') == 0);
	/* nor do more of ours: when they're all waiting, the next is refused */
	for (i = 0; i < VM_MAX_REACTIONS + 5; i++) {
		h1[0] = (UInt8)i;
		h1[1] = (UInt8)(i >> 8);
		if (OutboxAddReaction(chan, h1, "Bob", 'F') != errNone)
			break;
	}
	CHECK(i == VM_MAX_REACTIONS - 1 && Mine(ann, 'E') == VM_REACT_WAITING);
	ReactionsClear(chan);
	gDmFull = 1;
	CHECK(OutboxAddReaction(chan, h1, "Bob", 'F') != errNone);
	gDmFull = 0;
	CHECK(ReactionsNextWaiting(&r) && r.glyph == 'E' && gDmLocks == 0);
	ReactionsClear(ann);
	CHECK(!ReactionsNextWaiting(&r));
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

	Reactions(&ann, &chan);
	Mentions();

	if (failures) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	printf("outbox: all tests passed\n");
	return 0;
}
