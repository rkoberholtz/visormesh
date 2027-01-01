/* Host-side tests for recognising our channel messages as repeaters pass them on (src/echo.c). */
#include <stdio.h>
#include <string.h>
#include "../src/echo.h"

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } \
} while (0)

#define WHEN 1798000123UL

/* A flooded channel text in the radio's log: its relays (3 bytes each, the same byte) and its ciphertext. */
static VmRxLog Packet(const char *relays, const UInt8 *cipher)
{
	UInt8 p[200];
	UInt16 n = 0, i, k;
	VmRxLog rx;

	p[n++] = VM_PUSH_LOG_RX;
	p[n++] = 20;
	p[n++] = 0xB0;
	p[n++] = VM_PAYLOAD_GRP_TXT << 2 | 1;
	p[n++] = (UInt8)(0x80 | strlen(relays));
	for (i = 0; relays[i]; i++)
		for (k = 0; k < 3; k++)
			p[n++] = (UInt8)relays[i];
	p[n++] = 0x5A;                  /* channel hash, MAC */
	p[n++] = 1;
	p[n++] = 2;
	memcpy(p + n, cipher, 16);
	n += 16;
	memset(&rx, 0, sizeof(rx));
	CHECK(VmParseRxLog(p, n, &rx));
	return rx;
}

int main(void)
{
	/* FIPS 197, appendix C.1 */
	static const UInt8 fips[16] = { 0x69, 0xc4, 0xe0, 0xd8, 0x6a, 0x7b, 0x04, 0x30, 0xd8, 0xcd, 0xb7, 0x80, 0x70, 0xb4, 0xc5, 0x5a };
	/* openssl's AES-128-ECB of what the firmware encrypts: time, 0, "Juniper Falls: Bring envelopes", and "Al: hi" with its zeros */
	static const UInt8 falls[16] = { 0xca, 0x17, 0xfd, 0x8c, 0xe0, 0x97, 0x07, 0x55, 0xc8, 0x4b, 0xaf, 0x6b, 0x8d, 0x23, 0x4c, 0xca };
	static const UInt8 al[16] = { 0x47, 0xe9, 0x20, 0x72, 0xd2, 0xea, 0x5a, 0x51, 0xd9, 0xf9, 0xf2, 0xc2, 0x06, 0x47, 0x46, 0x80 };
	UInt8 key[16], in[16], out[16];
	VmRxLog rx;
	VmEcho e;
	UInt16 i;

	for (i = 0; i < 16; i++) {
		key[i] = (UInt8)i;
		in[i] = (UInt8)(i * 0x11);
	}
	VmAesBlock(key, in, out);
	CHECK(memcmp(out, fips, 16) == 0);

	for (i = 0; i < 16; i++)
		key[i] = (UInt8)(0x10 + i);
	rx = Packet("A", falls);
	CHECK(EchoHeard(&rx, &e) == 0);         /* nothing sent yet */
	EchoExpect(50, key, WHEN, (const UInt8 *)"Juniper Falls", (const UInt8 *)"Bring envelopes", 15);
	EchoExpect(51, key, WHEN, (const UInt8 *)"Al", (const UInt8 *)"hi", 2);
	CHECK(EchoHeard(&rx, &e) == 50 && e.count == 1 && e.hashSize == 3 && e.pathBytes == 3 && e.path[0] == 'A');
	CHECK(EchoHeard(&rx, &e) == 0);         /* the same repeater again */
	rx = Packet("AB", falls);
	CHECK(EchoHeard(&rx, &e) == 50 && e.count == 2 && e.path[3] == 'B');
	rx = Packet("Q", al);
	CHECK(EchoHeard(&rx, &e) == 51 && e.count == 1 && e.path[0] == 'Q');
	/* someone else's message, or another kind of packet */
	in[0] = 9;
	rx = Packet("C", in);
	CHECK(EchoHeard(&rx, &e) == 0);
	rx = Packet("C", falls);
	rx.payloadType = VM_PAYLOAD_TXT;
	CHECK(EchoHeard(&rx, &e) == 0);
	rx = Packet("", falls);                 /* not passed on by anyone */
	CHECK(EchoHeard(&rx, &e) == 0);
	/* a path longer than the log keeps: its last repeater counts too */
	rx = Packet("ABCDEFG", falls);
	CHECK(EchoHeard(&rx, &e) == 50 && e.count == 6 && e.pathBytes == 15 && e.path[14] == 'E');
	/* a retry of the same message keeps them; another message under that id doesn't */
	EchoExpect(50, key, WHEN, (const UInt8 *)"Juniper Falls", (const UInt8 *)"Bring envelopes", 15);
	rx = Packet("H", falls);
	CHECK(EchoHeard(&rx, &e) == 50 && e.count == 7);
	/* many: the count stops, nothing runs over */
	for (i = 0; i < 40; i++) {
		char r[2] = { (char)(0x30 + i), 0 };

		rx = Packet(r, falls);
		EchoHeard(&rx, &e);
	}
	CHECK(e.count == VM_ECHO_HASHES && e.pathBytes == 15);
	/* only the last few sent are looked for */
	for (i = 0; i < VM_ECHO_MSGS + 2; i++)      /* so the next takes the place of 50, which has a count */
		EchoExpect(60 + i, key, WHEN + 1 + i, (const UInt8 *)"Al", (const UInt8 *)"hi", 2);
	rx = Packet("Z", al);
	CHECK(EchoHeard(&rx, &e) == 0);
	/* one that takes an old one's place starts from none */
	EchoExpect(70, key, WHEN, (const UInt8 *)"Al", (const UInt8 *)"hi", 2);
	CHECK(EchoHeard(&rx, &e) == 70 && e.count == 1);

	if (failures) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	printf("echo: all tests passed\n");
	return 0;
}
