/*
 * Host-side tests for the MCOimg v4 decoder (src/mco4.c). Run with `make test`.
 *
 * tests/mco4_vectors.tsv comes from upstream's own Dart codec
 * (tools/mco4_vectors/gen.dart): documents its encoder wrote and damaged
 * copies of them, each with what its decoder made of it. Every line must
 * come out the same here: the same failure, or the same document.
 * An optional second argument names a bigger vector file (an offline run).
 */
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

/* "im4:" and the Base91 of the gBuilt bytes */
static const char *BuiltText(void)
{
	static const char a[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789!#$%&()*+,./:;<=>?@[]^_`{|}~\"";
	static char out[1024];
	UInt32 b = 0, n = 0, v, i, len = (gBuiltBits + 7) / 8;
	size_t o = 4;

	memcpy(out, "im4:", 4);
	for (i = 0; i < len; i++) {
		b |= (UInt32)gBuilt[i] << n;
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

int main(int argc, char **argv)
{
	gCap = 4096;
	gOut = malloc(gCap);
	gFonts[0] = LoadFont("resources/smallfont.nfnt");
	gFonts[1] = LoadFont("resources/largefont.nfnt");
	test_render();
	test_text();
	test_repeat_text();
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
