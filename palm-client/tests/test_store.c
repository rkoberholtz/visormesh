/* Host-side tests for drafts, remembered passwords and battery readings (src/store.c and its users). */
#include <PalmOS.h>
#include "palm/dm_fake.h"
#include "../src/channels.h"
#include "../src/drafts.h"
#include "../src/passwords.h"
#include "../src/batt_log.h"

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } \
} while (0)

/* slot 1 and 2 hold the channels with these secrets; 0: empty */
static UInt8 gSlots[3];
Boolean ChannelsFindSlot(UInt8 slot, VmChannel *c)
{
	if (slot > 2 || !gSlots[slot])
		return 0;
	memset(c, 0, sizeof(*c));
	memset(c->secret, gSlots[slot], sizeof(c->secret));
	return 1;
}

static VmConv Channel(UInt8 slot) { VmConv c; memset(&c, 0, sizeof(c)); c.channel = slot; return c; }
static VmConv Person(UInt8 k) { VmConv c; memset(&c, k, sizeof(c)); c.type = VM_CONV_DIRECT; return c; }

static int Is(VmConv c, const char *want)
{
	Char t[VM_DRAFT_MAX];
	Boolean has = DraftLoad(&c, t);

	return strcmp(t, want) == 0 && has == (*want != 0) && gDmLocks == 0;
}

static void Drafts(void)
{
	VmConv ann = Person(7), bob = Person(8), one = Channel(1), two = Channel(2);
	char longText[400], t[16];
	int i;

	CHECK(Is(ann, ""));
	DraftSave(&ann, "half a sen");
	DraftSave(&bob, "other");
	CHECK(Is(ann, "half a sen") && Is(bob, "other"));
	DraftSave(&ann, "half a sentence");
	CHECK(Is(ann, "half a sentence") && Is(bob, "other"));
	DraftsClose();          /* a restart */
	CHECK(Is(ann, "half a sentence"));
	DraftSave(&ann, NULL);
	DraftSave(&bob, "");
	CHECK(Is(ann, "") && Is(bob, ""));

	/* no memory: the last one saved stays */
	DraftSave(&ann, "first");
	gDmFull = 1;
	DraftSave(&ann, "second");
	gDmFull = 0;
	CHECK(Is(ann, "first"));

	/* a channel's follows it to another slot, and never shows in the channel that takes its slot */
	gSlots[1] = 0x11;
	gSlots[2] = 0x22;
	DraftSave(&one, "for 11");
	gSlots[1] = 0x33;
	gSlots[2] = 0x11;
	CHECK(Is(one, "") && Is(two, "for 11"));
	/* one that was left isn't saved */
	gSlots[1] = 0;
	DraftSave(&one, "too late");
	CHECK(Is(one, ""));
	gSlots[1] = 0x33;
	CHECK(Is(one, ""));

	memset(longText, 'x', sizeof(longText));
	longText[399] = 0;
	DraftSave(&ann, longText);
	longText[VM_DRAFT_MAX - 1] = 0;
	CHECK(Is(ann, longText));
	/* bounded: the newest 40 stay */
	for (i = 0; i < 60; i++) {
		VmConv c = Person((UInt8)(100 + i));

		sprintf(t, "d%d", i);
		DraftSave(&c, t);
	}
	CHECK(Is(Person(100), "") && Is(Person(119), "") && Is(Person(120), "d20") && Is(Person(159), "d59"));
}

static void Passwords(void)
{
	UInt8 a[VM_PUB_KEY_SIZE], b[VM_PUB_KEY_SIZE];
	Char pw[VM_NAME_SIZE];

	memset(a, 1, sizeof(a));
	memcpy(b, a, sizeof(b));
	b[31] = 2;              /* the whole key counts */
	CHECK(!PasswordGet(a, pw) && !*pw);
	CHECK(PasswordPut(a, "hunter2") && PasswordPut(b, ""));
	CHECK(PasswordGet(a, pw) && strcmp(pw, "hunter2") == 0);
	CHECK(PasswordGet(b, pw) && !*pw);          /* a guest's empty one is remembered too */
	PasswordsClose();
	CHECK(PasswordGet(a, pw) && strcmp(pw, "hunter2") == 0);
	/* HotSync doesn't copy them */
	CHECK(!(DmFakeAttrs("VisorMeshLogins") & dmHdrAttrBackup));
	CHECK(DmFakeAttrs("VisorMeshDrafts") & dmHdrAttrBackup);
	gDmFull = 1;
	CHECK(!PasswordPut(a, "new"));
	gDmFull = 0;
	CHECK(PasswordGet(a, pw) && strcmp(pw, "hunter2") == 0);
	/* a replaced or forgotten one is gone, blanked before its record is dropped */
	CHECK(PasswordPut(a, "correcthorse") && !DmFakeHolds("VisorMeshLogins", "hunter2", 7) && !DmFakeDropped("hunter2", 7));
	CHECK(PasswordForget(a) && !PasswordGet(a, pw) && !*pw);
	CHECK(!DmFakeHolds("VisorMeshLogins", "correcthorse", 12) && !DmFakeDropped("correcthorse", 12));
	PasswordsClose();
	CHECK(!PasswordGet(a, pw) && PasswordForget(a) && PasswordGet(b, pw) && gDmLocks == 0);
}

static void Battery(void)
{
	UInt8 node[6] = { 1, 2, 3, 4, 5, 6 };
	VmBattSample s[VM_BATT_SAMPLES];
	UInt16 n, i, lo, hi;
	Int16 x, y, last = -1;
	Char t[48];
	UInt32 t0 = 1798000000UL, day = 86400;

	CHECK(BattLogGet(node, s) == 0);
	BattLogNote(node, 0, t0);               /* a board that can't measure */
	CHECK(BattLogGet(node, s) == 0);
	BattLogNote(node, 3900, t0);
	BattLogNote(node, 3950, t0 + 60);       /* soon after: replaces it */
	BattLogNote(node, 4100, t0 + 2 * day);
	BattLogNote(node, 3610, t0 + day);      /* out of order, after a clock change */
	BattLogClose();
	n = BattLogGet(node, s);
	CHECK(n == 3 && s[0].mv == 3950 && s[0].when == t0 + 60 && s[1].mv == 3610 && s[2].mv == 4100);
	BattRange(s, n, &lo, &hi);
	CHECK(lo == 3600 && hi == 4200);
	BattPoint(s, n, 0, lo, hi, 120, 90, &x, &y);
	CHECK(x == 0 && y > 0 && y < 89);
	BattPoint(s, n, 2, lo, hi, 120, 90, &x, &y);
	CHECK(x == 119);
	BattSummary(t, s, n);
	CHECK(strcmp(t, "3.61 to 4.10 V, 3 readings") == 0);
	BattVolts(t, 4005);
	CHECK(strcmp(t, "4.01") == 0);

	/* full: the oldest go, in order, within the graph, however long the time */
	for (i = 0; i < 200; i++)
		BattLogNote(node, (UInt16)(3500 + i), t0 + (3 + i * 30UL) * day);
	n = BattLogGet(node, s);
	CHECK(n == VM_BATT_SAMPLES && s[n - 1].mv == 3699 && s[0].mv == 3699 - 63);
	BattRange(s, n, &lo, &hi);
	for (i = 0; i < n; i++) {
		BattPoint(s, n, i, lo, hi, 120, 90, &x, &y);
		CHECK(x >= last && x < 120 && y >= 0 && y < 90);
		last = x;
	}
	BattLogNote(node, 3000, t0);            /* older than all it holds */
	CHECK(BattLogGet(node, s) == VM_BATT_SAMPLES && s[0].mv == 3636);
	/* one reading, or several the same: still a range */
	s[0].mv = 65535;
	BattRange(s, 1, &lo, &hi);
	s[0].mv = 4000;
	BattRange(s, 1, &lo, &hi);
	BattPoint(s, 1, 0, lo, hi, 120, 90, &x, &y);
	CHECK(hi - lo == 200 && x == 60 && y >= 0 && y < 90);
	CHECK(gDmLocks == 0);
}

int main(void)
{
	Drafts();
	Passwords();
	Battery();
	if (failures) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	printf("store: all tests passed\n");
	return 0;
}
