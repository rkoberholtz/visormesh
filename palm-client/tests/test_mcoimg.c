/*
 * Host-side tests for the MCOimg v3 decoder (src/mcoimg.c). Run with `make test`.
 *
 * The 39 upstream fixtures (tests/mcoimg_fixtures.h) must decode to their
 * expected pixels; damaged, truncated and non-canonical images must be
 * rejected; and random corruptions must never touch memory outside the
 * buffers, which are sized exactly so AddressSanitizer catches it (the test
 * target builds with it when the compiler has it).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/mcoimg.h"
#include "../src/ui/text.h"
#include "mcoimg_fixtures.h"

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } \
} while (0)

static const char kAlphabet[] =
	"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789"
	"!#$%&()*+,./:;<=>?@[]^_`{|}~\"";

static McoWork gWork;

/* ---- helpers: Base91 both ways, and a bit writer, to build test images ---- */

static size_t B91Encode(const unsigned char *in, size_t n, char *out)
{
	unsigned long queue = 0;
	unsigned bits = 0, value;
	size_t i, o = 0;

	for (i = 0; i < n; i++) {
		queue |= (unsigned long)in[i] << bits;
		bits += 8;
		if (bits > 13) {
			value = queue & 8191;
			if (value > 88) {
				queue >>= 13;
				bits -= 13;
			} else {
				value = queue & 16383;
				queue >>= 14;
				bits -= 14;
			}
			out[o++] = kAlphabet[value % 91];
			out[o++] = kAlphabet[value / 91];
		}
	}
	if (bits > 0) {
		out[o++] = kAlphabet[queue % 91];
		if (bits > 7 || queue > 90)
			out[o++] = kAlphabet[queue / 91];
	}
	out[o] = 0;
	return o;
}

static size_t B91Decode(const char *s, unsigned char *out)
{
	long value = -1;
	unsigned long queue = 0;
	unsigned bits = 0;
	size_t o = 0;

	for (; *s; s++) {
		long c = strchr(kAlphabet, *s) - kAlphabet;
		if (value < 0) {
			value = c;
		} else {
			value += c * 91;
			queue |= (unsigned long)value << bits;
			bits += (value & 8191) > 88 ? 13 : 14;
			while (bits > 7) {
				out[o++] = queue & 0xff;
				queue >>= 8;
				bits -= 8;
			}
			value = -1;
		}
	}
	if (value >= 0)
		out[o++] = (queue | ((unsigned long)value << bits)) & 0xff;
	return o;
}

/* "im3:" + Base91 of bytes[n]. */
static void Text(const unsigned char *bytes, size_t n, char *out)
{
	memcpy(out, "im3:", 4);
	B91Encode(bytes, n, out + 4);
}

typedef struct {
	unsigned char b[600];
	size_t bit;
} Writer;

static void Put(Writer *w, unsigned long v, unsigned n)
{
	while (n--) {
		if (v & 1)
			w->b[w->bit >> 3] |= 1 << (w->bit & 7);
		v >>= 1;
		w->bit++;
	}
}

/* 0x13, a nonce and the header byte, ready for dimensions. */
static void Start(Writer *w, unsigned header)
{
	memset(w, 0, sizeof(*w));
	Put(w, 0x13, 8);
	Put(w, 0x5a, 8);
	Put(w, header, 8);
}

static size_t Bytes(const Writer *w)
{
	return (w->bit + 7) / 8;
}

/*
 * Decodes text the way the app will: probe, allocate exactly width * height,
 * decode. Returns the result; *out gets the pixels (caller frees) on MCO_OK.
 */
static UInt8 Decode(const char *text, McoInfo *info, UInt16 **out)
{
	UInt16 *px, *tmp;
	size_t n;
	UInt8 kind;

	*out = NULL;
	kind = McoProbe(text, (UInt16)strlen(text), info, &gWork);
	if (kind != MCO_OK)
		return kind;
	n = (size_t)info->width * info->height;
	px = malloc(n * sizeof(UInt16));
	tmp = malloc(n * sizeof(UInt16));
	kind = McoDecode(text, (UInt16)strlen(text), info, px, tmp, (UInt16)n, &gWork);
	free(tmp);
	if (kind == MCO_OK)
		*out = px;
	else
		free(px);
	return kind;
}

/* ---- tests ---- */

static void test_fixtures(void)
{
	size_t i, n, k;
	McoInfo info;
	UInt16 *px;
	UInt8 kind;

	for (i = 0; i < sizeof(kMcoFixtures) / sizeof(kMcoFixtures[0]); i++) {
		const McoFixture *f = &kMcoFixtures[i];

		kind = Decode(f->text, &info, &px);
		if (kind != MCO_OK) {
			printf("FAIL fixture %s (%s/%s): result %d\n", f->name, f->container, f->algorithm, kind);
			failures++;
			continue;
		}
		CHECK(info.width == f->width && info.height == f->height);
		CHECK(info.profile == f->profile);
		CHECK(info.hasTransparent == (f->transparent >= 0));
		if (f->transparent >= 0)
			CHECK(info.transparent == f->transparent);
		n = (size_t)f->width * f->height;
		for (k = 0; k < n; k++)
			if (px[k] != f->pixels[k]) {
				printf("FAIL fixture %s: pixel %zu is %u, expected %u\n", f->name, k, px[k], f->pixels[k]);
				failures++;
				break;
			}
		free(px);
	}
}

/* compactUint: 0+2 bits, 1,0+4 bits, 1,1,0+8 bits (the varuint form isn't needed here). */
static void PutCompact(Writer *w, unsigned v)
{
	if (v < 4) {
		Put(w, 0, 1);
		Put(w, v, 2);
	} else if (v < 20) {
		Put(w, 1, 1);
		Put(w, 0, 1);
		Put(w, v - 4, 4);
	} else {
		Put(w, 1, 1);
		Put(w, 1, 1);
		Put(w, 0, 1);
		Put(w, v - 20, 8);
	}
}

/* A flat master4 palette of all four colours, so local index == colour. */
static void PutPalette4(Writer *w)
{
	unsigned i;

	Put(w, 0, 1);
	Put(w, 3, 2);
	for (i = 0; i < 4; i++)
		Put(w, i, 2);
}

/* Decodes w's image and compares it with want[n]. */
static void Expect(const char *name, const Writer *w, const UInt16 *want, size_t n)
{
	char text[256];
	McoInfo info;
	UInt16 *px;
	size_t k;

	Text(w->b, Bytes(w), text);
	if (Decode(text, &info, &px) != MCO_OK) {
		printf("FAIL built %s: doesn't decode\n", name);
		failures++;
		return;
	}
	if ((size_t)info.width * info.height != n) {
		printf("FAIL built %s: %ux%u\n", name, info.width, info.height);
		failures++;
	} else {
		for (k = 0; k < n; k++)
			if (px[k] != want[k]) {
				printf("FAIL built %s: pixel %zu is %u, expected %u\n", name, k, px[k], want[k]);
				failures++;
				break;
			}
	}
	free(px);
}

/*
 * Images built by hand from the spec, with the expected pixels worked out on
 * paper, for what the upstream fixtures don't pin down (their quadtree is a
 * 2x2 checkerboard, so any child order passes; no shift predictors, residuals,
 * delta geometry and so on).
 */
static void test_built(void)
{
	Writer w;
	unsigned i;

	{	/* 2x2 quadtree: children top-left, top-right, bottom-left, bottom-right */
		static const UInt16 want[] = { 0, 1, 2, 3 };
		Start(&w, 0x01);               /* master4, scan h */
		Put(&w, 0, 2);
		Put(&w, 1, 6);                 /* 2x2 */
		Put(&w, (0 << 5) | 7, 8);      /* block, quadtree */
		PutPalette4(&w);
		Put(&w, 0, 1);                 /* root: split */
		for (i = 0; i < 4; i++) {
			Put(&w, 1, 1);             /* solid */
			Put(&w, i, 2);
		}
		Expect("quadtree", &w, want, 4);
	}
	{	/* 4x3 rowDelta with shift predictors: left, then right plus a change */
		static const UInt16 want[] = { 0, 1, 2, 3,  3, 0, 1, 2,  0, 1, 0, 3 };
		Start(&w, 0x01);
		Put(&w, 1, 2);                 /* non-square up to 32 */
		Put(&w, 3, 5);
		Put(&w, 2, 5);                 /* 4x3 */
		Put(&w, (0 << 5) | 13, 8);     /* block, rowDelta */
		PutPalette4(&w);
		Put(&w, 0, 1);                 /* no virtual row */
		Put(&w, 1, 1);                 /* shift predictors allowed */
		for (i = 0; i < 4; i++)
			Put(&w, i, 2);             /* first row 0 1 2 3 */
		Put(&w, 2, 2);                 /* indexed */
		Put(&w, 1, 1); Put(&w, 0, 1);  /* left: x takes the value above x-1 */
		Put(&w, 0, 3);                 /* no changes */
		Put(&w, 2, 2);                 /* indexed */
		Put(&w, 1, 1); Put(&w, 1, 1);  /* right: x takes the value above x+1 */
		Put(&w, 1, 3);                 /* one change */
		Put(&w, 2, 2);                 /* at x 2 */
		Put(&w, 0, 2);                 /* to 0 */
		Expect("rowDelta shifts", &w, want, 12);
	}
	{	/* 4x3 rowDelta masks: one value per set bit, then one value for all */
		static const UInt16 want[] = { 1, 1, 1, 1,  2, 1, 3, 1,  2, 0, 3, 0 };
		Start(&w, 0x01);
		Put(&w, 1, 2);
		Put(&w, 3, 5);
		Put(&w, 2, 5);
		Put(&w, (0 << 5) | 13, 8);
		PutPalette4(&w);
		Put(&w, 0, 1);
		Put(&w, 0, 1);                 /* no shift predictors: no predictor bits */
		for (i = 0; i < 4; i++)
			Put(&w, 1, 2);
		Put(&w, 3, 2); Put(&w, 0, 2);  /* extended: mask */
		Put(&w, 1, 1); Put(&w, 0, 1); Put(&w, 1, 1); Put(&w, 0, 1);
		Put(&w, 2, 2); Put(&w, 3, 2);
		Put(&w, 3, 2); Put(&w, 2, 2);  /* extended: same-scalar mask */
		Put(&w, 0, 1); Put(&w, 1, 1); Put(&w, 0, 1); Put(&w, 1, 1);
		Put(&w, 0, 2);
		Expect("rowDelta masks", &w, want, 12);
	}
	{	/* 3x2 directRowDelta, grayscale16, residuals +2 and -3 */
		static const UInt16 want[] = { 5, 5, 5,  7, 5, 2 };
		Start(&w, 0x06);               /* grayscale16 */
		Put(&w, 1, 2);
		Put(&w, 2, 5);
		Put(&w, 1, 5);                 /* 3x2 */
		Put(&w, (0 << 5) | 12, 8);     /* block, directRowDelta */
		Put(&w, 0, 1);                 /* no virtual row */
		for (i = 0; i < 3; i++)
			Put(&w, 5, 4);
		Put(&w, 2, 3);                 /* indexed */
		Put(&w, 0, 1);                 /* predictor: same */
		Put(&w, 1, 1);                 /* residuals */
		Put(&w, 1, 2);                 /* two changes (max 2: 2 bits) */
		Put(&w, 0, 1);                 /* x 0 (max gap 1) */
		Put(&w, 1, 1);                 /* x 2 (gap 1, max 1) */
		PutCompact(&w, 3 - 1);         /* +2: code 3 */
		PutCompact(&w, 6 - 1);         /* -3: code 6 */
		Expect("directRowDelta residuals", &w, want, 6);
	}
	{	/* 5x2 compactRowDelta, two segments: 0..1 and 3..4 */
		static const UInt16 want[] = { 0, 0, 0, 0, 0,  1, 2, 0, 3, 1 };
		Start(&w, 0x01);
		Put(&w, 1, 2);
		Put(&w, 4, 5);
		Put(&w, 1, 5);                 /* 5x2 */
		Put(&w, (0 << 5) | 11, 8);     /* block, compactRowDelta */
		PutPalette4(&w);
		Put(&w, 0, 1);
		for (i = 0; i < 5; i++)
			Put(&w, 0, 2);
		Put(&w, 4, 3);                 /* segments */
		Put(&w, 0, 1);                 /* predictor: same */
		Put(&w, 1, 3);                 /* two segments (max 4: 3 bits) */
		Put(&w, 0, 2);                 /* gap 0 (max 3) */
		Put(&w, 1, 2);                 /* length 2 (max 3) */
		Put(&w, 1, 2);                 /* gap 1 from 2 (max 2): starts at 3 */
		Put(&w, 1, 1);                 /* length 2 (max 1) */
		Put(&w, 1, 2); Put(&w, 2, 2); Put(&w, 3, 2); Put(&w, 1, 2);
		Expect("compactRowDelta segments", &w, want, 10);
	}
	{	/* 2x3 rowRepeat: a raw row, then a repeat of it (not of the first) */
		static const UInt16 want[] = { 1, 2,  3, 0,  3, 0 };
		Start(&w, 0x01);
		Put(&w, 1, 2);
		Put(&w, 1, 5);
		Put(&w, 2, 5);                 /* 2x3 */
		Put(&w, (0 << 5) | 5, 8);      /* block, rowRepeat */
		PutPalette4(&w);
		Put(&w, 1, 2); Put(&w, 2, 2);
		Put(&w, 0, 1); Put(&w, 3, 2); Put(&w, 0, 2);
		Put(&w, 1, 1);
		Expect("rowRepeat", &w, want, 6);
	}
	{	/* 4x4 compact regions with delta geometry: (1,0) 2x1, then (0,2) 4x2 */
		static const UInt16 want[] = { 0, 3, 3, 0,  0, 0, 0, 0,  1, 1, 1, 1,  2, 2, 2, 2 };
		Start(&w, 0x01);
		Put(&w, 0, 2);
		Put(&w, 3, 6);                 /* 4x4 */
		Put(&w, (5 << 5) | 1, 8);      /* compactRegionsStream, 2 regions */
		Put(&w, 0, 2);                 /* background white */
		Put(&w, 1, 1);                 /* common header */
		Put(&w, 1, 1);                 /* delta geometry */
		Put(&w, 0, 1);                 /* no shared palette */
		Put(&w, 0, 5);                 /* rawGlobal (horizontal, so no scan bits) */
		Put(&w, 1, 2); Put(&w, 0, 2);  /* x 1, y 0 */
		Put(&w, 1, 2); Put(&w, 0, 2);  /* 2 wide, 1 high */
		Put(&w, 3, 2); Put(&w, 3, 2);
		PutCompact(&w, 1);             /* dx -1 */
		PutCompact(&w, 4);             /* dy +2 */
		PutCompact(&w, 4);             /* dw +2 */
		PutCompact(&w, 2);             /* dh +1 */
		for (i = 0; i < 8; i++)
			Put(&w, i < 4 ? 1 : 2, 2);
		Expect("regions delta", &w, want, 16);
	}
	{	/* solid colour 77 of dynamicGlobal128: 5 bits in the context, 2 after */
		static const UInt16 want[] = { 77 };
		Start(&w, 0x0d);               /* dynamicGlobal128 */
		Put(&w, 0, 2);
		Put(&w, 0, 6);                 /* 1x1 */
		Put(&w, (6 << 5) | (77 & 31), 8);
		Put(&w, 77 >> 5, 2);
		Expect("solid high bits", &w, want, 1);
	}
}

static void test_kind(void)
{
	CHECK(McoKind("im3:g/LAU)", 10) == MCO_OK);
	CHECK(McoKind("  im3:abc \n", 11) == MCO_OK);
	CHECK(McoKind("im4:abc", 7) == MCO_IM4);
	CHECK(McoKind("IM3:abc", 7) == MCO_NOT_IMAGE);    /* lowercase only, as upstream */
	CHECK(McoKind("im3", 3) == MCO_NOT_IMAGE);
	CHECK(McoKind("hello im3:abc", 13) == MCO_NOT_IMAGE);
	CHECK(McoKind("", 0) == MCO_NOT_IMAGE);
	{
		char big[MCO_MAX_TEXT + 2];
		memset(big, 'A', sizeof(big));
		memcpy(big, "im3:", 4);
		CHECK(McoKind(big, MCO_MAX_TEXT) == MCO_OK);
		CHECK(McoKind(big, MCO_MAX_TEXT + 1) == MCO_NOT_IMAGE);
	}
}

static void test_rejects(void)
{
	char text[1200];
	unsigned char bytes[600];
	McoInfo info;
	UInt16 *px;
	Writer w;
	size_t i, n, cut;

	/* Not Base91, or no image after the prefix */
	CHECK(Decode("im3:abc def", &info, &px) == MCO_INVALID);   /* space isn't in the alphabet */
	CHECK(Decode("im3:", &info, &px) == MCO_INVALID);
	CHECK(Decode("im3:AA", &info, &px) == MCO_INVALID);
	CHECK(Decode("im4:AAAA", &info, &px) == MCO_IM4);
	CHECK(Decode("just text", &info, &px) == MCO_NOT_IMAGE);

	for (i = 0; i < sizeof(kMcoFixtures) / sizeof(kMcoFixtures[0]); i++) {
		const McoFixture *f = &kMcoFixtures[i];

		n = B91Decode(f->text + 4, bytes);
		/* A trailing byte */
		bytes[n] = 0;
		Text(bytes, n + 1, text);
		CHECK(Decode(text, &info, &px) == MCO_INVALID);
		/* Every shorter body */
		for (cut = 0; cut < n; cut++) {
			Text(bytes, cut, text);
			if (Decode(text, &info, &px) == MCO_OK) {
				printf("FAIL fixture %s cut to %zu bytes still decodes\n", f->name, cut);
				failures++;
				free(px);
			}
		}
		/* Another subtype/version */
		bytes[0] = 0x14;
		Text(bytes, n, text);
		CHECK(Decode(text, &info, &px) == MCO_INVALID);
	}

	/* A solid 1x1 master4 image, valid, then with a set padding bit */
	Start(&w, 0x01);
	Put(&w, 0, 2);                 /* square */
	Put(&w, 0, 6);                 /* 1x1 */
	Put(&w, (6 << 5) | 2, 8);      /* solidBackground, colour 2 */
	Text(w.b, Bytes(&w), text);
	CHECK(Decode(text, &info, &px) == MCO_OK);
	CHECK(px && px[0] == 2);
	free(px);
	Put(&w, 1, 1);                 /* one more bit, set: now non-zero padding */
	Text(w.b, Bytes(&w), text);
	CHECK(Decode(text, &info, &px) == MCO_INVALID);

	/* 4x4 in the non-square mode: non-canonical */
	Start(&w, 0x01);
	Put(&w, 1, 2);
	Put(&w, 3, 5);
	Put(&w, 3, 5);
	Put(&w, (6 << 5) | 2, 8);
	Text(w.b, Bytes(&w), text);
	CHECK(Decode(text, &info, &px) == MCO_INVALID);

	/* 40x40 as extended: non-canonical */
	Start(&w, 0x01);
	Put(&w, 3, 2);
	Put(&w, 0, 1);
	Put(&w, 39, 8);
	Put(&w, (6 << 5) | 2, 8);
	Text(w.b, Bytes(&w), text);
	CHECK(Decode(text, &info, &px) == MCO_INVALID);

	/* rawGlobal in a plain block: must be compactBlock */
	Start(&w, 0x01);
	Put(&w, 0, 2);
	Put(&w, 0, 6);
	Put(&w, (0 << 5) | 0, 8);
	Put(&w, 2, 2);
	Text(w.b, Bytes(&w), text);
	CHECK(Decode(text, &info, &px) == MCO_INVALID);

	/* Implicit white with rawGlobal: no background to stand for */
	Start(&w, 0x41);
	Put(&w, 0, 2);
	Put(&w, 0, 6);
	Put(&w, (1 << 5) | 0, 8);
	Put(&w, 2, 2);
	Text(w.b, Bytes(&w), text);
	CHECK(Decode(text, &info, &px) == MCO_INVALID);

	/* A rawLocal palette with the same colour twice */
	Start(&w, 0x01);
	Put(&w, 0, 2);
	Put(&w, 0, 6);
	Put(&w, (1 << 5) | 1, 8);      /* compactBlock rawLocal */
	Put(&w, 0, 1);                 /* flat palette */
	Put(&w, 1, 2);                 /* 2 colours */
	Put(&w, 3, 2);
	Put(&w, 3, 2);
	Put(&w, 0, 1);                 /* the pixel */
	Text(w.b, Bytes(&w), text);
	CHECK(Decode(text, &info, &px) == MCO_INVALID);
}

static void test_size(void)
{
	char text[64];
	McoInfo info;
	UInt16 px[4], tmp[4];
	Writer w;

	/* 200x200 solid: valid, but over MCO_MAX_SIDE */
	Start(&w, 0x01);
	Put(&w, 3, 2);
	Put(&w, 0, 1);
	Put(&w, 199, 8);
	Put(&w, (6 << 5) | 1, 8);
	Text(w.b, Bytes(&w), text);
	CHECK(McoProbe(text, (UInt16)strlen(text), &info, &gWork) == MCO_TOO_BIG);
	CHECK(info.width == 200 && info.height == 200);

	/* 3x3 into buffers of 4: too big for them, nothing written past */
	Start(&w, 0x01);
	Put(&w, 0, 2);
	Put(&w, 2, 6);
	Put(&w, (6 << 5) | 1, 8);
	Text(w.b, Bytes(&w), text);
	CHECK(McoDecode(text, (UInt16)strlen(text), &info, px, tmp, 4, &gWork) == MCO_TOO_BIG);
}

/* Random damage to every fixture: rejected or decoded, never out of bounds. */
static void test_fuzz(void)
{
	char text[1200];
	unsigned char bytes[600], orig[600];
	McoInfo info;
	UInt16 *px;
	size_t i, n, k, decoded = 0, runs = 0;
	unsigned seed = 12345;
	int m, flips;

	for (i = 0; i < sizeof(kMcoFixtures) / sizeof(kMcoFixtures[0]); i++) {
		n = B91Decode(kMcoFixtures[i].text + 4, orig);
		for (m = 0; m < 3000; m++) {
			memcpy(bytes, orig, n);
			flips = 1 + m % 4;
			while (flips--) {
				seed = seed * 1103515245u + 12345u;
				k = 1 + (seed >> 8) % (n - 1);        /* keep the 0x13 */
				bytes[k] ^= 1 << ((seed >> 4) & 7);
			}
			Text(bytes, n, text);
			if (Decode(text, &info, &px) == MCO_OK) {
				decoded++;
				free(px);
			}
			runs++;
		}
	}
	/* Some still decode (a flipped pixel bit is often still a valid image). */
	printf("mcoimg fuzz: %zu of %zu damaged images still decoded\n", decoded, runs);
}

static void test_grey(void)
{
	static const UInt8 black[9][2] = {
		{ 0, 1 }, { 1, 3 }, { 2, 2 }, { 3, 2 }, { 4, 3 }, { 5, 7 }, { 6, 15 }, { 7, 31 }, { 8, 7 }
	};
	static const UInt16 sizes[16] = { 2, 4, 8, 16, 32, 64, 16, 32, 8, 8, 16, 32, 64, 128, 256, 512 };
	UInt8 p, i;

	for (p = 0; p < 16; p++) {
		CHECK(McoGrey(p, 0) == 0);                 /* white is reference 0 everywhere */
		CHECK(McoGrey(p, sizes[p]) == 15);         /* past the profile: black, not someone else's grey */
	}
	for (i = 0; i < 9; i++)
		CHECK(McoGrey(black[i][0], black[i][1]) == 15);
	for (i = 0; i < 16; i++)
		CHECK(McoGrey(6, i) == i);                 /* grayscale16 is the Visor's own scale */
}

/* Messages arrive as UTF-8 and are stored in the Visor's charset: the alphabet must survive. */
/* Builds a channel datagram: LEB128 name length, name, bytes. */
static size_t Envelope(unsigned char *out, const char *name, size_t nameLen, const unsigned char *b, size_t n)
{
	size_t o = 0, v = nameLen;

	do {
		out[o] = v & 0x7f;
		v >>= 7;
		if (v)
			out[o] |= 0x80;
		o++;
	} while (v);
	memcpy(out + o, name, nameLen);
	o += nameLen;
	memcpy(out + o, b, n);
	return o + n;
}

/* Pictures sent as channel data come out as the text the same picture is sent as. */
static void test_data(void)
{
	unsigned char bytes[600], data[800], rnd[200];
	char out[MCO_DATA_TEXT + 1], want[MCO_DATA_TEXT + 600], name[200];
	size_t f, n, d, k;
	UInt16 len;

	for (f = 0; f < sizeof(kMcoFixtures) / sizeof(kMcoFixtures[0]); f++) {
		const char *text = kMcoFixtures[f].text;

		n = B91Decode(text + 4, bytes);
		d = Envelope(data, "Ann", 3, bytes, n);
		len = McoTextFromData(data, (UInt16)d, out, MCO_DATA_TEXT);
		snprintf(want, sizeof(want), "Ann: %s", text);
		if (strlen(want) > MCO_DATA_TEXT) {
			CHECK(len == 0);
			continue;
		}
		CHECK(len == strlen(want) && memcmp(out, want, len) == 0);
		CHECK(McoKind(out + 5, len - 5) == MCO_OK);
	}
	/* v4, no name, a two-byte name length */
	bytes[0] = 0x14;
	bytes[1] = 0x55;
	d = Envelope(data, "", 0, bytes, 2);
	len = McoTextFromData(data, (UInt16)d, out, MCO_DATA_TEXT);
	B91Encode(bytes + 1, 1, want + 4);     /* v4's text leaves out the 0x14 */
	memcpy(want, "im4:", 4);
	CHECK(len == strlen(want) && memcmp(out, want, len) == 0);
	CHECK(McoKind(out, len) == MCO_IM4);
	memset(name, 'n', 130);
	d = Envelope(data, name, 130, bytes, 2);
	CHECK(data[0] == 0x82 && data[1] == 0x01);
	len = McoTextFromData(data, (UInt16)d, out, MCO_DATA_TEXT);
	CHECK(len == 130 + 2 + strlen(want) && out[130] == ':' && memcmp(out + 132, want, len - 132) == 0);
	/* not MCOimg, cut short, or too long for out: nothing */
	bytes[0] = 0x21;
	d = Envelope(data, "Ann", 3, bytes, 2);
	CHECK(McoTextFromData(data, (UInt16)d, out, MCO_DATA_TEXT) == 0);
	bytes[0] = 0x13;
	d = Envelope(data, "Ann", 3, bytes, 2);
	for (k = 0; k < d - 1; k++)
		CHECK(McoTextFromData(data, (UInt16)k, out, MCO_DATA_TEXT) == 0);
	CHECK(McoTextFromData(data, (UInt16)d, out, MCO_DATA_TEXT) > 0);
	for (k = 0; k < 12; k++)                       /* "Ann: im3:" and 3 characters */
		CHECK(McoTextFromData(data, (UInt16)d, out, (UInt16)k) == 0);
	CHECK(McoTextFromData(data, (UInt16)d, out, 12) == 12);
	CHECK(McoTextFromData((const unsigned char *)"\xff\xff\xff\xff\xff\x01", 6, out, MCO_DATA_TEXT) == 0);
	/* any bytes: decoding the text gives them back, and any datagram fits MCO_DATA_TEXT */
	srand(7);
	for (k = 0; k < 5000; k++) {
		size_t nameLen = (size_t)rand() % 40, m;

		n = 1 + (size_t)rand() % (162 - nameLen);
		for (m = 0; m < n; m++)
			rnd[m] = (unsigned char)(rand() & 0xff);
		rnd[0] = (k & 1) ? 0x13 : 0x14;
		memset(name, 'a' + (int)(k % 26), nameLen);
		d = Envelope(data, name, nameLen, rnd, n);
		CHECK(d <= 163);
		len = McoTextFromData(data, (UInt16)d, out, MCO_DATA_TEXT);
		CHECK(len > 0);
		if (len == 0)
			continue;
		out[len] = 0;
		m = nameLen ? nameLen + 2 : 0;
		if (rnd[0] == 0x13)
			CHECK(B91Decode(out + m + 4, bytes) == n && memcmp(bytes, rnd, n) == 0);
		else                                    /* v4: the text has the body without 0x14 */
			CHECK(B91Decode(out + m + 4, bytes) == n - 1 && memcmp(bytes, rnd + 1, n - 1) == 0);
	}
}

/* What the Visor sends: a body in the envelope, which reads back as the same text. */
static void test_send_data(void)
{
	unsigned char body[200], data[300];
	char out[MCO_DATA_TEXT + 1], name[200];
	UInt16 d, len, k;

	for (k = 0; k < sizeof(body); k++)
		body[k] = (unsigned char)(k * 13 + 1);
	d = McoDataFromBody("Ann", 3, 4, body, 5, data, sizeof(data));
	CHECK(d == 1 + 3 + 1 + 5 && data[0] == 3 && data[1] == 'A' && data[4] == 0x14 && data[5] == 1 && data[9] == body[4]);
	len = McoTextFromData(data, d, out, MCO_DATA_TEXT);
	CHECK(len == 5 + 4 + McoBase91Encode(body, 5, out + 200, 40) && memcmp(out, "Ann: im4:", 9) == 0);
	CHECK(memcmp(out + 9, out + 200, len - 9) == 0);
	/* a name of 128 bytes or more takes two length bytes */
	memset(name, 'n', 130);
	d = McoDataFromBody(name, 130, 4, body, 5, data, sizeof(data));
	CHECK(d == 2 + 130 + 1 + 5 && data[0] == 0x82 && data[1] == 0x01 && data[132] == 0x14);
	CHECK(McoTextFromData(data, d, out, MCO_DATA_TEXT) == 130 + 2 + 4 + (len - 9));
	CHECK(McoDataFromBody(name, 130, 4, body, 5, data, 138) == 138);
	CHECK(McoDataFromBody(name, 130, 4, body, 5, data, 137) == 0);
	CHECK(McoDataFromBody(name, 127, 4, body, 5, data, 134) == 134);   /* 127 still takes one */
	/* v3, no name; and a max one byte short */
	d = McoDataFromBody("", 0, 3, body, 7, data, sizeof(data));
	CHECK(d == 1 + 1 + 7 && data[0] == 0 && data[1] == 0x13);
	CHECK(McoDataFromBody("Ann", 3, 4, body, 5, data, 9) == 0);
	CHECK(McoDataFromBody("Ann", 3, 4, body, 5, data, 10) == 10);
	/* the encoder on its own: fits exactly, or not at all */
	len = McoBase91Encode(body, 120, out, MCO_DATA_TEXT);
	CHECK(len > 0 && McoBase91Encode(body, 120, out, len) == len && McoBase91Encode(body, 120, out, len - 1) == 0);
}

static void test_charset(void)
{
	char out[128];
	UInt16 n = TxtUtf8ToPalm((const UInt8 *)kAlphabet, (UInt16)strlen(kAlphabet), out, sizeof(out));

	CHECK(n == strlen(kAlphabet));
	CHECK(memcmp(out, kAlphabet, strlen(kAlphabet)) == 0);
}

int main(void)
{
	test_fixtures();
	test_built();
	test_kind();
	test_rejects();
	test_size();
	test_grey();
	test_charset();
	test_send_data();
	test_data();
	test_fuzz();
	if (failures) {
		printf("mcoimg: %d failures\n", failures);
		return 1;
	}
	printf("mcoimg: all tests passed\n");
	return 0;
}
