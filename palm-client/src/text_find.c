#include "ui/glyphs.h"
#include "text_find.h"

static UInt8 Fold(Char ch) VM_SECT3;

#define SNIPPET_LEAD 8      /* characters shown before a match further along */

/* Lower case, in the Visor's Latin character set (0xD7 is the multiplication sign). */
static UInt8 Fold(Char ch)
{
	UInt8 c = (UInt8)ch;

	if ((c >= 'A' && c <= 'Z') || (c >= 0xC0 && c <= 0xDE && c != 0xD7))
		return (UInt8)(c + 0x20);
	return c;
}

UInt16 TextFind(const Char *s, UInt16 len, const Char *find)
{
	UInt16 i, k;
	UInt8 first = Fold(find[0]);

	if (!find[0])
		return 0;
	for (i = 0; i < len; i++) {
		if (Fold(s[i]) != first)
			continue;
		for (k = 1; find[k] && i + k < len && Fold(s[i + k]) == Fold(find[k]); k++)
			;
		if (!find[k])
			return i;
	}
	return TEXT_NOT_FOUND;
}

UInt16 TextReadable(const Char *s, UInt16 len)
{
	UInt16 i;

	if (len < 4 || s[3] != ':')
		return 0;
	if (!(s[0] == 'i' && s[1] == 'm' && s[2] >= '0' && s[2] <= '9') &&
	    !(s[0] == 's' && s[1] == 'q' && s[2] == '1'))
		return 0;
	for (i = 4; i < len && s[i] != ' ' && s[i] != '\n'; i++)
		;
	return i;
}

UInt16 TextAfterMentions(const Char *s, UInt16 len)
{
	UInt16 i = 0, k;

	while (i + 1 < len && s[i] == '@' && s[i + 1] == '[') {
		for (k = i + 2; k < len && s[k] != ']'; k++)
			;
		if (k == len)
			break;
		for (k++; k < len && (s[k] == ' ' || s[k] == '\n'); k++)
			;
		if (k == len)
			return 0;
		i = k;
	}
	return i;
}

void TextSnippet(Char *out, const Char *s, UInt16 len, UInt16 pos)
{
	UInt16 i = 0, n = 0, k;

	if (pos > SNIPPET_LEAD + 1) {
		i = pos - SNIPPET_LEAD;
		/* from the start of a word, if one starts in between */
		for (k = i; k < pos; k++)
			if (s[k - 1] == ' ' || s[k - 1] == '\n') {
				i = k;
				break;
			}
		out[n++] = GLYPH_ELLIPSIS;
	}
	for (; i < len && n < TEXT_SNIPPET - 1; i++)
		out[n++] = s[i] == '\n' || s[i] == '\r' || s[i] == '\t' ? ' ' : s[i];
	out[n] = 0;
}
