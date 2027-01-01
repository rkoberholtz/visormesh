/* The My Position dialog (position.h). */
#include <PalmOS.h>
#include "resources.h"
#include "session.h"
#include "app.h"
#include "pos_fmt.h"
#include "position.h"

/* In an extra code segment (VM_SECT6): see sections.h for the rules. */
static void *Obj(FormType *form, UInt16 id) VM_SECT6;
static void SetField(FormType *form, UInt16 id, const Char *text) VM_SECT6;
static const Char *FieldText(FormType *form, UInt16 id) VM_SECT6;
static Boolean Read(FormType *form, UInt16 id, Int32 max, Int32 *v) VM_SECT6;
static Boolean Save(FormType *form) VM_SECT6;

static Boolean gPicking = false;
static Boolean gShare;            /* the checkbox, kept while picking */

static void *Obj(FormType *form, UInt16 id)
{
	return FrmGetObjectPtr(form, FrmGetObjectIndex(form, id));
}

/* Before the form is drawn. */
static void SetField(FormType *form, UInt16 id, const Char *text)
{
	MemHandle h = MemHandleNew(StrLen(text) + 1);

	if (!h)
		return;
	StrCopy(MemHandleLock(h), text);
	MemHandleUnlock(h);
	FldSetTextHandle(Obj(form, id), h);      /* deleting the form frees it */
}

static const Char *FieldText(FormType *form, UInt16 id)
{
	const Char *t = FldGetTextPtr(Obj(form, id));

	return t ? t : "";
}

/* *v comes in as the radio has it, and stays so if that's still what the field shows. */
static Boolean Read(FormType *form, UInt16 id, Int32 max, Int32 *v)
{
	Char was[VM_POS_TEXT];
	const Char *t = FieldText(form, id);

	VmPosFormat(was, *v);
	return StrCompare(t, was) == 0 || VmPosParse(t, max, v);
}

/* True if the radio has what the form says; otherwise it has said why not. */
static Boolean Save(FormType *form)
{
	const VmSelfInfo *self = SessionSelf();
	Int32 lat = self->latE6, lon = self->lonE6;
	Boolean share = CtlGetValue(Obj(form, PositionShareCheck)) != 0;
	Char msg[48];
	Err err;

	if (!*FieldText(form, PositionLatField) && !*FieldText(form, PositionLonField)) {
		lat = lon = 0;
	} else if (!Read(form, PositionLatField, VM_LAT_MAX, &lat)) {
		FrmCustomAlert(SettingsErrorAlert, "Latitude is a number from -90 to 90, such as 39.9526.", "", "");
		return false;
	} else if (!Read(form, PositionLonField, VM_LON_MAX, &lon)) {
		FrmCustomAlert(SettingsErrorAlert, "Longitude is a number from -180 to 180, such as -75.1652.", "", "");
		return false;
	}
	/* the radio would advertise 0, 0 */
	if (share && lat == 0 && lon == 0) {
		FrmCustomAlert(SettingsErrorAlert, "There's no position to send in adverts. Enter one, or turn that off.", "", "");
		return false;
	}
	err = SessionSetPosition(lat, lon, share);
	if (err == errNone)
		return true;
	AppErrorText(err, msg);
	FrmCustomAlert(SettingsErrorAlert, msg, "", "");
	return false;
}

void PositionDialog(const Int32 *at)
{
	const VmSelfInfo *self = SessionSelf();
	FormType *prev, *form;
	Char text[VM_POS_TEXT];
	UInt16 button;
	Int32 lat, lon;

	if (!SessionIsConnected()) {
		FrmCustomAlert(SettingsErrorAlert, "Connect to the radio first (Node).", "", "");
		if (gPicking && FrmGetActiveFormID() == MapForm)
			FrmUpdateForm(MapForm, frmRedrawUpdateCode);     /* without the prompt */
		gPicking = false;
		return;
	}
	gPicking = false;
	lat = at ? at[0] : self->latE6;
	lon = at ? at[1] : self->lonE6;
	prev = FrmGetActiveForm();
	form = FrmInitForm(PositionForm);
	FrmSetActiveForm(form);
	if (at || lat || lon) {
		VmPosFormat(text, lat);
		SetField(form, PositionLatField, text);
		VmPosFormat(text, lon);
		SetField(form, PositionLonField, text);
	}
	CtlSetValue(Obj(form, PositionShareCheck), at ? gShare : self->advertLocPolicy != 0);
	FrmSetFocus(form, FrmGetObjectIndex(form, PositionLatField));
	do {
		button = FrmDoDialog(form);
	} while (button == PositionOKButton && !Save(form));
	gShare = CtlGetValue(Obj(form, PositionShareCheck)) != 0;
	FrmDeleteForm(form);
	FrmSetActiveForm(prev);
	gPicking = button == PositionMapButton;
	if (FrmGetActiveFormID() == MapForm)
		FrmUpdateForm(MapForm, frmRedrawUpdateCode);
	else if (gPicking)
		FrmGotoForm(MapForm);
}

Boolean PositionPicking(void)
{
	return gPicking;
}

void PositionPickEnd(void)
{
	gPicking = false;
}
