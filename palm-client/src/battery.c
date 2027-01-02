#include <PalmOS.h>
#include "resources.h"
#include "session.h"
#include "protocol2.h"
#include "battery.h"

static UInt16 Read(void) VM_SECT6;
static void   Warn(UInt8 level, UInt16 mv) VM_SECT6;

static VmBattWatch gWatch;           /* kept across reconnects, so each doesn't warn again */
static UInt8  gBar = VM_BATT_UNKNOWN;
static UInt16 gConnects = 0;         /* the connection the last reading belongs to (SessionConnects) */
static UInt32 gReadAt;               /* by the clock, in seconds */
static UInt16 gEvery;

/* Millivolts; 0 if the radio didn't say. */
static UInt16 Read(void)
{
	UInt8 frame[VM_HEADER_LEN + 2], reply[32];
	UInt16 len, got;
	VmBattery b;

	len = VmBuildCode(frame, sizeof(frame), VM_CMD_GET_BATT_AND_STORAGE);
	if (SessionQuery(frame, len, VM_RESP_BATT_AND_STORAGE, reply, sizeof(reply), &got) != errNone ||
	    !VmParseBattery(reply, got, &b))
		return 0;
	return b.battMv;
}

static void Warn(UInt8 level, UInt16 mv)
{
	Char volts[12];

	StrPrintF(volts, "%u.%02u", mv / 1000, mv % 1000 / 10);
	FrmCustomAlert(level == VM_BATT_EMPTY ? BattEmptyAlert : BattLowAlert, volts, "", "");
}

Boolean BatteryTick(void)
{
	UInt8 was = BatteryBar(), note;
	UInt16 mv;

	/* waiting messages come first */
	if (!SessionIsConnected() || SessionMessageWaiting())
		return false;
	if (gConnects == SessionConnects() && !BattDue(TimGetSeconds(), gReadAt, gEvery))
		return false;
	mv = Read();
	gConnects = SessionConnects();
	gBar = BattBar(mv);
	note = BattNote(&gWatch, mv);
	gReadAt = TimGetSeconds();
	gEvery = note == VM_BATT_CHECK ? VM_BATT_CHECK_SECS : VM_BATT_READ_SECS;
	if (note == VM_BATT_LOW || note == VM_BATT_EMPTY)
		Warn(note, mv);
	return BatteryBar() != was;
}

UInt8 BatteryBar(void)
{
	return SessionIsConnected() && gConnects == SessionConnects() ? gBar : VM_BATT_UNKNOWN;
}
