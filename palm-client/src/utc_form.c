/* The Time Zone dialog (utc_form.h). */
#include <PalmOS.h>
#include "resources.h"
#include "session.h"
#include "app.h"
#include "utc.h"
#include "utc_form.h"

static FieldType *Field(FormType *form) VM_SECT3;
static Boolean Read(FormType *form, Int16 *minutes) VM_SECT3;
static Boolean HandleEvent(EventType *event) VM_SECT3;

static FieldType *Field(FormType *form)
{
	return FrmGetObjectPtr(form, FrmGetObjectIndex(form, UtcOffsetField));
}

static Boolean Read(FormType *form, Int16 *minutes)
{
	const Char *s = FldGetTextPtr(Field(form));

	return s && UtcParse(s, minutes);
}

/* Keeps the dialog open on OK until the offset makes sense. */
static Boolean HandleEvent(EventType *event)
{
	Int16 minutes;

	if (event->eType != ctlSelectEvent || event->data.ctlSelect.controlID != UtcOKButton ||
	    Read(FrmGetActiveForm(), &minutes))
		return false;
	FrmCustomAlert(NoteAlert, "Enter hours from -12 to 14, e.g. -5 or 5.5.", "", "");
	return true;
}

Boolean UtcEnsure(void)
{
	FormType *prev, *form;
	Char text[VM_UTC_TEXT];
	Int16 minutes;
	Boolean ok;

	if (SessionUtcOffset() != VM_UTC_UNKNOWN)
		return true;
	prev = FrmGetActiveForm();
	form = FrmInitForm(UtcForm);
	FrmSetActiveForm(form);
	FrmSetEventHandler(form, HandleEvent);
	UtcFormat(text, UtcSuggest((Int32)PrefGetPreference(prefMinutesWestOfGMT)));
	if (text[0])
		FldInsert(Field(form), text, StrLen(text));
	FrmSetFocus(form, FrmGetObjectIndex(form, UtcOffsetField));
	ok = FrmDoDialog(form) == UtcOKButton && Read(form, &minutes);
	FrmDeleteForm(form);
	FrmSetActiveForm(prev);
	if (ok) {
		SessionSetUtcOffset(minutes);
		AppSavePrefs();
	}
	return ok;
}
