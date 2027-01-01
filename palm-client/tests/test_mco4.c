/*
 * Host-side tests for the MCOimg v4 decoder (src/mco4.c). Run with `make test`.
 *
 * tests/mco4_vectors.tsv comes from upstream's own Dart codec
 * (tools/mco4_vectors/gen.dart): documents its encoder wrote and damaged
 * copies of them, each with what its decoder made of it. Every line must
 * come out the same here: the same failure, or the same document.
 * An optional second argument names a bigger vector file (an offline run).
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/mco4.h"
#include "../src/mcotxt.h"

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } \
} while (0)

static Mco4Figure gFigures[MCO4_MAX_FIGURES];
static Mco4Point gPoints[MCO4_MAX_POINTS];
static McoWork gWork;
static Mco4Doc gDoc;

/* ---- the dump gen.dart prints ---- */

static char *gOut;
static size_t gLen, gCap;

static void Put(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

#include <stdarg.h>
static void Put(const char *fmt, ...)
{
	va_list ap;
	int n;

	for (;;) {
		va_start(ap, fmt);
		n = vsnprintf(gOut + gLen, gCap - gLen, fmt, ap);
		va_end(ap);
		if ((size_t)n < gCap - gLen)
			break;
		gCap = gCap * 2 + n + 64;
		gOut = realloc(gOut, gCap);
	}
	gLen += (size_t)n;
}

static void PutColour(Int16 c)
{
	if (c == MCO4_NONE)
		Put("-");
	else
		Put("%d", c);
}

static void PutStyle(const Mco4Style *st)
{
	Put("S ");
	PutColour(st->fill);
	Put(" ");
	PutColour(st->stroke);
	Put(" %u", st->width);
}

/* One figure (and a group's children); returns the record after it. */
static UInt16 PutFigure(const Mco4Doc *d, UInt16 i)
{
	const Mco4Figure *f = &d->figures[i];
	const Mco4Point *p = &d->points[f->first];
	UInt16 k, j;

	switch (f->kind) {
	case MCO4_DOT:
		Put("D %d %d ", p[0].x, p[0].y);
		break;
	case MCO4_LINE:
		Put("L %d %d %d %d ", p[0].x, p[0].y, p[1].x, p[1].y);
		break;
	case MCO4_RECT:
	case MCO4_ELLIPSE:
		Put("%c %d %d %d %d %d %d ", f->kind, p[0].x, p[0].y, p[1].x, p[1].y, p[2].x, p[2].y);
		break;
	case MCO4_PATH:
		Put("P %d %u", f->flag, f->count);
		for (k = 0; k < f->count; k++)
			Put(" %d %d", p[k].x, p[k].y);
		Put(" ");
		break;
	case MCO4_WAVE:
		Put("W %d %d %d %d %d %d ", p[0].x, p[0].y, p[1].x, p[1].y, f->a, f->flag);
		break;
	case MCO4_TEXT: {
		static UInt32 runes[4096];
		UInt16 n;

		Put("T %d %d ", p[0].x, p[0].y);
		if (f->a)
			Put("%d", f->a);
		else
			Put("-");
		Put(" %d %d ", f->b, f->flag);
		CHECK(McoTxtDecode(d->bytes + 1, f->text, f->textBits, runes, 4096, &n) == MCO_OK);
		if (n == 0)
			Put("-");
		for (k = 0; k < n; k++)
			Put(k ? ".%lx" : "%lx", (unsigned long)runes[k]);
		Put(" ");
		break;
	}
	case MCO4_LAYER: {
		const Mco4Layer *l = &d->layers[f->a];

		Put("I %d %d %u %u ", p[0].x, p[0].y, l->w, l->h);
		if (l->hasTransparent)
			Put("%u ", l->transparent);
		else
			Put("- ");
		for (k = 0; k < (UInt16)(l->w * l->h); k++)
			Put(k ? ",%u" : "%u", l->pixels[k]);
		return i + 1;
	}
	case MCO4_GROUP:
		Put("G %d ", f->b);
		PutStyle(&f->style);
		j = i + 1;
		for (k = 0; k < (UInt16)f->b; k++) {
			Put(" ");
			j = PutFigure(d, j);
		}
		return j;
	}
	PutStyle(&f->style);
	return i + 1;
}

static const char *Dump(const Mco4Doc *d)
{
	UInt16 i, top = 0;

	for (i = 0; i < d->nFigures; i += d->figures[i].kind == MCO4_GROUP ? 1 + d->figures[i].a : 1)
		top++;
	gLen = 0;
	Put("M %u %u %u %u ", d->mode, d->width, d->height, d->profile);
	PutColour(d->background);
	Put(" %u ", top);                /* gen.dart joins the figures after this space */
	for (i = 0; i < d->nFigures; ) {
		if (i)
			Put(" ");
		i = PutFigure(d, i);
	}
	return gOut;
}

/* ---- drawing ---- */

static UInt8 gGrey[160 * 160];
static const UInt8 *gFonts[2];     /* resources/smallfont.nfnt and largefont.nfnt */

static const UInt8 *LoadFont(const char *path)
{
	FILE *f = fopen(path, "rb");
	static UInt8 data[2][8192];
	static int next;
	size_t n;

	if (!f) {
		printf("FAIL: can't open %s\n", path);
		failures++;
		return NULL;
	}
	n = fread(data[next], 1, sizeof(data[0]), f);
	fclose(f);
	CHECK(n > 26 && n < sizeof(data[0]));
	return data[next++];
}
static long gRendered;

/* Draws a document at the sizes the Visor uses (inline, enlarged) and a tiny one. */
static void RenderAll(const Mco4Doc *d)
{
	static const UInt16 box[3][2] = { { 150, 64 }, { 150, 140 }, { 7, 5 } };
	UInt16 k, w, h;

	for (k = 0; k < 3; k++) {
		/* fit, keeping the aspect, at least a pixel */
		w = box[k][0];
		h = (UInt16)((UInt32)d->height * w / d->width);
		if (h > box[k][1]) {
			h = box[k][1];
			w = (UInt16)((UInt32)d->width * h / d->height);
		}
		if (w < 1)
			w = 1;
		if (h < 1)
			h = 1;
		CHECK(Mco4Render(d, gGrey, w, h, gFonts));
		gRendered++;
	}
}

/* A document built by hand: W x H cells, white background, profile mono. */
static void Blank(UInt16 W, UInt16 H)
{
	memset(&gDoc, 0, sizeof(gDoc));
	gDoc.figures = gFigures;
	gDoc.points = gPoints;
	gDoc.work = &gWork;
	gDoc.width = W;
	gDoc.height = H;
	gDoc.profile = 0;            /* mono: 0 white, 1 black */
	gDoc.background = 0;
}

static Mco4Figure *Fig(UInt8 kind, Int16 fill, Int16 stroke, UInt16 width, UInt16 npts, const Int16 *xy)
{
	Mco4Figure *f = &gDoc.figures[gDoc.nFigures++];
	UInt16 k;

	memset(f, 0, sizeof(*f));
	f->kind = kind;
	f->style.fill = fill;
	f->style.stroke = stroke;
	f->style.width = width;
	f->first = gDoc.nPoints;
	f->count = npts;
	for (k = 0; k < npts; k++) {
		gDoc.points[gDoc.nPoints].x = xy[2 * k];
		gDoc.points[gDoc.nPoints++].y = xy[2 * k + 1];
	}
	return f;
}

/* The pixels at 15 (black) as a row-major string of '#' and '.', for comparing. */
static const char *Pic(UInt16 w, UInt16 h)
{
	static char out[160 * 161];
	UInt16 x, y, n = 0;

	for (y = 0; y < h; y++) {
		for (x = 0; x < w; x++)
			out[n++] = gGrey[y * w + x] == 15 ? '#' : (gGrey[y * w + x] == MCO_CLEAR ? ' ' : '.');
		out[n++] = '/';
	}
	out[n] = 0;
	return out;
}

static void ExpectPic(const char *name, UInt16 w, UInt16 h, const char *want)
{
	const char *got;

	CHECK(Mco4Render(&gDoc, gGrey, w, h, gFonts));
	got = Pic(w, h);
	if (strcmp(got, want) != 0) {
		printf("FAIL render %s\n  want %s\n  got  %s\n", name, want, got);
		failures++;
	}
}

/* A text figure: utf8 as an MCOtxt RAW_UTF8 stream, laid in the body as v4 lays it. */
static Mco4Figure *TextFig(Int16 x, Int16 y, Int16 area, Int16 font, UInt8 align, Int16 fill, const char *utf8)
{
	static UInt16 bit;
	const Int16 at[2] = { x, y };
	Mco4Figure *f = Fig(MCO4_TEXT, fill, 1, 1, 1, at);
	/* version 1, generation 0, extended header 7, RAW_UTF8 1, four zero bits */
	UInt8 head[2] = { 0x20, 0x0F | 0 }, b;
	size_t k, n = strlen(utf8);
	int j;

	if (gDoc.nFigures == 1)
		bit = 0;
	head[0] = 0x20;                  /* 001 000 11 */
	head[0] = (UInt8)((1 << 5) | (0 << 2) | 3);
	head[1] = (UInt8)((1 << 7) | (1 << 4));   /* 1 001 0000: A's last bit, B = 1, padding */
	f->text = bit;
	for (k = 0; k < 2 + n; k++) {
		b = k < 2 ? head[k] : (UInt8)utf8[k - 2];
		for (j = 7; j >= 0; j--, bit++)
			if (b & (1 << j))
				gDoc.bytes[1 + (bit >> 3)] |= (UInt8)(1 << (bit & 7));
			else
				gDoc.bytes[1 + (bit >> 3)] &= (UInt8)~(1 << (bit & 7));
	}
	f->textBits = (UInt16)(bit - f->text);
	f->a = area;
	f->b = font;
	f->flag = align;
	return f;
}

/* The box around the pixels of grey g (black 15); false if there are none. */
static int Extent(UInt16 w, UInt16 h, UInt8 g, int *x0, int *x1, int *y0, int *y1)
{
	int x, y, any = 0;

	*x0 = *y0 = 9999;
	*x1 = *y1 = -1;
	for (y = 0; y < h; y++)
		for (x = 0; x < w; x++)
			if (gGrey[y * w + x] == g) {
				any = 1;
				if (x < *x0) *x0 = x;
				if (x > *x1) *x1 = x;
				if (y < *y0) *y0 = y;
				if (y > *y1) *y1 = y;
			}
	return any;
}

/* ---- streams built by hand, for what upstream's encoder never writes ---- */

static UInt8 gBuilt[512];
static UInt32 gBuiltBits;

/* value's low n bits, LSB first, as v4 packs them */
static void W(UInt32 value, UInt16 n)
{
	while (n--) {
		if (value & 1)
			gBuilt[gBuiltBits >> 3] |= (UInt8)(1 << (gBuiltBits & 7));
		value >>= 1;
		gBuiltBits++;
	}
}

static const char *Base91Text(const UInt8 *bytes, UInt32 len);

/* "im4:" and the Base91 of the gBuilt bytes */
static const char *BuiltText(void)
{
	return Base91Text(gBuilt, (gBuiltBits + 7) / 8);
}

static const char *Base91Text(const UInt8 *bytes, UInt32 len)
{
	static const char a[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789!#$%&()*+,./:;<=>?@[]^_`{|}~\"";
	static char out[20000];
	UInt32 b = 0, n = 0, v, i;
	size_t o = 4;

	memcpy(out, "im4:", 4);
	for (i = 0; i < len; i++) {
		b |= (UInt32)bytes[i] << n;
		n += 8;
		if (n > 13) {
			v = b & 8191;
			if (v > 88) {
				b >>= 13;
				n -= 13;
			} else {
				v = b & 16383;
				b >>= 14;
				n -= 14;
			}
			out[o++] = a[v % 91];
			out[o++] = a[v / 91];
		}
	}
	if (n) {
		out[o++] = a[b % 91];
		if (n > 7 || b > 90)
			out[o++] = a[b / 91];
	}
	out[o] = 0;
	return out;
}

/* A repeated text figure is the same text, moved (upstream's encoder writes text afresh,
   but its decoder takes REPEAT of any figure). */
static void test_repeat_text(void)
{
	static UInt32 runes[8];
	const char *t;
	UInt16 n;
	int j;

	memset(gBuilt, 0, sizeof(gBuilt));
	memset(gFigures, 0xAA, sizeof(gFigures));        /* nothing left over from before */
	gBuiltBits = 0;
	W(0x42, 8);                                       /* nonce */
	W(0, 2); W(0, 4); W(0, 2); W(19, 6); W(0, 1);     /* vector, mono, 20 x 20, white */
	W(15, 4); W(15, 4); W(0, 4);                      /* EXTENDED ESCAPE TEXT */
	W(2 + 3, 5); W(4 + 3, 5); W(0, 3);                /* at (2, 4), nothing changed */
	W(3, 3); W(12, 8);                                /* compact 32: 110, 32 - 20 */
	/* MCOtxt RAW_UTF8 "Hi", MSB first: 001 000 111 001 0000, 'H', 'i' */
	{
		const UInt8 m[4] = { 0x23, 0x90, 'H', 'i' };

		for (n = 0; n < 4; n++)
			for (j = 7; j >= 0; j--)
				W((m[n] >> j) & 1, 1);
	}
	W(14, 4); W(0, 2); W(4, 3); W(1, 3);              /* REPEAT_SHORT, 3 bits: dx 2, dy -1 */
	W(0, 4);                                          /* END */
	t = BuiltText();
	gDoc.figures = gFigures;
	gDoc.points = gPoints;
	gDoc.work = &gWork;
	CHECK(Mco4Decode(t, (UInt16)strlen(t), &gDoc) == MCO_OK);
	CHECK(gDoc.nFigures == 2 && gFigures[1].kind == MCO4_TEXT);
	CHECK(gPoints[gFigures[1].first].x == 4 && gPoints[gFigures[1].first].y == 3);
	CHECK(McoTxtDecode(gDoc.bytes + 1, gFigures[1].text, gFigures[1].textBits, runes, 8, &n) == MCO_OK);
	CHECK(n == 2 && runes[0] == 'H' && runes[1] == 'i');
	Mco4Free(&gDoc);
}

static void test_text(void)
{
	UInt16 n;
	UInt32 runes[8];
	int x0, x1, y0, y1, lx0, lx1;

	/* the stream TextFig makes decodes to its text */
	Blank(40, 10);
	TextFig(0, 0, 0, 7, 0, MCO4_NONE, "Hi\xc3\xa9");
	CHECK(McoTxtDecode(gDoc.bytes + 1, gDoc.figures[0].text, gDoc.figures[0].textBits, runes, 8, &n) == MCO_OK);
	CHECK(n == 3 && runes[0] == 'H' && runes[1] == 'i' && runes[2] == 0xE9);

	/* 1 px a cell, font 7: line box 9 px, capitals up to 5.4: the small font (capitals 5,
	   6 px), centred: rows 2..7 */
	Blank(40, 10);
	TextFig(0, 0, 0, 7, 0, MCO4_NONE, "Hi");
	CHECK(Mco4Render(&gDoc, gGrey, 40, 10, gFonts));
	CHECK(Extent(40, 10, 15, &x0, &x1, &y0, &y1));
	CHECK(x0 <= 2 && x1 < 20 && y0 >= 2 && y1 <= 7);
	lx0 = x0;
	lx1 = x1;
	/* right-aligned in the whole width: the same glyphs at the right */
	gDoc.figures[0].flag = 2;
	CHECK(Mco4Render(&gDoc, gGrey, 40, 10, gFonts));
	CHECK(Extent(40, 10, 15, &x0, &x1, &y0, &y1));
	CHECK(x1 >= 37 && x1 - x0 == lx1 - lx0);
	/* centred: as much room either side, give or take the glyphs' own margins */
	gDoc.figures[0].flag = 1;
	CHECK(Mco4Render(&gDoc, gGrey, 40, 10, gFonts));
	CHECK(Extent(40, 10, 15, &x0, &x1, &y0, &y1));
	CHECK(abs(x0 - (39 - x1)) <= 2);
	/* no fonts: a bar */
	CHECK(Mco4Render(&gDoc, gGrey, 40, 10, NULL));
	CHECK(Extent(40, 10, 15, &x0, &x1, &y0, &y1) && y1 - y0 <= 3 && x1 - x0 >= 20);

	/* 4 px a cell: line box 36 px, capitals up to 21.6: the large font three times (21)
	   beats the small four times (20) */
	Blank(40, 10);
	TextFig(0, 0, 0, 7, 0, MCO4_NONE, "l");
	CHECK(Mco4Render(&gDoc, gGrey, 160, 40, gFonts));
	CHECK(Extent(160, 40, 15, &x0, &x1, &y0, &y1));
	CHECK((x1 - x0 + 1) % 3 == 0 && (y1 - y0 + 1) % 3 == 0 && y0 >= 6);
	/* 0.7 px a cell: line box 6.3 px, too small for capitals of 3.8; the small font fits it */
	CHECK(Mco4Render(&gDoc, gGrey, 28, 7, gFonts));
	CHECK(Extent(28, 7, 15, &x0, &x1, &y0, &y1) && y1 - y0 <= 5 && x1 - x0 <= 3);

	/* half a pixel a cell: no font fits a 4.5 px line, so a bar */
	Blank(40, 10);
	TextFig(0, 0, 0, 7, 0, MCO4_NONE, "Hi");
	CHECK(Mco4Render(&gDoc, gGrey, 20, 5, gFonts));
	CHECK(Extent(20, 5, 15, &x0, &x1, &y0, &y1) && x1 - x0 >= 10);

	/* wrapped at the space in a 30-cell area: two lines, the fill two line boxes tall
	   (from the origin's centre, 2.5: rows 2..19, columns 2..31) */
	Blank(40, 30);
	TextFig(2, 2, 30, 7, 0, 1, "Hiya there");
	gDoc.figures[0].style.stroke = 0;           /* white text on the black fill */
	CHECK(Mco4Render(&gDoc, gGrey, 40, 30, gFonts));
	CHECK(Extent(40, 30, 15, &x0, &x1, &y0, &y1));
	CHECK(x0 == 2 && x1 == 31 && y0 == 2 && y1 == 19);
	gDoc.background = MCO4_NONE;
	CHECK(Mco4Render(&gDoc, gGrey, 40, 30, gFonts));
	CHECK(Extent(40, 30, 0, &x0, &x1, &y0, &y1) && y0 >= 3 && y0 < 9 && y1 > 12 && y1 <= 19 && x1 <= 31);

	/* a line feed starts a line; a word longer than the area is cut */
	Blank(40, 40);
	gDoc.background = MCO4_NONE;
	TextFig(0, 0, 0, 7, 0, MCO4_NONE, "a\nb");
	CHECK(Mco4Render(&gDoc, gGrey, 40, 40, gFonts));
	CHECK(Extent(40, 40, 15, &x0, &x1, &y0, &y1) && y0 < 9 && y1 > 9 && y1 < 18);
	Blank(40, 40);
	gDoc.background = MCO4_NONE;
	TextFig(0, 0, 6, 7, 0, MCO4_NONE, "WWWWWW");
	CHECK(Mco4Render(&gDoc, gGrey, 40, 40, gFonts));
	CHECK(Extent(40, 40, 15, &x0, &x1, &y0, &y1) && x1 < 7 + 8 && y1 > 18);
}

static void test_render(void)
{
	/* rect from cell 2 to 4 at 1 px a cell: corners at centres, so a fill covers
	   pixels 2..3 (centres 2.5, 3.5 inside [2.5, 4.5)); a 1-wide square-capped
	   stroke covers 2..4 */
	static const Int16 rect[] = { 2, 2, 4, 4, 2, 4 };
	static const Int16 line[] = { 0, 1, 5, 1 };
	static const Int16 dot[] = { 3, 3 };
	static const Int16 thin[] = { 1, 1, 4, 1, 2, 1 };
	static const Int16 at[] = { 1, 1 };
	static UInt16 px[4] = { 1, 0, 1, 1 };

	Blank(6, 6);
	Fig(MCO4_RECT, 1, MCO4_NONE, 1, 3, rect);
	ExpectPic("rect fill", 6, 6, "....../....../..##../..##../....../....../");
	Blank(6, 6);
	Fig(MCO4_RECT, MCO4_NONE, 1, 1, 3, rect);
	ExpectPic("rect stroke", 6, 6, "....../....../..###./..#.#./..###./....../");
	Blank(6, 6);
	gDoc.background = MCO4_NONE;
	Fig(MCO4_LINE, MCO4_NONE, 1, 1, 2, line);
	ExpectPic("line, no background", 6, 6, "      /######/      /      /      /      /");
	/* a dot 3 cells wide at 2 px a cell: a circle of radius 3 px about (7, 7) */
	Blank(6, 6);
	Fig(MCO4_DOT, MCO4_NONE, 1, 3, 1, dot);
	CHECK(Mco4Render(&gDoc, gGrey, 12, 12, gFonts));
	CHECK(gGrey[7 * 12 + 7] == 15 && gGrey[7 * 12 + 9] == 15 && gGrey[7 * 12 + 4] == 15);
	CHECK(gGrey[7 * 12 + 10] != 15 && gGrey[4 * 12 + 4] != 15 && gGrey[11 * 12 + 7] != 15);
	/* an ellipse thinner than half a cell is its chord */
	Blank(6, 3);
	Fig(MCO4_ELLIPSE, MCO4_NONE, 1, 1, 3, thin);
	ExpectPic("thin ellipse", 6, 3, "....../.####./....../");
	/* a 2 x 2 layer at (1, 1), one pixel transparent */
	Blank(4, 4);
	gDoc.layers[0].w = gDoc.layers[0].h = 2;
	gDoc.layers[0].hasTransparent = 1;
	gDoc.layers[0].transparent = 0;
	gDoc.layers[0].pixels = px;
	gDoc.nLayers = 1;
	Fig(MCO4_LAYER, MCO4_NONE, MCO4_NONE, 1, 1, at)->a = 0;
	ExpectPic("layer", 4, 4, "..../.#../.##./..../");
	gDoc.layers[0].pixels = NULL;
	gDoc.nLayers = 0;
}

/* The picture sent as channel data (0x14 and the body) must come back as the same text. */
static void SameAsData(const char *msg)
{
	static UInt8 body[600], data[700];
	static Char out[MCO_DATA_TEXT];
	Boolean good;
	UInt16 n = McoBase91(msg + 4, (UInt16)strlen(msg) - 4, body, sizeof(body), &good), len;

	CHECK(good);
	data[0] = 3;
	memcpy(data + 1, "Ann", 3);
	data[4] = 0x14;
	memcpy(data + 5, body, n);
	len = McoTextFromData(data, (UInt16)(n + 5), out, MCO_DATA_TEXT);
	if (strlen(msg) + 5 > MCO_DATA_TEXT) {
		CHECK(len == 0);
		return;
	}
	CHECK(len == strlen(msg) + 5 && memcmp(out, "Ann: ", 5) == 0 && memcmp(out + 5, msg, len - 5) == 0);
}

/* ---- the vectors ---- */

static long gTexts;

static const char *Name(UInt8 k);

/* A txt line: "<bits>:<hex>", decoded on its own; returns 1 if it matched. */
static int TxtLine(const char *path, long line, const char *msg, const char *status, const char *want)
{
	static UInt8 bytes[4096];
	static UInt32 runes[8192];
	static char got[65536];
	unsigned long bits = strtoul(msg, NULL, 10);
	const char *hex = strchr(msg, ':') + 1;
	size_t k, len = 0;
	UInt16 n;
	UInt8 why;

	for (k = 0; hex[2 * k] && hex[2 * k + 1]; k++) {
		unsigned v;

		sscanf(hex + 2 * k, "%2x", &v);
		bytes[k] = (UInt8)v;
	}
	why = McoTxtDecode(bytes, 0, bits, runes, 8192, &n);
	if (strcmp(status, Name(why)) != 0) {
		printf("FAIL %s line %ld (txt): got %s, upstream %s\n  %.200s\n", path, line, Name(why), status, msg);
		failures++;
		return 0;
	}
	if (why != MCO_OK)
		return 1;
	got[0] = 0;
	if (n == 0)
		strcpy(got, "-");
	for (k = 0; k < n && len < sizeof(got) - 16; k++)
		len += (size_t)snprintf(got + len, sizeof(got) - len, k ? ".%lx" : "%lx", (unsigned long)runes[k]);
	if (!want || strcmp(got, want) != 0) {
		printf("FAIL %s line %ld (txt): text differs\n  want %.300s\n  got  %.300s\n", path, line, want ? want : "(none)", got);
		failures++;
		return 0;
	}
	return 1;
}

static const char *Name(UInt8 k)
{
	switch (k) {
	case MCO_OK:        return "OK";
	case MCO_INVALID:   return "INVALID";
	case MCO_IM4:       return "UNSUPPORTED";
	case MCO_TOO_BIG:   return "TOO_BIG";
	case MCO_NOT_IMAGE: return "NOT_IMAGE";
	}
	return "?";
}

static void RunFile(const char *path, int verbose)
{
	FILE *f = fopen(path, "r");
	static char line[1 << 20];
	long n = 0, ok = 0, big = 0, bigDamaged = 0, longer = 0;

	if (!f) {
		printf("FAIL: can't open %s\n", path);
		failures++;
		return;
	}
	while (fgets(line, sizeof(line), f)) {
		char *kind = strtok(line, "\t\n"), *msg = strtok(NULL, "\t\n"), *status = strtok(NULL, "\t\n"),
		     *want = strtok(NULL, "\t\n");
		UInt8 got;

		if (!kind || kind[0] == '#' || !msg || !status)
			continue;
		n++;
		if (strcmp(kind, "txt") == 0) {
			gTexts += TxtLine(path, n, msg, status, want);
			continue;
		}
		gDoc.figures = gFigures;
		gDoc.points = gPoints;
		gDoc.work = &gWork;
		got = Mco4Decode(msg, (UInt16)strlen(msg), &gDoc);
		if (got == MCO_NOT_IMAGE && strlen(msg) > MCO_MAX_TEXT) {
			longer++;               /* past the longest text taken as a picture: no message is that long */
		} else if (got == MCO_TOO_BIG) {
			/* over this port's limits: fine for a damaged copy upstream rejects, or a big document */
			if (strcmp(status, "OK") == 0)
				big++;
			else if (strcmp(status, "INVALID") == 0)
				bigDamaged++;
			else {
				printf("FAIL %s line %ld: TOO_BIG, upstream %s\n", path, n, status);
				failures++;
			}
		} else if (strcmp(status, Name(got)) != 0) {
			printf("FAIL %s line %ld (%s): got %s, upstream %s\n  %.200s\n", path, n, kind, Name(got), status, msg);
			failures++;
		} else if (got == MCO_OK) {
			const char *mine = Dump(&gDoc);

			if (ok < 200)
				SameAsData(msg);

			if (!want || strcmp(mine, want) != 0) {
				printf("FAIL %s line %ld: documents differ\n  text %.300s\n  want %.600s\n  got  %.600s\n",
				       path, n, msg, want ? want : "(none)", mine);
				failures++;
			} else {
				ok++;
			}
			RenderAll(&gDoc);
		}
		Mco4Free(&gDoc);
		if (failures > 20)
			break;
	}
	fclose(f);
	if (verbose)
		printf("mco4: %s: %ld vectors, %ld documents matched, %ld texts matched, %ld over the limits "
		       "(%ld more damaged), %ld longer than a message\n", path, n, ok, gTexts, big, bigDamaged, longer);
}

#ifdef MCO4_COVER
extern unsigned long gMco4Cover[32];
#endif

/* ---- the encoder ---- */

static UInt32 gSeed = 1;

static UInt32 Rnd(UInt32 n)
{
	gSeed = gSeed * 1664525UL + 1013904223UL;
	return (UInt32)(((gSeed >> 8) & 0xFFFFFF) % n);
}

static Mco4Figure gEncFig[64];
static Mco4Point gEncPts[1024];

static Int16 Coord(Int16 size, Int16 m)
{
	switch (Rnd(6)) {
	case 0:  return (Int16)-m;                       /* the edges of the range */
	case 1:  return (Int16)(size + m - 1);
	default: return (Int16)Rnd((UInt32)size);
	}
}

/* A document of the kinds the sketch makes, at random. */
static void SketchDoc(Mco4Doc *d)
{
	static const UInt16 kSize[16] = { 2, 4, 8, 16, 32, 64, 16, 32, 8, 8, 16, 32, 64, 128, 256, 512 };
	UInt16 i, k, n, W, H, big, psize;
	Int16 mx, my;
	Mco4Figure *f;
	Mco4Point *p;

	memset(d, 0, sizeof(*d));
	d->figures = gEncFig;
	d->points = gEncPts;
	switch (Rnd(4)) {
	case 0:  W = 75; H = 55; break;
	case 1:  W = H = (UInt16)(1 + Rnd(64)); break;
	case 2:  W = (UInt16)(1 + Rnd(32)); H = (UInt16)(1 + Rnd(32)); break;
	default: W = (UInt16)(1 + Rnd(256)); H = (UInt16)(1 + Rnd(256)); break;
	}
	d->width = W;
	d->height = H;
	big = W > H ? W : H;
	mx = (Int16)((W + 7) / 8 < 1 ? 1 : ((W + 7) / 8 > 16 ? 16 : (W + 7) / 8));
	my = (Int16)((H + 7) / 8 < 1 ? 1 : ((H + 7) / 8 > 16 ? 16 : (H + 7) / 8));
	d->profile = (UInt8)Rnd(16);
	psize = kSize[d->profile];
	switch (Rnd(3)) {
	case 0:  d->background = (Int16)McoWhite(d->profile); break;
	case 1:  d->background = MCO4_NONE; break;
	default: d->background = (Int16)Rnd(psize); break;
	}
	n = (UInt16)Rnd(Rnd(4) ? 8 : 40);
	for (i = 0; i < n; i++) {
		f = &d->figures[d->nFigures];
		memset(f, 0, sizeof(*f));
		f->first = d->nPoints;
		p = &d->points[d->nPoints];
		f->style.fill = Rnd(2) ? MCO4_NONE : (Int16)Rnd(psize);
		f->style.stroke = Rnd(4) == 0 ? MCO4_NONE : (Int16)Rnd(psize);
		f->style.width = (UInt16)(Rnd(3) ? 1 + Rnd(3) : 1 + Rnd(big));
		if (f->style.width > big)
			f->style.width = big;
		switch (Rnd(5)) {
		case 0:
			f->kind = MCO4_DOT;
			f->count = 1;
			if (f->style.stroke == MCO4_NONE)
				f->style.stroke = 0;
			p[0].x = Coord((Int16)W, mx);
			p[0].y = Coord((Int16)H, my);
			break;
		case 1:
			f->kind = MCO4_LINE;
			f->count = 2;
			for (k = 0; k < 2; k++) {
				p[k].x = Coord((Int16)W, mx);
				p[k].y = Coord((Int16)H, my);
			}
			break;
		case 2:
		case 3:
			f->kind = Rnd(2) ? MCO4_RECT : MCO4_ELLIPSE;
			f->count = 3;
			for (k = 0; k < 2; k++) {
				p[k].x = Coord((Int16)W, mx);
				p[k].y = Coord((Int16)H, my);
			}
			switch (Rnd(3)) {
			case 0:  p[2].x = p[0].x; p[2].y = p[1].y; break;     /* the axis forms */
			case 1:  p[2].x = p[1].x; p[2].y = p[0].y; break;
			default: p[2].x = Coord((Int16)W, mx); p[2].y = Coord((Int16)H, my); break;
			}
			if ((p[0].x == p[1].x && p[0].y == p[1].y) || (p[0].x == p[2].x && p[0].y == p[2].y) ||
			    (p[1].x == p[2].x && p[1].y == p[2].y))
				continue;
			break;
		default:
			f->kind = MCO4_PATH;
			f->flag = (UInt8)Rnd(2);
			f->count = (UInt16)((f->flag ? 3 : 2) + Rnd(Rnd(3) ? 10 : 300));
			if (d->nPoints + f->count > 1024)
				continue;
			p[0].x = Coord((Int16)W, mx);
			p[0].y = Coord((Int16)H, my);
			for (k = 1; k < f->count; k++) {
				Int32 x, y, r = (Int32)(Rnd(3) ? 2 + Rnd(40) : 2);

				if (Rnd(8) == 0) {
					x = Coord((Int16)W, mx);         /* a jump: an escape */
					y = Coord((Int16)H, my);
				} else {
					x = p[k - 1].x + (Int32)Rnd((UInt32)(2 * r + 1)) - r;
					y = p[k - 1].y + (Int32)Rnd((UInt32)(2 * r + 1)) - r;
				}
				if (x < -mx) x = -mx;
				if (x >= W + mx) x = W + mx - 1;
				if (y < -my) y = -my;
				if (y >= H + my) y = H + my - 1;
				p[k].x = (Int16)x;
				p[k].y = (Int16)y;
			}
			break;
		}
		d->nPoints += f->count;
		d->nFigures++;
	}
}

/*
 * Random sketches, encoded and read back: the same document, and the encoder's
 * measure is its length. With list, prints "enc<TAB>text" lines for
 * tools/mco4_vectors (gen.dart check) instead. tests/mco4_encoded.tsv pins the
 * texts and what upstream's decoder made of them.
 */
static void test_encode(int list)
{
	static UInt8 body[8192];
	static char line[1 << 16];
	Mco4Doc d;
	FILE *pinned = list ? NULL : fopen("tests/mco4_encoded.tsv", "r");
	UInt16 len, i, k;
	long n, matched = 0;
	const char *t;

	gSeed = 4;
	if (!list && !pinned) {
		printf("FAIL: can't open tests/mco4_encoded.tsv\n");
		failures++;
	}
	for (n = 0; n < 600; n++) {
		SketchDoc(&d);
		len = Mco4Encode(&d, (UInt8)n, body, sizeof(body));
		CHECK(len > 1 && len == Mco4Encode(&d, 0, NULL, sizeof(body)));
		CHECK(Mco4Encode(&d, 0, body + 4096, (UInt16)(len - 1)) == 0);   /* a byte short: no */
		CHECK(body[0] == (UInt8)n);
		t = Base91Text(body, len);
		if (list) {
			printf("enc\t%s\n", t);
			continue;
		}
		/* the pinned line: the same text, and what upstream's decoder made of it */
		{
			char *kind = NULL, *msg = NULL, *status = NULL, *want = NULL;

			if (pinned && fgets(line, sizeof(line), pinned)) {
				kind = strtok(line, "\t\n");
				msg = strtok(NULL, "\t\n");
				status = strtok(NULL, "\t\n");
				want = strtok(NULL, "\t\n");
			}
			if (!kind || !msg || strcmp(msg, t) != 0) {
				printf("FAIL encode %ld: the text isn't the pinned one (regenerate tests/mco4_encoded.tsv"
				       " if the encoder changed on purpose)\n", n);
				failures++;
				continue;
			}
			if (!status || strcmp(status, "OK") != 0) {
				printf("FAIL encode %ld: upstream says %s\n", n, status ? status : "?");
				failures++;
				continue;
			}
			if (strlen(t) > MCO_MAX_TEXT)
				continue;                    /* longer than a message: upstream's word is all there is */
			gDoc.figures = gFigures;
			gDoc.points = gPoints;
			gDoc.work = &gWork;
			if (Mco4Decode(t, (UInt16)strlen(t), &gDoc) != MCO_OK) {
				printf("FAIL encode %ld: doesn't decode\n  %s\n", n, t);
				failures++;
				continue;
			}
			CHECK(gDoc.mode == 0 && gDoc.width == d.width && gDoc.height == d.height &&
			      gDoc.profile == d.profile && gDoc.background == d.background && gDoc.nFigures == d.nFigures);
			for (i = 0; i < d.nFigures && i < gDoc.nFigures; i++) {
				const Mco4Figure *a = &d.figures[i], *b = &gDoc.figures[i];

				CHECK(a->kind == b->kind && a->count == b->count && a->style.fill == b->style.fill &&
				      a->style.stroke == b->style.stroke && a->style.width == b->style.width &&
				      (a->kind != MCO4_PATH || a->flag == b->flag));
				for (k = 0; k < a->count && k < b->count; k++)
					CHECK(d.points[a->first + k].x == gDoc.points[b->first + k].x &&
					      d.points[a->first + k].y == gDoc.points[b->first + k].y);
			}
			if (!want || strcmp(Dump(&gDoc), want) != 0) {
				printf("FAIL encode %ld: read differently upstream\n  want %.300s\n  got  %.300s\n", n,
				       want ? want : "-", Dump(&gDoc));
				failures++;
			} else {
				matched++;
			}
			Mco4Free(&gDoc);
		}
	}
	if (pinned) {
		fclose(pinned);
		printf("mco4: %ld encoded sketches upstream reads, %ld of them short enough to read here too, and the same\n",
		       n, matched);
	}
}

/* distance from q to the line through a and b (to a, if they meet), in cells */
static double LineDist(Mco4Point a, Mco4Point b, Mco4Point q)
{
	double dx = b.x - a.x, dy = b.y - a.y, len = sqrt(dx * dx + dy * dy);

	if (len == 0)
		return sqrt((double)(q.x - a.x) * (q.x - a.x) + (double)(q.y - a.y) * (q.y - a.y));
	return fabs(dx * (q.y - a.y) - dy * (q.x - a.x)) / len;
}

static void test_simplify(void)
{
	static Mco4Point p[MCO4_SIMPLIFY_MAX + 10], orig[MCO4_SIMPLIFY_MAX + 10];
	UInt16 n, i, k, t, m;

	/* a straight stroke, with repeats: its ends */
	for (i = 0; i < 40; i++) {
		p[i].x = (Int16)(3 + i / 2);
		p[i].y = (Int16)(5 + i / 2);
	}
	CHECK(Mco4Simplify(p, 40, 2, NULL, NULL) == 2 && p[0].x == 3 && p[1].x == 22 && p[1].y == 24);
	/* an L keeps its corner */
	for (i = 0; i < 10; i++) {
		p[i].x = (Int16)i;
		p[i].y = 0;
		p[10 + i].x = 10;
		p[10 + i].y = (Int16)i;
	}
	CHECK(Mco4Simplify(p, 20, 2, NULL, NULL) == 3 && p[1].x == 10 && p[1].y == 0 && p[2].x == 10 && p[2].y == 9);
	/* a tap, a repeated tap, two points, a loop back to its start */
	p[0].x = p[0].y = 4;
	CHECK(Mco4Simplify(p, 1, 2, NULL, NULL) == 1);
	p[1] = p[0];
	CHECK(Mco4Simplify(p, 2, 2, NULL, NULL) == 1);
	p[1].x = 5;
	CHECK(Mco4Simplify(p, 2, 2, NULL, NULL) == 2);
	for (i = 0; i < 9; i++) {           /* a square, back where it began */
		static const Int16 sx[9] = { 0, 5, 10, 10, 10, 5, 0, 0, 0 }, sy[9] = { 0, 0, 0, 5, 10, 10, 10, 5, 0 };

		p[i].x = sx[i];
		p[i].y = sy[i];
	}
	CHECK(Mco4Simplify(p, 9, 2, NULL, NULL) == 5 && p[1].x == 10 && p[1].y == 0 && p[2].x == 10 && p[2].y == 10 && p[3].x == 0 &&
	      p[3].y == 10 && p[4].x == 0 && p[4].y == 0);
	/* over the limit: only the first MCO4_SIMPLIFY_MAX are read */
	for (i = 0; i < MCO4_SIMPLIFY_MAX + 10; i++) {
		p[i].x = (Int16)(i % 2 ? 0 : 100);
		p[i].y = (Int16)(i / 4);
	}
	CHECK(Mco4Simplify(p, MCO4_SIMPLIFY_MAX + 10, 2, NULL, NULL) <= MCO4_SIMPLIFY_MAX);
	/*
	 * random strokes, x stepping on so no point repeats: the ends kept, kept
	 * points in order, and every other point within tol/4 of the stretch it's in
	 */
	gSeed = 99;
	for (t = 0; t < 3000; t++) {
		UInt16 tol = (UInt16)(1 + Rnd(8));

		n = (UInt16)(1 + Rnd(120));
		p[0].x = (Int16)(Rnd(10) - 5);
		p[0].y = (Int16)Rnd(55);
		for (i = 1; i < n; i++) {
			Int16 r = Rnd(4) ? 1 : 4;

			p[i].x = (Int16)(p[i - 1].x + 1);
			p[i].y = (Int16)(p[i - 1].y + (Int16)Rnd((UInt32)(2 * r + 1)) - r);
		}
		memcpy(orig, p, n * sizeof(p[0]));
		m = Mco4Simplify(p, n, tol, NULL, NULL);
		CHECK(m >= 1 && m <= n && p[0].x == orig[0].x && p[0].y == orig[0].y &&
		      p[m - 1].x == orig[n - 1].x && p[m - 1].y == orig[n - 1].y);
		for (k = 1; k < m; k++)
			CHECK(p[k].x > p[k - 1].x);
		for (i = 0, k = 1; i < n && m > 1; i++) {
			while (k < m - 1 && p[k].x < orig[i].x)
				k++;
			if (orig[i].x == p[k].x || orig[i].x == p[k - 1].x) {
				CHECK(orig[i].y == (orig[i].x == p[k].x ? p[k].y : p[k - 1].y));   /* a kept point itself */
				continue;
			}
			if (LineDist(p[k - 1], p[k], orig[i]) > tol / 4.0 + 1e-9) {
				printf("FAIL simplify %u: point %u off by %.2f (tol %u)\n", t, i, LineDist(p[k - 1], p[k], orig[i]), tol);
				failures++;
				break;
			}
		}
	}
}

static double SegDist(Mco4Point a, Mco4Point b, Mco4Point q)
{
	double dx = b.x - a.x, dy = b.y - a.y, l = dx * dx + dy * dy;
	double u = l ? ((q.x - a.x) * dx + (q.y - a.y) * dy) / l : 0;

	u = u < 0 ? 0 : u > 1 ? 1 : u;
	dx = q.x - a.x - u * dx;
	dy = q.y - a.y - u * dy;
	return sqrt(dx * dx + dy * dy);
}

/* Whether kept is the stroke's points in order, ends and all, with every point left out within tol/4 of its segment. */
static int Follows(const Mco4Point *o, int n, const Mco4Point *kept, int m, UInt16 tol)
{
	static char at[2][MCO4_SIMPLIFY_MAX];
	int i, j, k, x;

	memset(at, 0, sizeof(at));
	if (kept[0].x != o[0].x || kept[0].y != o[0].y)
		return 0;
	at[0][0] = 1;
	for (k = 1; k < m; k++) {
		memset(at[k & 1], 0, sizeof(at[0]));
		for (j = 0; j < n; j++)
			for (i = j + 1; at[!(k & 1)][j] && i < n; i++) {
				if (o[i].x != kept[k].x || o[i].y != kept[k].y)
					continue;
				for (x = j + 1; x < i && SegDist(o[j], o[i], o[x]) <= tol / 4.0 + 1e-9; x++)
					;
				if (x == i)
					at[k & 1][i] = 1;
			}
	}
	return at[(m - 1) & 1][n - 1];
}

/* The bytes a picture of this one path takes. */
static UInt16 PathSize(const Mco4Doc *like, Mco4Point *p, UInt16 n)
{
	static Mco4Doc d;
	Mco4Figure f;
	UInt8 out[1024];

	d = *like;
	memset(&f, 0, sizeof(f));
	f.kind = MCO4_PATH;
	f.count = n;
	f.style.fill = MCO4_NONE;
	f.style.width = 1;
	d.figures = &f;
	d.points = p;
	d.nFigures = 1;
	d.nPoints = n;
	return Mco4Encode(&d, 0, out, sizeof(out));
}

/* Strokes as they're drawn: the fitted points follow the stroke as closely as the plain ones, in no more bytes. */
static void test_fit(void)
{
	static Mco4Fit work;
	static Mco4Doc d;
	Mco4Point o[MCO4_SIMPLIFY_MAX], p[MCO4_SIMPLIFY_MAX], q[MCO4_SIMPLIFY_MAX];
	UInt32 plain = 0, fitted = 0;
	UInt16 t, n, m, k, i, tol, a, b;

	d.width = 75;
	d.height = 55;
	d.profile = 8;
	d.background = MCO4_NONE;
	/* out along a line and back past the start: the tip stays */
	for (i = 0; i < 30; i++) {
		o[i].x = (Int16)(i < 20 ? 10 + i : 48 - i);
		o[i].y = 7;
	}
	for (k = 0; k < 2; k++) {
		memcpy(p, o, sizeof(p));
		m = Mco4Simplify(p, 30, 3, k ? &d : NULL, k ? &work : NULL);
		CHECK(m == 3 && p[1].x == 29 && p[2].x == 19);
	}
	/* a long straight line is still two points */
	for (i = 0; i < 75; i++) {
		p[i].x = (Int16)i;
		p[i].y = 20;
	}
	CHECK(Mco4Simplify(p, 75, 3, &d, &work) == 2 && p[1].x == 74);
	gSeed = 7;
	for (t = 0; t < 1500; t++) {
		double x = 15 + Rnd(45), y = 12 + Rnd(30), h = Rnd(628) / 100.0, w = 0, step = t & 1 ? 1 : 1.5;

		tol = (UInt16)(t % 3 ? 3 : 1 + Rnd(8));
		n = (UInt16)(t % 50 ? 10 + Rnd(100) : MCO4_SIMPLIFY_MAX);
		for (i = m = 0; i < n; i++) {
			o[m].x = (Int16)(x + 0.5);
			o[m].y = (Int16)(y + 0.5);
			if (!m || o[m].x != o[m - 1].x || o[m].y != o[m - 1].y)
				m++;
			w = w * 0.9 + ((double)Rnd(200) - 100) * 0.0009;
			h += w;
			x += step * cos(h);
			y += step * sin(h);
			if (x < 1 || x > 73 || y < 1 || y > 53)
				h += 1.2;
			x = x < 0 ? 0 : x > 74 ? 74 : x;
			y = y < 0 ? 0 : y > 54 ? 54 : y;
		}
		n = m;
		memcpy(p, o, sizeof(p));
		memcpy(q, o, sizeof(q));
		m = Mco4Simplify(p, n, tol, &d, &work);
		k = Mco4Simplify(q, n, tol, NULL, NULL);
		CHECK(Follows(o, n, p, m, tol));
		CHECK(Follows(o, n, q, k, tol));
		if (m < 2 || k < 2)
			continue;
		a = PathSize(&d, p, m);
		b = PathSize(&d, q, k);
		CHECK(a && b && a <= b);
		if (tol == 3) {
			fitted += a;
			plain += b;
		}
	}
	printf("mco4: fitted strokes %lu bytes, plain %lu\n", (unsigned long)fitted, (unsigned long)plain);
	CHECK(fitted * 100 < plain * 92);
}

int main(int argc, char **argv)
{
	if (argc > 1 && strcmp(argv[1], "--encoded") == 0) {
		gCap = 4096;
		gOut = malloc(gCap);
		test_encode(1);
		return failures != 0;
	}
	gCap = 4096;
	gOut = malloc(gCap);
	gFonts[0] = LoadFont("resources/smallfont.nfnt");
	gFonts[1] = LoadFont("resources/largefont.nfnt");
	test_render();
	test_text();
	test_repeat_text();
	test_encode(0);
	test_simplify();
	test_fit();
	RunFile(argc > 1 ? argv[1] : "tests/mco4_vectors.tsv", 1);
	printf("mco4: %ld renders\n", gRendered);
#ifdef MCO4_COVER
	{
		int k;

		for (k = 0; k < 32; k++)
			printf("%s%d:%lu", k ? " " : "cover ", k, gMco4Cover[k]);
		printf("\n");
	}
#endif
	if (failures) {
		printf("mco4: %d failures\n", failures);
		return 1;
	}
	printf("mco4: all tests passed\n");
	return 0;
}
