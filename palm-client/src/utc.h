/*
 * The UTC offset: local time minus UTC in minutes, which the user gives since
 * the Visor's clock has no time zone. Until they have, it's VM_UTC_UNKNOWN
 * and the radio's clock isn't set: a guess would put it hours off, and it
 * can't be set back. Pure C (tests/test_utc.c); the dialog is in utc_form.c.
 */
#ifndef VM_UTC_H
#define VM_UTC_H

#include "protocol.h"
#include "sections.h"   /* this module is in the third code segment */

#define VM_UTC_UNKNOWN   0x7FFF
#define VM_UTC_TEXT      8       /* bytes for UtcFormat, the longest being "-11.75" */

/* App prefs before this version saved 0 when the offset had never been set. */
#define VM_UTC_PREFS_VERSION 3

/* "-5", "+5.5", "5.75" (quarter hours) to minutes, -12..+14 h. */
Boolean UtcParse(const Char *s, Int16 *minutes) VM_SECT3;
/* Minutes to hours: -300 -> "-5", 330 -> "5.5", 345 -> "5.75"; unknown -> "". */
void    UtcFormat(Char *out, Int16 minutes) VM_SECT3;
/* The offset in saved prefs: from the older ones, 0 may only mean it was never set. */
Int16   UtcFromPrefs(UInt16 version, Int16 saved) VM_SECT3;
/* What to suggest from the system's minutes west of GMT; unknown if that's unset or no real zone. */
Int16   UtcSuggest(Int32 west) VM_SECT3;

#endif
