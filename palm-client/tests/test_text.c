/* Host-side tests for the small-font text layout. Run with `make test`. */
#include <stdio.h>
#include <string.h>
#include "../src/ui/text.h"
#include "../src/ui/fontmetrics.h"
#include "../src/ui/glyphs.h"

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } \
} while (0)

/* Fixed-width stand-in: every character 4 px, so expectations are easy to read. */
static Int16 Four(Char c)
{
	(void)c;
	return 4;
}

static void test_metrics(void)
{
	CHECK(TxtSmallWidth('A') == 4);
	CHECK(TxtSmallWidth((Char)0x80) == 5);       /* the star glyph is drawn 5 px wide */
	CHECK(TxtWidth("abc", 3, TxtSmallWidth) == 12);
}

static void test_fit_and_wrap(void)
{
	const char *t = "I'll bring a spare antenna for anyone";
	UInt16 n, used;

	CHECK(TxtFit("abcdef", 6, 12, Four) == 3);
	CHECK(TxtFit("abcdef", 6, 100, Four) == 6);

	/* 20 px = 5 characters: "I'll " fits, so the break is after "I'll" */
	n = TxtWrap(t, strlen(t), 20, Four, &used);
	CHECK(n == 4 && used == 5);

	/* 13 chars wide: "I'll bring a " -> "I'll bring a" */
	n = TxtWrap(t, strlen(t), 13 * 4, Four, &used);
	CHECK(n == 12 && memcmp(t, "I'll bring a", 12) == 0 && used == 13);

	/* a word longer than the line is broken */
	n = TxtWrap("https://example.com/long", 24, 10 * 4, Four, &used);
	CHECK(n == 10 && used == 10);

	/* line breaks end the line and are consumed */
	n = TxtWrap("ab\ncd", 5, 100, Four, &used);
	CHECK(n == 2 && used == 3);
	n = TxtWrap("ab\r\ncd", 6, 100, Four, &used);
	CHECK(n == 2 && used == 4);
	n = TxtWrap("\n\nx", 3, 100, Four, &used);            /* an empty line */
	CHECK(n == 0 && used == 1);
	n = TxtWrap("abcdef ghij\nk", 13, 5 * 4, Four, &used);  /* the width wraps before the break */
	CHECK(n == 5 && used == 5);

	/* a mention isn't split, unless it alone is longer than the line */
	n = TxtWrap("hi @[Ann Lee] ok", 16, 12 * 4, Four, &used);
	CHECK(n == 2 && used == 3);
	n = TxtWrap("@[A very long name] x", 21, 10 * 4, Four, &used);
	CHECK(n == 8 && used == 9);         /* at its last space, as before */

	/* the rest fits */
	n = TxtWrap("short", 5, 100, Four, &used);
	CHECK(n == 5 && used == 5);

	/* a whole transcript paragraph wraps into lines that each fit */
	{
		const char *p = t;
		UInt16 left = strlen(t), lines = 0;

		while (left) {
			n = TxtWrap(p, left, 26 * 4, TxtSmallWidth, &used);
			CHECK(TxtWidth(p, n, TxtSmallWidth) <= 26 * 4);
			CHECK(used > 0);
			p += used;
			left -= used;
			lines++;
		}
		CHECK(lines == 2);
	}
}

static void test_age_and_snr(void)
{
	char buf[16];

	{
		/* thumbs up with a skin tone, tears of joy, rolling (same glyph), a heart with VS16, 100, a rocket */
		static const UInt8 em[] = {
			0xF0, 0x9F, 0x91, 0x8D, 0xF0, 0x9F, 0x8F, 0xBD,
			0xF0, 0x9F, 0x98, 0x82, 0xF0, 0x9F, 0xA4, 0xA3,
			0xE2, 0x9D, 0xA4, 0xEF, 0xB8, 0x8F,
			0xF0, 0x9F, 0x92, 0xAF, 0xF0, 0x9F, 0x9A, 0x80
		};
		Char o[16];

		CHECK(TxtUtf8ToPalm(em, sizeof(em), o, sizeof(o)) == 6);
		CHECK(o[0] == GLYPH_THUMBS && o[1] == GLYPH_LAUGH && o[2] == GLYPH_LAUGH);
		CHECK(o[3] == GLYPH_HEART && o[4] == GLYPH_HUNDRED && o[5] == GLYPH_EMOJI);
	}
	{
		static const UInt8 key[] = { 0x00, 0x9c, 0xd8, 0xff, 0x0a };
		Char hex[11];

		TxtHex(key, 5, hex);    CHECK(strcmp(hex, "009cd8ff0a") == 0);
		TxtHex(key, 0, hex);    CHECK(hex[0] == 0);
	}
	TxtFormatAge(buf, 0);       CHECK(strcmp(buf, "now") == 0);
	TxtFormatAge(buf, 59);      CHECK(strcmp(buf, "now") == 0);
	TxtFormatAge(buf, 300);     CHECK(strcmp(buf, "5m") == 0);
	TxtFormatAge(buf, 82800);   CHECK(strcmp(buf, "23h") == 0);
	TxtFormatAge(buf, 259200);  CHECK(strcmp(buf, "3d") == 0);
	TxtFormatAge(buf, 63072000UL); CHECK(strcmp(buf, "2y") == 0);

	TxtFormatSnr(buf, 24);      CHECK(strcmp(buf, "+6dB") == 0);
	TxtFormatSnr(buf, 26);      CHECK(strcmp(buf, "+7dB") == 0);   /* 6.5 rounds away from zero */
	TxtFormatSnr(buf, -10);     CHECK(strcmp(buf, "-3dB") == 0);   /* -2.5 */
	TxtFormatSnr(buf, 1);       CHECK(strcmp(buf, "0dB") == 0);
	TxtFormatSnr(buf, 127);     CHECK(strcmp(buf, "+32dB") == 0);
}

static void test_sender_split(void)
{
	CHECK(TxtSplitSender("Alice: hi all", 13) == 5);
	CHECK(TxtSplitSender("no sender here", 14) == 0);
	CHECK(TxtSplitSender("time 12:30 ok", 13) == 0);       /* colon not followed by a space */
	CHECK(TxtSplitSender(": empty name", 12) == 0);
	CHECK(TxtSplitSender("Alice:", 6) == 0);
}

/* in as the Visor shows it. */
static void shows(const char *in, const char *want)
{
	char out[48];
	UInt16 n = TxtUtf8ToPalm((const UInt8 *)in, (UInt16)strlen(in), out, sizeof(out));

	if (n != strlen(want) || strcmp(out, want) != 0)
		printf("FAIL \"%s\" shows as \"%s\"\n", in, out);
	CHECK(n == strlen(want) && strcmp(out, want) == 0);
}

/* Characters drawn with one that looks alike, and ones that aren't meant to be seen. */
static void test_alike(void)
{
	char out[4];

	shows("\u22C6 \u2605 \u2606 \u2B50 \u2726 \U0001F31F", "\x80 \x80 \x80 \x80 \x80 \x80");
	/* data hidden after an emoji, as some app on the mesh does, and after plain text */
	shows("ha \U0001F602\u2060\U000E01B0\U000E0181\uFE03\U000E0100\U000E01EF", "ha \x92");
	shows("ok\uFE00\uFE0F\U000E0155!", "ok!");
	shows("\U0001F602\U000E0155\U0001F602", "\x92\x92");
	shows("\uFEFFa\u202Ab\u202C\u2066c\u2069", "abc");
	shows("e\u0301a\u0361b", "eab");
	shows("(\u256F\u00B0\u25A1\u00B0)\u256F\uFE35 \u253B\u2501\u253B", "(/\xB0\x83\xB0)/~ +\x8D+");
	shows("\u251C\u2500 a", "+\x8D a");
	shows("\u25D3\u2B55\u2299", "\x81\x86\x84");
	shows("\u2B1B\u25B6\u25C0\u25BC", "\x83\x9B\x8B\x8A");
	shows("x\u2122 no\u203C \u2049", "xTM no!! !?");
	shows("\u2194\u2195\u2B06\uFE0F\u27A1", "\x8E\x8F\x89\x8A\x89\x8F");
	shows("\u23F0\u23F3\u23FE", "\x99\x99\x1C");
	shows("\U0001D593\U0001D594 \U0001D400\U0001D433 \U0001D7D8\U0001D7FF", "no Az 09");
	shows("\uFF08\uFF21\uFF5E\u3000\u2009.", "(A~  .");
	shows("\u30C4\u0CA0\u4E07", "???");
	/* two characters, and room for one */
	CHECK(TxtUtf8ToPalm((const UInt8 *)"ab\u203C", 5, out, sizeof(out)) == 3 && strcmp(out, "ab!") == 0);
}

static void test_utf8(void)
{
	char out[32];
	static const UInt8 cafe[] = { 'c', 'a', 'f', 0xC3, 0xA9 };
	static const UInt8 dots[] = { 'a', 0xE2, 0x80, 0xA6 };
	static const UInt8 emoji[] = { 'h', 'i', ' ', 0xF0, 0x9F, 0x91, 0x8B };
	static const UInt8 broken[] = { 'x', 0xC3 };

	CHECK(TxtUtf8ToPalm(cafe, sizeof(cafe), out, sizeof(out)) == 4 && (unsigned char)out[3] == 0xE9);
	CHECK(TxtUtf8ToPalm(dots, sizeof(dots), out, sizeof(out)) == 2 && out[1] == GLYPH_ELLIPSIS);
	CHECK(TxtUtf8ToPalm(emoji, sizeof(emoji), out, sizeof(out)) == 4 && out[3] == GLYPH_WAVE);
	{
		/* "a→b" (arrow), "“hi”" (curly quotes), "x—y" (em dash), "❤️" (heart + VS16) */
		static const UInt8 arrow[] = { 'a', 0xE2, 0x86, 0x92, 'b' };
		static const UInt8 quotes[] = { 0xE2, 0x80, 0x9C, 'h', 'i', 0xE2, 0x80, 0x9D };
		static const UInt8 dash[] = { 'x', 0xE2, 0x80, 0x94, 'y' };
		static const UInt8 heart[] = { 0xE2, 0x9D, 0xA4, 0xEF, 0xB8, 0x8F };
		static const UInt8 check[] = { 0xE2, 0x9C, 0x93 };

		CHECK(TxtUtf8ToPalm(arrow, sizeof(arrow), out, sizeof(out)) == 3 && out[1] == GLYPH_RIGHT);
		CHECK(TxtUtf8ToPalm(quotes, sizeof(quotes), out, sizeof(out)) == 4 && strcmp(out, "\"hi\"") == 0);
		CHECK(TxtUtf8ToPalm(dash, sizeof(dash), out, sizeof(out)) == 3 && strcmp(out, "x-y") == 0);
		CHECK(TxtUtf8ToPalm(heart, sizeof(heart), out, sizeof(out)) == 1 && out[0] == GLYPH_HEART);
		CHECK(TxtUtf8ToPalm(check, sizeof(check), out, sizeof(out)) == 1 && out[0] == GLYPH_ACKED);
	}
	CHECK(TxtUtf8ToPalm(broken, sizeof(broken), out, sizeof(out)) == 2 && strcmp(out, "x?") == 0);
	CHECK(TxtUtf8ToPalm((const UInt8 *)"abcdef", 6, out, 4) == 3 && strcmp(out, "abc") == 0);
}

/* What in comes out as, compared with want. */
static int Shows(const char *in, const char *want)
{
	char out[64];
	UInt16 n = TxtUtf8ToPalm((const UInt8 *)in, (UInt16)strlen(in), out, sizeof(out));

	return n == strlen(want) && strcmp(out, want) == 0;
}

static void test_emoji(void)
{
	char glyph[3] = { 'a', 0, 0 }, back[16], all[40];
	UInt8 out[16];
	UInt16 i, n;
	int c;

	/* every emoji glyph goes out as one emoji and comes back as itself; no text character is one */
	for (i = 0; i < VM_EMOJI_CPS; i++) {
		glyph[1] = (char)gEmojiGlyphs[i];
		CHECK(TxtIsSymbol(glyph[1]) && gSmallFontWidths[gEmojiGlyphs[i]] >= 5);
		n = TxtPalmToUtf8(glyph, 2, out, sizeof(out));
		CHECK(n > 3 && TxtUtf8ToPalm(out, n, back, sizeof(back)) == 2 && strcmp(back, glyph) == 0);
	}
	/* those that are text symbols on their own are sent with the emoji selector */
	glyph[0] = GLYPH_SUN;
	CHECK(TxtPalmToUtf8(glyph, 1, out, sizeof(out)) == 6 && memcmp(out, "\xE2\x98\x80\xEF\xB8\x8F", 6) == 0);
	glyph[0] = GLYPH_RAIN;
	CHECK(TxtPalmToUtf8(glyph, 1, out, sizeof(out)) == 7 && memcmp(out, "\xF0\x9F\x8C\xA7\xEF\xB8\x8F", 7) == 0);
	glyph[0] = GLYPH_COFFEE;
	CHECK(TxtPalmToUtf8(glyph, 1, out, sizeof(out)) == 3);

	/* a duck; a goose has no glyph; similar ones share */
	CHECK(Shows("\xF0\x9F\xA6\x86", (char[]){ GLYPH_DUCK, 0 }));
	CHECK(Shows("\xF0\x9F\xAA\xBF", (char[]){ GLYPH_EMOJI, 0 }));
	CHECK(Shows("\xF0\x9F\x8D\xBB", (char[]){ GLYPH_BEER, 0 }));
	/* U+F44D, a private-use character, isn't U+1F44D */
	CHECK(Shows("\xEF\x91\x8D", "?"));

	/* joined: shrugging man; black bird then text; family; heart on fire; then a separate emoji */
	CHECK(Shows("\xF0\x9F\xA4\xB7\xE2\x80\x8D\xE2\x99\x82\xEF\xB8\x8F ok", (char[]){ GLYPH_SHRUG, ' ', 'o', 'k', 0 }));
	CHECK(Shows("\xF0\x9F\x90\xA6\xE2\x80\x8D\xE2\xAC\x9Bx", (char[]){ GLYPH_BIRD, 'x', 0 }));
	CHECK(Shows("\xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x91\xA7", (char[]){ GLYPH_EMOJI, 0 }));
	CHECK(Shows("\xE2\x9D\xA4\xEF\xB8\x8F\xE2\x80\x8D\xF0\x9F\x94\xA5\xF0\x9F\x94\xA5", (char[]){ GLYPH_HEART, GLYPH_FIRE, 0 }));
	/* a joiner in plain text joins nothing */
	CHECK(Shows("a\xE2\x80\x8D\xF0\x9F\x94\xA5", (char[]){ 'a', GLYPH_FIRE, 0 }));

	/* the US flag, Scotland's (a black flag and tags), keycap 1 */
	CHECK(Shows("\xF0\x9F\x87\xBA\xF0\x9F\x87\xB8!", "US!"));
	CHECK(Shows("\xF0\x9F\x8F\xB4\xF3\xA0\x81\xA7\xF3\xA0\x81\xA2\xF3\xA0\x81\xBF", (char[]){ GLYPH_EMOJI, 0 }));
	CHECK(Shows("1\xEF\xB8\x8F\xE2\x83\xA3 up", "1 up"));

	/* control characters in a message don't become emoji; line breaks and tabs stay */
	for (c = 1, n = 0; c < 0x20; c++)
		all[n++] = (char)c;
	all[n++] = 0x7F;
	all[n] = 0;
	CHECK(Shows(all, "\t\n\r"));
	CHECK(!TxtIsSymbol('\n') && !TxtIsSymbol(' ') && !TxtIsSymbol('~') && !TxtIsSymbol((char)0xE9) && !TxtIsSymbol(0));
}

/* Names saved when the fonts had fewer emoji (the block list). */
static void test_same_name(void)
{
	static const char duck[] = { GLYPH_DUCK, 'B', 'o', 'b', 0 }, was[] = { GLYPH_EMOJI, 'B', 'o', 'b', 0 };
	static const char flag[] = { 'B', GLYPH_EMOJI, GLYPH_EMOJI, 0 }, two[] = { 'B', GLYPH_DUCK, GLYPH_BAT, 0 };

	CHECK(TxtSameName("Bob", "Bob") && TxtSameName("", "") && TxtSameName(duck, duck) && TxtSameName(was, was));
	CHECK(TxtSameName(was, duck) && TxtSameName(flag, "BUS") && TxtSameName(flag, two));
	CHECK(!TxtSameName("Bob", "Bobby") && !TxtSameName("Bobby", "Bob") && !TxtSameName("Bob", "bob"));
	CHECK(!TxtSameName("XBob", duck) && !TxtSameName(was, "Bob") && !TxtSameName(was, "XBob") && !TxtSameName(was, duck + 1));
	CHECK(!TxtSameName(flag, "B") && !TxtSameName(flag, "BU") && !TxtSameName(duck, was));
}

static Int16 W5(Char c) { return c == ' ' ? 2 : 5; }
static Int16 W9(Char c) { (void)c; return 9; }

/* Titles: the system's letters 5 px wide and spaces 2, emoji 9 */
static void test_title(void)
{
	static const char duck[] = { 'B', 'o', GLYPH_DUCK, 'b', GLYPH_EMOJI, 0 }, ducks[] = { GLYPH_DUCK, GLYPH_DUCK, GLYPH_DUCK, 0 };
	char out[20];
	TxtMark m[4];
	UInt16 n, i, k, size;
	Int16 w, maxW, used;

	CHECK(TxtTitle("Bob", 15, W5, W9, out, sizeof(out), m, 4, &n) == 15 && n == 0 && strcmp(out, "Bob") == 0);
	CHECK(TxtTitle("Bobby", 24, W5, W9, out, sizeof(out), m, 4, &n) == 20 && strcmp(out, "Bob\x85") == 0);
	CHECK(TxtTitle("", 24, W5, W9, out, sizeof(out), m, 4, &n) == 0 && out[0] == 0);
	/* 5 spaces, 10 px, for 9 px of emoji */
	CHECK(TxtTitle(duck, 100, W5, W9, out, sizeof(out), m, 4, &n) == 35 && strcmp(out, "Bo     b     ") == 0);
	CHECK(n == 2 && m[0].c == GLYPH_DUCK && m[0].x == 10 && m[1].c == GLYPH_EMOJI && m[1].x == 25);
	/* every width, room and number of marks: what's drawn stays inside, and each mark over spaces */
	for (maxW = 5; maxW < 40; maxW++)
		for (size = 2; size <= sizeof(out); size++)
			for (i = 0; i < 2; i++) {
				const char *s = i ? ducks : duck;

				memset(out, 'x', sizeof(out));
				w = TxtTitle(s, maxW, W5, W9, out, size, m, 2, &n);
				CHECK(strlen(out) < size && w <= maxW && n <= 2);
				for (used = 0, k = 0; out[k]; k++)
					used += W5(out[k]);
				CHECK(used == w && (n == 0 || m[n - 1].x + 9 <= w));
			}
}

static void test_to_utf8(void)
{
	UInt8 out[16];
	char back[16];
	static const char cafe[] = { 'c', 'a', 'f', (char)0xE9 };
	static const char emoji[] = { GLYPH_HEART, 'h', 'i', GLYPH_THUMBS, (char)0x85 };
	static const UInt8 heart[] = { 0xE2, 0x9D, 0xA4, 0xEF, 0xB8, 0x8F };
	static const UInt8 thumbs[] = { 0xF0, 0x9F, 0x91, 0x8D };

	CHECK(TxtPalmToUtf8(cafe, 4, out, sizeof(out)) == 5 && out[3] == 0xC3 && out[4] == 0xA9);
	/* the emoji glyphs go out as the emoji they show (the font draws them in cp1252's quote slots) */
	CHECK(TxtPalmToUtf8(emoji, 5, out, sizeof(out)) == 15);
	CHECK(memcmp(out, heart, 6) == 0 && memcmp(out + 8, thumbs, 4) == 0);
	CHECK(out[12] == 0xE2 && out[13] == 0x80 && out[14] == 0xA6);       /* U+2026 */
	CHECK(TxtUtf8ToPalm(out, 15, back, sizeof(back)) == 5 && memcmp(back, emoji, 5) == 0);
	/* doesn't fit: nothing rather than a cut character */
	CHECK(TxtPalmToUtf8(cafe, 4, out, 4) == 0);
}

int main(void)
{
	test_metrics();
	test_fit_and_wrap();
	test_age_and_snr();
	test_sender_split();
	test_utf8();
	test_alike();
	test_to_utf8();
	test_emoji();
	test_title();
	test_same_name();
	if (failures) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	printf("all text tests passed\n");
	return 0;
}
