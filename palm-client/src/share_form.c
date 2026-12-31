/*
 * Telemetry sharing dialogs (share_form.h). The radio-wide modes go out with
 * SET_OTHER_PARAMS (SessionSetTelemetryModes). A contact's permissions are
 * bits in its flags on the radio; the Visor doesn't keep a contact's path,
 * so the flags are changed on the radio's own record: GET_CONTACT_BY_KEY,
 * then the same record back as ADD_UPDATE_CONTACT with new flags.
 */
#include <PalmOS.h>
#include "resources.h"
#include "protocol.h"
#include "session.h"
#include "contacts.h"
#include "app.h"
#include "share_form.h"

/* In an extra code segment (VM_SECT6): see sections.h for the rules. */
static void *Obj(FormType *form, UInt16 id) VM_SECT6;
static void Error(const Char *msg) VM_SECT6;
static void ErrorFor(Err err) VM_SECT6;
static Boolean Connected(void) VM_SECT6;
static UInt8 Mode(UInt8 modes, UInt16 kind) VM_SECT6;
static Err WriteFlags(const UInt8 *pubKey, UInt8 mask, UInt8 bits) VM_SECT6;

#define KINDS 3     /* base, location, environment: the rows of both dialogs, in this order */

static void *Obj(FormType *form, UInt16 id)
{
	return FrmGetObjectPtr(form, FrmGetObjectIndex(form, id));
}

static void Error(const Char *msg)
{
	FrmCustomAlert(SettingsErrorAlert, msg, "", "");
}

static void ErrorFor(Err err)
{
	Char msg[48];

	AppErrorText(err, msg);
	Error(msg);
}

static Boolean Connected(void)
{
	if (SessionIsConnected())
		return true;
	Error("Connect to the radio first (Node).");
	return false;
}

/* One kind's VM_TELEM_* from the packed modes; kind 0 base, 1 location, 2 environment. */
static UInt8 Mode(UInt8 modes, UInt16 kind)
{
	return (UInt8)((modes >> (2 * kind)) & 3);
}

void ShareRadioDialog(void)
{
	FormType *prev, *form;
	ListType *list;
	UInt8 modes, now = 0;
	UInt16 k;
	Int16 sel;
	Err err;

	if (!Connected())
		return;
	modes = SessionSelf()->telemetryModes;
	prev = FrmGetActiveForm();
	form = FrmInitForm(ShareForm);
	FrmSetActiveForm(form);
	for (k = 0; k < KINDS; k++) {
		sel = Mode(modes, k);
		if (sel > VM_TELEM_ALL)
			sel = VM_TELEM_DENY;    /* the firmware has no mode 3: treated as deny */
		list = Obj(form, ShareBaseList + 2 * k);
		LstSetSelection(list, sel);
		CtlSetLabel(Obj(form, ShareBaseTrigger + 2 * k), LstGetSelectionText(list, sel));
	}
	if (FrmDoDialog(form) == ShareOKButton) {
		for (k = 0; k < KINDS; k++) {
			sel = LstGetSelection(Obj(form, ShareBaseList + 2 * k));
			now |= (UInt8)((sel < 0 ? 0 : sel) << (2 * k));
		}
	} else {
		now = modes;
	}
	FrmDeleteForm(form);
	FrmSetActiveForm(prev);
	if (now != modes) {
		err = SessionSetTelemetryModes(now);
		if (err != errNone)
			ErrorFor(err);
	}
}

/* The contact's record as the radio has it, back with the flags in mask set to bits. */
static Err WriteFlags(const UInt8 *pubKey, UInt8 mask, UInt8 bits)
{
	UInt8 frame[VM_HEADER_LEN + 1 + VM_PUB_KEY_SIZE + 3 + VM_MAX_PATH_SIZE + VM_NAME_SIZE + 12];
	UInt8 reply[1 + VM_PUB_KEY_SIZE + 3 + VM_MAX_PATH_SIZE + VM_NAME_SIZE + 16];
	UInt16 len, got;
	Err err;

	len = VmBuildKeyCommand(frame, sizeof(frame), VM_CMD_GET_CONTACT_BY_KEY, pubKey);
	err = SessionQuery(frame, len, VM_RESP_CONTACT, reply, sizeof(reply), &got);
	if (err != errNone)
		return err;
	if (got < 1 + VM_PUB_KEY_SIZE + 2 || MemCmp(reply + 1, pubKey, VM_PUB_KEY_SIZE) != 0)
		return vmErrBadReply;
	len = VmBuildContactFlags(frame, sizeof(frame), reply, got,
	                          (UInt8)((reply[1 + VM_PUB_KEY_SIZE + 1] & ~mask) | bits));
	if (len == 0)
		return vmErrBadReply;
	err = SessionCommand(frame, len);
	if (err == errNone)
		err = ContactsUpdate();     /* the radio stamped the change, so the update picks it up */
	return err;
}

Boolean ContactSetFlags(VmContact *c, UInt8 mask, UInt8 bits)
{
	Err err;

	if (!Connected())
		return false;
	err = WriteFlags(c->pubKey, mask, bits);
	if (err != errNone) {
		ErrorFor(err);
		return false;
	}
	/* a radio clock behind the last sync would hide the change from the update: read them all */
	if (!ContactsFindByPrefixN(c->pubKey, VM_PUB_KEY_SIZE, c) || (c->flags & mask) != bits) {
		err = ContactsRefresh(NULL);
		if (err != errNone)
			ErrorFor(err);
		ContactsFindByPrefixN(c->pubKey, VM_PUB_KEY_SIZE, c);
	}
	return true;
}

Boolean ShareContactDialog(VmContact *c)
{
	FormType *prev, *form;
	UInt8 modes, share, now = 0;
	UInt16 k, button;
	Char note[KINDS][12];

	if (!Connected())
		return false;
	modes = SessionSelf()->telemetryModes;
	share = (UInt8)(c->flags & VM_SHARE_MASK);
	prev = FrmGetActiveForm();
	form = FrmInitForm(ContactShareForm);
	FrmSetActiveForm(form);
	FrmCopyTitle(form, c->name);
	for (k = 0; k < KINDS; k++) {
		CtlSetValue(Obj(form, ContactShareBaseCheck + 2 * k), (share >> (k + 1)) & 1);
		/* the radio only looks at these bits for kinds set to "Contacts I allow" */
		switch (Mode(modes, k)) {
		case VM_TELEM_CONTACTS: StrCopy(note[k], ""); break;
		case VM_TELEM_ALL:      StrCopy(note[k], "(everyone)"); break;
		default:                StrCopy(note[k], "(nobody)"); break;
		}
		FrmCopyLabel(form, ContactShareBaseNote + 2 * k, note[k]);
	}
	button = FrmDoDialog(form);
	for (k = 0; k < KINDS; k++)
		if (CtlGetValue(Obj(form, ContactShareBaseCheck + 2 * k)))
			now |= (UInt8)(1 << (k + 1));
	FrmDeleteForm(form);
	FrmSetActiveForm(prev);
	if (button != ContactShareOKButton || now == share)
		return false;
	return ContactSetFlags(c, VM_SHARE_MASK, now);
}
