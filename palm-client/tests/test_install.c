/*
 * Host-side tests for the module's installer (module/install_core.c): every
 * step failing, with and without an old VisorMesh, and a reset at every step.
 * Run with `make test`.
 */
#include <setjmp.h>
#include <stdio.h>
#include <string.h>
#include "../module/install_core.h"

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } \
} while (0)

/* What memory and the module hold. IDs: the old app 10, copies from 20 up. */
static struct { LocalID id; UInt16 version; int whole; } app, copy, source;
static LocalID nextId;
static int notified;

enum { F_NONE, F_DROP, F_ROOM, F_COPY, F_HALF, F_SAME, F_DELETE, F_FINISH, F_COUNT };
static int fault;          /* this step fails */
static int resetAt, calls; /* the Visor resets on entering this call */
static jmp_buf reset;

static void Step(void)
{
	if (++calls == resetAt)
		longjmp(reset, 1);
}

Boolean InsFindApp(LocalID *id, UInt16 *version)
{
	Step();
	if (!app.id)
		return 0;
	*id = app.id;
	*version = app.version;
	return 1;
}

Boolean InsFindSource(LocalID *id, UInt16 *version)
{
	Step();
	if (!source.id)
		return 0;
	*id = source.id;
	*version = source.version;
	return 1;
}

Boolean InsDropUnfinished(void)
{
	Step();
	if (copy.id && fault == F_DROP)
		return 0;
	copy.id = 0;
	return 1;
}

Boolean InsRoom(LocalID s) { Step(); CHECK(s == source.id); return fault != F_ROOM; }

Boolean InsCopy(LocalID s, LocalID *id)
{
	CHECK(s == source.id && !copy.id);
	copy.version = source.version;
	copy.whole = 0;
	if (fault == F_COPY)
		return 0;
	copy.id = nextId++;
	Step();                    /* a reset here leaves half a copy */
	if (fault == F_HALF)
		return 0;
	copy.whole = fault != F_SAME;
	*id = copy.id;
	return 1;
}

Boolean InsSame(LocalID s, LocalID c) { Step(); CHECK(s == source.id && c == copy.id); return copy.whole; }

Boolean InsDelete(LocalID id)
{
	Step();
	CHECK(id == app.id && copy.id && copy.whole);   /* never before the copy is good */
	if (fault == F_DELETE)
		return 0;
	app.id = 0;
	return 1;
}

Boolean InsFinish(LocalID c)
{
	Step();
	CHECK(c == copy.id && copy.whole && !app.id);
	if (fault == F_FINISH)
		return 0;
	app = copy;
	copy.id = 0;
	return 1;
}

void InsNotify(LocalID id) { Step(); CHECK(id == app.id); notified++; }

static void Setup(int old, UInt16 oldVersion, UInt16 version)
{
	memset(&app, 0, sizeof(app));
	memset(&copy, 0, sizeof(copy));
	source.id = 99;
	source.version = version;
	source.whole = 1;
	if (old) {
		app.id = 10;
		app.version = oldVersion;
		app.whole = 1;
	}
	nextId = 20;
	fault = F_NONE;
	resetAt = calls = notified = 0;
}

static void test_choice(void)
{
	LocalID run;

	Setup(0, 0, 200);
	CHECK(InstallRun(&run) == INS_INSTALLED && run == app.id && app.version == 200 && notified == 1);
	CHECK(InstallRun(&run) == INS_CURRENT && run == app.id && notified == 1);
	Setup(1, 1, 200);              /* releases up to 0.2 were all version 1 */
	CHECK(InstallRun(&run) == INS_INSTALLED && run == app.id && app.version == 200);
	Setup(1, 200, 200);            /* the same: a newer build HotSynced during development stays */
	CHECK(InstallRun(&run) == INS_CURRENT && run == 10 && app.id == 10);
	Setup(1, 300, 200);
	CHECK(InstallRun(&run) == INS_CURRENT && run == 10 && app.version == 300);
	Setup(1, 1, 200);
	source.id = 0;
	CHECK(InstallRun(&run) == INS_CURRENT && run == 10);
	Setup(0, 0, 200);
	source.id = 0;
	CHECK(InstallRun(&run) == INS_NO_SOURCE && run == 0);
}

static void test_faults(void)
{
	static const UInt8 want[F_COUNT] = { INS_INSTALLED, INS_FAILED, INS_NO_ROOM, INS_FAILED,
	                                     INS_FAILED, INS_MISMATCH, INS_FAILED, INS_FAILED };
	LocalID run;
	int f, old;

	for (old = 0; old < 2; old++)
		for (f = 1; f < F_COUNT; f++) {
			if (f == F_DELETE && !old)
				continue;
			Setup(old, 100, 200);
			fault = f;
			if (f == F_DROP) {
				copy.id = 15;
				copy.whole = 0;
			}
			CHECK(InstallRun(&run) == want[f]);
			CHECK(run == app.id && notified == 0);
			CHECK(!old || f == F_FINISH || app.id == 10);   /* the old one survives */
			CHECK(f == F_DROP || !copy.id);
			fault = F_NONE;
			CHECK(InstallRun(&run) == INS_INSTALLED && run == app.id && app.version == 200 && !copy.id);
		}
}

static void test_reset(void)
{
	LocalID run;
	int old, total, at;

	for (old = 0; old < 2; old++) {
		Setup(old, 100, 200);
		InstallRun(&run);
		total = calls;
		CHECK(total >= 8);
		for (at = 1; at <= total; at++) {
			Setup(old, 100, 200);
			resetAt = at;
			if (setjmp(reset) == 0)
				InstallRun(&run);
			CHECK(!app.id || app.whole);
			resetAt = 0;
			InstallRun(&run);
			CHECK(run && run == app.id && app.whole && app.version == 200 && !copy.id);
		}
	}
}

int main(void)
{
	test_choice();
	test_faults();
	test_reset();
	if (failures) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	printf("install: all tests passed\n");
	return 0;
}
