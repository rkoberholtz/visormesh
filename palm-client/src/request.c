#include "request.h"

Err VmRequestRun(const VmRequestLink *l, UInt16 tries, Boolean *linkGone)
{
	Err err = vmErrNoReply;
	UInt16 t = 0, unsent = 0;

	*linkGone = 0;
	while (t < tries) {
		if (l->cancelled(l->ctx))
			return vmErrCancelled;
		l->drain(l->ctx);
		err = l->send(l->ctx);
		if (err == serErrTimeOut && ++unsent < VM_UNSENT_TRIES)
			continue;
		if (err != errNone)
			break;
		err = l->wait(l->ctx);
		if (err != vmErrNoReply)
			return err;
		t++;
	}
	if (err == serErrTimeOut || err == vmErrPartSent)
		err = vmErrNoReply;
	*linkGone = 1;
	return err;
}

UInt8 VmWakeAction(Int32 wall, Int32 run, Boolean slot, Boolean connected, Boolean wanted)
{
	if (wall - run <= VM_SLEEP_GAP_SECS || (!connected && !wanted))
		return VM_WAKE_NOTHING;
	return slot && connected ? VM_WAKE_SYNC : VM_WAKE_RECONNECT;
}

/* One download. *clean: nothing lost. *whole: got to the end, with nothing dropped by the ring. */
static Err ListOnce(const VmContactLink *l, UInt32 *total, UInt16 *added, Boolean *clean, Boolean *whole)
{
	VmContact c[2];         /* the one to keep if the next frame follows it, and the next */
	UInt16 uart0, ring0, uart, ring;
	Boolean end, gap, isNew, pending = 0;
	UInt8 at = 0;
	Err err, keepErr;

	*added = 0;
	*clean = 1;
	*whole = 0;
	l->lost(l->ctx, &uart0, &ring0);
	err = l->start(l->ctx, total);
	if (err != errNone)
		return err;
	for (;;) {
		end = gap = 0;
		err = l->next(l->ctx, &c[at], &end, &gap);
		l->lost(l->ctx, &uart, &ring);
		if (gap || uart != uart0 || ring != ring0)
			*clean = 0;
		if (err != errNone && (*clean || (err != vmErrNoReply && err != vmErrBadReply && err != vmErrRadio)))
			return err;
		if (err == vmErrNoReply)
			return errNone;          /* a gap took the end of the list */
		if (pending && !gap && ring == ring0) {
			isNew = 0;
			keepErr = l->keep(l->ctx, &c[1 - at], &isNew);
			if (keepErr != errNone)
				return keepErr;
			if (isNew)
				(*added)++;
		}
		pending = 0;
		if (err != errNone)
			continue;
		if (end) {
			*whole = ring == ring0;
			return errNone;
		}
		pending = 1;
		at = 1 - at;
	}
}

Err VmContactsRun(const VmContactLink *l, Boolean all)
{
	UInt32 total, held = 0;
	UInt16 t, added, idle = 0;
	Boolean clean, whole;
	Err err;

	for (t = 0; t < VM_LIST_TRIES; t++) {
		err = ListOnce(l, &total, &added, &clean, &whole);
		if (err != errNone)
			return err;
		held += added;
		if (clean || (all && held == total))
			return errNone;
		if (added)
			idle = 0;
		else if (whole && ++idle == 2)
			return errNone;
	}
	return vmErrDamaged;
}
