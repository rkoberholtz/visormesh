/* Host tests for the UTC offset (src/utc.c). Run with `make test`. */
#include <stdio.h>
#include <string.h>
#include "../src/utc.h"

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } \
} while (0)

static void test_parse(void)
{
	static const struct { const char *s; Int16 m; } good[] = {
		{ "-5", -300 }, { "-4", -240 }, { "0", 0 }, { "+5.5", 330 }, { "5.75", 345 },
		{ "-3.5", -210 }, { "14", 840 }, { "-12", -720 },
	};
	static const char *const bad[] = { "", "-", "+", "x", "-5h", "--5", "5.3", "14.25", "-12.25", "19", "-19" };
	Int16 m;
	unsigned i;

	for (i = 0; i < sizeof(good) / sizeof(good[0]); i++) {
		m = 99;
		CHECK(UtcParse(good[i].s, &m) && m == good[i].m);
	}
	for (i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
		m = 99;
		CHECK(!UtcParse(bad[i], &m) && m == 99);
	}
}

/* Every offset the field takes reads back the same, in the field's 6 characters. */
static void test_format(void)
{
	Char s[VM_UTC_TEXT];
	Int16 m, back;

	for (m = -720; m <= 840; m += 15) {
		UtcFormat(s, m);
		CHECK(strlen(s) <= 6 && UtcParse(s, &back) && back == m);
	}
	UtcFormat(s, VM_UTC_UNKNOWN);
	CHECK(s[0] == 0);
}

static void test_prefs(void)
{
	CHECK(UtcFromPrefs(2, 0) == VM_UTC_UNKNOWN);      /* maybe never set: ask */
	CHECK(UtcFromPrefs(2, -300) == -300);
	CHECK(UtcFromPrefs(3, 0) == 0);                   /* the user's answer */
	CHECK(UtcFromPrefs(3, -300) == -300);
	CHECK(UtcFromPrefs(3, VM_UTC_UNKNOWN) == VM_UTC_UNKNOWN);   /* saved with the link, before an answer */
}

static void test_suggest(void)
{
	CHECK(UtcSuggest(300) == -300);
	CHECK(UtcSuggest(-330) == 330);
	CHECK(UtcSuggest(720) == -720);
	CHECK(UtcSuggest(-840) == 840);
	CHECK(UtcSuggest(0) == VM_UTC_UNKNOWN);
	CHECK(UtcSuggest(1140) == VM_UTC_UNKNOWN);        /* what the Neo held */
	CHECK(UtcSuggest(-855) == VM_UTC_UNKNOWN);
	CHECK(UtcSuggest(301) == VM_UTC_UNKNOWN);
}

int main(void)
{
	test_parse();
	test_format();
	test_prefs();
	test_suggest();
	if (failures) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	printf("utc: all tests passed\n");
	return 0;
}
