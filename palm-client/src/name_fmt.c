#include "name_fmt.h"
#include "ui/text.h"

static Boolean WholeUtf8(const UInt8 *s, UInt16 len) VM_SECT5;

/* False if a character is cut short, as at the end of a name too long for an advert. */
static Boolean WholeUtf8(const UInt8 *s, UInt16 len)
{
	UInt16 i, more = 0;

	for (i = 0; i < len; i++) {
		if (more) {
			if ((s[i] & 0xC0) != 0x80)
				return 0;
			more--;
		} else if (s[i] >= 0x80) {
			if ((s[i] & 0xE0) == 0xC0)
				more = 1;
			else if ((s[i] & 0xF0) == 0xE0)
				more = 2;
			else if ((s[i] & 0xF8) == 0xF0)
				more = 3;
			else
				return 0;
		}
	}
	return more == 0;
}

Boolean VmNameLossy(const UInt8 *name, UInt16 len, Char *out)
{
	UInt8 back[VM_NAME_SIZE * 2];
	UInt16 n = TxtUtf8ToPalm(name, len, out, VM_NAME_SIZE), b, i;

	if (n == 0 || !WholeUtf8(name, len))
		return 0;
	b = TxtPalmToUtf8(out, n, back, sizeof(back));
	if (b != len)
		return 1;
	for (i = 0; i < len; i++)
		if (back[i] != name[i])
			return 1;
	return 0;
}

UInt16 VmTextToUtf8(const Char *in, UInt16 inLen, UInt8 *out, UInt16 outSize, VmNameFn find)
{
	Char name[VM_NAME_SIZE];
	UInt8 known[VM_NAME_SIZE];
	UInt16 start = 0, i, k, n, o = 0, len;

	/* start: what's not converted yet */
	for (i = 0; i + 2 < inLen; i++) {
		if (in[i] != '@' || in[i + 1] != '[')
			continue;
		for (k = i + 2, n = 0; k < inLen && in[k] != ']' && n < VM_NAME_SIZE - 1; k++)
			name[n++] = in[k];
		name[n] = 0;
		if (n == 0 || k == inLen || in[k] != ']' || (len = find(name, known)) == 0)
			continue;
		n = TxtPalmToUtf8(in + start, i + 2 - start, out + o, outSize - o);
		if (n == 0 || o + n + len > outSize)
			return 0;
		o += n;
		for (n = 0; n < len; n++)
			out[o++] = known[n];
		start = k;
		i = k;
	}
	n = TxtPalmToUtf8(in + start, inLen - start, out + o, outSize - o);
	return n ? o + n : 0;
}
