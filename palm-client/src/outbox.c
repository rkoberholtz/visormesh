#include <PalmOS.h>
#include "session.h"
#include "outbox.h"

static Int16 Oldest(void) VM_SECT8;

static UInt16  gConnection = 0;      /* SessionConnects() when last looked */
static Boolean gDue = false;         /* some may be waiting on this connection */
static UInt32  gNextAt;              /* ticks */

Err OutboxAdd(const VmConv *conv, const Char *text)
{
	UInt16 index;
	Err err = MessagesAddOutgoing(conv, text, SessionNow(), &index);

	if (err == errNone) {
		MessagesSetStatus(index, VM_ST_WAITING, 0, 0);
		gDue = true;
	}
	return err;
}

static Int16 Oldest(void)
{
	UInt16 i, n = MessagesCount();
	const VmMsgHeader *h;
	Boolean waiting;

	for (i = 0; i < n; i++) {
		h = MessagesLock(i);
		if (!h)
			continue;
		waiting = h->dir == VM_DIR_OUT && h->status == VM_ST_WAITING;
		MessagesRelease(i);
		if (waiting)
			return (Int16)i;
	}
	return -1;
}

Err OutboxAddReaction(const VmConv *conv, const UInt8 *hash, const Char *target, Char glyph)
{
	if (!ReactionsAddMine(conv, hash, target, glyph, SessionNow(), VM_REACT_WAITING))
		return dmErrMemError;
	gDue = true;
	return errNone;
}

Boolean OutboxTick(void)
{
	VmReact r;
	Int16 i;
	Err err;

	if (!SessionIsConnected())
		return false;
	if (SessionConnects() != gConnection) {
		gConnection = SessionConnects();
		gDue = true;
		gNextAt = TimGetTicks();
	}
	if (!gDue || (Int32)(TimGetTicks() - gNextAt) < 0)
		return false;
	i = Oldest();
	if (i >= 0) {
		err = SessionSendWaiting((UInt16)i);
	} else if (ReactionsNextWaiting(&r)) {
		err = SessionSendWaitingReaction(&r);
	} else {
		gDue = false;
		return false;
	}
	/* still waiting: it wasn't tried, and won't be until the next connection */
	if (err == vmErrPending)
		gDue = false;
	gNextAt = TimGetTicks() + VM_OUTBOX_GAP_SECS * SysTicksPerSecond();
	return true;
}
