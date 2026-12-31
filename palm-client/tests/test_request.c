/*
 * Host tests for the request retry rules (src/request.c), with a scripted
 * link: what each send and each wait returns, and how many frames went out.
 * The point: a frame that went out is only sent again when tries allows it,
 * so messages, adverts and syncs (tries 1) are never sent twice.
 * Run with `make test`.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/request.h"

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } \
} while (0)


typedef struct {
	Err sends[8], waits[8];
	int nSends, nWaits;     /* script positions */
	int delivered;          /* sends that went out whole */
	int attempts;           /* every call to send */
	int cancelAt;           /* cancelled from this attempt on; 0 = never */
} Script;

static Boolean Cancelled(void *ctx)
{
	Script *s = (Script *)ctx;

	return s->cancelAt && s->attempts + 1 >= s->cancelAt;
}

static void Drain(void *ctx)
{
	(void)ctx;
}

static Err Send(void *ctx)
{
	Script *s = (Script *)ctx;
	Err e = s->sends[s->nSends++];

	s->attempts++;
	if (e == errNone)
		s->delivered++;
	return e;
}

static Err Wait(void *ctx)
{
	Script *s = (Script *)ctx;

	return s->waits[s->nWaits++];
}

static Err Run(Script *s, UInt16 tries, Boolean *gone)
{
	VmRequestLink l;

	l.cancelled = Cancelled;
	l.drain = Drain;
	l.send = Send;
	l.wait = Wait;
	l.ctx = s;
	return VmRequestRun(&l, tries, gone);
}

/*
 * The contact list, from bytes: the decoder and the parser are the app's, and
 * stretches of each download are dropped as the slot's UART or ring would.
 */
#define LIST_N 195
#define FRAME  151
static UInt8 stream[LIST_N * FRAME + 8];
static int streamLen, streamPos, starts, wrong, nKept, countExtra;
static Boolean kept[LIST_N];
static UInt16 uartLost, ringLost;
static VmFrameDecoder dec;
/* the gaps of the current download, in order; and what makes them */
static struct { int at, len; Boolean ring; } gaps[8];
static int nGaps, nextGap;
static void (*plan)(int download);

static void BuildList(void)
{
	int i, k;

	streamLen = 0;
	for (i = 0; i < LIST_N; i++) {
		UInt8 *p = stream + streamLen;

		memset(p, 0, FRAME);
		p[0] = VM_FRAME_FROM_RADIO; p[1] = FRAME - 3; p[3] = VM_RESP_CONTACT;
		for (k = 0; k < 32; k++)
			p[4 + k] = (UInt8)(rand() >> 4);
		p[4] = (UInt8)i;                /* which one, to check its name against */
		p[36] = VM_ADV_TYPE_CHAT; p[38] = 0xFF;
		sprintf((char *)p + 103, "Contact %d", i);
		p[135] = p[147] = (UInt8)rand();
		streamLen += FRAME;
	}
	memcpy(stream + streamLen, "\x3e\x05\x00\x04\x01\x02\x03\x04", 8);
	streamLen += 8;
}

static Err ListStart(void *ctx, UInt32 *total)
{
	(void)ctx;
	*total = (UInt32)(LIST_N + countExtra);
	streamPos = nGaps = nextGap = 0;
	VmDecoderReset(&dec);
	dec.skipped = 0;
	if (plan)
		plan(starts);
	starts++;
	return errNone;
}

static Err ListNext(void *ctx, VmContact *c, Boolean *end, Boolean *gap)
{
	UInt32 when;
	Boolean whole;

	(void)ctx;
	for (;;) {
		if (nextGap < nGaps && streamPos >= gaps[nextGap].at) {
			streamPos += gaps[nextGap].len;
			if (gaps[nextGap].ring)
				ringLost += (UInt16)gaps[nextGap].len;
			else
				uartLost++;
			nextGap++;
			continue;
		}
		if (streamPos >= streamLen) {
			*gap = dec.skipped;
			return vmErrNoReply;
		}
		/* in one go where it can, as session.c does, up to the next gap */
		streamPos += VmDecoderTake(&dec, stream + streamPos,
		                           (UInt16)((nextGap < nGaps ? gaps[nextGap].at : streamLen) - streamPos));
		if (streamPos >= streamLen || (nextGap < nGaps && streamPos >= gaps[nextGap].at))
			continue;
		whole = VmDecoderFeed(&dec, stream[streamPos++]);
		if (!whole || !dec.len)
			continue;
		if (dec.payload[0] != VM_RESP_CONTACT && dec.payload[0] != VM_RESP_END_OF_CONTACTS &&
		    dec.payload[0] != VM_RESP_ERR)
			continue;
		*gap = dec.skipped;
		dec.skipped = 0;
		if (dec.payload[0] == VM_RESP_ERR)
			return vmErrRadio;
		if (dec.payload[0] == VM_RESP_CONTACT)
			return VmParseContact(dec.payload, dec.len, c) ? errNone : vmErrBadReply;
		*end = 1;
		return VmParseEndOfContacts(dec.payload, dec.len, &when) ? errNone : vmErrBadReply;
	}
}

static void ListLost(void *ctx, UInt16 *uart, UInt16 *ring)
{
	(void)ctx;
	*uart = uartLost;
	*ring = ringLost;
}

static Err ListKeep(void *ctx, const VmContact *c, Boolean *isNew)
{
	char want[16];
	int i = c->pubKey[0];

	(void)ctx;
	sprintf(want, "Contact %d", i);
	if (i >= LIST_N || strcmp(c->name, want) != 0 || memcmp(c->pubKey, stream + i * FRAME + 4, 32) != 0) {
		wrong++;
		return errNone;
	}
	*isNew = !kept[i];
	if (!kept[i])
		nKept++;
	kept[i] = 1;
	return errNone;
}

static Err List(void (*p)(int download))
{
	VmContactLink l;

	l.start = ListStart;
	l.next = ListNext;
	l.lost = ListLost;
	l.keep = ListKeep;
	l.ctx = 0;
	plan = p;
	starts = wrong = nKept = 0;
	memset(kept, 0, sizeof(kept));
	return VmContactsRun(&l, 1);
}

static int oneAt, oneLen;

static void Gap(int at, int len, Boolean ring)
{
	if (nGaps && at < gaps[nGaps - 1].at + gaps[nGaps - 1].len)
		return;
	gaps[nGaps].at = at;
	gaps[nGaps].len = len;
	gaps[nGaps++].ring = ring;
}

static void OneOnce(int download)   { if (download == 0) Gap(oneAt, oneLen, 0); }
static void OneRing(int download)   { if (download == 0) Gap(oneAt, oneLen, 1); }
static void AlwaysRing(int download) { (void)download; Gap(FRAME * 3 + 50, FRAME, 1); }

/* the Neo's rate and twice it: a few short UART overruns in every download */
static int perDownload;
static void SomeUart(int download)
{
	int i, at = 0;

	(void)download;
	for (i = 0; i < perDownload; i++) {
		at += 1 + rand() % (2 * streamLen / (perDownload + 1));
		if (at + 20 < streamLen)
			Gap(at, 1 + rand() % 12, 0);
	}
}

static void test_contacts(void)
{
	int i, ok = 0, all = 0;
	Err e;

	srand(1);
	BuildList();
	CHECK(List(0) == errNone && nKept == LIST_N && !wrong && starts == 1);
	/* the radio counts one it never sends: a clean list is still good */
	countExtra = 1;
	CHECK(List(0) == errNone && nKept == LIST_N && starts == 1);
	/* and with overruns, it ends when nothing new comes */
	perDownload = 2;
	for (i = 0; i < 200; i++) {
		e = List(SomeUart);
		CHECK(!wrong);
		ok += e == errNone;
		all += nKept == LIST_N;
	}
	CHECK(ok == 200 && all >= 198);
	countExtra = 0;

	/* one gap, at every place in the last frames and the first: the second download makes up for it */
	for (oneLen = 1; oneLen <= 40; oneLen += 13)
		for (oneAt = 0; oneAt + oneLen <= streamLen; oneAt = oneAt == FRAME * 3 ? streamLen - FRAME * 3 : oneAt + 1) {
			CHECK(List(OneOnce) == errNone && nKept == LIST_N && !wrong && starts <= 2);
			CHECK(List(OneRing) == errNone && nKept == LIST_N && !wrong && starts <= 2);
		}

	for (perDownload = 2; perDownload <= 4; perDownload += 2)
		for (i = 0; i < 200; i++) {
			CHECK(List(SomeUart) == errNone);
			CHECK(nKept == LIST_N && !wrong);
		}

	/* a whole frame's worth dropped by the ring joins two contacts without a trace: never kept, never "done" */
	CHECK(List(AlwaysRing) == vmErrDamaged && !wrong && nKept <= 3 && starts == VM_LIST_TRIES);

	/* a silent radio, with nothing lost, is still no reply */
	streamLen = FRAME * 2;
	CHECK(List(0) == vmErrNoReply);
}

int main(void)
{
	test_contacts();
	Boolean gone;
	Err e;

	/* answered first time */
	{ Script s = { { errNone }, { errNone }, 0, 0, 0, 0, 0 };
	  e = Run(&s, 1, &gone);
	  CHECK(e == errNone && !gone && s.delivered == 1); }

	/* tries 1, sent but no answer: never sent again, and the link is reported gone */
	{ Script s = { { errNone, errNone }, { vmErrNoReply, errNone }, 0, 0, 0, 0, 0 };
	  e = Run(&s, 1, &gone);
	  CHECK(e == vmErrNoReply && gone && s.delivered == 1); }

	/* tries 2, safe to repeat: the second try answers */
	{ Script s = { { errNone, errNone }, { vmErrNoReply, errNone }, 0, 0, 0, 0, 0 };
	  e = Run(&s, 2, &gone);
	  CHECK(e == errNone && !gone && s.delivered == 2); }

	/* tries 2, no answer either time */
	{ Script s = { { errNone, errNone }, { vmErrNoReply, vmErrNoReply }, 0, 0, 0, 0, 0 };
	  e = Run(&s, 2, &gone);
	  CHECK(e == vmErrNoReply && gone && s.delivered == 2); }

	/* tries 1, the frame didn't go twice (USB re-attaching), then did: delivered once */
	{ Script s = { { serErrTimeOut, serErrTimeOut, errNone }, { errNone }, 0, 0, 0, 0, 0 };
	  e = Run(&s, 1, &gone);
	  CHECK(e == errNone && !gone && s.attempts == 3 && s.delivered == 1); }

	/* frames that don't go stop after VM_UNSENT_TRIES, nothing delivered */
	{ Script s = { { serErrTimeOut, serErrTimeOut, serErrTimeOut, serErrTimeOut, errNone }, { errNone }, 0, 0, 0, 0, 0 };
	  e = Run(&s, 1, &gone);
	  CHECK(e == vmErrNoReply && gone && s.attempts == VM_UNSENT_TRIES && s.delivered == 0); }

	/* unsent sends don't use up tries: one didn't go, one went unanswered, tries 1 stops there */
	{ Script s = { { serErrTimeOut, errNone, errNone }, { vmErrNoReply, errNone }, 0, 0, 0, 0, 0 };
	  e = Run(&s, 1, &gone);
	  CHECK(e == vmErrNoReply && s.attempts == 2 && s.delivered == 1); }

	/* cut off part way: never resent, even with tries 2 */
	{ Script s = { { vmErrPartSent, errNone }, { errNone }, 0, 0, 0, 0, 0 };
	  e = Run(&s, 2, &gone);
	  CHECK(e == vmErrNoReply && gone && s.attempts == 1); }

	/* the radio said no: that's an answer, not a lost link, and not retried */
	{ Script s = { { errNone, errNone }, { vmErrRadio, errNone }, 0, 0, 0, 0, 0 };
	  e = Run(&s, 2, &gone);
	  CHECK(e == vmErrRadio && !gone && s.delivered == 1); }

	/* the user taps first: nothing sent */
	{ Script s = { { errNone }, { errNone }, 0, 0, 0, 0, 1 };
	  e = Run(&s, 2, &gone);
	  CHECK(e == vmErrCancelled && !gone && s.attempts == 0); }

	/* after sleep: Slot asks for messages, USB reconnects */
	CHECK(VmWakeAction(600, 1, 1, 1, 0) == VM_WAKE_SYNC);
	CHECK(VmWakeAction(600, 1, 0, 1, 0) == VM_WAKE_RECONNECT);
	/* the link was already lost, or a connect was under way: start over, on either */
	CHECK(VmWakeAction(600, 1, 1, 0, 1) == VM_WAKE_RECONNECT);
	CHECK(VmWakeAction(600, 1, 0, 0, 1) == VM_WAKE_RECONNECT);
	/* never connected: left alone */
	CHECK(VmWakeAction(600, 1, 1, 0, 0) == VM_WAKE_NOTHING);
	CHECK(VmWakeAction(600, 1, 0, 0, 0) == VM_WAKE_NOTHING);
	/* awake all along, or the clock set back: nothing, so it isn't asked on every event */
	CHECK(VmWakeAction(600, 600, 1, 1, 0) == VM_WAKE_NOTHING);
	CHECK(VmWakeAction(5, 0, 1, 1, 0) == VM_WAKE_NOTHING);
	CHECK(VmWakeAction(6, 0, 1, 1, 0) == VM_WAKE_SYNC);
	CHECK(VmWakeAction(-3600, 1, 1, 1, 0) == VM_WAKE_NOTHING);

	if (failures) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	printf("request: all tests passed\n");
	return 0;
}
