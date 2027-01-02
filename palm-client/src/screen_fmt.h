/*
 * Lines of text the screens build at run time, kept out of the forms so the
 * host tests (tests/test_screens.c) can feed them their longest values and
 * measure the result in the large font. Pure C, no Palm OS calls.
 * Each out[] needs SCR_LINE bytes.
 */
#ifndef VM_SCREEN_FMT_H
#define VM_SCREEN_FMT_H

#include "protocol2.h"
#include "ui/text.h"     /* gTxtLarge */

#define SCR_LINE  48

/* A local or UTC time as the screens show it. */
typedef struct {
	UInt8 month, day, hour, minute;
} ScrTime;

/* "45s", "12m", "3h 20m", "2d 4h" */
void   ScrSecs(Char *out, UInt32 secs) VM_SECT5;

/* Radio Stats: the report as the screen's pieces of text, "-" for what the radio didn't give. */
typedef struct {
	Char  volts[16];        /* "4.07 V, 85%" */
	Char  storage[16];      /* "4% of 2 MB" */
	UInt8 storagePct;
	Char  up[28];           /* "23h 29m, 0 queued" */
	Char  last[20];         /* "-29 dBm, +9dB" */
	Char  errors[6];        /* "0104", or empty for none */
	Char  cells[2][3][12];  /* heard, sent: flood, direct, airtime */
	Char  noise[40];        /* the graph's heading: "noise floor -104 dBm, 5 min" */
} ScrStats;
void   ScrStatsText(ScrStats *out, const VmStats *st, const VmBattery *batt, Boolean hasBatt) VM_SECT5;

/*
 * Columns that differ with the text size, from the row's text (x 1 of a list
 * 153 wide, so to 151). tests/test_screens.c measures them in both.
 */
/* A contact's key: bytes to a row, and where they start, after "Key" */
#define SCR_KEY_X        18
#define SCR_KEY_BYTES    (gTxtLarge ? 12 : 16)
#define SCR_KEY_ROWS     (gTxtLarge ? 3 : 2)
/* When a node was heard, "12-31 18:06", then its signal (no "dBm" in large) */
#define SCR_HEARD_SNR_X  (gTxtLarge ? 58 : 48)
/* Heard Packets: the time (no seconds in large), type (shorter names in large), hops, who */
#define SCR_PKT_TYPE_X   (gTxtLarge ? 29 : 34)
#define SCR_PKT_HOPS_X   (gTxtLarge ? 62 : 72)
#define SCR_PKT_WHO_X    (gTxtLarge ? 100 : 104)
/* The console's answers start 6 in */
#define SCR_REMOTE_X     6
#define SCR_REMOTE_W     (151 - SCR_REMOTE_X)

/* Home's row columns, from the row's left edge. */
#define SCR_HOME_NAME_X   8
#define SCR_HOME_RIGHT    152
#define SCR_HOME_BADGE_R  84
#define SCR_HOME_AGE_R    100
#define SCR_HOME_PREVIEW_X (gTxtLarge ? 105 : 103)   /* closer, "now" and the message run together */
#define SCR_HOME_GAP      4     /* between the badge and the age: closer, "1" and "25m" read as 125m */
/* Where a Home row's badge ends and how wide its name can be: all the room its age and badge (widths, 0 = none) leave. */
void   ScrHomeRow(Int16 ageW, Int16 badgeW, Int16 *badgeR, Int16 *nameW) VM_SECT5;

/*
 * The top of an actions popup h high for the row at rowTop..rowBottom, in a
 * list that ends at areaBottom: below the row if it fits, else above it, else
 * as low as it goes, over the row.
 */
Int16  ScrPopupTop(Int16 rowTop, Int16 rowBottom, Int16 areaBottom, Int16 h) VM_SECT5;

/* Node: "Visor 11/8 14:02 (UTC-5:00)" */
void   ScrVisorClock(Char *out, const ScrTime *local, Int16 offsetMin) VM_SECT5;
/*
 * Node: "Radio 11/8 19:02 UTC", or from SCR_CLOCK_OFF seconds out, by how much:
 * "Radio: 5 h ahead, check UTC". radio is NULL while it's unknown.
 */
#define SCR_CLOCK_OFF  180
void   ScrRadioClock(Char *out, const ScrTime *radio, Int32 aheadSeconds) VM_SECT5;

/* The telemetry a contact may ask for (its flags' VM_SHARE_* bits). */
void   ScrContactShare(Char *out, UInt8 flags) VM_SECT5;
/* Contact: "<glyph> Room server, 3 hops, logged in" */
void   ScrContactSummary(Char *out, Char glyph, const Char *type, const Char *route, Boolean loggedIn) VM_SECT5;
/* Contacts' title: "Contacts (12)", or "Contacts (330 of 350)" once max (0: not known) is near */
#define SCR_CONTACTS_TITLE 24
void   ScrContactsTitle(Char *out, UInt16 count, UInt16 max) VM_SECT5;
/* Contact: "Advert 11-08 14:02 (3h ago)" */
void   ScrContactAdvert(Char *out, const ScrTime *when, const Char *ago) VM_SECT5;

/* SB-LoRa Test: "Slot: ok, window 16 MB at 28000000": the address space the Visor gives the module, not its flash */
void   ScrSlotLine(Char *out, const Char *base, UInt32 size) VM_SECT5;
/* SB-LoRa Test: "Flash ID: 000122DA, 1 MB, ok"; megabytes 0 for a chip it doesn't know */
void   ScrFlashId(Char *out, const Char *id, UInt16 megabytes) VM_SECT5;
/* SB-LoRa Test: "Flash: check D3 D7" or "Flash: check A16 A17 A18 A19 +2", bit n of lines being <kind>n */
void   ScrFlashLines(Char *out, Char kind, UInt32 lines) VM_SECT5;

/* Song: "0:02/0:05 186 bpm 4/4 loop"; at is -1 while it isn't playing. A bar is barSteps, grid to a quarter note */
void   ScrSong(Char *out, Int16 at, UInt16 seconds, UInt16 bpm, UInt16 barSteps, UInt8 grid, Boolean loop) VM_SECT5;

/* Trace: "Back in 1.2 s, 3 hops" */
void   ScrTraceBack(Char *out, UInt32 ms, UInt16 hops) VM_SECT5;

#endif
