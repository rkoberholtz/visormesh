/*
 * The module's Welcome app: the Visor runs it from the module's flash when
 * the module goes in (its database name, CardWelcome, is what the OS looks
 * for). It installs VisorMesh into memory if need be and opens it. The rules
 * are in install_core.h. It's marked hidden (installer.def), to keep it out of
 * the launcher, where it looks like a second VisorMesh.
 *
 * VisorMesh can't run from the module itself: its interrupt handler would go
 * away with the module.
 */
#include <PalmOS.h>
#include "../src/hs_card.h"
#include "install_core.h"
#include "ids.h"

#define APP_CREATOR   'VMsh'
#define APP_NAME      "VisorMesh"
#define STORED_TYPE   'VMap'           /* as make_rom.py stores it */
#define COPY_NAME     "VisorMesh-copying"
#define TEMP_NAME     "VisorMesh-temp"  /* for HsDatabaseCopy's own use */
#define SPARE_BYTES   0x10000UL        /* left free after installing */
#define MIN_ROM       sysMakeROMVersion(3, 5, 0, sysROMStageRelease, 0)

/* A database of VisorMesh's with this type on this card. */
static Boolean FindOn(UInt32 type, UInt16 wantCard, LocalID *id, UInt16 *version)
{
	DmSearchStateType state;
	Boolean first = true;
	UInt16 card;
	LocalID found;

	while (DmGetNextDatabaseByTypeCreator(first, &state, type, APP_CREATOR, false, &card, &found) == errNone) {
		first = false;
		if (card != wantCard)
			continue;
		if (DmDatabaseInfo(card, found, NULL, NULL, version, NULL, NULL, NULL, NULL, NULL, NULL,
		                   NULL, NULL) != errNone)
			return false;
		*id = found;
		return true;
	}
	return false;
}

Boolean InsFindApp(LocalID *id, UInt16 *version)
{
	return FindOn(sysFileTApplication, 0, id, version);
}

Boolean InsFindSource(LocalID *id, UInt16 *version)
{
	return FindOn(STORED_TYPE, hsCardSlot, id, version);
}

Boolean InsDropUnfinished(void)
{
	LocalID id;

	if ((id = DmFindDatabase(0, COPY_NAME)) != 0 && DmDeleteDatabase(0, id) != errNone)
		return false;
	if ((id = DmFindDatabase(0, TEMP_NAME)) != 0 && DmDeleteDatabase(0, id) != errNone)
		return false;
	return true;
}

Boolean InsRoom(LocalID source)
{
	UInt32 total, freeBytes;

	return DmDatabaseSize(hsCardSlot, source, NULL, &total, NULL) == errNone &&
	       MemCardInfo(0, NULL, NULL, NULL, NULL, NULL, NULL, &freeBytes) == errNone &&
	       freeBytes >= total + SPARE_BYTES;
}

Boolean InsCopy(LocalID source, LocalID *copy)
{
	return HsDatabaseCopy(hsCardSlot, source, 0, COPY_NAME, 0, TEMP_NAME, copy) == errNone &&
	       (*copy = DmFindDatabase(0, COPY_NAME)) != 0;
}

static Boolean SameResource(DmOpenRef a, DmOpenRef b, UInt16 i)
{
	UInt32 type;
	UInt16 id, j;
	MemHandle ha, hb;
	Boolean same = false;

	if (DmResourceInfo(a, i, &type, &id, NULL) != errNone)
		return false;
	j = DmFindResource(b, type, id, NULL);
	if (j == (UInt16)-1)
		return false;
	ha = DmGetResourceIndex(a, i);
	hb = DmGetResourceIndex(b, j);
	if (ha && hb) {
		UInt32 size = MemHandleSize(ha);

		if (MemHandleSize(hb) == size) {
			same = MemCmp(MemHandleLock(ha), MemHandleLock(hb), (Int32)size) == 0;
			MemHandleUnlock(ha);
			MemHandleUnlock(hb);
		}
	}
	if (ha)
		DmReleaseResource(ha);
	if (hb)
		DmReleaseResource(hb);
	return same;
}

Boolean InsSame(LocalID source, LocalID copy)
{
	DmOpenRef a = DmOpenDatabase(hsCardSlot, source, dmModeReadOnly);
	DmOpenRef b = DmOpenDatabase(0, copy, dmModeReadOnly);
	UInt16 i, n;
	Boolean same = false;

	if (a && b) {
		n = DmNumResources(a);
		same = n > 0 && DmNumResources(b) == n;
		for (i = 0; same && i < n; i++)
			same = SameResource(a, b, i);
	}
	if (b)
		DmCloseDatabase(b);
	if (a)
		DmCloseDatabase(a);
	return same;
}

Boolean InsDelete(LocalID id)
{
	AlmSetAlarm(0, id, 0, 0, true);     /* its background check; the new one sets its own */
	return DmDeleteDatabase(0, id) == errNone;
}

Boolean InsFinish(LocalID copy)
{
	UInt32 type = sysFileTApplication;
	UInt16 attr;

	if (DmDatabaseInfo(0, copy, NULL, &attr, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL) != errNone)
		return false;
	attr = (attr & ~dmHdrAttrReadOnly) | dmHdrAttrBackup;
	return DmSetDatabaseInfo(0, copy, APP_NAME, &attr, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
	                         &type, NULL) == errNone;
}

void InsNotify(LocalID id)
{
	UInt32 result;

	SysAppLaunch(0, id, 0, sysAppLaunchCmdSyncNotify, NULL, &result);
}

static void ShowBusy(void)
{
	WinEraseWindow();
	FntSetFont(boldFont);
	WinDrawChars("VisorMesh", 9, 8, 60);
	FntSetFont(stdFont);
	WinDrawChars("Starting from the module...", 27, 8, 76);
}

UInt32 PilotMain(UInt16 cmd, MemPtr cmdPBP, UInt16 launchFlags)
{
	UInt32 rom, version;
	LocalID app;
	UInt8 result;
	const Char *why;

	if (cmd != sysAppLaunchCmdNormalLaunch)
		return errNone;
	FtrGet(sysFtrCreator, sysFtrNumROMVersion, &rom);
	if (rom < MIN_ROM || FtrGet(hsFtrCreator, hsFtrIDVersion, &version) != errNone)
		return sysErrRomIncompatible;
	ShowBusy();
	result = InstallRun(&app);
	switch (result) {
	case INS_CURRENT:
	case INS_INSTALLED:
		why = NULL;
		break;
	case INS_NO_SOURCE:
		why = "The module has no VisorMesh on it. Write it again with VM Updater.";
		break;
	case INS_NO_ROOM:
		why = "There isn't enough free memory. Delete something, then take the module out and put it back.";
		break;
	case INS_MISMATCH:
		why = "The copy didn't match the module's. Take the module out, put it back and try again.";
		break;
	default:
		why = "The copy failed. Take the module out, reset the Visor, then put it back.";
		break;
	}
	if (why)
		FrmCustomAlert(app ? InsOldAlert : InsFailAlert, why, "", "");
	if (app)
		SysUIAppSwitch(0, app, sysAppLaunchCmdNormalLaunch, NULL);
	return errNone;
}
