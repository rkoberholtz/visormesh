/* Names the Visor can't show exactly, put back in what's sent (name_fmt.c). */
#include <stdio.h>
#include <string.h>
#include "../src/name_fmt.h"
#include "../src/ui/text.h"
#include "../src/ui/glyphs.h"

static int fails;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); fails++; } } while (0)

#define ORANGE "\xF0\x9F\x8D\x8A"            /* no picture: a smiley */
#define DUCK   "\xF0\x9F\xA6\x86"
#define FLAG   "\xF0\x9F\x87\xBA\xF0\x9F\x87\xB8"
#define SUNNY  "\xF0\x9F\x8C\x9E"            /* shares the sun's */

static const char *known[] = { ORANGE " Ann", FLAG "Bob", SUNNY, DUCK "x" ORANGE, NULL };

static UInt16 Find(const Char *name, UInt8 *out)
{
	char shown[VM_NAME_SIZE];
	int i;

	for (i = 0; known[i]; i++) {
		VmNameLossy((const UInt8 *)known[i], (UInt16)strlen(known[i]), shown);
		if (strcmp(shown, name) == 0) {
			memcpy(out, known[i], strlen(known[i]));
			return (UInt16)strlen(known[i]);
		}
	}
	return 0;
}

/* Knows every name of 31 characters */
static UInt16 FindAny(const Char *name, UInt8 *out)
{
	out[0] = '!';
	return strlen(name) == VM_NAME_SIZE - 1;
}

static int Lossy(const char *name)
{
	char out[VM_NAME_SIZE];

	return VmNameLossy((const UInt8 *)name, (UInt16)strlen(name), out);
}

/* UTF-8 as the Visor shows it, then sent: what comes out. */
static int Sends(const char *utf8, const char *want)
{
	char shown[200];
	UInt8 out[200];
	UInt16 n = TxtUtf8ToPalm((const UInt8 *)utf8, (UInt16)strlen(utf8), shown, sizeof(shown)), got;

	got = VmTextToUtf8(shown, n, out, sizeof(out), Find);
	return got == strlen(want) && memcmp(out, want, got) == 0;
}

int main(void)
{
	static const char *same[] = { "@[" ORANGE " Ann] hi", "hi @[" FLAG "Bob] and @[" SUNNY "]", "@[" ORANGE " Ann]@[" DUCK "x" ORANGE "]",
		"no names", "@[", "@[]", "@[Bob", "a@[b", "@[" DUCK "] plain", "[Ann] @ [x]", NULL };
	char longName[80], shown[64];
	UInt8 out[64];
	UInt16 i, n, full;

	CHECK(Lossy(ORANGE " Ann") && Lossy(FLAG "Bob") && Lossy(SUNNY) && Lossy("\xD0\x98\xD0\xB2"));
	CHECK(!Lossy("Bob") && !Lossy(DUCK "Bob") && !Lossy("Ren\xC3\xA9") && !Lossy(""));
	/* a heart without the emoji selector: it would go out with it */
	CHECK(Lossy("\xE2\x9D\xA4"));
	/* a name cut in the middle of its last character isn't worth keeping */
	CHECK(!Lossy("Bob" "\xF0\x9F\x8D") && !Lossy(ORANGE "\x8D") && !Lossy("\xF0\x9F" "Bob"));

	for (i = 0; same[i]; i++)
		if (!Sends(same[i], same[i])) {
			printf("FAIL: %s\n", same[i]);
			fails++;
		}
	/* outside a mention, or someone not known: as before */
	CHECK(Sends(FLAG " hi", "US hi") && Sends("@[" FLAG "Jo]", "@[USJo]"));
	/* a bracket that never closes, longer than a name; then a real one */
	memset(longName, 'a', 60);
	strcpy(longName + 60, "] @[" SUNNY "]");
	memcpy(longName, "@[", 2);
	CHECK(Sends(longName, longName));

	/* 31 characters that are someone's name, but the one mentioned goes on */
	{
		static const char pad[] = { '@', '[', GLYPH_SUN, 0 };
		char t[40];

		strcpy(t, pad);
		strcat(t, "abcdefghijklmnopqrstuvwxyz12345]");
		CHECK(VmTextToUtf8(t, (UInt16)strlen(t), out, sizeof(out), FindAny) > 0 && memcmp(out + 2, "\xE2\x98\x80", 3) == 0);
	}

	/* room: fits exactly, and nothing at all with less */
	n = TxtUtf8ToPalm((const UInt8 *)"to @[" FLAG "Bob] ok", 20, shown, sizeof(shown));
	full = VmTextToUtf8(shown, n, out, sizeof(out), Find);
	CHECK(full == 20 && memcmp(out, "to @[" FLAG "Bob] ok", 20) == 0);
	for (i = 0; i < full; i++) {
		memset(out, 0xEE, sizeof(out));
		CHECK(VmTextToUtf8(shown, n, out, i, Find) == 0 && out[i] == 0xEE);
	}
	CHECK(VmTextToUtf8(shown, n, out, full, Find) == full);
	if (fails)
		return 1;
	printf("all name tests passed\n");
	return 0;
}
