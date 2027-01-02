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

static void test_percent(void)
{
	unsigned mv;
	UInt8 last = 0, pct;

	CHECK(BattPercent(0) == VM_BATT_UNKNOWN);
	CHECK(BattPercent(2499) == VM_BATT_UNKNOWN);
	CHECK(BattPercent(2500) == 0);
	CHECK(BattPercent(VM_BATT_EMPTY_MV) == 0);
	CHECK(BattPercent(3840) == 50);
	CHECK(BattPercent(3870) == 60);
	CHECK(BattPercent(3600) < 10);
	CHECK(BattPercent(4199) < 100);
	CHECK(BattPercent(4200) == 100);
	CHECK(BattPercent(65535) == 100);
	for (mv = 2500; mv <= 5000; mv++) {          /* never falls as the voltage rises, or jumps */
		pct = BattPercent((UInt16)mv);
		CHECK(pct >= last && pct <= last + 1);
		last = pct;
	}
	/* seen on the Neo: the voltage fell this far and the bars didn't show it */
	CHECK(BattPercent(4100) >= BattPercent(3970) + 10);
	CHECK(BattBar(4100) < VM_BATT_BAR_MAX);
	CHECK(BattBar(3970) < BattBar(4100));
}

static void test_due(void)
{
	CHECK(!BattDue(1000, 1000, VM_BATT_READ_SECS));
	CHECK(!BattDue(1299, 1000, VM_BATT_READ_SECS));
	CHECK(BattDue(1300, 1000, VM_BATT_READ_SECS));
	CHECK(BattDue(1000 + 8 * 3600UL, 1000, VM_BATT_READ_SECS));     /* slept all night */
	CHECK(BattDue(999, 1000, VM_BATT_READ_SECS));                   /* the clock was set back: don't wait for it to catch up */
	CHECK(!BattDue(1014, 1000, VM_BATT_CHECK_SECS) && BattDue(1015, 1000, VM_BATT_CHECK_SECS));
	/* Palm seconds since 1904 are past 2^31 */
	CHECK(!BattDue(0xE8000000UL + 10, 0xE8000000UL, VM_BATT_READ_SECS));
	CHECK(BattDue(0xE8000000UL + 300, 0xE8000000UL, VM_BATT_READ_SECS));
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
	test_percent();
	test_due();
	test_warn();
	test_odd();
	if (failures) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	printf("battery: all tests passed\n");
	return 0;
}
