#include <PalmOS.h>
#include "resources.h"
#include "session.h"
#include "passwords.h"
#include "ui/draw.h"
#include "login_form.h"

static void   *Obj(FormType *form, UInt16 id) VM_SECT8;
static void    Error(const Char *msg) VM_SECT8;
static Boolean Ask(const VmContact *c, Char *pw, Boolean *remember) VM_SECT8;
static void    Keep(const VmContact *c, const Char *pw, Boolean remember) VM_SECT8;

#define NAME_W 144

static void *Obj(FormType *form, UInt16 id)
{
	return FrmGetObjectPtr(form, FrmGetObjectIndex(form, id));
}

static void Error(const Char *msg)
{
	FrmCustomAlert(SettingsErrorAlert, msg, "", "");
}

/* pw needs VM_NAME_SIZE; false if cancelled. */
static Boolean Ask(const VmContact *c, Char *pw, Boolean *remember)
{
	FormType *prev = FrmGetActiveForm(), *form = FrmInitForm(LoginForm);
	Char name[VM_NAME_SIZE];
	const Char *t;
	Boolean ok;

	FrmSetActiveForm(form);
	UiCutName(c->name, NAME_W, name, sizeof(name));
	FrmCopyLabel(form, LoginNameLabel, name);
	CtlSetValue(Obj(form, LoginRememberCheck), *remember);
	FrmSetFocus(form, FrmGetObjectIndex(form, LoginPasswordField));
	ok = FrmDoDialog(form) == LoginOKButton;
	t = FldGetTextPtr(Obj(form, LoginPasswordField));
	StrNCopy(pw, ok && t ? t : "", VM_NAME_SIZE - 1);
	pw[VM_NAME_SIZE - 1] = 0;
	*remember = CtlGetValue(Obj(form, LoginRememberCheck)) != 0;
	FrmDeleteForm(form);
	FrmSetActiveForm(prev);
	return ok;
}

/* After a typed password worked. */
static void Keep(const VmContact *c, const Char *pw, Boolean remember)
{
	if (remember && !PasswordPut(c->pubKey, pw))
		Error("Logged in, but the password couldn't be saved: the Visor's memory is full.");
	else if (!remember && !PasswordForget(c->pubKey))
		Error("Logged in, but the old password couldn't be removed.");
}

Boolean LoginTo(const VmContact *c, AppStatusFn status)
{
	Char pw[VM_NAME_SIZE], msg[VM_NAME_SIZE + 72];
	Boolean admin = false, saved, remember;
	Err err;

	if (!SessionIsConnected()) {
		Error("Connect to the radio first (Node).");
		return false;
	}
	saved = remember = PasswordGet(c->pubKey, pw);
	for (;;) {
		if (!saved && !Ask(c, pw, &remember))
			return false;
		status("Logging in over the mesh...");
		err = SessionLogin(c->pubKey, pw, &admin);
		status("");
		if (!saved || err != vmErrLoginFailed)
			break;
		saved = false;      /* so the next time round is the last */
		Error("The remembered password was refused. Type it again.");
	}
	if (err == errNone && !saved)
		Keep(c, pw, remember);
	MemSet(pw, sizeof(pw), 0);
	if (err == vmErrNoReply) {
		Error(saved ? "No answer: the node may be out of range, or its password has changed (More > Forget Password)."
		            : "No answer: the node may be out of range. Try again, or Reset Path under More.");
	} else if (err != errNone) {
		AppErrorText(err, msg);
		Error(msg);
	} else if (!admin && c->type == VM_ADV_TYPE_REPEATER) {
		StrPrintF(msg, "Logged in to %s as a guest: status and telemetry only, no CLI.", c->name);
		FrmCustomAlert(ContactInfoAlert, "Login", msg, "");
	}
	return err == errNone;
}
