#include "contact_find.h"
#include "text_find.h"

Boolean ContactMatches(const Char *name, UInt8 type, const Char *find, UInt8 wantType)
{
	UInt16 len = 0;

	if (wantType != VM_FIND_ANY && type != wantType)
		return 0;
	while (name[len])
		len++;
	return TextFind(name, len, find) != TEXT_NOT_FOUND;
}
