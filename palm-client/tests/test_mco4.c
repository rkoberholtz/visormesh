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
	case MCO4_TEXT:
		Put("T %d %d ", p[0].x, p[0].y);
		if (f->a)
			Put("%d", f->a);
		else
			Put("-");
		Put(" %d %d ", f->b, f->flag);
		break;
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
		CHECK(Mco4Render(d, gGrey, w, h));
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

	CHECK(Mco4Render(&gDoc, gGrey, w, h));
	got = Pic(w, h);
	if (strcmp(got, want) != 0) {
		printf("FAIL render %s\n  want %s\n  got  %s\n", name, want, got);
		failures++;
	}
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
	CHECK(Mco4Render(&gDoc, gGrey, 12, 12));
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
	long n = 0, ok = 0, text = 0, big = 0, bigDamaged = 0, longer = 0;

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
		gDoc.figures = gFigures;
		gDoc.points = gPoints;
		gDoc.work = &gWork;
		got = Mco4Decode(msg, (UInt16)strlen(msg), &gDoc);
		if (got == MCO_NOT_IMAGE && strlen(msg) > MCO_MAX_TEXT) {
			longer++;               /* past the longest text taken as a picture: no message is that long */
		} else if (strcmp(status, "TEXT") == 0) {
			text++;                 /* a text figure's MCOtxt failed upstream: not read here */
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
		printf("mco4: %s: %ld vectors, %ld documents matched, %ld with unread text, %ld over the limits "
		       "(%ld more damaged), %ld longer than a message\n", path, n, ok, text, big, bigDamaged, longer);
}

#ifdef MCO4_COVER
extern unsigned long gMco4Cover[32];
#endif

int main(int argc, char **argv)
{
	gCap = 4096;
	gOut = malloc(gCap);
	test_render();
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
