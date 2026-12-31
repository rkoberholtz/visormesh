/*
 * Host-side tests for the battery icon's level and the low-battery warning
 * (src/batt_level.c). Run with `make test`.
 */
#include <stdio.h>
#include "../src/batt_level.h"

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } \
} while (0)

static void test_bar(void)
{
	unsigned mv;
	UInt8 last = 0, bar;

	CHECK(BattBar(0) == VM_BATT_UNKNOWN);
	CHECK(BattBar(2499) == VM_BATT_UNKNOWN);
	CHECK(BattBar(4200) == VM_BATT_BAR_MAX);
	CHECK(BattBar(5000) == VM_BATT_BAR_MAX);     /* on USB */
	for (mv = 2500; mv <= 5000; mv++) {          /* never falls as the voltage rises, or skips a step */
		bar = BattBar((UInt16)mv);
		CHECK(bar == last || bar == last + 1);
		last = bar;
	}
	/* when it warns, the icon looks low too */
	CHECK(BattBar(VM_BATT_LOW_MV - 1) == 1);
	CHECK(BattBar(VM_BATT_EMPTY_MV - 1) == 0);
}

static void test_warn(void)
{
	VmBattWatch w = { 0, 0 };

	CHECK(BattNote(&w, 4000) == VM_BATT_OK);
	CHECK(BattNote(&w, 3600) == VM_BATT_OK);
	/* a dip while it transmits: looked at again, no warning */
	CHECK(BattNote(&w, 3590) == VM_BATT_CHECK);
	CHECK(BattNote(&w, 3640) == VM_BATT_OK);
	/* really low: once */
	CHECK(BattNote(&w, 3590) == VM_BATT_CHECK);
	CHECK(BattNote(&w, 3580) == VM_BATT_LOW);
	CHECK(BattNote(&w, 3570) == VM_BATT_OK);
	/* hovering around the limit doesn't warn again */
	CHECK(BattNote(&w, 3700) == VM_BATT_OK);
	CHECK(BattNote(&w, 3590) == VM_BATT_OK);
	/* then almost empty: once */
	CHECK(BattNote(&w, 3390) == VM_BATT_CHECK);
	CHECK(BattNote(&w, 3380) == VM_BATT_EMPTY);
	CHECK(BattNote(&w, 3300) == VM_BATT_OK);
	/* charged, then low again */
	CHECK(BattNote(&w, 3750) == VM_BATT_OK);
	CHECK(BattNote(&w, 3500) == VM_BATT_CHECK);
	CHECK(BattNote(&w, 3500) == VM_BATT_LOW);
}

static void test_odd(void)
{
	VmBattWatch w = { 0, 0 };

	/* no reading isn't a flat battery, and doesn't confirm a low one */
	CHECK(BattNote(&w, 0) == VM_BATT_OK);
	CHECK(BattNote(&w, 0) == VM_BATT_OK);
	CHECK(BattNote(&w, 3500) == VM_BATT_CHECK);
	CHECK(BattNote(&w, 0) == VM_BATT_OK);
	CHECK(BattNote(&w, 3500) == VM_BATT_CHECK);
	/* one very low and one low reading: only the low one is sure */
	w.pending = 0;
	CHECK(BattNote(&w, 3300) == VM_BATT_CHECK);
	CHECK(BattNote(&w, 3500) == VM_BATT_LOW);
	/* almost empty when first read */
	w.warned = w.pending = 0;
	CHECK(BattNote(&w, 3300) == VM_BATT_CHECK);
	CHECK(BattNote(&w, 3300) == VM_BATT_EMPTY);
	CHECK(BattNote(&w, 3500) == VM_BATT_OK);
	/* a missed reading keeps what was warned about */
	CHECK(BattNote(&w, 0) == VM_BATT_OK);
	CHECK(BattNote(&w, 3300) == VM_BATT_OK);
}

int main(void)
{
	test_bar();
	test_warn();
	test_odd();
	if (failures) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	printf("battery: all tests passed\n");
	return 0;
}
