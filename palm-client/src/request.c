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

Err VmContactsRun(const VmContactLink *l, UInt32 lostBefore, UInt32 expect,
                  Err (*add)(const VmContact *c, void *ctx), void *addCtx)
{
	VmContact c;
	UInt32 got = 0;
	Boolean end, damaged;
	Err err;

	for (;;) {
		end = 0;
		err = l->next(l->ctx, &c, &end);
		damaged = l->lost(l->ctx) != lostBefore;
		if (damaged && (err == vmErrBadReply || err == vmErrRadio))
			continue;
		if (damaged && err == vmErrNoReply)
			return vmErrDamaged;     /* the gap took the end of the list */
		if (err != errNone)
			return err;
		if (end)
			return damaged || got < expect ? vmErrDamaged : errNone;
		if (damaged)
			continue;
		err = add(&c, addCtx);
		if (err != errNone)
			return err;
		got++;
	}
}
