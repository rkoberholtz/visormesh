#include <PalmOS.h>
#include "../resources.h"
#include "draw.h"
#include "text.h"
#include "field_font.h"

/* In the second code segment: see sections.h for the rules. */


static Int16 StdWidth(Char c) VM_SECT2;
static void MakeFieldFont(void) VM_SECT2;

static MemHandle gFontH = 0;
static UInt8    *gFieldFont = NULL;
UInt16 gUiFontHeight = VM_SMALL_FONT_HEIGHT;

static void MakeFieldFont(void)
{
	MemHandle h = DmGetResource('NFNT', LargeFontRes);
	const UInt8 *std, *app;
	FontID old;
	UInt16 size;

	if (!h)
		return;
	app = (const UInt8 *)MemHandleLock(h);
	old = FntSetFont(stdFont);
	std = (const UInt8 *)FntGetFontPtr();
	FntSetFont(old);
	size = VmFieldFont(std, app, NULL, 0);
	gFieldFont = MemPtrNew(size);
	if (gFieldFont && (VmFieldFont(std, app, gFieldFont, size) == 0 ||
	                   FntDefineFont(vmFieldFont, (FontPtr)gFieldFont) != errNone)) {
		MemPtrFree(gFieldFont);
		gFieldFont = NULL;
	}
	MemHandleUnlock(h);
	DmReleaseResource(h);
}

FontID UiFieldFont(void)
{
	return gFieldFont ? vmFieldFont : stdFont;
}

void UiFieldSetFont(FormType *form, UInt16 fieldId)
{
	FldSetFont(FrmGetObjectPtr(form, FrmGetObjectIndex(form, fieldId)), UiFieldFont());
}

Err UiFontInit(Boolean large)
{
	if (gFontH)
		return errNone;
	if (!gFieldFont)
		MakeFieldFont();
	gFontH = DmGetResource('NFNT', large ? LargeFontRes : SmallFontRes);
	if (!gFontH)
		return DmGetLastErr();
	gUiFontHeight = large ? VM_LARGE_FONT_HEIGHT : VM_SMALL_FONT_HEIGHT;
	gTxtLarge = large;
	return FntDefineFont(vmSmallFont, (FontPtr)MemHandleLock(gFontH));
}

/* FntDefineFont replaces the font at that ID; the old resource is released after. */
Err UiFontSetLarge(Boolean large)
{
	MemHandle old = gFontH;
	Err err;

	gFontH = 0;
	err = UiFontInit(large);
	if (err != errNone) {
		gFontH = old;
		return err;
	}
	if (old) {
		MemHandleUnlock(old);
		DmReleaseResource(old);
	}
	return errNone;
}

void UiFontRelease(void)
{
	if (gFontH) {
		MemHandleUnlock(gFontH);
		DmReleaseResource(gFontH);
		gFontH = 0;
	}
	if (gFieldFont) {
		MemPtrFree(gFieldFont);
		gFieldFont = NULL;
	}
}

void DrawSection(const Char *label, Coord x0, Coord y, Coord width)
{
	Char rule = GLYPH_RULE;
	FontID old = FntSetFont(vmSmallFont);
	Coord ruleW = FntCharWidth(rule);
	Coord labelW = FntCharsWidth(label, StrLen(label));
	Coord x = x0;
	UInt16 i;

	for (i = 0; i < 2; i++, x += ruleW)
		WinDrawChars(&rule, 1, x, y);
	x += 2;
	WinDrawChars(label, StrLen(label), x, y);
	for (x += labelW + 2; x + ruleW <= x0 + width; x += ruleW)
		WinDrawChars(&rule, 1, x, y);
	FntSetFont(old);
}

/* 2 px of black either side and 1 px above and below: inverted 4x6 text smears with less. */
#define CHIP_PAD_X 2
#define CHIP_PAD_Y 1
#define CHIP_RIGHT 152     /* lists are 153 wide, then the scroll bar */

Coord ChipWidth(const Char *text)
{
	return FntCharsWidth(text, StrLen(text)) + 2 * CHIP_PAD_X;
}

Coord DrawChip(const Char *text, Coord x, Coord y)
{
	Int16 len = StrLen(text), textW = FntCharsWidth(text, len), room = CHIP_RIGHT - x - 2 * CHIP_PAD_X;
	Coord w = textW;
	Char ell = GLYPH_ELLIPSIS;
	RectangleType r;
	Boolean cut = textW > room, fits;

	if (cut) {
		textW = room - FntCharWidth(ell);
		FntCharsInWidth(text, &textW, &len, &fits);
		w = textW + FntCharWidth(ell);
	}
	w += 2 * CHIP_PAD_X;
	RctSetRectangle(&r, x, y, w, FntLineHeight() + 2 * CHIP_PAD_Y);
	WinDrawRectangle(&r, 0);
	WinDrawInvertedChars(text, len, x + CHIP_PAD_X, y + CHIP_PAD_Y);
	if (cut)
		WinDrawInvertedChars(&ell, 1, x + CHIP_PAD_X + textW, y + CHIP_PAD_Y);
	return w;
}

Coord DrawCut(const Char *text, Coord x, Coord y, Coord maxW)
{
	Int16 w = maxW;
	Int16 len = StrLen(text);
	Boolean fits;
	Char ell = GLYPH_ELLIPSIS;

	if (FntCharsWidth(text, len) <= maxW) {
		WinDrawChars(text, len, x, y);
		return FntCharsWidth(text, len);
	}
	w = maxW - FntCharWidth(ell);
	FntCharsInWidth(text, &w, &len, &fits);
	WinDrawChars(text, len, x, y);
	WinDrawChars(&ell, 1, x + w, y);
	return w + FntCharWidth(ell);
}

Coord DrawWrap(const Char *text, Coord x, Coord y, Coord maxW)
{
	UInt16 n;

	while (*text) {
		n = FntWordWrap(text, maxW);
		if (n == 0)
			break;
		WinDrawChars(text, n, x, y);
		text += n;
		y += VM_ROW_H;
	}
	return y;
}

Coord DrawRight(const Char *text, Coord xRight, Coord y)
{
	UInt16 len = StrLen(text);
	Coord x = xRight - FntCharsWidth(text, len);

	WinDrawChars(text, len, x, y);
	return x;
}

static Int16 StdWidth(Char c)
{
	FontID old = FntSetFont(stdFont);
	Int16 w = FntCharWidth(c);

	FntSetFont(old);
	return w;
}

void UiCutName(const Char *name, Coord maxW, Char *out, UInt16 size)
{
	TxtMark marks[32];
	UInt16 n;

	TxtTitle(name, maxW, StdWidth, StdWidth, out, size, marks, sizeof(marks) / sizeof(marks[0]), &n);
}
