#include <PalmOS.h>
#include "resources.h"
#include "transport.h"
#include "session.h"
#include "app.h"
#include "utc.h"
#include "utc_form.h"
#include "sounds.h"
#include "mutes.h"
#include "scopes.h"
#include "pins.h"

VmConv  gAppConv;
Boolean gAppAutoConnectTried = false;

typedef struct {
	UInt16 version;
	UInt32 port;       /* VM_PORT_USB, VM_PORT_SERIAL or VM_PORT_SBLORA */
	Int16  utcOffset;  /* local minus UTC, minutes, or VM_UTC_UNKNOWN */
} AppPrefs;

void AppOpenConversation(const VmConv *conv)
{
	gAppConv = *conv;
	FrmGotoForm(ConvoForm);
}

void AppLoadPrefs(void)
{
	AppPrefs prefs;
	UInt16 size = sizeof(prefs);
	UInt32 base, csSize;

	SoundsLoad();
	MutesLoad();
	ScopesLoad();
	PinsLoad();
	if (PrefGetAppPreferences(VM_CREATOR, VM_PREFS_ID, &prefs, &size, true) != noPreferenceFound &&
	    size == sizeof(prefs) && (prefs.version == VM_PREFS_VERSION || prefs.version == 2)) {
		/*
		 * Slot only while the OS reports a module: with the slot empty, the
		 * first bus read at csSlot0 is a bus error that resets the Visor, and
		 * the Home form auto-connects at launch. SbSlotState doesn't touch the
		 * bus. The closed-app check needs Slot restored to use the module.
		 */
		if (prefs.port != VM_PORT_SBLORA || SbSlotState(&base, &csSize) == SB_SLOT_READY)
			TransportSetPort(prefs.port);
		SessionSetUtcOffset(UtcFromPrefs(prefs.version, prefs.utcOffset));
		return;
	}
	SessionSetUtcOffset(VM_UTC_UNKNOWN);     /* AppConnect asks */
}

void AppSavePrefs(void)
{
	AppPrefs prefs;

	prefs.version = VM_PREFS_VERSION;
	prefs.port = TransportGetPort();
	prefs.utcOffset = SessionUtcOffset();
	PrefSetAppPreferences(VM_CREATOR, VM_PREFS_ID, VM_PREFS_VERSION, &prefs, sizeof(prefs), true);
}

void AppErrorText(Err err, Char *out)
{
	if (err == vmErrNoReply)
		StrCopy(out, "No reply from radio.");
	else if (err == vmErrRadio)
		StrCopy(out, "Radio returned error.");
	else if (err == vmErrBadReply)
		StrCopy(out, "Bad reply from radio.");
	else if (err == vmErrTooLong)
		StrCopy(out, "Message too long.");
	else if (err == serErrNotOpen)
		StrCopy(out, "Not connected.");
	else if (err == vmErrDamaged)
		SessionListLost(out);
	else if (err == memErrNotEnoughSpace)
		StrCopy(out, "Not enough memory.");
	else if (err == vmErrNoModule)
		StrCopy(out, "No module in the slot.");
	else if (err == vmErrCancelled)
		StrCopy(out, "Connect stopped.");
	else if (err == vmErrLoginFailed)
		StrCopy(out, "Login refused: wrong password?");
	else
		StrPrintF(out, "Error 0x%x.", err);
}

Err AppConnect(AppStatusFn status, Boolean quiet)
{
	Char msg[40];
	Err err;

	if (SessionIsConnected())
		return errNone;
	UtcEnsure();      /* if cancelled, connect anyway: the radio's clock is left alone */
	if (status)
		status("Connecting...");
	err = SessionConnect();
	if (err != errNone && err != vmErrCancelled && !quiet) {
		AppErrorText(err, msg);
		FrmCustomAlert(SettingsErrorAlert, msg, "", "");
	}
	return err;
}

void AppAbout(void)
{
	const VmDeviceInfo *d = SessionDevice();
	Char text[120];
	MemHandle h = DmGetResource('tver', 1);

	StrCopy(text, "VisorMesh ");
	if (h) {
		StrCat(text, MemHandleLock(h));
		MemHandleUnlock(h);
		DmReleaseResource(h);
	}
	StrCat(text, "\nA MeshCore client for the Handspring Visor.\n\n");
	if (SessionIsConnected()) {
		StrCat(text, "Radio: ");
		StrCat(text, d->version);
		StrCat(text, ", ");
		StrCat(text, d->buildDate);
		StrCat(text, "\nCompanion protocol ");
		StrIToA(text + StrLen(text), d->fwVerCode);
	} else {
		StrCat(text, "Radio: not connected");
	}
	FrmCustomAlert(AboutAlert, text, "", "");
}
