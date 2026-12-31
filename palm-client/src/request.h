/*
 * The retry rules for a request to the radio, apart from the transport so
 * the host tests (tests/test_request.c) can drive them with a fake link:
 *
 *   - a frame that didn't go at all (serErrTimeOut from the transport: the
 *     USB host re-attaching) is sent again, up to VM_UNSENT_TRIES times,
 *     whatever tries says;
 *   - a frame that went out but got no reply is sent again only while tries
 *     lasts, so tries > 1 only for commands that are safe to repeat;
 *   - a frame cut off part way (vmErrPartSent) is never sent again.
 *
 * Pure C: session.c supplies the link.
 */
#ifndef VM_REQUEST_H
#define VM_REQUEST_H

#include "protocol.h"

#ifdef __palmos__
#include <PalmOS.h>
#else
typedef UInt16 Err;
#define errNone        0
#define serErrTimeOut  0x0305
#define appErrorClass  0x8000
#endif

/* session.h and transport.h define these on the Palm; the host tests get them here */
#ifndef vmErrNoReply
#define vmErrNoReply   (appErrorClass | 1)
#endif
#ifndef vmErrCancelled
#define vmErrCancelled (appErrorClass | 7)
#endif
#ifndef vmErrPartSent
#define vmErrPartSent  (appErrorClass | 9)
#endif

#ifndef vmErrDamaged
#define vmErrDamaged   (appErrorClass | 10)
#endif
#ifndef vmErrRadio
#define vmErrRadio     (appErrorClass | 2)
#endif
#ifndef vmErrBadReply
#define vmErrBadReply  (appErrorClass | 3)
#endif

#define VM_UNSENT_TRIES 4    /* sends that didn't go, about a second each (transport_srm.c) */

typedef struct {
	Boolean (*cancelled)(void *ctx);   /* the user wants out */
	void    (*drain)(void *ctx);       /* drops stale input before a send */
	Err     (*send)(void *ctx);        /* the frame: errNone, serErrTimeOut (nothing went) or another error */
	Err     (*wait)(void *ctx);        /* the reply: errNone, vmErrNoReply or another error */
	void     *ctx;
} VmRequestLink;

/*
 * Runs one request. *linkGone is set when it ended without an answer from
 * the radio (which always answers at once), so the caller can go offline.
 * serErrTimeOut and vmErrPartSent come back as vmErrNoReply.
 */
Err VmRequestRun(const VmRequestLink *l, UInt16 tries, Boolean *linkGone);

/*
 * What to do about the radio after the Visor slept. The USB link drops, so
 * reconnect, which syncs the messages. The Slot link stays up, but the radio
 * announces each message once and the bytes can be lost while the Visor
 * wakes, so ask for messages; if the link is dead, no answer shows it at once.
 * wanted: connecting, or offline without the user having asked for it.
 */
#define VM_WAKE_NOTHING    0
#define VM_WAKE_SYNC       1
#define VM_WAKE_RECONNECT  2
#define VM_SLEEP_GAP_SECS  5    /* clock running ahead of the ticks by more than this: it slept */

/* wall, run: seconds by the clock and by the ticks (which stop during sleep) since the last look. */
UInt8 VmWakeAction(Int32 wall, Int32 run, Boolean slot, Boolean connected, Boolean wanted);

/*
 * Downloading the contact list. Frames have no checksum, so one that lost
 * bytes on the way still parses, with a blank or wrong name.
 */
typedef struct {
	/* asks for the list; total: the radio's count */
	Err     (*start)(void *ctx, UInt32 *total);
	/*
	 * The next frame: a contact in *c, or *end set; or vmErrNoReply, vmErrBadReply,
	 * vmErrRadio, vmErrCancelled. *gap: stray bytes came between it and the one before.
	 */
	Err     (*next)(void *ctx, VmContact *c, Boolean *end, Boolean *gap);
	/* counters that change when the link loses bytes: at the UART (a few), or in the ring (any number) */
	void    (*lost)(void *ctx, UInt16 *uart, UInt16 *ring);
	/* keeps a good contact, replacing one with the same key; *isNew if there wasn't one */
	Err     (*keep)(void *ctx, const VmContact *c, Boolean *isNew);
	void     *ctx;
} VmContactLink;

#define VM_LIST_TRIES 8

/*
 * A contact is kept only once the next frame starts right behind it: one that
 * lost bytes takes them from the frame after, so stray bytes follow. After
 * the ring drops some, nothing more is kept from that download, since any
 * number may be gone and a whole frame's worth wouldn't show.
 *
 * With losses, the list is read to its end (the radio won't start another
 * before that) and downloaded again, adding what was missed. It's done when a
 * download loses nothing, when as many are held as the radio counts, or when
 * two in a row that lost only a few bytes bring nothing new: the count alone
 * can't decide, since it includes contacts with no last-modified time, which
 * are never sent. vmErrDamaged if none of that happens in VM_LIST_TRIES.
 * all: the whole list, not just what changed.
 */
Err VmContactsRun(const VmContactLink *l, Boolean all);

#endif
