/*
 * Host tests for the screens' run-time lines (src/screen_fmt.c): each fed its
 * longest realistic values must fit its screen's width in the large font,
 * which is what the user sees with Text size Large. Run with `make test`.
 */
#include <stdio.h>
#include <string.h>
#include "../src/screen_fmt.h"
#include "../src/batt_graph.h"
#include "../src/ui/text.h"
#include "../src/ui/glyphs.h"

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } \
} while (0)

/* Widths available: x to the right edge of each screen (see the Draw code). */
/* stats_form.c: its columns */
#define STATS_VALUE_X 58
#define STATS_GAUGE_X 93
#define W_NODE     155   /* x 5 */
#define W_CONTACT  151   /* the 153-wide gadget, x 1, right x - 1 */
#define W_TRACE    151

static void fits(const char *what, const Char *s, int maxW)
{
	int w = TxtWidth(s, (UInt16)strlen(s), TxtSmallWidth);

	if (w > maxW) {
		printf("FAIL %s: \"%s\" is %d px, room for %d\n", what, s, w, maxW);
		failures++;
	}
}

/* Rows s takes when word-wrapped to maxW. */
static int wrapped(const Char *s, int maxW)
{
	UInt16 len = (UInt16)strlen(s), used;
	int rows = 0;

	while (len) {
		TxtWrap(s, len, maxW, TxtSmallWidth, &used);
		if (used == 0)
			break;
		s += used;
		len -= used;
		rows++;
	}
	return rows;
}

static void test_secs(void)
{
	Char s[SCR_LINE];

	ScrSecs(s, 45);         CHECK(strcmp(s, "45s") == 0);
	ScrSecs(s, 720);        CHECK(strcmp(s, "12m") == 0);
	ScrSecs(s, 12000);      CHECK(strcmp(s, "3h 20m") == 0);
	ScrSecs(s, 187200UL);   CHECK(strcmp(s, "2d 4h") == 0);
}

static void test_stats(void)
{
	VmStats st;
	VmBattery b;
	ScrStats s;
	UInt16 k;

	memset(&st, 0, sizeof(st));
	memset(&b, 0, sizeof(b));
	ScrStatsText(&s, &st, &b, 0);
	CHECK(strcmp(s.volts, "-") == 0 && strcmp(s.storage, "-") == 0 && strcmp(s.up, "-") == 0 && !s.errors[0]);
	CHECK(strcmp(s.last, "-") == 0 && strcmp(s.cells[1][2], "-") == 0 && strcmp(s.noise, "noise floor") == 0);

	b.battMv = 4205;
	b.hasStorage = 1;
	b.usedKb = 312;
	b.totalKb = 4096;
	st.hasCore = st.hasRadio = st.hasPackets = 1;
	st.uptimeSecs = 84540UL;
	st.queueLen = 2;
	st.noiseFloor = -112;
	st.lastRssi = -87;
	st.lastSnrQ = 25;
	st.recvFlood = 99999UL;
	st.recvDirect = 100000UL;
	st.sentFlood = 9999999UL;
	st.sentDirect = 10000000UL;
	st.rxAirSecs = 720;
	st.txAirSecs = 15;
	ScrStatsText(&s, &st, &b, 1);
	CHECK(strcmp(s.volts, "4.20 V, 100%") == 0);
	b.battMv = 3970;
	ScrStatsText(&s, &st, &b, 1);
	CHECK(strcmp(s.volts, "3.97 V, 72%") == 0);
	b.battMv = 0;                /* a board that can't measure */
	ScrStatsText(&s, &st, &b, 1);
	CHECK(strcmp(s.volts, "0.00 V") == 0);
	CHECK(strcmp(s.storage, "7% of 4 MB") == 0 && s.storagePct == 7);
	CHECK(strcmp(s.up, "23h 29m, 2 queued") == 0);
	CHECK(strcmp(s.last, "-87 dBm, +6dB") == 0);
	CHECK(strcmp(s.cells[0][0], "99999") == 0 && strcmp(s.cells[0][1], "100k") == 0);
	CHECK(strcmp(s.cells[1][0], "9999k") == 0 && strcmp(s.cells[1][1], "10M") == 0);
	CHECK(strcmp(s.cells[0][2], "12m") == 0 && strcmp(s.cells[1][2], "15s") == 0);
	CHECK(strcmp(s.noise, "noise floor -112 dBm, 5 min") == 0);
	st.errFlags = 0x0104;
	b.usedKb = 20;
	b.totalKb = 512;
	ScrStatsText(&s, &st, &b, 1);
	CHECK(strcmp(s.errors, "0104") == 0 && strcmp(s.storage, "3% of 512 KB") == 0);
	b.usedKb = 600;
	ScrStatsText(&s, &st, &b, 1);
	CHECK(s.storagePct == 100);

	/* a radio up for years that hears a busy mesh */
	b.battMv = 65535;
	b.usedKb = 65535;
	b.totalKb = 65535;
	st.uptimeSecs = 999UL * 86400 + 23 * 3600;
	st.queueLen = 255;
	st.noiseFloor = -128;
	st.lastRssi = -128;
	st.lastSnrQ = -128;
	st.txAirSecs = st.rxAirSecs = 999UL * 86400 + 23 * 3600;
	st.recvFlood = st.recvDirect = st.sentFlood = st.sentDirect = 0xFFFFFFFFUL;
	ScrStatsText(&s, &st, &b, 1);
	fits("Stats volts", s.volts, 158 - STATS_GAUGE_X);
	fits("Stats storage", s.storage, 158 - STATS_GAUGE_X);
	fits("Stats up", s.up, 158 - STATS_VALUE_X);
	fits("Stats last", s.last, 158 - STATS_VALUE_X);
	fits("Stats label", "Last heard", STATS_VALUE_X - 3 - 3);
	fits("Stats heading", s.noise, 160 - 12);
	for (k = 0; k < 2; k++) {
		fits("Stats flood", s.cells[k][0], 77 - 34);
		fits("Stats direct", s.cells[k][1], 112 - 77 - 3);
		fits("Stats airtime", s.cells[k][2], 157 - 112 - 3);
	}
}

static void test_node(void)
{
	ScrTime t = { 12, 31, 23, 59 };
	Char s[SCR_LINE];

	ScrVisorClock(s, &t, -300);
	CHECK(strcmp(s, "Visor 12/31 23:59 (UTC-5:00)") == 0);
	ScrVisorClock(s, &t, 765);   /* +12:45, the widest zone */
	fits("Node clock", s, W_NODE);
	ScrRadioClock(s, NULL, 0);
	CHECK(strcmp(s, "Radio --") == 0);
	ScrRadioClock(s, &t, 0);
	CHECK(strcmp(s, "Radio 12/31 23:59 UTC") == 0);
	ScrRadioClock(s, &t, -179);
	CHECK(strcmp(s, "Radio 12/31 23:59 UTC") == 0);
	ScrRadioClock(s, &t, 180);
	CHECK(strcmp(s, "Radio: 3 min ahead") == 0);
	ScrRadioClock(s, &t, -59L * 60);
	CHECK(strcmp(s, "Radio: 1 h behind, check UTC") == 0);
	/* whole hours, near enough: a wrong UTC setting */
	ScrRadioClock(s, &t, 5 * 3600L + 100);
	CHECK(strcmp(s, "Radio: 5 h ahead, check UTC") == 0);
	ScrRadioClock(s, &t, 5 * 3600L - 100);
	CHECK(strcmp(s, "Radio: 5 h ahead, check UTC") == 0);
	ScrRadioClock(s, &t, 5 * 3600L + 1200);
	CHECK(strcmp(s, "Radio: 5 h 20 min ahead") == 0);
	ScrRadioClock(s, &t, -26 * 3600L);
	CHECK(strcmp(s, "Radio: 26 h behind") == 0);   /* more than any zone */
	ScrRadioClock(s, &t, -14 * 3600L);
	CHECK(strcmp(s, "Radio: 14 h behind, check UTC") == 0);
	fits("Node radio clock", s, W_NODE);
	ScrRadioClock(s, &t, -(47 * 3600L + 50 * 60));
	fits("Node radio clock", s, W_NODE);
	ScrRadioClock(s, &t, 7L * 86400);
	CHECK(strcmp(s, "Radio: 7 days ahead") == 0);
	ScrRadioClock(s, &t, -2147483647L - 1);
	CHECK(strcmp(s, "Radio: 24855 days behind") == 0);
	fits("Node radio clock", s, W_NODE);
}

static void test_contact(void)
{
	ScrTime t = { 12, 31, 23, 59 };
	Char s[SCR_LINE];

	/* only repeaters and rooms are logged into; 32 hops is the most a path holds */
	ScrContactSummary(s, GLYPH_REPEATER, "Repeater", "32 hops", 1);
	fits("Contact summary", s, W_CONTACT);
	ScrContactSummary(s, GLYPH_ROOM, "Room", "32 hops", 1);
	fits("Contact summary", s, W_CONTACT);
	ScrContactSummary(s, GLYPH_COMPANION, "Person", "32 hops", 0);
	fits("Contact summary", s, W_CONTACT);
	ScrContactSummary(s, GLYPH_COMPANION, "Person", "direct", 0);
	CHECK(strcmp(s + 1, " Person, direct") == 0);
	ScrContactsTitle(s, 12, 350);
	CHECK(strcmp(s, "Contacts (12)") == 0);
	ScrContactsTitle(s, 314, 350);
	CHECK(strcmp(s, "Contacts (314)") == 0);
	ScrContactsTitle(s, 315, 350);
	CHECK(strcmp(s, "Contacts (315 of 350)") == 0);
	ScrContactsTitle(s, 510, 510);
	CHECK(strlen(s) < SCR_CONTACTS_TITLE);
	ScrContactsTitle(s, 350, 0);
	CHECK(strcmp(s, "Contacts (350)") == 0);
	ScrContactAdvert(s, &t, "364d");
	CHECK(strcmp(s, "Advert 12-31 23:59 (364d ago)") == 0);
	fits("Contact advert", s, W_CONTACT);
	ScrContactAdvert(s, &t, "now");
	CHECK(strcmp(s, "Advert 12-31 23:59 (now)") == 0);
	ScrContactShare(s, 0xFF);
	CHECK(strcmp(s, "Telemetry: base, location, env") == 0);
	fits("Contact telemetry", s, W_CONTACT);
	ScrContactShare(s, VM_CONTACT_FAVOURITE);
	CHECK(strcmp(s, "Telemetry: not shared") == 0);
	ScrContactShare(s, VM_SHARE_LOC | VM_SHARE_ENV);
	CHECK(strcmp(s, "Telemetry: location, env") == 0);
}

static void test_trace(void)
{
	Char s[SCR_LINE];

	ScrTraceBack(s, 1250, 1);
	CHECK(strcmp(s, "Back in 1.2 s, 1 hop") == 0);
	ScrTraceBack(s, 99999UL, 64);
	fits("Trace", s, W_TRACE);
}

/* SB-LoRa Test wraps its lines at 154, so the check is that nothing is lost. */
static void test_flash(void)
{
	Char s[SCR_LINE];

	ScrSlotLine(s, "28000000", 0x1000000UL);
	CHECK(strcmp(s, "Slot: ok, window 16 MB at 28000000") == 0);
	CHECK(wrapped(s, 154) <= 2);
	ScrFlashId(s, "000122DA", 1);      CHECK(strcmp(s, "Flash ID: 000122DA, 1 MB, ok") == 0);
	CHECK(wrapped(s, 154) <= 2);
	ScrFlashId(s, "FFFFFFFF", 0);      CHECK(strcmp(s, "Flash ID: FFFFFFFF") == 0);
	ScrFlashLines(s, 'D', 0x0088);     CHECK(strcmp(s, "Flash: check D3 D7") == 0);
	ScrFlashLines(s, 'A', 0x100000UL); CHECK(strcmp(s, "Flash: check A20") == 0);
	ScrFlashLines(s, 'A', 0x1FFC00UL); CHECK(strcmp(s, "Flash: check A10 A11 A12 A13 +7") == 0);
	CHECK(wrapped(s, 154) <= 2);
}

/* Home: the unread count stays clear of the age and the name ("1" by "25m" read as 125m in the large font). */
static void test_home(void)
{
	static const UInt32 ages[] = { 5, 300, 1500, 3599, 3600, 82800UL, 86400UL * 28, 86400UL * 364, 31536000UL * 2 };
	static const unsigned counts[] = { 1, 2, 12, 99, 999 };
	Char age[12], badge[8];
	Int16 badgeR, nameW, ageW, badgeW;
	UInt16 i, j;

	for (i = 0; i < sizeof(ages) / sizeof(ages[0]); i++) {
		TxtFormatAge(age, ages[i]);
		ageW = TxtWidth(age, (UInt16)strlen(age), TxtSmallWidth);
		for (j = 0; j < 2 * (sizeof(counts) / sizeof(counts[0])); j++) {
			/* @: one of them mentions us */
			sprintf(badge, "%c%u", j % 2 ? '@' : GLYPH_COMPANION, counts[j / 2]);
			badgeW = TxtWidth(badge, (UInt16)strlen(badge), TxtSmallWidth);
			ScrHomeRow(ageW, badgeW, &badgeR, &nameW);
			CHECK(SCR_HOME_AGE_R - ageW - badgeR >= SCR_HOME_GAP);
			CHECK(SCR_HOME_NAME_X + nameW + 2 <= badgeR - badgeW);
			CHECK(nameW >= 35);     /* still shows some of the name */
		}
		ScrHomeRow(ageW, 0, &badgeR, &nameW);
		CHECK(SCR_HOME_NAME_X + nameW + SCR_HOME_GAP == SCR_HOME_AGE_R - ageW);
	}
	CHECK(SCR_HOME_PREVIEW_X - SCR_HOME_AGE_R >= (gTxtLarge ? 5 : 3));
	/* no messages: the name has the row */
	ScrHomeRow(0, 0, &badgeR, &nameW);
	CHECK(SCR_HOME_NAME_X + nameW == SCR_HOME_RIGHT);
}

static int width(const char *s)
{
	return TxtWidth(s, (UInt16)strlen(s), TxtSmallWidth);
}

/* Rows with fixed columns: each column's longest text ends before the next starts. */
static void test_columns(void)
{
	static const char *longTypes[] = { "Request", "Response", "DM", "Ack", "Advert", "Channel", "Ch data", "Anon req",
		"Path", "Trace", "Multipart", "Control", "Raw", "Other" };
	static const char *shortTypes[] = { "Req", "Resp", "DM", "Ack", "Advert", "Chan", "ChData", "Anon",
		"Path", "Trace", "Multi", "Ctrl", "Raw", "Other" };
	char hex[40];
	UInt16 i;

	/* a contact's key, and all of it */
	memset(hex, '0', sizeof(hex));
	hex[2 * SCR_KEY_BYTES] = 0;
	CHECK(width("Key") < SCR_KEY_X);
	CHECK(SCR_KEY_X + width(hex) <= W_CONTACT);
	CHECK(SCR_KEY_BYTES * SCR_KEY_ROWS >= 32 && SCR_KEY_BYTES * (SCR_KEY_ROWS - 1) < 32);
	/* when a node was heard, its signal, and how */
	CHECK(width("12-31 18:06") + 2 < SCR_HEARD_SNR_X);
	CHECK(SCR_HEARD_SNR_X + width(gTxtLarge ? "-10dB -107" : "-10dB -107dBm") + 3 <= W_CONTACT - width("relay x2"));
	CHECK(width("12-31 18:06") + 3 <= W_CONTACT - width("advert via 12 hops"));
	/* Heard Packets */
	CHECK(width(gTxtLarge ? "18:08" : "18:08:33") < SCR_PKT_TYPE_X);
	for (i = 0; i < sizeof(longTypes) / sizeof(longTypes[0]); i++)
		CHECK(SCR_PKT_TYPE_X + width(gTxtLarge ? shortTypes[i] : longTypes[i]) < SCR_PKT_HOPS_X);
	CHECK(SCR_PKT_HOPS_X + width("63 hops") < SCR_PKT_WHO_X && SCR_PKT_HOPS_X + width("direct") < SCR_PKT_WHO_X);
	CHECK(SCR_PKT_WHO_X + width("0351") + 3 <= W_CONTACT - width("-10dB"));
	/* the console */
	CHECK(SCR_REMOTE_X + SCR_REMOTE_W <= W_CONTACT);
}

/* An actions popup stays on the screen, whichever row it's for (Home's list ends at 144, a conversation's at 120). */
static void test_popup(void)
{
	static const Int16 bottoms[] = { 144, 120 };
	static const Int16 rowHs[] = { 8, 10, 11 };
	Int16 a, r, n, top, h, y;

	for (a = 0; a < 2; a++)
		for (r = 0; r < 3; r++)
			for (n = 1; n <= 9; n++)
				for (top = 16; top + rowHs[r] <= bottoms[a]; top += rowHs[r]) {
					h = n * 11 + 2;
					y = ScrPopupTop(top, top + rowHs[r], bottoms[a], h);
					CHECK(y >= 1 && y + h <= bottoms[a]);
				}
	CHECK(ScrPopupTop(16, 26, 120, 79) == 26);       /* below */
	CHECK(ScrPopupTop(106, 116, 120, 79) == 27);     /* above */
	CHECK(ScrPopupTop(60, 70, 120, 79) == 41);       /* neither fits: it was at -19 */
}

/* Battery History (batt_form.c): its two lines in 154 px, and the scale's volts right of a graph that ends at 128. */
static void test_batt(void)
{
	static const VmBattSample far[2] = { { 0, 13444 }, { 1, 14444 } };
	VmBattSample s[VM_BATT_SAMPLES];
	Char t[48];
	UInt16 i;

	for (i = 0; i < VM_BATT_SAMPLES; i++)
		s[i] = far[i & 1];
	BattSummary(t, s, VM_BATT_SAMPLES);
	CHECK(strlen(t) < sizeof(t) && TxtWidth(t, (UInt16)strlen(t), TxtSmallWidth) <= 154);
	strcpy(t, "14.44 V on 12-28 18:06");
	CHECK(TxtWidth(t, (UInt16)strlen(t), TxtSmallWidth) <= 154);
	BattVolts(t, 14444);
	CHECK(157 - TxtWidth(t, (UInt16)strlen(t), TxtSmallWidth) > 128);
}

/* The player's line under its title (song_form.c, 154 px). */
static void test_song(void)
{
	Char s[SCR_LINE];

	ScrSong(s, 2, 5, 186, 16, 4, 1);        CHECK(strcmp(s, "0:02/0:05 186 bpm 4/4 loop") == 0);
	ScrSong(s, -1, 72, 120, 12, 4, 0);     CHECK(strcmp(s, "1:12 120 bpm 3/4") == 0);
	ScrSong(s, -1, 9, 90, 14, 4, 0);       CHECK(strcmp(s, "0:09 90 bpm 7/8") == 0);
	ScrSong(s, -1, 9, 90, 13, 4, 0);       CHECK(strcmp(s, "0:09 90 bpm 13/16") == 0);
	ScrSong(s, -1, 9, 90, 7, 3, 0);        CHECK(strcmp(s, "0:09 90 bpm") == 0);
	/* an odd bar (255/32) is cut short */
	ScrSong(s, 600, 600, 295, 30, 8, 1);       fits("song", s, 154);
}

int main(void)
{
	test_flash();
	test_song();
	test_popup();
	test_home();
	test_columns();
	gTxtLarge = 1;
	test_song();
	test_home();
	test_columns();
	test_secs();
	test_stats();
	test_node();
	test_contact();
	test_trace();
	gTxtLarge = 0;
	test_batt();
	gTxtLarge = 1;
	test_batt();
	if (failures) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	printf("screens: all tests passed\n");
	return 0;
}
