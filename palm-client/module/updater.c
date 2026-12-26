/*
 * Writes the module image into the SB-LoRa's flash. HotSynced like any app;
 * the image is in its own RomI resources (tools/make_rom.py). It can be
 * deleted afterwards. The write sequence is in rom_write.c.
 *
 * The Visor may have the module mounted while its flash is erased, so from
 * the first write to the reset nothing here may look for a database or handle
 * events, and the reset always follows, as in Handspring's Card Updater.
 */
#include <PalmOS.h>
#include "../src/hs_card.h"
#include "rom_write.h"
#include "ids.h"

#define IMAGE_TYPE    'RomI'
#define INFO_TYPE     'RomC'
#define FIRST_ID      1000
#define HDR_OFFSET    0x08000000UL     /* make_rom.py's HDR_OFFSET */
#define MIN_BATTERY   20               /* percent, unless it's on power */
#define MIN_ROM       sysMakeROMVersion(3, 5, 0, sysROMStageRelease, 0)
#define TEXT_LEN      48
#define BAR_X         8
#define BAR_Y         122
#define BAR_W         144

typedef struct {        /* the RomC resource */
	UInt32 size;
	UInt16 crc;
	UInt16 version;
} ImageInfo;

static ImageInfo gImage;
static MemHandle gPiece;

const UInt8 *RomLock(UInt16 piece)
{
	gPiece = DmGet1Resource(IMAGE_TYPE, FIRST_ID + piece);
	return gPiece ? MemHandleLock(gPiece) : NULL;
}

void RomUnlock(UInt16 piece)
{
	MemHandleUnlock(gPiece);
	DmReleaseResource(gPiece);
}

void RomProgress(UInt16 percent)
{
	RectangleType r;

	EvtResetAutoOffTimer();
	r.topLeft.x = BAR_X;
	r.topLeft.y = BAR_Y;
	r.extent.x = BAR_W;
	r.extent.y = 8;
	WinDrawRectangleFrame(simpleFrame, &r);
	r.extent.x = BAR_W * percent / 100;
	WinDrawRectangle(&r, 0);
}

static void Line(Int16 y, const Char *text)
{
	WinDrawChars(text, StrLen(text), BAR_X, y);
}

/* The version number is major * 10000 + minor * 100 + patch (the Makefile). */
static void VersionText(Char *out, UInt16 v)
{
	StrIToA(out, v / 10000);
	StrCat(out, ".");
	StrIToA(out + StrLen(out), v / 100 % 100);
	if (v % 100) {
		StrCat(out, ".");
		StrIToA(out + StrLen(out), v % 100);
	}
}

static Boolean LoadInfo(void)
{
	MemHandle h = DmGet1Resource(INFO_TYPE, FIRST_ID);

	if (!h)
		return false;
	MemMove(&gImage, MemHandleLock(h), sizeof(gImage));
	MemHandleUnlock(h);
	DmReleaseResource(h);
	return true;
}

/* A HotSync that went wrong would show here, before anything is erased. */
static Boolean ImageWhole(void)
{
	UInt32 left = gImage.size, n;
	UInt16 crc = 0, piece = 0;
	const UInt8 *p;
	Boolean fits;

	while (left) {
		n = left < ROM_CHUNK ? left : ROM_CHUNK;
		p = RomLock(piece);
		if (!p)
			return false;
		fits = MemHandleSize(gPiece) == n;
		if (fits)
			crc = Crc16CalcBlock((MemPtr)p, (UInt16)n, crc);
		RomUnlock(piece++);
		if (!fits)
			return false;
		left -= n;
	}
	return crc == gImage.crc;
}

/* Finds the module's flash. Returns NULL, or what's wrong. */
static const Char *FindFlash(UInt32 *cs0)
{
	UInt32 version, size;
	UInt8 installed = 0;
	UInt16 id[2];

	if (FtrGet(hsFtrCreator, hsFtrIDVersion, &version) != errNone)
		return "This isn't a Handspring Visor.";
	if (HsCardAttrGet(hsCardSlot, hsCardAttrHwInstalled, &installed) != errNone || !installed)
		return "There's no module in the slot.";
	if (HsCardAttrGet(hsCardSlot, hsCardAttrCsBase, cs0) != errNone ||
	    HsCardAttrGet(hsCardSlot, hsCardAttrCsSize, &size) != errNone || size < ROM_MAX_SIZE)
		return "The slot's address space isn't set up.";
	if (!SbFlashId(*cs0, id))
		return "The module's flash didn't answer. Is it an SB-LoRa rev 2, with JP2 bridged?";
	return NULL;
}

/* Why the module can't be written now, or NULL. */
static const Char *Problem(UInt32 *cs0)
{
	const Char *why = FindFlash(cs0);
	UInt32 logical;
	UInt8 percent;
	Boolean plugged;

	if (why)
		return why;
	if (HsCardAttrGet(hsCardSlot, hsCardAttrLogicalBase, &logical) == errNone && *cs0 - logical != HDR_OFFSET)
		return "The slot's base address isn't the one this image was made for.";
	SysBatteryInfo(false, NULL, NULL, NULL, NULL, &plugged, &percent);
	if (percent < MIN_BATTERY && !plugged)
		return "The batteries are too low. Put in fresh ones first.";
	if (!ImageWhole())
		return "This copy of VM Updater is damaged. HotSync it again.";
	return NULL;
}

static void DrawInfo(void)
{
	Char text[TEXT_LEN];
	UInt32 cs0, v;
	UInt16 version;
	const Char *why = FindFlash(&cs0);

	Line(20, "Puts VisorMesh on an SB-LoRa");
	Line(31, "module, so it installs and opens");
	Line(42, "when the module goes in.");
	StrCopy(text, "This image: ");
	VersionText(text + StrLen(text), gImage.version);
	Line(60, text);
	StrCopy(text, "On the module: ");
	if (why)
		StrCat(text, "not found");
	else if (RomPresent(cs0, &version))
		VersionText(text + StrLen(text), version);
	else
		StrCat(text, "nothing");
	Line(71, text);
	if (why)
		return;
	if (HsCardAttrGet(hsCardSlot, hsCardAttrAccessTime, &v) == errNone) {
		StrCopy(text, "Slot access time: ");
		StrIToA(text + StrLen(text), (Int32)v);
		StrCat(text, " ns");
		Line(89, text);
	}
	if (HsCardAttrGet(hsCardSlot, hsCardAttrLogicalBase, &v) == errNone) {
		StrCopy(text, "Slot base: ");
		StrIToH(text + StrLen(text), v);
		Line(100, text);
	}
}

/* VisorMesh may have left its interrupt handler in the slot, to wake for messages. */
static void SlotQuiet(void)
{
	UInt32 none = 0;
	UInt8 off = false;

	HsCardAttrSet(hsCardSlot, hsCardAttrIntEnable, &off);
	HsCardAttrSet(hsCardSlot, hsCardAttrPwrHandler, &none);
	HsCardAttrSet(hsCardSlot, hsCardAttrEvtHandler, &none);
	HsCardAttrSet(hsCardSlot, hsCardAttrIntHandler, &none);
}

static void WriteModule(void)
{
	UInt32 cs0, at;
	UInt8 result;
	Char where[12];
	const Char *why = Problem(&cs0), *what;

	if (why) {
		FrmCustomAlert(UpdStopAlert, why, "", "");
		return;
	}
	if (FrmAlert(UpdConfirmAlert) != 0)
		return;
	why = FindFlash(&cs0);       /* it could have been pulled while the alert was up */
	if (why) {
		FrmCustomAlert(UpdStopAlert, why, "", "");
		return;
	}
	SlotQuiet();
	result = RomWrite(cs0, gImage.size, &at);
	switch (result) {
	case ROM_OK:
		FrmAlert(UpdOkAlert);
		break;
	case ROM_BAD_IMAGE:
	case ROM_LOCKED:
		FrmCustomAlert(UpdStopAlert, result == ROM_LOCKED ? "The flash is write-protected. The Visor will reset."
		                                                  : "The image is damaged. The Visor will reset.", "", "");
		break;
	default:
		what = result == ROM_ERASE ? "erasing" : result == ROM_PROGRAM ? "programming" : "checking";
		StrIToH(where, at);
		FrmCustomAlert(UpdBadAlert, what, where, "");
		break;
	}
	SysReset();
}

static Boolean UpdHandleEvent(EventType *e)
{
	switch (e->eType) {
	case frmOpenEvent:
		FrmDrawForm(FrmGetActiveForm());
		DrawInfo();
		return true;
	case frmUpdateEvent:
		FrmDrawForm(FrmGetActiveForm());
		DrawInfo();
		return true;
	case ctlSelectEvent:
		if (e->data.ctlSelect.controlID == UpdWriteButton) {
			WriteModule();
			return true;
		}
		if (e->data.ctlSelect.controlID == UpdDoneButton) {
			EventType stop;

			MemSet(&stop, sizeof(stop), 0);
			stop.eType = appStopEvent;
			EvtAddEventToQueue(&stop);
			return true;
		}
		break;
	default:
		break;
	}
	return false;
}

UInt32 PilotMain(UInt16 cmd, MemPtr cmdPBP, UInt16 launchFlags)
{
	EventType e;
	Err err;
	UInt32 rom;

	if (cmd != sysAppLaunchCmdNormalLaunch)
		return errNone;
	FtrGet(sysFtrCreator, sysFtrNumROMVersion, &rom);
	if (rom < MIN_ROM)
		return sysErrRomIncompatible;
	if (!LoadInfo())
		return dmErrResourceNotFound;
	FrmGotoForm(UpdForm);
	do {
		EvtGetEvent(&e, evtWaitForever);
		if (SysHandleEvent(&e) || MenuHandleEvent(NULL, &e, &err))
			continue;
		if (e.eType == frmLoadEvent) {
			FormType *frm = FrmInitForm(e.data.frmLoad.formID);

			FrmSetActiveForm(frm);
			FrmSetEventHandler(frm, UpdHandleEvent);
			continue;
		}
		FrmDispatchEvent(&e);
	} while (e.eType != appStopEvent);
	FrmCloseAllForms();
	return errNone;
}
