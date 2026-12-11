/*
 * Host-side tests for the sq1 decoder (src/sq1.c). Run with `make test`.
 *
 * meshseq's own test vectors (tests/sq1_vectors.h, from its
 * test-vectors.json) must decode to their header values, length, loop,
 * pickup, swing, message, and the played voice's notes and swung starts,
 * and its reject cases must be refused. Then the chat-message token rules,
 * the datagram envelope, and garbled payloads, which must never read
 * outside their buffers (the test target builds with AddressSanitizer when
 * the compiler has it).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/sq1.h"
#include "../src/ui/text.h"

typedef struct {
	const char *name, *text, *hex;
	int error, bpm, grid, bar, length, loop, pickup, swing, swing16;
	const char *message;
	int voice, nNotes;
	const long *notes;     /* start, length, pitch */
	int nSwung;
	const long *swung;     /* 1/300 steps */
} Sq1Vector;

#include "sq1_vectors.h"

static int failures, checks;

#define CHECK(cond) do { \
	checks++; \
	if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } \
} while (0)
#define CHECKV(cond, v) do { \
	checks++; \
	if (!(cond)) { printf("FAIL %s:%d [%s]: %s\n", __FILE__, __LINE__, (v)->name, #cond); failures++; } \
} while (0)

static Sq1Voice gWork;
static Sq1Notes gNotes;

static int FromHex(const char *hex, UInt8 *out)
{
	int n = 0;
	unsigned b;

	while (hex[0] && hex[1] && sscanf(hex, "%2x", &b) == 1) {
		out[n++] = (UInt8)b;
		hex += 2;
	}
	return n;
}

static void TestVectors(void)
{
	UInt8 bytes[1024], fromText[SQ1_MAX_BYTES];
	Sq1Song song;
	size_t k;
	int n, i;

	for (k = 0; k < sizeof(kVectors) / sizeof(kVectors[0]); k++) {
		const Sq1Vector *v = &kVectors[k];
		UInt32 start, len;
		UInt8 pitch;

		if (v->text) {
			/* as a message arrives: UTF-8 in the Visor's character set */
			char palm[400];
			UInt16 pl = TxtUtf8ToPalm((const UInt8 *)v->text, (UInt16)strlen(v->text), palm, sizeof(palm));
			UInt16 t = Sq1TextBytes(palm, pl, fromText, sizeof(fromText));

			if (!v->hex) {
				CHECKV(t == 0, v);           /* a text that must be refused */
				continue;
			}
			n = FromHex(v->hex, bytes);
			CHECKV(t == n && memcmp(fromText, bytes, (size_t)n) == 0, v);
		}
		n = FromHex(v->hex, bytes);
		if (v->error) {
			CHECKV(!Sq1Parse(bytes, (UInt16)n, &song, &gWork), v);
			continue;
		}
		if (!Sq1Parse(bytes, (UInt16)n, &song, &gWork)) {
			CHECKV(!"parses", v);
			continue;
		}
		CHECKV(song.bpm == v->bpm && song.grid == v->grid && song.barSteps == v->bar, v);
		CHECKV(song.length == (UInt32)v->length, v);
		CHECKV(song.loop == v->loop, v);
		CHECKV(song.pickup == v->pickup, v);
		CHECKV(song.swing == v->swing && song.swing16 == v->swing16, v);
		CHECKV(strcmp(song.message, v->message ? v->message : "") == 0, v);
		CHECKV(song.voice == v->voice, v);
		if (!song.voice)
			continue;
		Sq1NotesStart(&song, &gNotes);
		for (i = 0; Sq1NextNote(&gNotes, &start, &len, &pitch); i++) {
			if (i >= v->nNotes)
				break;
			CHECKV((long)start == v->notes[i * 3] && (long)len == v->notes[i * 3 + 1] &&
			       pitch == v->notes[i * 3 + 2], v);
			if (v->nSwung)
				CHECKV((long)Sq1SwungTime(&song, start) == v->swung[i], v);
			else
				CHECKV(Sq1SwungTime(&song, start) == start * 300, v);
		}
		CHECKV(i == v->nNotes, v);
	}
}

/* The 7/8 case, which several tests below wrap. */
static const char *kSevenEight = "sq1:MoRuVqxj00tc8jXj[CIAnBB8A";

static int Finds(const char *msg, const char *want)
{
	UInt8 out[SQ1_MAX_BYTES];
	Sq1Song song;
	UInt16 at, len;

	if (!Sq1Find(msg, (UInt16)strlen(msg), out, sizeof(out), &song, &gWork, &at, &len))
		return want == NULL;
	return want && len == strlen(want) && memcmp(msg + at, want, len) == 0;
}

static void TestFind(void)
{
	char msg[200];

	CHECK(Finds(kSevenEight, kSevenEight));
	snprintf(msg, sizeof(msg), "listen to this %s", kSevenEight);
	CHECK(Finds(msg, kSevenEight));
	snprintf(msg, sizeof(msg), "%s is my ringtone", kSevenEight);
	CHECK(Finds(msg, kSevenEight));
	/* a sentence's full stop comes off when the token doesn't decode with it */
	snprintf(msg, sizeof(msg), "here: %s.", kSevenEight);
	CHECK(Finds(msg, kSevenEight));
	snprintf(msg, sizeof(msg), "(%s)", kSevenEight);
	CHECK(Finds(msg, NULL));                 /* not after whitespace */
	snprintf(msg, sizeof(msg), "x%s", kSevenEight);
	CHECK(Finds(msg, NULL));
	snprintf(msg, sizeof(msg), "a\xA0%s", kSevenEight);   /* a no-break space ends a word too */
	CHECK(Finds(msg, kSevenEight));
	snprintf(msg, sizeof(msg), "%sZ", kSevenEight);       /* a character too many */
	CHECK(Finds(msg, NULL));
	snprintf(msg, sizeof(msg), "%.*s", (int)strlen(kSevenEight) - 1, kSevenEight);  /* one too few */
	CHECK(Finds(msg, NULL));
	snprintf(msg, sizeof(msg), "sq1:nonsense then %s", kSevenEight);  /* the first that decodes */
	CHECK(Finds(msg, kSevenEight));
	CHECK(Finds("sq1:", NULL));
	CHECK(Finds("no songs here", NULL));
	CHECK(Finds("", NULL));
}

static void TestTextCleaning(void)
{
	/* the type 2 case has a '"'; a phone's curly quote (Windows-1252 0x93) must read the same */
	const char *plain = "sq1:*t#BM5|9v*us_MfTfZa\"sBTq(a{A,A";
	char curly[64], spaced[64];
	UInt8 a[SQ1_MAX_BYTES], b[SQ1_MAX_BYTES];
	UInt16 na, nb;
	size_t i, o = 0;

	strcpy(curly, plain);
	curly[strchr(plain, '"') - plain] = (char)0x93;
	na = Sq1TextBytes(plain, (UInt16)strlen(plain), a, sizeof(a));
	nb = Sq1TextBytes(curly, (UInt16)strlen(curly), b, sizeof(b));
	CHECK(na == 24 && nb == na && memcmp(a, b, na) == 0);
	/* line breaks and spaces inside pasted text are dropped */
	for (i = 0; plain[i]; i++) {
		spaced[o++] = plain[i];
		if (i % 7 == 6)
			spaced[o++] = (i % 2) ? '\n' : ' ';
	}
	nb = Sq1TextBytes(spaced, (UInt16)o, b, sizeof(b));
	CHECK(nb == na && memcmp(a, b, na) == 0);
	CHECK(Sq1TextBytes("SQ1:MoRuVqxj00tc8jXj[CIAnBB8A", 29, b, sizeof(b)) == 0);   /* the prefix is lower case */
	CHECK(Sq1TextBytes("sq1:MoRu\x01Vqxj00tc8jXj[CIAnBB8A", 30, b, sizeof(b)) == 0);  /* not in the alphabet */
}

static void TestDatagram(void)
{
	/* the spec's example: the 7/8 case sent by "bob" at Unix time 1,765,200,000 */
	UInt8 payload[SQ1_MAX_BYTES], data[300];
	char text[240], want[100];
	UInt16 n = Sq1TextBytes(kSevenEight, (UInt16)strlen(kSevenEight), payload, sizeof(payload)), len, t;
	static const UInt8 head[] = { 0x03, 'b', 'o', 'b', 0x44, 0x80, 0xd0, 0x36, 0x69 };
	int i;

	CHECK(n == 20);
	memcpy(data, head, sizeof(head));
	memcpy(data + sizeof(head), payload, n);
	len = (UInt16)(sizeof(head) + n);
	t = Sq1TextFromData(data, len, text, sizeof(text));
	snprintf(want, sizeof(want), "bob: %s", kSevenEight);
	CHECK(t == strlen(want) && memcmp(text, want, t) == 0);
	/* no name: no "Name: " */
	data[0] = 0;
	memmove(data + 1, data + 4, len - 4);
	t = Sq1TextFromData(data, (UInt16)(len - 3), text, sizeof(text));
	CHECK(t == strlen(kSevenEight) && memcmp(text, kSevenEight, t) == 0);
	/* another app's format (an MCOimg 0x14), and a revision that doesn't match the body's */
	data[1] = 0x14;
	CHECK(Sq1TextFromData(data, (UInt16)(len - 3), text, sizeof(text)) == 0);
	data[1] = 0x45;
	CHECK(Sq1TextFromData(data, (UInt16)(len - 3), text, sizeof(text)) == 0);
	data[1] = 0x44;
	/* cut off: no payload after the time */
	CHECK(Sq1TextFromData(data, 6, text, sizeof(text)) == 0);
	CHECK(Sq1TextFromData(data, 0, text, sizeof(text)) == 0);
	/* a name length's second byte of 0 is damage; over 64 bytes too */
	data[0] = 0x83;
	data[1] = 0x00;
	CHECK(Sq1TextFromData(data, len, text, sizeof(text)) == 0);
	data[0] = 65;
	memset(data + 1, 'a', 65);
	data[66] = 0x44;
	memset(data + 67, 0, 4);
	memcpy(data + 71, payload, n);
	CHECK(Sq1TextFromData(data, (UInt16)(71 + n), text, sizeof(text)) == 0);
	/* a 40-byte name shows as its first 32, and a UTF-8 character isn't cut in half */
	data[0] = 40;
	memset(data + 1, 'a', 40);
	data[32] = 0xC3;                         /* "é" across name bytes 31 and 32 */
	data[33] = 0xA9;
	data[41] = 0x44;
	memset(data + 42, 0, 4);
	memcpy(data + 46, payload, n);
	t = Sq1TextFromData(data, (UInt16)(46 + n), text, sizeof(text));
	CHECK(t > 33 && text[31] == ':' && text[32] == ' ');
	for (i = 0; i < 31; i++)
		CHECK(text[i] == 'a');
	/* the longest: a 32-byte name and a 163-byte datagram fit the 240 bytes DataMessage has */
	data[0] = 32;
	memset(data + 1, 'a', 32);
	data[33] = 0x44;
	memset(data + 34, 0, 4);
	data[38] = 0x44;
	memset(data + 39, 0xFF, 163 - 39);
	CHECK(Sq1TextFromData(data, 163, text, sizeof(text)) > 0);
}

/* Random, cut, flipped and padded payloads: clean refusals or valid songs whose notes stay inside their length. */
static void TestGarbled(void)
{
	UInt8 bytes[1024], buf[SQ1_MAX_BYTES + 8];
	Sq1Song song;
	int n, i, round, accepted = 0;
	UInt32 start, len;
	UInt8 pitch;
	UInt8 *heap;

	srand(1);
	for (round = 0; round < 30000; round++) {
		const Sq1Vector *v = &kVectors[rand() % (sizeof(kVectors) / sizeof(kVectors[0]))];

		if (!v->hex)
			continue;
		n = FromHex(v->hex, bytes);
		if (n > SQ1_MAX_BYTES)
			n = SQ1_MAX_BYTES;
		memcpy(buf, bytes, (size_t)n);
		switch (round % 4) {
		case 0:
			n = rand() % (n + 1);
			break;
		case 1:
			for (i = rand() % 4 + 1; i > 0; i--)
				buf[rand() % n] ^= (UInt8)(1 << (rand() % 8));
			break;
		case 2:
			n = rand() % 60;
			for (i = 0; i < n; i++)
				buf[i] = (UInt8)rand();
			if (n)
				buf[0] = (UInt8)(0x40 | (buf[0] & 0x0F));
			break;
		default:
			for (i = rand() % 8 + 1; i > 0 && n < SQ1_MAX_BYTES; i--)
				buf[n++] = (UInt8)rand();
			break;
		}
		/* exactly n bytes on the heap, so AddressSanitizer sees a read past them */
		heap = malloc(n ? (size_t)n : 1);
		memcpy(heap, buf, (size_t)n);
		if (Sq1Parse(heap, (UInt16)n, &song, &gWork)) {
			accepted++;
			CHECK(song.length > 0);
			if (song.voice) {
				Sq1NotesStart(&song, &gNotes);
				while (Sq1NextNote(&gNotes, &start, &len, &pitch))
					if (start + len > song.length || pitch > 127)
						break;
				CHECK(!Sq1NextNote(&gNotes, &start, &len, &pitch));
			}
		}
		free(heap);
	}
	CHECK(accepted > 0);
}

int main(void)
{
	TestVectors();
	TestFind();
	TestTextCleaning();
	TestDatagram();
	TestGarbled();
	if (failures) {
		printf("test_sq1: %d of %d checks failed\n", failures, checks);
		return 1;
	}
	printf("test_sq1: %d checks passed\n", checks);
	return 0;
}
