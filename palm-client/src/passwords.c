#include <PalmOS.h>
#include "store.h"
#include "passwords.h"

static VmStore gStore = { "VisorMeshLogins", 'pass', VM_PUB_KEY_SIZE, 60, true, 0 };

Boolean PasswordGet(const UInt8 *pubKey, Char *pw)
{
	Int16 len = StoreGet(&gStore, pubKey, pw, VM_NAME_SIZE - 1);

	pw[len < 0 ? 0 : len] = 0;
	return len >= 0;
}

Boolean PasswordPut(const UInt8 *pubKey, const Char *pw)
{
	return StorePut(&gStore, pubKey, pw, StrLen(pw));
}

Boolean PasswordForget(const UInt8 *pubKey)
{
	return StoreDelete(&gStore, pubKey);
}

void PasswordsClose(void)
{
	StoreClose(&gStore);
}
