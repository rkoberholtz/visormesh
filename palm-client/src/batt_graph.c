#include "batt_graph.h"

static UInt16 PutNum(Char *out, UInt16 at, UInt16 v) VM_SECT8;
static UInt16 PutVolts(Char *out, UInt16 at, UInt16 mv) VM_SECT8;
static UInt16 Put(Char *out, UInt16 at, const Char *s) VM_SECT8;
static void   Extremes(const VmBattSample *s, UInt16 n, UInt16 *lo, UInt16 *hi) VM_SECT8;

UInt16 BattAdd(VmBattSample *s, UInt16 n, UInt32 when, UInt16 mv)
{
	UInt16 at, i;

	for (at = n; at > 0 && s[at - 1].when > when; at--)     /* not at the end if a clock was changed */
		;
	if (at > 0 && when - s[at - 1].when < VM_BATT_SAME_SECS) {
		s[at - 1].when = when;
		s[at - 1].mv = mv;
		return n;
	}
	if (n == VM_BATT_SAMPLES) {
		if (at == 0)
			return n;           /* older than all of them */
		for (i = 1; i < at; i++)
			s[i - 1] = s[i];
		at--;
	} else {
		for (i = n; i > at; i--)
			s[i] = s[i - 1];
		n++;
	}
	s[at].when = when;
	s[at].mv = mv;
	return n;
}

static void Extremes(const VmBattSample *s, UInt16 n, UInt16 *lo, UInt16 *hi)
{
	UInt16 i;

	*lo = *hi = n ? s[0].mv : 0;
	for (i = 1; i < n; i++) {
		if (s[i].mv < *lo)
			*lo = s[i].mv;
		if (s[i].mv > *hi)
			*hi = s[i].mv;
	}
}

void BattRange(const VmBattSample *s, UInt16 n, UInt16 *lo, UInt16 *hi)
{
	Extremes(s, n, lo, hi);
	*lo = (UInt16)(*lo / 100 * 100);
	*hi = (UInt16)(*hi / 100 * 100 + 100);
	if (*hi - *lo < 200)
		*lo = (UInt16)(*hi - 200);
}

void BattPoint(const VmBattSample *s, UInt16 n, UInt16 i, UInt16 lo, UInt16 hi, Int16 w, Int16 h, Int16 *x, Int16 *y)
{
	UInt32 span = s[n - 1].when - s[0].when, at = s[i].when - s[0].when;

	/* years of seconds times a width would overflow */
	while (span > 0xFFFFFFUL) {
		span >>= 1;
		at >>= 1;
	}
	*x = span ? (Int16)(at * (UInt16)(w - 1) / span) : (Int16)(w / 2);
	*y = (Int16)((UInt32)(hi - s[i].mv) * (UInt16)(h - 1) / (UInt16)(hi - lo));
}

static UInt16 Put(Char *out, UInt16 at, const Char *s)
{
	while (*s)
		out[at++] = *s++;
	out[at] = 0;
	return at;
}

static UInt16 PutNum(Char *out, UInt16 at, UInt16 v)
{
	if (v >= 10)
		at = PutNum(out, at, (UInt16)(v / 10));
	out[at++] = (Char)('0' + v % 10);
	out[at] = 0;
	return at;
}

static UInt16 PutVolts(Char *out, UInt16 at, UInt16 mv)
{
	UInt16 c = (UInt16)((mv + 5UL) / 10);

	at = PutNum(out, at, (UInt16)(c / 100));
	out[at++] = '.';
	out[at++] = (Char)('0' + c / 10 % 10);
	out[at++] = (Char)('0' + c % 10);
	out[at] = 0;
	return at;
}

void BattVolts(Char *out, UInt16 mv)
{
	PutVolts(out, 0, mv);
}

void BattSummary(Char *out, const VmBattSample *s, UInt16 n)
{
	UInt16 lo, hi, at;

	Extremes(s, n, &lo, &hi);
	at = PutVolts(out, 0, lo);
	at = Put(out, at, " to ");
	at = PutVolts(out, at, hi);
	at = Put(out, at, " V, ");
	at = PutNum(out, at, n);
	Put(out, at, n == 1 ? " reading" : " readings");
}
