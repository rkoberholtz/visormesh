#include <PalmOS.h>
#include "resources.h"
#include "app.h"
#include "session.h"
#include "contacts.h"
#include "contacts_form.h"
#include "protocol2.h"
#include "new_nodes.h"
#include "auto_add.h"

static void   *Obj(FormType *form, UInt16 id) VM_SECT7;
static void    Error(Err err) VM_SECT7;
static Err     Read(VmAutoAdd *a) VM_SECT7;
static Err     Write(const VmAutoAdd *a) VM_SECT7;
static Boolean Told(void) VM_SECT7;
static void    SetTold(Boolean told) VM_SECT7;

#define FULL_PREFS_ID  12        /* unsaved: whether the full list was mentioned */
#define FAR_ITEMS      10        /* AutoAddFarList: any distance, heard directly, up to 1..8 hops */

static UInt16 gConnects = 0;     /* the connection whose list was checked (SessionConnects) */

static void *Obj(FormType *form, UInt16 id)
{
	return FrmGetObjectPtr(form, FrmGetObjectIndex(form, id));
}

static void Error(Err err)
{
	Char msg[48];

	AppErrorText(err, msg);
	FrmCustomAlert(SettingsErrorAlert, msg, "", "");
}

static Err Read(VmAutoAdd *a)
{
	UInt8 frame[VM_HEADER_LEN + 2], reply[8];
	UInt16 len = VmBuildCode(frame, sizeof(frame), VM_CMD_GET_AUTOADD), got;
	Err err = SessionQuery(frame, len, VM_RESP_AUTOADD, reply, sizeof(reply), &got);

	if (err == errNone && !VmParseAutoAdd(reply, got, SessionSelf()->manualAdd, a))
		err = vmErrBadReply;
	return err;
}

/* The kinds first: they only count once the radio is told not to add everything. */
static Err Write(const VmAutoAdd *a)
{
	UInt8 frame[VM_HEADER_LEN + 3], manual;
	UInt16 len = VmBuildSetAutoAdd(frame, sizeof(frame), a);
	Err err = SessionCommand(frame, len);

	manual = VmAutoAddManual(a, SessionSelf()->manualAdd);
	if (err == errNone && manual != SessionSelf()->manualAdd)
		err = SessionSetManualAdd(manual);
	return err;
}

void AutoAddDialog(void)
{
	FormType *prev, *form;
	ListType *list;
	VmAutoAdd was, now;
	Char far[20];
	UInt16 k;
	Int16 sel;
	Boolean ok;
	Err err;

	if (!SessionIsConnected()) {
		FrmCustomAlert(SettingsErrorAlert, "Connect to the radio first (Node).", "", "");
		return;
	}
	err = Read(&was);
	if (err != errNone) {
		if (err == vmErrRadio)
			FrmCustomAlert(NoteAlert, "This radio's firmware is too old to choose what it adds.", "", "");
		else
			Error(err);
		return;
	}
	now = was;
	prev = FrmGetActiveForm();
	form = FrmInitForm(AutoAddForm);
	FrmSetActiveForm(form);
	for (k = 0; k < VM_AUTOADD_KINDS; k++)
		CtlSetValue(Obj(form, AutoAddFirstCheck + k), (was.kinds >> k) & 1);
	CtlSetValue(Obj(form, AutoAddReplaceCheck), was.replace);
	list = Obj(form, AutoAddFarList);
	if (was.maxHops < FAR_ITEMS) {
		LstSetSelection(list, was.maxHops);
		CtlSetLabel(Obj(form, AutoAddFarTrigger), LstGetSelectionText(list, was.maxHops));
	} else {
		/* set by another app: kept unless one of these is picked */
		LstSetSelection(list, noListSelection);
		StrPrintF(far, "Up to %u hops", was.maxHops - 1);
		CtlSetLabel(Obj(form, AutoAddFarTrigger), far);
	}
	ok = FrmDoDialog(form) == AutoAddOKButton;
	now.kinds = 0;
	for (k = 0; k < VM_AUTOADD_KINDS; k++)
		if (CtlGetValue(Obj(form, AutoAddFirstCheck + k)))
			now.kinds |= (UInt8)(1 << k);
	now.replace = CtlGetValue(Obj(form, AutoAddReplaceCheck)) != 0;
	sel = LstGetSelection(list);
	if (sel >= 0)
		now.maxHops = (UInt8)sel;
	FrmDeleteForm(form);
	FrmSetActiveForm(prev);
	if (!ok || (now.kinds == was.kinds && now.replace == was.replace && now.maxHops == was.maxHops))
		return;
	err = Write(&now);
	if (err != errNone)
		Error(err);
}

Boolean AutoAddPick(UInt16 listId)
{
	ListType *list = Obj(FrmGetActiveForm(), listId);
	Char *names[VM_NEW_NODES_MAX], (*lines)[VM_NAME_SIZE + 14];
	UInt8 which[VM_NEW_NODES_MAX];
	const VmContact *c;
	VmContact node, known;
	UInt16 i, n = 0;
	Int16 pick;
	Err err;

	if (!SessionIsConnected()) {
		FrmCustomAlert(SettingsErrorAlert, "Connect to the radio first (Node).", "", "");
		return false;
	}
	lines = MemPtrNew(VM_NEW_NODES_MAX * sizeof(*lines));
	if (!lines)
		return false;
	for (i = 0; (c = NewNodesGet(i)) != NULL; i++) {
		if (ContactsFindByPrefixN(c->pubKey, VM_PUB_KEY_SIZE, &known))
			continue;          /* added since, here or in another app */
		StrCopy(lines[n], c->name);
		StrCat(lines[n], ", ");
		StrCat(lines[n], ContactTypeName(c->type));
		names[n] = lines[n];
		which[n++] = (UInt8)i;
	}
	if (!n) {
		MemPtrFree(lines);
		FrmCustomAlert(NoteAlert, "Every node heard since VisorMesh opened is a contact.", "", "");
		return false;
	}
	LstSetListChoices(list, names, n);
	LstSetHeight(list, n < 8 ? n : 8);
	LstSetSelection(list, noListSelection);
	pick = LstPopupList(list);
	LstSetListChoices(list, NULL, 0);
	MemPtrFree(lines);
	if (pick < 0)
		return false;
	node = *NewNodesGet(which[pick]);
	if (FrmCustomAlert(AddNodeAlert, node.name, ContactTypeName(node.type), "") != 0)
		return false;
	err = SessionAddContact(node.pubKey, node.type, node.name);
	if (err == vmErrRadio) {
		FrmCustomAlert(NoteAlert, "The radio didn't take it: its contact list may be full.", "", "");
		return false;
	}
	if (err == errNone) {
		NewNodesDrop(node.pubKey);
		err = ContactsUpdate();
		/* a radio clock behind the last sync hides it from the update: read them all */
		if (err == errNone && !ContactsFindByPrefixN(node.pubKey, VM_PUB_KEY_SIZE, &known))
			err = ContactsRefresh(NULL);
	}
	if (err != errNone)
		Error(err);
	return true;
}

static Boolean Told(void)
{
	UInt8 told = false;
	UInt16 size = sizeof(told);

	return PrefGetAppPreferences(VM_CREATOR, FULL_PREFS_ID, &told, &size, false) != noPreferenceFound &&
	       size == sizeof(told) && told;
}

static void SetTold(Boolean told)
{
	UInt8 v = told;

	if (told != Told())
		PrefSetAppPreferences(VM_CREATOR, FULL_PREFS_ID, 1, &v, sizeof(v), false);
}

Boolean AutoAddTick(void)
{
	UInt16 max = SessionDevice()->maxContacts;
	Boolean changed, full;
	VmAutoAdd a;
	Char count[8];

	/* waiting messages come first */
	if (!SessionIsConnected() || SessionMessageWaiting())
		return false;
	changed = ContactsDropGone();
	full = SessionTakeContactsFull();
	if (gConnects != SessionConnects()) {
		/* the radio only says so when a new node finds no room, so look too */
		gConnects = SessionConnects();
		if (max && ContactsOpen() == errNone) {
			if (ContactsCount() < max)
				SetTold(false);
			else if (!full && !Told())
				full = Read(&a) == errNone && !a.replace;
		}
	}
	if (full && !Told()) {
		SetTold(true);
		StrPrintF(count, "%u", max);
		if (FrmCustomAlert(ContactsFullAlert, count, "", "") == 1)
			AutoAddDialog();
	}
	return changed;
}
