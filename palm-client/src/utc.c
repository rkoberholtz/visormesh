/* The UTC offset's text, saved value and first guess (utc.h). */
#include "utc.h"

#define UTC_MIN  (-720)
#define UTC_MAX  840

Boolean UtcParse(const Char *s, Int16 *minutes)
{
	Boolean neg = 0;
	UInt32 hundredths;
	Int16 m;

	if (*s == '-' || *s == '+') {
		neg = *s == '-';
		s++;
	}
	if (!VmParseDecimal(s, 2, &hundredths) || hundredths % 25 != 0 || hundredths > 1400)
		return 0;
	m = (Int16)(hundredths * 60 / 100);
	if (neg)
		m = -m;
	if (m < UTC_MIN)
		return 0;
	*minutes = m;
	return 1;
}

void UtcFormat(Char *out, Int16 minutes)
{
	UInt16 m = (UInt16)(minutes < 0 ? -minutes : minutes);

	out[0] = 0;
	if (minutes == VM_UTC_UNKNOWN)
		return;
	if (minutes < 0)
		*out++ = '-';
	VmFormatDecimal(out, (UInt32)m * 100 / 60, 2);
}

Int16 UtcFromPrefs(UInt16 version, Int16 saved)
{
	if (version < VM_UTC_PREFS_VERSION && saved == 0)
		return VM_UTC_UNKNOWN;
	return saved;
}

/* The Neo's held 1140 (19 h), which made times 19 h off. */
Int16 UtcSuggest(Int32 west)
{
	if (west == 0 || west < -UTC_MAX || west > -UTC_MIN || west % 15 != 0)
		return VM_UTC_UNKNOWN;
	return (Int16)-west;
}
