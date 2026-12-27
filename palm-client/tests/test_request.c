/*
 * Host tests for the request retry rules (src/request.c), with a scripted
 * link: what each send and each wait returns, and how many frames went out.
 * The point: a frame that went out is only sent again when tries allows it,
 * so messages, adverts and syncs (tries 1) are never sent twice.
 * Run with `make test`.
 */
#include <stdio.h>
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
 * a stretch of the stream is dropped as the slot's UART or ring would.
 */
#define LIST_N 6
static UInt8 stream[LIST_N * 151 + 8];
static int streamLen, streamPos, gapAt, gapLen, taken, blank;
static UInt32 lostCount;
static VmFrameDecoder dec;

static void BuildList(void)
{
	int i, k;

	streamLen = 0;
	for (i = 0; i < LIST_N; i++) {
		UInt8 *p = stream + streamLen;

		memset(p, 0, 151);
		p[0] = VM_FRAME_FROM_RADIO; p[1] = 148; p[3] = VM_RESP_CONTACT;
		for (k = 0; k < 32; k++)
			p[4 + k] = (UInt8)(i * 37 + k * 11 + 1);
		p[36] = VM_ADV_TYPE_CHAT; p[38] = 0xFF;
		sprintf((char *)p + 103, "Contact %d", i);
		streamLen += 151;
	}
	memcpy(stream + streamLen, "\x3e\x05\x00\x04\x01\x02\x03\x04", 8);
	streamLen += 8;
}

static Err NextFrame(void *ctx, VmContact *c, Boolean *end)
{
	UInt32 when;

	(void)ctx;
	for (;;) {
		if (streamPos == gapAt && gapLen) {
			streamPos += gapLen;
			lostCount++;
			gapAt = -1;
		}
		if (streamPos >= streamLen)
			return vmErrNoReply;
		if (!VmDecoderFeed(&dec, stream[streamPos++]) || !dec.len)
			continue;
		if (dec.payload[0] == VM_RESP_CONTACT)
			return VmParseContact(dec.payload, dec.len, c) ? errNone : vmErrBadReply;
		if (dec.payload[0] == VM_RESP_END_OF_CONTACTS) {
			*end = 1;
			return VmParseEndOfContacts(dec.payload, dec.len, &when) ? errNone : vmErrBadReply;
		}
		if (dec.payload[0] == VM_RESP_ERR)
			return vmErrRadio;
	}
}

static UInt32 Lost(void *ctx)
{
	(void)ctx;
	return lostCount;
}

static Err Take(const VmContact *c, void *ctx)
{
	char want[16];

	(void)ctx;
	sprintf(want, "Contact %d", taken++);
	if (strcmp(c->name, want) != 0)
		blank++;
	return errNone;
}

static Err List(int at, int len, UInt32 expect, int counted)
{
	VmContactLink l;

	l.next = NextFrame;
	l.lost = Lost;
	l.ctx = 0;
	streamPos = taken = blank = 0;
	gapAt = at;
	gapLen = len;
	VmDecoderReset(&dec);
	lostCount = counted ? 0 : 1000;
	return VmContactsRun(&l, lostCount, expect, Take, 0);
}

static void test_contacts(void)
{
	int at, len;

	BuildList();
	CHECK(List(-1, 0, LIST_N, 1) == errNone && taken == LIST_N && !blank);
	CHECK(List(-1, 0, 0, 1) == errNone && taken == LIST_N);          /* since a time: count unknown */
	CHECK(List(-1, 0, LIST_N + 1, 1) == vmErrDamaged);              /* one never came, with nothing counted lost */

	/* any gap, anywhere: reported, and nothing wrong passed on */
	for (at = 0; at < streamLen; at++)
		for (len = 1; len <= 40 && at + len <= streamLen; len += 3) {
			CHECK(List(at, len, LIST_N, 1) == vmErrDamaged);
			CHECK(!blank);
		}
	/* a silent radio, with nothing lost, is still no reply */
	streamLen = 151 * 2;
	CHECK(List(-1, 0, LIST_N, 1) == vmErrNoReply && taken == 2);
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

	if (failures) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	printf("request: all tests passed\n");
	return 0;
}
