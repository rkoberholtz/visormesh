/* Host-side tests for the Contacts screen's Find and type picker (src/contact_find.c). Run with `make test`. */
#include <stdio.h>
#include "../src/contact_find.h"

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } \
} while (0)

int main(void)
{
	/* nothing asked for: everything, a blank name too */
	CHECK(ContactMatches("Rich", VM_ADV_TYPE_CHAT, "", VM_FIND_ANY));
	CHECK(ContactMatches("", VM_ADV_TYPE_CHAT, "", VM_FIND_ANY));

	/* anywhere in the name, in either case */
	CHECK(ContactMatches("PHL-Roxborough", VM_ADV_TYPE_REPEATER, "phl", VM_FIND_ANY));
	CHECK(ContactMatches("PHL-Roxborough", VM_ADV_TYPE_REPEATER, "ROX", VM_FIND_ANY));
	CHECK(ContactMatches("PHL-Roxborough", VM_ADV_TYPE_REPEATER, "ugh", VM_FIND_ANY));
	CHECK(!ContactMatches("PHL-Roxborough", VM_ADV_TYPE_REPEATER, "rob", VM_FIND_ANY));
	/* a false start before the match */
	CHECK(ContactMatches("aaab", VM_ADV_TYPE_CHAT, "aab", VM_FIND_ANY));
	/* longer than the name, or a blank name: no match, and nothing read past the end */
	CHECK(!ContactMatches("ab", VM_ADV_TYPE_CHAT, "abc", VM_FIND_ANY));
	CHECK(!ContactMatches("", VM_ADV_TYPE_CHAT, "a", VM_FIND_ANY));

	/* accents fold; the multiplication and division signs aren't a pair */
	CHECK(ContactMatches("\xC9ric", VM_ADV_TYPE_CHAT, "\xE9r", VM_FIND_ANY));
	CHECK(!ContactMatches("\xD7", VM_ADV_TYPE_CHAT, "\xF7", VM_FIND_ANY));
	/* characters next to the letters aren't folded */
	CHECK(!ContactMatches("@[", VM_ADV_TYPE_CHAT, "`", VM_FIND_ANY));

	/* the type, alone and with text */
	CHECK(ContactMatches("Rich", VM_ADV_TYPE_CHAT, "", VM_ADV_TYPE_CHAT));
	CHECK(!ContactMatches("Rich", VM_ADV_TYPE_CHAT, "", VM_ADV_TYPE_ROOM));
	CHECK(ContactMatches("Rich", VM_ADV_TYPE_CHAT, "ri", VM_ADV_TYPE_CHAT));
	CHECK(!ContactMatches("Rich", VM_ADV_TYPE_CHAT, "x", VM_ADV_TYPE_CHAT));
	CHECK(!ContactMatches("Rich", VM_ADV_TYPE_CHAT, "ri", VM_ADV_TYPE_REPEATER));

	if (failures) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	printf("contact_find: all tests passed\n");
	return 0;
}
