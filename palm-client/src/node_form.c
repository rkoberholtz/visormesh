/*
 * Node: this radio's details, the link (USB / serial), connect/disconnect,
 * settings and sending an advert.
 */
#include <PalmOS.h>
#include "resources.h"
#include "protocol.h"
#include "transport.h"
#include "session.h"
#include "app.h"
#include "screen_fmt.h"
#include "node_form.h"
#include "ui/draw.h"

/* In the fourth code segment: see sections.h for the rules. */
static void SetLabel(FormType *form, UInt16 id, const Char *text) VM_SECT4;
static Int16 StdWidth(Char c) VM_SECT4;
static void SetName(FormType *form, const Char *name) VM_SECT4;
static void FormatFreq(Char *out, UInt32 kHz) VM_SECT4;
static void FormatBandwidth(Char *out, UInt32 hz) VM_SECT4;
static void ShowRadioInfo(FormType *form) VM_SECT4;
static void DrawClockLine(void) VM_SECT4;
static void ShowStatus(const Char *text) VM_SECT4;
static void ConnectOrDisconnect(FormType *form) VM_SECT4;
static void SendAdvert(void) VM_SECT4;

#define NAME_W         108   /* from the labels' x, 50, to the edge */
#define VM_LABEL_CHARS 22    /* the info labels in the .rcp are padded to this width */

/* Replaces a label's text, truncated to the width reserved for it in the .rcp. */
static void SetLabel(FormType *form, UInt16 id, const Char *text)
{
	Char buf[VM_LABEL_CHARS + 1];
	UInt16 index = FrmGetObjectIndex(form, id);
	Boolean visible = FrmVisible(form);

	StrNCopy(buf, text, VM_LABEL_CHARS);
	buf[VM_LABEL_CHARS] = 0;
	if (visible)
		FrmHideObject(form, index);
	FrmCopyLabel(form, id, buf);
	if (visible)
		FrmShowObject(form, index);
}

static Int16 StdWidth(Char c)
{
	FontID old = FntSetFont(stdFont);
	Int16 w = FntCharWidth(c);

	FntSetFont(old);
	return w;
}

/* The radio's name, cut with an ellipsis to fit. The label can't draw emoji: each is a space. */
static void SetName(FormType *form, const Char *name)
{
	Char buf[VM_LABEL_CHARS + 1];
	TxtMark marks[VM_LABEL_CHARS];
	UInt16 n;

	TxtTitle(name, NAME_W, StdWidth, StdWidth, buf, sizeof(buf), marks, VM_LABEL_CHARS, &n);
	SetLabel(form, MainNameLabel, buf);
}

/* Formats e.g. 869618 kHz as "869.618 MHz" and 62500 Hz as "62.5" (kHz), without floating point. */
static void FormatFreq(Char *out, UInt32 kHz)
{
	StrPrintF(out, "%lu.%03lu MHz", kHz / 1000, kHz % 1000);
}

static void FormatBandwidth(Char *out, UInt32 hz)
{
	if (hz % 1000)
		StrPrintF(out, "%lu.%lu", hz / 1000, (hz % 1000) / 100);
	else
		StrPrintF(out, "%lu", hz / 1000);
}

static void ShowRadioInfo(FormType *form)
{
	const VmDeviceInfo *dev = SessionDevice();
	const VmSelfInfo *self = SessionSelf();
	Char buf[40], bw[12];

	if (!SessionIsConnected()) {
		SetLabel(form, MainNameLabel, "Not connected");
		SetLabel(form, MainFreqLabel, "-");
		SetLabel(form, MainModeLabel, "-");
		SetLabel(form, MainPowerLabel, "-");
		SetLabel(form, MainFirmwareLabel, "-");
		CtlSetLabel(FrmGetObjectPtr(form, FrmGetObjectIndex(form, MainConnectButton)), "Connect");
		return;
	}
	SetName(form, self->name);
	FormatFreq(buf, self->freqKHz);
	SetLabel(form, MainFreqLabel, buf);
	FormatBandwidth(bw, self->bwHz);
	StrPrintF(buf, "BW %s SF%u CR%u", bw, self->sf, self->cr);
	SetLabel(form, MainModeLabel, buf);
	StrPrintF(buf, "%d dBm (max %u)", (Int16)self->txPowerDbm, self->maxTxPowerDbm);
	SetLabel(form, MainPowerLabel, buf);
	StrPrintF(buf, "%s (%u)", dev->version, dev->fwVerCode);
	SetLabel(form, MainFirmwareLabel, buf);
	CtlSetLabel(FrmGetObjectPtr(form, FrmGetObjectIndex(form, MainConnectButton)), "Disconnect");
}

/*
 * Clock check, in the UI font, under the radio details:
 *   Visor 11/1 17:02 (UTC-5:00)
 *   Radio 11/1 22:02 UTC, sys 300
 * "sys" is Palm OS's own minutes-west-of-GMT preference (the offset's default).
 */
static void DrawClockLine(void)
{
	DateTimeType dt;
	RectangleType r;
	ScrTime t;
	Char line[SCR_LINE];
	UInt32 rt = SessionIsConnected() ? SessionRadioTime() : 0;      /* offline it would be a guess */
	FontID old = FntSetFont(vmSmallFont);

	RctSetRectangle(&r, 0, 104, 160, 20);
	WinEraseRectangle(&r, 0);
	TimSecondsToDateTime(TimGetSeconds(), &dt);
	t.month = (UInt8)dt.month;
	t.day = (UInt8)dt.day;
	t.hour = (UInt8)dt.hour;
	t.minute = (UInt8)dt.minute;
	ScrVisorClock(line, &t, SessionUtcOffset());
	DrawCut(line, 5, 105, 155);
	if (rt) {
		TimSecondsToDateTime(rt + 2082844800UL, &dt);
		t.month = (UInt8)dt.month;
		t.day = (UInt8)dt.day;
		t.hour = (UInt8)dt.hour;
		t.minute = (UInt8)dt.minute;
	}
	ScrRadioClock(line, rt ? &t : NULL, (Int32)(rt - SessionNow()));
	DrawCut(line, 5, 105 + VM_ROW_H, 155);
	FntSetFont(old);
}

static FormType *gStatusForm;

static void ShowStatus(const Char *text)
{
	SetLabel(gStatusForm, MainNameLabel, text);
}

static void ConnectOrDisconnect(FormType *form)
{
	Char msg[40];
	Err err;

	if (SessionIsConnected()) {
		SessionDisconnect();
		ShowRadioInfo(form);
		DrawClockLine();
		return;
	}
	gStatusForm = form;
	err = AppConnect(ShowStatus, true);
	ShowRadioInfo(form);
	DrawClockLine();
	if (err != errNone) {
		AppErrorText(err, msg);
		SetLabel(form, MainNameLabel, msg);
	}
}

static void SendAdvert(void)
{
	UInt16 choice;
	Char msg[40];
	Err err;

	if (!SessionIsConnected()) {
		FrmCustomAlert(SettingsErrorAlert, "Connect to the radio first.", "", "");
		return;
	}
	choice = FrmAlert(AdvertAlert);       /* 0 zero-hop, 1 flood, 2 cancel */
	if (choice > 1)
		return;
	err = SessionSendAdvert(choice == 1);
	if (err != errNone) {
		AppErrorText(err, msg);
		FrmCustomAlert(SettingsErrorAlert, msg, "", "");
	}
}

Boolean NodeFormHandleEvent(EventType *event)
{
	FormType *form = FrmGetActiveForm();

	switch (event->eType) {
	case frmOpenEvent: {
		UInt32 port = TransportGetPort();
		UInt16 link = port == VM_PORT_USB ? MainUsbPush : port == VM_PORT_SBLORA ? MainSlotPush : MainSerialPush;

		FrmSetControlGroupSelection(form, MainLinkGroup, link);
		ShowRadioInfo(form);
		FrmDrawForm(form);
		DrawClockLine();
		return true;
	}
	case frmUpdateEvent:
		ShowRadioInfo(form);
		if (event->data.frmUpdate.updateCode == frmRedrawUpdateCode)
			FrmDrawForm(form);
		DrawClockLine();
		return true;

	case ctlSelectEvent:
		switch (event->data.ctlSelect.controlID) {
		case MainSerialPush:
		case MainUsbPush:
		case MainSlotPush:
			/* Changing the link drops any open connection; it applies on the next Connect. */
			if (SessionIsConnected()) {
				SessionDisconnect();
				ShowRadioInfo(form);
			}
			switch (event->data.ctlSelect.controlID) {
			case MainUsbPush:  TransportSetPort(VM_PORT_USB); break;
			case MainSlotPush: TransportSetPort(VM_PORT_SBLORA); break;
			default:           TransportSetPort(VM_PORT_SERIAL); break;
			}
			AppSavePrefs();
			return true;
		case MainConnectButton:
			ConnectOrDisconnect(form);
			return true;
		case MainSettingsButton:
			if (SessionIsConnected())
				FrmGotoForm(SettingsForm);
			else
				FrmCustomAlert(SettingsErrorAlert, "Connect to the radio first.", "", "");
			return true;
		case MainAdvertButton:
			SendAdvert();
			return true;
		case MainStatsButton:
			FrmGotoForm(StatsForm);
			return true;
		case MainDoneButton:
			FrmGotoForm(HomeForm);
			return true;
		}
		break;
	default:
		break;
	}
	return false;
}
