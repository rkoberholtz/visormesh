#include "contact_find.h"

static UInt8 Fold(Char ch) VM_SECT3;

/* Lower case, in the Visor's Latin character set (0xD7 is the multiplication sign). */
static UInt8 Fold(Char ch)
{
	UInt8 c = (UInt8)ch;

	if ((c >= 'A' && c <= 'Z') || (c >= 0xC0 && c <= 0xDE && c != 0xD7))
		return (UInt8)(c + 0x20);
	return c;
}

Boolean ContactMatches(const Char *name, UInt8 type, const Char *find, UInt8 wantType)
{
	UInt16 i;

	if (wantType != VM_FIND_ANY && type != wantType)
		return 0;
	for (;; name++) {
		for (i = 0; find[i] && Fold(name[i]) == Fold(find[i]); i++)
			;
		if (!find[i])
			return 1;
		if (!*name)
			return 0;
	}
}
