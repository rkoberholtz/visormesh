/*
 * MCOimg pictures in a conversation (mco_view.h).
 */
#include <PalmOS.h>
#include "mcoimg.h"
#include "ui/emoji.h"
#include "mco_view.h"

static UInt8   Decode(UInt32 uid, const Char *text, UInt16 len, UInt16 *known) VM_SECT6;
static UInt16  Lookup(UInt32 uid, const Char *text, UInt16 len) VM_SECT6;
static Int16   Cached(UInt16 known, const Char *text, UInt16 len) VM_SECT6;
static UInt16  Scale(UInt16 w, UInt16 h, Coord maxW, Coord maxH) VM_SECT6;
static void    DrawGreys(const UInt8 *grey, UInt16 w, UInt16 h, UInt16 s, Coord x, Coord y, Coord top, Coord bottom) VM_SECT6;
static void    LabelOf(UInt16 known, Char *out) VM_SECT6;

#define KNOWN_MAX   48       /* messages remembered (about a screenful of transcript, and then some) */
#define CACHE_MAX   4        /* pictures whose greys are kept */
#define INLINE_H    64       /* tallest a picture is scaled to in the transcript */
#define BIG_W       150      /* the enlarged view's picture area */
#define BIG_H       140
#define CLEAR       0xFF     /* a transparent pixel in the greys */

#define ST_TEXT     0        /* not a picture: its text is drawn */
#define ST_PICTURE  1
#define ST_IM4      2        /* the rest can only be named */
#define ST_BIG      3
#define ST_MEMORY   4

typedef struct {
	UInt32 uid;
	UInt16 w, h;
	UInt8  state;
} Known;

typedef struct {
	UInt32 uid;
	UInt16 w, h;
	UInt8 *grey;             /* w * h greys, 0 white .. 15 black, or CLEAR */
	UInt32 used;             /* for dropping the least recently drawn */
} Picture;

static Known   gKnown[KNOWN_MAX];
static UInt16  gKnownCount, gKnownNext;
static Picture gCache[CACHE_MAX];
static UInt32  gTick;

/* What message uid is: decodes it, keeps its greys if it's a picture. Returns its state. */
static UInt8 Decode(UInt32 uid, const Char *text, UInt16 len, UInt16 *known)
{
	Known *k;
	McoWork *work = NULL;
	McoInfo info;
	UInt16 *px = NULL, *tmp = NULL, i, oldest = 0;
	UInt8 *grey = NULL, kind;
	UInt32 n;

	*known = gKnownNext;
	k = &gKnown[gKnownNext];
	gKnownNext = (gKnownNext + 1) % KNOWN_MAX;
	if (gKnownCount < KNOWN_MAX)
		gKnownCount++;
	k->uid = uid;
	k->w = k->h = 0;
	k->state = ST_TEXT;

	kind = McoKind(text, len);
	if (kind == MCO_IM4) {
		k->state = ST_IM4;
		return k->state;
	}
	if (kind != MCO_OK)
		return k->state;
	work = MemPtrNew(sizeof(McoWork));
	if (!work) {
		k->state = ST_MEMORY;
		return k->state;
	}
	kind = McoProbe(text, len, &info, work);
	if (kind == MCO_TOO_BIG) {
		k->state = ST_BIG;
		k->w = info.width;
		k->h = info.height;
	} else if (kind == MCO_OK) {
		n = (UInt32)info.width * info.height;
		px = MemPtrNew(n * sizeof(UInt16));
		tmp = MemPtrNew(n * sizeof(UInt16));
		grey = MemPtrNew(n);
		if (!px || !tmp || !grey) {
			k->state = ST_MEMORY;
		} else if (McoDecode(text, len, &info, px, tmp, (UInt16)n, work) == MCO_OK) {
			for (i = 0; i < n; i++)
				grey[i] = info.hasTransparent && px[i] == info.transparent ? CLEAR : McoGrey(info.profile, px[i]);
			k->state = ST_PICTURE;
			k->w = info.width;
			k->h = info.height;
			for (i = 1; i < CACHE_MAX; i++)
				if (gCache[i].used < gCache[oldest].used)
					oldest = i;
			if (gCache[oldest].grey)
				MemPtrFree(gCache[oldest].grey);
			gCache[oldest].uid = uid;
			gCache[oldest].w = info.width;
			gCache[oldest].h = info.height;
			gCache[oldest].grey = grey;
			gCache[oldest].used = ++gTick;
			grey = NULL;
		}
	}
	if (grey)
		MemPtrFree(grey);
	if (tmp)
		MemPtrFree(tmp);
	if (px)
		MemPtrFree(px);
	MemPtrFree(work);
	return k->state;
}

/* Message uid's entry in gKnown, decoding it the first time. */
static UInt16 Lookup(UInt32 uid, const Char *text, UInt16 len)
{
	UInt16 i;

	for (i = 0; i < gKnownCount; i++)
		if (gKnown[i].uid == uid)
			return i;
	Decode(uid, text, len, &i);
	return i;
}

/* The cache slot with a picture's greys, decoding it again if it was dropped; -1 if it can't be. */
static Int16 Cached(UInt16 known, const Char *text, UInt16 len)
{
	UInt32 uid = gKnown[known].uid;
	Int16 i;

	if (gKnown[known].state != ST_PICTURE)
		return -1;
	for (i = 0; i < CACHE_MAX; i++)
		if (gCache[i].grey && gCache[i].uid == uid) {
			gCache[i].used = ++gTick;
			return i;
		}
	gKnown[known].uid = 0;               /* the new entry replaces this one */
	if (Decode(uid, text, len, &known) != ST_PICTURE)
		return -1;
	for (i = 0; i < CACHE_MAX; i++)
		if (gCache[i].grey && gCache[i].uid == uid)
			return i;
	return -1;
}

/* The largest whole-pixel scale that fits maxW x maxH, at least 1. */
static UInt16 Scale(UInt16 w, UInt16 h, Coord maxW, Coord maxH)
{
	UInt16 sw = maxW > 0 ? (UInt16)maxW / w : 0, sh = maxH > 0 ? (UInt16)maxH / h : 0;
	UInt16 s = sw < sh ? sw : sh;

	return s ? s : 1;
}

/*
 * Draws the picture at scale s with its top left at (x, y), but only its
 * scaled rows top..bottom-1, as runs of one grey per picture row.
 */
static void DrawGreys(const UInt8 *grey, UInt16 w, UInt16 h, UInt16 s, Coord x, Coord y, Coord top, Coord bottom)
{
	IndexedColorType index[16];
	RGBColorType rgb;
	RectangleType r;
	UInt16 py, px, run, g;
	Coord y0, y1;
	const UInt8 *row;

	for (g = 0; g < 16; g++) {
		rgb.index = 0;
		rgb.r = rgb.g = rgb.b = (UInt8)(255 - g * 17);
		index[g] = WinRGBToIndex(&rgb);
	}
	if (bottom > (Coord)(h * s))
		bottom = h * s;
	WinPushDrawState();
	for (py = top / s; py < h && (Coord)(py * s) < bottom; py++) {
		y0 = py * s < top ? top : py * s;
		y1 = (py + 1) * s > bottom ? bottom : (py + 1) * s;
		row = grey + (UInt32)py * w;
		for (px = 0; px < w; px += run) {
			for (run = 1; px + run < w && row[px + run] == row[px]; run++)
				;
			if (row[px] == CLEAR)
				continue;
			WinSetForeColor(index[row[px]]);
			RctSetRectangle(&r, x + px * s, y + y0, run * s, y1 - y0);
			WinDrawRectangle(&r, 0);
		}
	}
	WinPopDrawState();
}

static void LabelOf(UInt16 known, Char *out)
{
	switch (gKnown[known].state) {
	case ST_IM4:
		StrCopy(out, "[IM4 image]");
		break;
	case ST_BIG:
		StrPrintF(out, "[image %ux%u, too big]", gKnown[known].w, gKnown[known].h);
		break;
	default:
		StrCopy(out, "[image: out of memory]");
		break;
	}
}

UInt16 McoViewRows(UInt32 uid, const Char *text, UInt16 len, Coord maxW, Coord rowH)
{
	UInt16 k, s;

	if (McoKind(text, len) == MCO_NOT_IMAGE)       /* most messages: no lookup */
		return 0;
	k = Lookup(uid, text, len);
	if (gKnown[k].state == ST_TEXT)
		return 0;
	if (gKnown[k].state != ST_PICTURE)
		return 1;
	s = Scale(gKnown[k].w, gKnown[k].h, maxW, INLINE_H);
	return (UInt16)((gKnown[k].h * s + rowH - 1) / rowH);
}

Boolean McoViewIsPicture(UInt32 uid, const Char *text, UInt16 len)
{
	return McoKind(text, len) == MCO_OK && gKnown[Lookup(uid, text, len)].state == ST_PICTURE;
}

void McoViewDrawSlice(UInt32 uid, const Char *text, UInt16 len, UInt16 slice, Coord x, Coord y,
                      Coord maxW, Coord rowH)
{
	UInt16 k = Lookup(uid, text, len), s;
	Int16 c;
	Char label[32];

	if (gKnown[k].state == ST_TEXT)
		return;
	c = Cached(k, text, len);
	if (c < 0) {
		if (slice == 0) {
			LabelOf(k, label);
			WinDrawChars(label, StrLen(label), x, y + 1);
		}
		return;
	}
	s = Scale(gCache[c].w, gCache[c].h, maxW, INLINE_H);
	DrawGreys(gCache[c].grey, gCache[c].w, gCache[c].h, s, x, y - (Coord)(slice * rowH),
	          slice * rowH, (slice + 1) * rowH);
}

Boolean McoViewShow(UInt32 uid, const Char *text, UInt16 len)
{
	UInt16 k = Lookup(uid, text, len), s, w, h, err;
	Int16 c = Cached(k, text, len);
	UInt32 depth, depths, want = 4;
	Boolean switched = false;
	RectangleType box, save;
	WinHandle under = NULL;

	if (c < 0)
		return false;
	w = gCache[c].w;
	h = gCache[c].h;
	s = Scale(w, h, BIG_W, BIG_H);
	/* 16 greys for this, if the screen isn't already at them (the map does the same) */
	WinScreenMode(winScreenModeGet, NULL, NULL, &depth, NULL);
	if (depth < 4 && WinScreenMode(winScreenModeGetSupportedDepths, NULL, NULL, &depths, NULL) == errNone &&
	    (depths & (1UL << (want - 1))) && WinScreenMode(winScreenModeSet, NULL, NULL, &want, NULL) == errNone)
		switched = true;
	RctSetRectangle(&box, (160 - w * s) / 2 - 3, (160 - h * s) / 2 - 3, w * s + 6, h * s + 6);
	RctSetRectangle(&save, box.topLeft.x - 3, box.topLeft.y - 3, box.extent.x + 6, box.extent.y + 6);
	if (switched)
		WinEraseWindow();               /* the new depth starts blank; the form is redrawn after */
	else
		under = WinSaveBits(&save, &err);
	WinEraseRectangle(&box, 0);
	WinDrawRectangleFrame(dialogFrame, &box);
	DrawGreys(gCache[c].grey, w, h, s, box.topLeft.x + 3, box.topLeft.y + 3, 0, h * s);
	WaitForTap();
	if (switched)
		WinScreenMode(winScreenModeSet, NULL, NULL, &depth, NULL);
	if (under)
		WinRestoreBits(under, save.topLeft.x, save.topLeft.y);
	else
		FrmUpdateForm(FrmGetActiveFormID(), frmRedrawUpdateCode);
	return true;
}

void McoViewFlush(void)
{
	UInt16 i;

	for (i = 0; i < CACHE_MAX; i++) {
		if (gCache[i].grey)
			MemPtrFree(gCache[i].grey);
		gCache[i].grey = NULL;
		gCache[i].used = 0;
	}
	gKnownCount = gKnownNext = 0;
}

const Char *McoViewLabel(const Char *text, UInt16 len)
{
	switch (McoKind(text, len)) {
	case MCO_OK:  return "[image]";
	case MCO_IM4: return "[IM4 image]";
	}
	return NULL;
}
