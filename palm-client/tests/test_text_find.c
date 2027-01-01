/* Host-side tests for finding text in messages (src/text_find.c). Run with `make test`. */
#include <stdio.h>
#include <string.h>
#include "../src/text_find.h"
#include "../src/ui/glyphs.h"

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } \
} while (0)

static UInt16 find(const char *s, const char *f)
{
	return TextFind(s, (UInt16)strlen(s), f);
}

static UInt16 readable(const char *s)
{
	return TextReadable(s, (UInt16)strlen(s));
}

static void test_find(void)
{
	CHECK(find("Meet at noon", "") == 0);
	CHECK(find("", "") == 0);
	CHECK(find("Meet at noon", "meet") == 0);
	CHECK(find("Meet at noon", "NOON") == 8);
	CHECK(find("Meet at noon", "oon") == 9);          /* inside a word too */
	CHECK(find("Meet at noon", "noons") == TEXT_NOT_FOUND);
	CHECK(find("", "a") == TEXT_NOT_FOUND);
	CHECK(find("aaab", "aab") == 1);                  /* a false start before the match */
	CHECK(find("caf\xC9", "\xE9") == 3);              /* accents fold; x and / signs don't */
	CHECK(find("\xD7", "\xF7") == TEXT_NOT_FOUND);
	CHECK(find("@[", "`") == TEXT_NOT_FOUND);
	/* never past len, though there's more after it */
	CHECK(TextFind("noon", 3, "noon") == TEXT_NOT_FOUND);
	CHECK(TextFind("noon", 3, "noo") == 0);
}

static void test_readable(void)
{
	CHECK(readable("hello") == 0);
	CHECK(readable("") == 0);
	CHECK(readable("im3") == 0);
	CHECK(readable("im here: now") == 0);
	CHECK(readable("sq2:abc") == 0);
	CHECK(readable("im3:AbC$x") == 9);                /* all code */
	CHECK(readable("im4:Q") == 5);
	CHECK(readable("sq1:AbC a tune") == 7);           /* what's written after it can be found */
	CHECK(readable("sq1:") == 4);
}

static void test_snippet(void)
{
	const char *s = "the quick brown fox jumps over the lazy dog, and then it did it again and again";
	char out[TEXT_SNIPPET], want[32];
	UInt16 len = (UInt16)strlen(s), pos, i;
	const char *at;

	TextSnippet(out, s, len, 4);
	CHECK(strncmp(out, "the quick", 9) == 0);
	CHECK(strlen(out) == TEXT_SNIPPET - 1);
	TextSnippet(out, s, len, 20);                     /* "jumps" */
	CHECK(out[0] == GLYPH_ELLIPSIS && strncmp(out + 1, "fox jumps", 9) == 0);
	TextSnippet(out, "one\ntwo\r\n", 9, 0);
	CHECK(strcmp(out, "one two  ") == 0);
	TextSnippet(out, "", 0, 0);
	CHECK(out[0] == 0);
	/* a 20-character find (the field's most) shows whole in the large font's 30 characters */
	for (pos = 0; pos + 20 <= len; pos++) {
		memcpy(want, s + pos, 20);
		want[20] = 0;
		TextSnippet(out, s, len, pos);
		at = strstr(out, want);
		CHECK(at && at + 20 - out <= 30);
	}
	/* one long word: no word start to go back to */
	for (i = 0; i < 31; i++)
		want[i] = (char)('a' + i % 26);
	TextSnippet(out, want, 31, 25);
	CHECK(out[0] == GLYPH_ELLIPSIS && out[1] == want[17]);
}

static UInt16 after(const char *s)
{
	return TextAfterMentions(s, (UInt16)strlen(s));
}

static void test_mentions(void)
{
	CHECK(after("hello") == 0);
	CHECK(after("") == 0);
	CHECK(after("@[Bob] hello") == 7);
	CHECK(after("@[Bob] @[Al] hi") == 13);
	CHECK(after("@[Bob]\nhi") == 7);
	CHECK(after("@[Bob]") == 0 && after("@[Bob] ") == 0);     /* nothing else: show it */
	CHECK(after("@[Bob hello") == 0 && after("@bob hi") == 0 && after("hi @[Bob] x") == 0);
}

int main(void)
{
	test_mentions();
	test_find();
	test_readable();
	test_snippet();
	if (failures) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	printf("text_find: all tests passed\n");
	return 0;
}
