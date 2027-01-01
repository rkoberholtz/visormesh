#include "echo.h"

static UInt8   Times2(UInt8 b) VM_SECT8;
static void    Add(UInt16 slot, const UInt8 *hash, UInt8 size, Boolean *added) VM_SECT8;

static const UInt8 kSbox[256] = {
	0x63, 0x7c, 0x77, 0x7b, 0xf2, 0x6b, 0x6f, 0xc5, 0x30, 0x01, 0x67, 0x2b, 0xfe, 0xd7, 0xab, 0x76,
	0xca, 0x82, 0xc9, 0x7d, 0xfa, 0x59, 0x47, 0xf0, 0xad, 0xd4, 0xa2, 0xaf, 0x9c, 0xa4, 0x72, 0xc0,
	0xb7, 0xfd, 0x93, 0x26, 0x36, 0x3f, 0xf7, 0xcc, 0x34, 0xa5, 0xe5, 0xf1, 0x71, 0xd8, 0x31, 0x15,
	0x04, 0xc7, 0x23, 0xc3, 0x18, 0x96, 0x05, 0x9a, 0x07, 0x12, 0x80, 0xe2, 0xeb, 0x27, 0xb2, 0x75,
	0x09, 0x83, 0x2c, 0x1a, 0x1b, 0x6e, 0x5a, 0xa0, 0x52, 0x3b, 0xd6, 0xb3, 0x29, 0xe3, 0x2f, 0x84,
	0x53, 0xd1, 0x00, 0xed, 0x20, 0xfc, 0xb1, 0x5b, 0x6a, 0xcb, 0xbe, 0x39, 0x4a, 0x4c, 0x58, 0xcf,
	0xd0, 0xef, 0xaa, 0xfb, 0x43, 0x4d, 0x33, 0x85, 0x45, 0xf9, 0x02, 0x7f, 0x50, 0x3c, 0x9f, 0xa8,
	0x51, 0xa3, 0x40, 0x8f, 0x92, 0x9d, 0x38, 0xf5, 0xbc, 0xb6, 0xda, 0x21, 0x10, 0xff, 0xf3, 0xd2,
	0xcd, 0x0c, 0x13, 0xec, 0x5f, 0x97, 0x44, 0x17, 0xc4, 0xa7, 0x7e, 0x3d, 0x64, 0x5d, 0x19, 0x73,
	0x60, 0x81, 0x4f, 0xdc, 0x22, 0x2a, 0x90, 0x88, 0x46, 0xee, 0xb8, 0x14, 0xde, 0x5e, 0x0b, 0xdb,
	0xe0, 0x32, 0x3a, 0x0a, 0x49, 0x06, 0x24, 0x5c, 0xc2, 0xd3, 0xac, 0x62, 0x91, 0x95, 0xe4, 0x79,
	0xe7, 0xc8, 0x37, 0x6d, 0x8d, 0xd5, 0x4e, 0xa9, 0x6c, 0x56, 0xf4, 0xea, 0x65, 0x7a, 0xae, 0x08,
	0xba, 0x78, 0x25, 0x2e, 0x1c, 0xa6, 0xb4, 0xc6, 0xe8, 0xdd, 0x74, 0x1f, 0x4b, 0xbd, 0x8b, 0x8a,
	0x70, 0x3e, 0xb5, 0x66, 0x48, 0x03, 0xf6, 0x0e, 0x61, 0x35, 0x57, 0xb9, 0x86, 0xc1, 0x1d, 0x9e,
	0xe1, 0xf8, 0x98, 0x11, 0x69, 0xd9, 0x8e, 0x94, 0x9b, 0x1e, 0x87, 0xe9, 0xce, 0x55, 0x28, 0xdf,
	0x8c, 0xa1, 0x89, 0x0d, 0xbf, 0xe6, 0x42, 0x68, 0x41, 0x99, 0x2d, 0x0f, 0xb0, 0x54, 0xbb, 0x16
};

#define CIPHER_SEEN 5      /* ciphertext bytes the log keeps: after the channel hash and the 2-byte MAC */
#define CIPHER_AT   3

typedef struct {
	UInt32 id;              /* 0: free */
	UInt8  cipher[CIPHER_SEEN];
	UInt8  hashSize;
	UInt8  count;
	UInt8  hashes[VM_ECHO_HASHES][3];
} Sent;

static Sent   gSent[VM_ECHO_MSGS];
static UInt16 gNext;        /* the one to replace */

static UInt8 Times2(UInt8 b)
{
	return (UInt8)((b << 1) ^ (b & 0x80 ? 0x1b : 0));
}

void VmAesBlock(const UInt8 key[16], const UInt8 in[16], UInt8 out[16])
{
	UInt8 k[16], s[16], t[16], rcon = 1, x;
	UInt16 i, c, round;

	for (i = 0; i < 16; i++) {
		k[i] = key[i];
		s[i] = (UInt8)(in[i] ^ key[i]);
	}
	for (round = 1; round <= 10; round++) {
		/* SubBytes and ShiftRows */
		for (i = 0; i < 16; i++)
			t[i] = kSbox[s[(i + 4 * (i & 3)) & 15]];
		/* the round's key */
		for (i = 0; i < 4; i++)
			k[i] ^= (UInt8)(kSbox[k[12 + ((i + 1) & 3)]] ^ (i == 0 ? rcon : 0));
		for (i = 4; i < 16; i++)
			k[i] ^= k[i - 4];
		rcon = Times2(rcon);
		for (c = 0; c < 16; c += 4) {
			x = (UInt8)(t[c] ^ t[c + 1] ^ t[c + 2] ^ t[c + 3]);
			for (i = 0; i < 4; i++)
				s[c + i] = (UInt8)(k[c + i] ^ t[c + i] ^
				                   (round < 10 ? x ^ Times2((UInt8)(t[c + i] ^ t[c + ((i + 1) & 3)])) : 0));
		}
	}
	for (i = 0; i < 16; i++)
		out[i] = s[i];
}

void EchoExpect(UInt32 id, const UInt8 *secret, UInt32 timestamp, const UInt8 *name, const UInt8 *text, UInt16 textLen)
{
	UInt8 block[16], out[16];
	UInt16 i, n = 0, slot;
	Boolean same;

	/* time (low byte first), type 0 (plain), "name: text", zeros */
	for (i = 0; i < 4; i++)
		block[n++] = (UInt8)(timestamp >> (8 * i));
	block[n++] = 0;
	for (i = 0; name[i] && n < 16; i++)
		block[n++] = name[i];
	if (n < 16)
		block[n++] = ':';
	if (n < 16)
		block[n++] = ' ';
	for (i = 0; i < textLen && n < 16; i++)
		block[n++] = text[i];
	while (n < 16)
		block[n++] = 0;
	VmAesBlock(secret, block, out);

	for (slot = 0; slot < VM_ECHO_MSGS && gSent[slot].id != id; slot++)
		;
	if (slot == VM_ECHO_MSGS) {
		slot = gNext;
		gNext = (UInt16)((gNext + 1) % VM_ECHO_MSGS);
		gSent[slot].id = 0;
	}
	same = gSent[slot].id == id;
	for (i = 0; i < CIPHER_SEEN; i++) {
		if (gSent[slot].cipher[i] != out[i])
			same = 0;
		gSent[slot].cipher[i] = out[i];
	}
	if (!same)
		gSent[slot].count = 0;
	gSent[slot].id = id;
}

static void Add(UInt16 slot, const UInt8 *hash, UInt8 size, Boolean *added)
{
	Sent *m = &gSent[slot];
	UInt16 i, b;

	for (i = 0; i < m->count; i++) {
		for (b = 0; b < size && m->hashes[i][b] == hash[b]; b++)
			;
		if (b == size)
			return;
	}
	if (m->count == VM_ECHO_HASHES)
		return;
	for (b = 0; b < size; b++)
		m->hashes[m->count][b] = hash[b];
	m->count++;
	*added = 1;
}

UInt32 EchoHeard(const VmRxLog *rx, VmEcho *out)
{
	UInt16 slot, i, b;
	Boolean added = 0;
	Sent *m;

	if (rx->payloadType != VM_PAYLOAD_GRP_TXT || !rx->flood || rx->hops == 0 || rx->hashSize == 0 ||
	    rx->hashSize > 3 || rx->payloadLen < CIPHER_AT + CIPHER_SEEN)
		return 0;
	for (slot = 0; slot < VM_ECHO_MSGS; slot++) {
		for (i = 0; i < CIPHER_SEEN && gSent[slot].cipher[i] == rx->payload[CIPHER_AT + i]; i++)
			;
		if (i == CIPHER_SEEN && gSent[slot].id)
			break;
	}
	if (slot == VM_ECHO_MSGS)
		return 0;
	m = &gSent[slot];
	if (m->count && m->hashSize != rx->hashSize)
		return 0;               /* the radio's hash size was changed meanwhile */
	m->hashSize = rx->hashSize;
	for (i = 0; i + rx->hashSize <= rx->pathBytes; i += rx->hashSize)
		Add(slot, rx->path + i, rx->hashSize, &added);
	if (rx->fromLen == rx->hashSize)
		Add(slot, rx->from, rx->hashSize, &added);    /* the last of a path too long to keep */
	if (!added)
		return 0;
	out->count = m->count;
	out->hashSize = m->hashSize;
	out->pathBytes = 0;
	for (i = 0; i < m->count && out->pathBytes + m->hashSize <= VM_RX_PATH_MAX; i++)
		for (b = 0; b < m->hashSize; b++)
			out->path[out->pathBytes++] = m->hashes[i][b];
	return m->id;
}
