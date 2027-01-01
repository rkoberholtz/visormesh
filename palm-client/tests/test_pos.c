/* Host-side tests for the radio's own position (src/pos_fmt.c). Run with `make test`. */
#include <stdio.h>
#include <string.h>
#include "../src/pos_fmt.h"

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } \
} while (0)

static int shows(Int32 v, const char *want)
{
	char s[VM_POS_TEXT];

	VmPosFormat(s, v);
	if (strcmp(s, want) != 0)
		printf("%ld shows as \"%s\", not \"%s\"\n", (long)v, s, want);
	return strcmp(s, want) == 0;
}

static int reads(const char *s, Int32 max, Int32 want)
{
	Int32 v = 12345;

	return VmPosParse(s, max, &v) && v == want;
}

static int refused(const char *s, Int32 max)
{
	Int32 v = 12345;

	return !VmPosParse(s, max, &v) && v == 12345;
}

int main(void)
{
	UInt8 out[32];
	const UInt8 want[9] = { 14, 0x17, 0xA0, 0x61, 0x02, 0xA2, 0x12, 0x85, 0xFB };
	Int32 v, back;
	char s[VM_POS_TEXT];

	CHECK(shows(39952600, "39.9526"));
	CHECK(shows(39952599, "39.9526"));       /* the radio's double, cut short */
	CHECK(shows(-75165222, "-75.16522"));
	CHECK(shows(0, "0.0"));
	CHECK(shows(-4, "0.0"));
	CHECK(shows(-500000, "-0.5"));
	CHECK(shows(5000010, "5.00001"));
	CHECK(shows(100000000, "100.0"));
	CHECK(shows(-180000000, "-180.0"));
	CHECK(shows(9999996, "10.0"));

	CHECK(reads("39.9526", VM_LAT_MAX, 39952600));
	CHECK(reads("-75.165222", VM_LON_MAX, -75165222));
	CHECK(reads("  -75,1652 ", VM_LON_MAX, -75165200));
	CHECK(reads("+40", VM_LAT_MAX, 40000000));
	CHECK(reads(".5", VM_LAT_MAX, 500000));
	CHECK(reads("7.", VM_LAT_MAX, 7000000));
	CHECK(reads("39.95258351234", VM_LAT_MAX, 39952583));
	CHECK(reads("-180", VM_LON_MAX, -180000000));
	CHECK(reads("90.000000", VM_LAT_MAX, 90000000));
	CHECK(refused("90.000001", VM_LAT_MAX));
	CHECK(refused("-91", VM_LAT_MAX));
	CHECK(refused("180.1", VM_LON_MAX));
	CHECK(refused("99999999999", VM_LON_MAX));
	CHECK(refused("", VM_LAT_MAX));
	CHECK(refused("-", VM_LAT_MAX));
	CHECK(refused(".", VM_LAT_MAX));
	CHECK(refused("1.2.3", VM_LAT_MAX));
	CHECK(refused("39 57", VM_LAT_MAX));
	CHECK(refused("39.9N", VM_LAT_MAX));

	/* what's shown reads back to within half of its last digit, and shows the same again */
	for (v = -VM_LON_MAX; v <= VM_LON_MAX - 77773; v += 77773) {
		VmPosFormat(s, v);
		if (!VmPosParse(s, VM_LON_MAX, &back) || back - v > 5 || v - back > 5 || !shows(back, s)) {
			CHECK(!"round trip");
			break;
		}
	}

	CHECK(VmBuildSetPosition(out, sizeof(out), 39952407, -75165022) == 3 + 9);
	CHECK(out[1] == 9 && out[2] == 0 && memcmp(out + 3, want, 9) == 0);
	CHECK(VmBuildSetPosition(out, 11, 1, 1) == 0);

	if (failures) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	printf("pos: all tests passed\n");
	return 0;
}
