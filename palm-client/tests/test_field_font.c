/* The fields' font (ui/field_font.c): the larger UI font stands in for Palm's, the small one gives the emoji. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/ui/field_font.h"
#include "../src/ui/fontmetrics.h"

static int fails;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); fails++; } } while (0)

static int W(const UInt8 *p, int i) { return p[2 * i] << 8 | p[2 * i + 1]; }

/* The glyph of c (-1: the missing one) as rows of text from the ascent up to 'top' rows above the baseline; 0: none */
static int Draw(const UInt8 *p, int c, char out[16][24])
{
	int n = W(p, 2) - W(p, 1) + 1, i = c < 0 ? n : c - W(p, 1), h = W(p, 7), rb = 2 * W(p, 12), r, x, x0, w;
	const UInt8 *loc = p + 26 + rb * h, *ow = p + 16 + 2 * W(p, 8);

	memset(out, 0, 16 * 24);
	if (ow != loc + 2 * (n + 2) || i < 0 || i > n || W(ow, i) == 0xFFFF)
		return 0;
	x0 = W(loc, i);
	w = W(loc, i + 1) - x0;
	if (w != (W(ow, i) & 0xFF) || x0 + w > rb * 8)
		return 0;
	for (r = 0; r < h; r++)
		for (x = 0; x < w; x++)
			out[r + 10 - W(p, 9)][x] = p[26 + r * rb + (x0 + x) / 8] & (0x80 >> ((x0 + x) % 8)) ? '#' : '.';
	return w;
}

static UInt8 *Load(const char *path)
{
	FILE *f = fopen(path, "rb");
	UInt8 *p = calloc(1, 8192);

	if (!f || !fread(p, 1, 8192, f)) {
		printf("can't read %s\n", path);
		exit(1);
	}
	fclose(f);
	return p;
}

int main(void)
{
	UInt8 *std = Load("resources/largefont.nfnt"), *app = Load("resources/smallfont.nfnt"), *out;
	char a[16][24], b[16][24];
	UInt16 size = VmFieldFont(std, app, NULL, 0), i;
	int c, x, r, emoji, same, n = 0;

	CHECK(size > 2000 && size < 6000);
	out = malloc(size);                      /* exactly: the sanitizer catches a byte over */
	CHECK(VmFieldFont(std, app, out, size - 1) == 0);
	CHECK(VmFieldFont(std, app, out, size) == size);
	CHECK(W(out, 7) == W(std, 7) && W(out, 9) == W(std, 9) && W(out, 10) == W(std, 10) && W(out, 3) >= W(app, 3));
	for (c = 0; c < 256; c++) {
		for (emoji = c == (UInt8)GLYPH_EMOJI, i = 0; i < VM_EMOJI_CPS; i++)
			emoji |= gEmojiGlyphs[i] == c;
		x = Draw(emoji ? app : std, c, a);
		CHECK(c == 0 || Draw(out, c, b) == x);
		if (emoji) {
			CHECK(x > 0);
			/* rows of the app's above or below the field font's are cut; here none are */
			n++;
		}
		for (same = 1, r = 0; r < 16; r++)
			for (x = 0; x < 24; x++)
				same &= (a[r][x] == '#') == (b[r][x] == '#');
		CHECK(c == 0 || same);
	}
	CHECK(n == 43);
	CHECK(Draw(std, -1, a) == Draw(out, -1, b) && memcmp(a, b, sizeof(a)) == 0);
	free(out);
	free(std);
	free(app);
	if (fails)
		return 1;
	printf("all field font tests passed\n");
	return 0;
}
