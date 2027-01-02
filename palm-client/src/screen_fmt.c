#include "screen_fmt.h"
#include "batt_level.h"
#include "ui/text.h"

/* In the fifth code segment: see sections.h for the rules. */
static void Put(Char *out, UInt16 *i, const Char *s) VM_SECT5;
static void PutNum(Char *out, UInt16 *i, UInt32 v, UInt16 minDigits) VM_SECT5;
static void PutInt(Char *out, UInt16 *i, Int32 v) VM_SECT5;
static void PutCount(Char *out, UInt32 v) VM_SECT5;
static void PutDate(Char *out, UInt16 *i, const ScrTime *t, Char sep, Boolean pad) VM_SECT5;

/* Every writer stops at SCR_LINE - 1 and keeps out[] terminated. */
static void Put(Char *out, UInt16 *i, const Char *s)
{
	while (*s && *i < SCR_LINE - 1)
		out[(*i)++] = *s++;
	out[*i] = 0;
}

static void PutNum(Char *out, UInt16 *i, UInt32 v, UInt16 minDigits)
{
	Char d[11];
	UInt16 n = 0;

	do {
		d[n++] = (Char)('0' + v % 10);
		v /= 10;
	} while (v || n < minDigits);
	while (n && *i < SCR_LINE - 1)
		out[(*i)++] = d[--n];
	out[*i] = 0;
}

static void PutInt(Char *out, UInt16 *i, Int32 v)
{
	if (v < 0) {
		Put(out, i, "-");
		v = -v;
	}
	PutNum(out, i, (UInt32)v, 1);
}

/* "11/8 14:02", or with pad "11-08 14:02" */
static void PutDate(Char *out, UInt16 *i, const ScrTime *t, Char sep, Boolean pad)
{
	Char s[2];

	s[0] = sep;
	s[1] = 0;
	PutNum(out, i, t->month, pad ? 2 : 1);
	Put(out, i, s);
	PutNum(out, i, t->day, pad ? 2 : 1);
	Put(out, i, " ");
	PutNum(out, i, t->hour, 2);
	Put(out, i, ":");
	PutNum(out, i, t->minute, 2);
}

void ScrSecs(Char *out, UInt32 s)
{
	UInt16 i = 0;

	out[0] = 0;
	if (s < 60) {
		PutNum(out, &i, s, 1);
		Put(out, &i, "s");
	} else if (s < 3600) {
		PutNum(out, &i, s / 60, 1);
		Put(out, &i, "m");
	} else if (s < 86400UL) {
		PutNum(out, &i, s / 3600, 1);
		Put(out, &i, "h ");
		PutNum(out, &i, s / 60 % 60, 1);
		Put(out, &i, "m");
	} else {
		PutNum(out, &i, s / 86400UL, 1);
		Put(out, &i, "d ");
		PutNum(out, &i, s / 3600 % 24, 1);
		Put(out, &i, "h");
	}
}

/* At most 5 characters: 99999, then 100k to 9999k, then 10M. */
static void PutCount(Char *out, UInt32 v)
{
	UInt16 i = 0;

	PutNum(out, &i, v < 100000UL ? v : v < 10000000UL ? v / 1000 : v / 1000000UL, 1);
	if (v >= 100000UL)
		Put(out, &i, v < 10000000UL ? "k" : "M");
}

void ScrStatsText(ScrStats *o, const VmStats *st, const VmBattery *b, Boolean hasBatt)
{
	UInt16 i = 0, k;
	Char c[16];
	UInt8 hex[2];

	Put(o->volts, &i, "-");
	i = 0;
	Put(o->storage, &i, "-");
	o->storagePct = 0;
	if (hasBatt) {
		i = 0;
		PutNum(o->volts, &i, b->battMv / 1000, 1);
		Put(o->volts, &i, ".");
		PutNum(o->volts, &i, b->battMv % 1000 / 10, 2);
		Put(o->volts, &i, " V");
		if (BattPercent(b->battMv) != VM_BATT_UNKNOWN) {
			Put(o->volts, &i, ", ");
			PutNum(o->volts, &i, BattPercent(b->battMv), 1);
			Put(o->volts, &i, "%");
		}
		if (b->hasStorage && b->totalKb) {
			o->storagePct = b->usedKb >= b->totalKb ? 100 : (UInt8)(b->usedKb / ((b->totalKb + 99) / 100));
			i = 0;
			PutNum(o->storage, &i, o->storagePct, 1);
			Put(o->storage, &i, "% of ");
			PutNum(o->storage, &i, b->totalKb < 1024 ? b->totalKb : b->totalKb / 1024, 1);
			Put(o->storage, &i, b->totalKb < 1024 ? " KB" : " MB");
		}
	}
	i = 0;
	Put(o->up, &i, "-");
	o->errors[0] = 0;
	if (st->hasCore) {
		ScrSecs(c, st->uptimeSecs);
		i = 0;
		Put(o->up, &i, c);
		Put(o->up, &i, ", ");
		PutNum(o->up, &i, st->queueLen, 1);
		Put(o->up, &i, " queued");
		if (st->errFlags) {
			hex[0] = (UInt8)(st->errFlags >> 8);
			hex[1] = (UInt8)st->errFlags;
			TxtHex(hex, 2, o->errors);
		}
	}
	for (k = 0; k < 6; k++) {
		i = 0;
		Put(o->cells[k / 3][k % 3], &i, "-");
	}
	if (st->hasPackets) {
		PutCount(o->cells[0][0], st->recvFlood);
		PutCount(o->cells[0][1], st->recvDirect);
		PutCount(o->cells[1][0], st->sentFlood);
		PutCount(o->cells[1][1], st->sentDirect);
	}
	i = 0;
	Put(o->last, &i, "-");
	i = 0;
	Put(o->noise, &i, "noise floor");
	if (st->hasRadio) {
		ScrSecs(o->cells[0][2], st->rxAirSecs);
		ScrSecs(o->cells[1][2], st->txAirSecs);
		Put(o->noise, &i, " ");
		PutInt(o->noise, &i, st->noiseFloor);
		Put(o->noise, &i, " dBm, 5 min");
		TxtFormatSnr(c, st->lastSnrQ);
		i = 0;
		PutInt(o->last, &i, st->lastRssi);
		Put(o->last, &i, " dBm, ");
		Put(o->last, &i, c);
	}
}

void ScrVisorClock(Char *out, const ScrTime *local, Int16 off)
{
	UInt16 i = 0;
	Int16 a = off < 0 ? -off : off;

	out[0] = 0;
	Put(out, &i, "Visor ");
	PutDate(out, &i, local, '/', 0);
	Put(out, &i, off < 0 ? " (UTC-" : " (UTC+");
	PutNum(out, &i, a / 60, 1);
	Put(out, &i, ":");
	PutNum(out, &i, a % 60, 2);
	Put(out, &i, ")");
}

void ScrRadioClock(Char *out, const ScrTime *radio, Int32 ahead)
{
	UInt16 i = 0;
	UInt32 off = ahead < 0 ? 0 - (UInt32)ahead : (UInt32)ahead, hours = (off + SCR_CLOCK_OFF) / 3600;
	Boolean whole = hours && off + SCR_CLOCK_OFF - hours * 3600 < 2 * SCR_CLOCK_OFF;

	out[0] = 0;
	Put(out, &i, "Radio ");
	if (!radio) {
		Put(out, &i, "--");
		return;
	}
	if (off < SCR_CLOCK_OFF) {
		PutDate(out, &i, radio, '/', 0);
		Put(out, &i, " UTC");
		return;
	}
	out[--i] = 0;                 /* no room for the date as well */
	Put(out, &i, ": ");
	if (off >= 48UL * 3600) {
		PutNum(out, &i, off / 86400, 1);
		Put(out, &i, " days");
	} else {
		if (!whole)
			hours = off / 3600;
		if (hours) {
			PutNum(out, &i, hours, 1);
			Put(out, &i, whole ? " h" : " h ");
		}
		if (!whole) {
			PutNum(out, &i, off % 3600 / 60, 1);
			Put(out, &i, " min");
		}
	}
	Put(out, &i, ahead < 0 ? " behind" : " ahead");
	/* whole hours, and no more than a time zone can be: most likely the UTC setting */
	if (whole && hours <= 14)
		Put(out, &i, ", check UTC");
}

void ScrContactSummary(Char *out, Char glyph, const Char *type, const Char *route, Boolean loggedIn)
{
	UInt16 i = 1;

	out[0] = glyph;
	out[1] = 0;
	Put(out, &i, " ");
	Put(out, &i, type);
	Put(out, &i, ", ");
	Put(out, &i, route);
	if (loggedIn)
		Put(out, &i, ", logged in");
}

void ScrContactAdvert(Char *out, const ScrTime *when, const Char *ago)
{
	UInt16 i = 0;

	out[0] = 0;
	Put(out, &i, "Advert ");
	PutDate(out, &i, when, '-', 1);
	Put(out, &i, " (");
	Put(out, &i, ago);
	Put(out, &i, ago[0] == 'n' ? ")" : " ago)");      /* "(now)" */
}

void ScrContactShare(Char *out, UInt8 flags)
{
	UInt16 i = 0;
	Char sep = ':';

	out[0] = 0;
	Put(out, &i, "Telemetry");
	if (!(flags & VM_SHARE_MASK)) {
		Put(out, &i, ": not shared");
		return;
	}
	if (flags & VM_SHARE_BASE) {
		out[i++] = sep; out[i] = 0; sep = ',';
		Put(out, &i, " base");
	}
	if (flags & VM_SHARE_LOC) {
		out[i++] = sep; out[i] = 0; sep = ',';
		Put(out, &i, " location");
	}
	if (flags & VM_SHARE_ENV) {
		out[i++] = sep; out[i] = 0;
		Put(out, &i, " env");
	}
}

void ScrTraceBack(Char *out, UInt32 ms, UInt16 hops)
{
	UInt16 i = 0;

	out[0] = 0;
	Put(out, &i, "Back in ");
	PutNum(out, &i, ms / 1000, 1);
	Put(out, &i, ".");
	PutNum(out, &i, ms % 1000 / 100, 1);
	Put(out, &i, " s, ");
	PutNum(out, &i, hops, 1);
	Put(out, &i, hops == 1 ? " hop" : " hops");
}

void ScrSlotLine(Char *out, const Char *base, UInt32 size)
{
	UInt16 i = 0;

	Put(out, &i, "Slot: ok, window ");
	PutNum(out, &i, size >> 20, 1);
	Put(out, &i, " MB at ");
	Put(out, &i, base);
}

void ScrFlashId(Char *out, const Char *id, UInt16 megabytes)
{
	UInt16 i = 0;

	Put(out, &i, "Flash ID: ");
	Put(out, &i, id);
	if (megabytes) {
		Put(out, &i, ", ");
		PutNum(out, &i, megabytes, 1);
		Put(out, &i, " MB, ok");
	}
}

void ScrFlashLines(Char *out, Char kind, UInt32 lines)
{
	Char s[3];
	UInt16 i = 0, n, named = 0, more = 0;

	s[0] = ' ';
	s[1] = kind;
	s[2] = 0;
	Put(out, &i, "Flash: check");
	for (n = 0; n < 32; n++) {
		if (!(lines & (1UL << n)))
			continue;
		if (named == 4) {
			more++;
			continue;
		}
		Put(out, &i, s);
		PutNum(out, &i, n, 1);
		named++;
	}
	if (more) {
		Put(out, &i, " +");
		PutNum(out, &i, more, 1);
	}
}

Int16 ScrPopupTop(Int16 rowTop, Int16 rowBottom, Int16 areaBottom, Int16 h)
{
	if (rowBottom + h <= areaBottom)
		return rowBottom;
	if (rowTop - h >= 1)       /* the list's frame is drawn 1 px outside it */
		return rowTop - h;
	return areaBottom - h;
}

void ScrHomeRow(Int16 ageW, Int16 badgeW, Int16 *badgeR, Int16 *nameW)
{
	*badgeR = SCR_HOME_AGE_R - ageW - SCR_HOME_GAP;
	if (*badgeR > SCR_HOME_BADGE_R)
		*badgeR = SCR_HOME_BADGE_R;
	if (badgeW)
		*nameW = *badgeR - badgeW - 2 - SCR_HOME_NAME_X;
	else
		*nameW = (ageW ? SCR_HOME_AGE_R - ageW - SCR_HOME_GAP : SCR_HOME_RIGHT) - SCR_HOME_NAME_X;
}

void ScrContactsTitle(Char *out, UInt16 count, UInt16 max)
{
	UInt16 i = 0;

	out[0] = 0;
	Put(out, &i, "Contacts (");
	PutNum(out, &i, count, 1);
	if (max && count >= max - max / 10) {
		Put(out, &i, " of ");
		PutNum(out, &i, max, 1);
	}
	Put(out, &i, ")");
}

void ScrSong(Char *out, Int16 at, UInt16 seconds, UInt16 bpm, UInt16 barSteps, UInt8 grid, Boolean loop)
{
	UInt16 i = 0, of;

	out[0] = 0;
	if (at >= 0) {
		PutNum(out, &i, (UInt16)at / 60, 1);
		Put(out, &i, ":");
		PutNum(out, &i, (UInt16)at % 60, 2);
		Put(out, &i, "/");
	}
	PutNum(out, &i, seconds / 60, 1);
	Put(out, &i, ":");
	PutNum(out, &i, seconds % 60, 2);
	Put(out, &i, " ");
	PutNum(out, &i, bpm, 1);
	Put(out, &i, " bpm");
	/* only the bar's length is known, so 6/8 is 3/4; none for a bar that isn't whole 32nds */
	for (of = 4; of <= 32 && (barSteps * (of / 4)) % grid; of *= 2)
		;
	if (of <= 32) {
		Put(out, &i, " ");
		PutNum(out, &i, barSteps * (of / 4) / grid, 1);
		Put(out, &i, "/");
		PutNum(out, &i, of, 1);
	}
	if (loop)
		Put(out, &i, " loop");
}
