/*
 * A connection to the companion radio: request/reply on top of the transport
 * and protocol layers. Pushes that arrive while waiting for a reply are
 * skipped; PUSH_MSG_WAITING is remembered for SessionMessageWaiting().
 */
#ifndef VM_SESSION_H
#define VM_SESSION_H

#include <PalmOS.h>
#include "protocol.h"
#include "messages.h"
#include "reactions.h"
#include "protocol2.h"

#define vmErrNoReply   (appErrorClass | 1)   /* radio didn't answer in time */
#define vmErrRadio     (appErrorClass | 2)   /* radio replied RESP_ERR */
#define vmErrBadReply  (appErrorClass | 3)   /* reply had the right code but didn't parse */
#define vmErrTooLong   (appErrorClass | 4)   /* message text over the byte limit */
#define vmErrLoginFailed (appErrorClass | 5) /* a room/repeater refused the password */
#define vmErrCancelled (appErrorClass | 7)   /* the user tapped or pressed a key during a connect */
#define vmErrPending   (appErrorClass | 8)   /* SessionConnectStep: still connecting */
#define vmErrDamaged   (appErrorClass | 10)  /* bytes were lost on the link while a list came in */

/* What SessionPoll found changed, so the screen on show can redraw. */
#define VM_CHANGED_MESSAGES  0x0001
#define VM_CHANGED_CONTACTS  0x0002
#define VM_CHANGED_ALERT     0x0004   /* something to sound for: see SessionTakeSounds */
#define VM_CHANGED_REMOTE    0x0008   /* the admin console has new lines */
#define VM_CHANGED_HEARD     0x0010   /* a node was heard: nothing stored changed, so only Contact Details shows it */


/*
 * Opens the link and runs DEVICE_QUERY + APP_START, then refreshes the clock,
 * channels and contacts and pulls queued messages. On error the link is closed.
 *
 * A connect gives way to the user: a pen tap or key press (left in the queue
 * for the app) stops it. Before the radio has answered, that's
 * vmErrCancelled and the link is closed; after, the connection stands and
 * only the refresh steps left are skipped, between requests so no reply is
 * lost (the stored copies are kept, and the next poll pulls the messages).
 */
Err     SessionConnect(void);
/*
 * Like SessionConnect without refreshing the channels and contacts (the stored
 * copies are used): for the check while the app is closed.
 */
Err     SessionConnectLight(void);
void    SessionDisconnect(void);
/*
 * A connect in steps, so the app keeps running while it finds the radio
 * (reconnects after a wake or a lost link). Start opens the link; then call
 * Step a few times a second until it returns something other than
 * vmErrPending: errNone once connected and synced, or the error (link
 * closed). SessionConnect or SessionDisconnect abandons it.
 */
Err     SessionConnectStart(void);
Err     SessionConnectStep(void);
Boolean SessionConnecting(void);
Boolean SessionIsConnected(void);
/* Counts the connections made: a new number means what was read from the radio may be another's. */
UInt16  SessionConnects(void);
/* True once after the radio stopped answering a command and the session closed itself; clears it. */
Boolean SessionTakeLost(void);
/* True once after the radio had no room for a node it heard; clears it. */
Boolean SessionTakeContactsFull(void);
/* True once after the Slot link lost bytes of a message and there was nothing to show of it: tell the user. */
Boolean SessionTakeMsgLost(void);
Boolean SessionMessageWaiting(void);
/* Has the next SessionPoll ask the radio for messages, announced or not. */
void    SessionCheckMessages(void);

/* What the radio last reported (valid while connected). */
const VmDeviceInfo *SessionDevice(void);

/* The radio's default flood scope (scope_proto.h): name[VM_SCOPE_NAME_SIZE], "" for none. */
Err     SessionGetDefaultScope(Char *name);
/* name NULL: no default. */
Err     SessionSetDefaultScope(const Char *name);
/*
 * Asks a repeater for its regions (scope_proto.h): names gets them comma-separated
 * ("" if it has none). Only reaches neighbours; vmErrNoReply if it doesn't answer.
 */
Err     SessionAskRegions(const UInt8 *pubKey, Char *names, UInt16 size);
const VmSelfInfo   *SessionSelf(void);
/* Our name in UTF-8, as the radio has it; "" until the first connection. */
const Char         *SessionSelfUtf8(void);

/*
 * Sends a request whose reply has this code (safe to repeat: reads, two
 * tries) and copies up to size bytes of the reply (code byte first).
 */
Err     SessionQuery(const UInt8 *frame, UInt16 len, UInt8 code, UInt8 *reply, UInt16 size, UInt16 *got);
/*
 * Sends a trace along path (protocol2.h: it must lead back to us) and waits
 * for its answer: vmErrNoReply if none came in the radio's estimate. tripMs
 * is from the send to the answer.
 */
Err     SessionTrace(const UInt8 *path, UInt16 pathBytes, UInt8 hashSize, VmTrace *out, UInt32 *tripMs);
/* Asks the mesh for a route to a contact (VmBuildFindPath: a flood) and waits the same way. */
Err     SessionFindPath(const UInt8 *pubKey, VmFoundPath *out, UInt32 *tripMs);
/* Sends a complete command frame and requires RESP_OK. */
Err     SessionCommand(const UInt8 *frame, UInt16 len);
/*
 * Asks the radio to reboot (it restarts without replying), drops the link,
 * waits for it to come back and reconnects. Used after radio-parameter
 * changes, which the receiver only picks up after a restart.
 */
Err     SessionRebootAndReconnect(void);
/*
 * Sets who may ask the radio for telemetry (VM_TELEM_* per kind, packed as in
 * SELF_INFO). SET_OTHER_PARAMS also carries three other prefs; they go back
 * as SELF_INFO reported them.
 */
Err     SessionSetTelemetryModes(UInt8 modes);
/* SELF_INFO's manual_add (VmAutoAddManual, protocol2.h), saved on the radio. */
Err     SessionSetManualAdd(UInt8 manualAdd);
/* The radio's own position (degrees * 1e6; 0, 0 for none), and whether its adverts carry it. */
Err     SessionSetPosition(Int32 latE6, Int32 lonE6, Boolean share);
/* Re-reads DEVICE_INFO and SELF_INFO, e.g. after changing settings. */
Err     SessionRefresh(void);

/*
 * GET_CONTACTS: calls fn for each contact changed since 'since' (0 = all).
 * count is the radio's total (not the filtered number); lastMod is the newest
 * lastmod, to pass as 'since' next time. A non-zero return from fn stops the
 * download (the rest of the list is left in the radio's output).
 */
typedef Err (*SessionContactFn)(const VmContact *c, void *ctx);
/*
 * After vmErrDamaged: what those downloads lost, up to 38 characters: UART
 * overruns (U), bytes dropped with the ring full (R), and how many good
 * contacts came of the radio's total.
 */
void    SessionListLost(Char *out);
Err     SessionGetContacts(UInt32 since, SessionContactFn fn, void *ctx, UInt32 *count, UInt32 *lastMod);

/* Now as Unix seconds (UTC), from the Visor's local clock and the UTC offset. */
UInt32  SessionNow(void);
/* A UTC Unix time as the Visor's local clock reads it (for TimSecondsToDateTime). */
UInt32  SessionLocalPalm(UInt32 utc);
/* Local time minus UTC, in minutes (e.g. -300 for EST). */
void    SessionSetUtcOffset(Int16 minutes);
Int16   SessionUtcOffset(void);
/* Sets the radio's clock to ours (UTC) if it's behind; it can only move forward. */
void    SessionSyncClock(void);
/*
 * Sets the radio's clock to ours (UTC), however far apart they are (Set Radio
 * Clock). The radio refuses a time before its own: VM_CLOCK_AHEAD, untouched.
 */
#define VM_CLOCK_SET     0
#define VM_CLOCK_AHEAD   1
#define VM_CLOCK_FAILED  2
UInt8   SessionSetClock(void);
/* True if the radio's and the Visor's clocks differ by more than a week (one is wrong; not synced). */
/* The radio's clock (UTC) as last read, advanced by the time since; 0 if never read. */
UInt32  SessionRadioTime(void);

/*
 * Call regularly (the app does on nilEvent): handles pushes, pulls waiting
 * messages and times out unacked DMs. Returns VM_CHANGED_* flags.
 */
UInt16  SessionPoll(void);
/* The sound kinds (1 << VM_SND_*, sounds.h) noted since the last call; clears them. */
UInt16  SessionTakeSounds(void);
/* The conversation of the newest message of that kind. */
const VmConv *SessionSoundConv(UInt8 kind);
/* Pulls queued messages into the message store (SYNC_NEXT_MESSAGE until none are left). */
Err     SessionSyncMessages(void);
Err     SessionGetChannel(UInt8 slot, VmChannel *out);

/*
 * Stores an outgoing message and sends it; *index is its record. Status goes
 * pending -> sent (channel: final) -> acked / failed. Never retried by itself.
 */
Err     SessionSend(const VmConv *conv, const Char *text, UInt16 *index);
/*
 * Sends a message that was waiting (outbox.h calls it). vmErrPending: it
 * couldn't be tried and is still waiting; anything else is SessionSend's.
 */
Err     SessionSendWaiting(UInt16 index);
/* The same for a reaction that was waiting; one that doesn't go is kept as VM_REACT_UNSENT. */
Err     SessionSendWaitingReaction(const VmReact *r) VM_SECT8;
/* Sends a failed message again (next attempt number). */
Err     SessionRetry(UInt16 index);
/*
 * Sends an emoji reaction (reaction_fmt.h) to the message with this hash;
 * target is its sender, for a channel. Not a chat message: it's kept in
 * the reaction store once the radio takes it.
 */
Err     SessionSendReaction(const VmConv *conv, const UInt8 *hash, const Char *target, Char glyph);
Err     SessionSendAdvert(Boolean flood);
/*
 * Sends a datagram on a channel (an MCOimg picture as MCO Advanced sends it),
 * once, and stores text (the same picture as "im4:...") as an outgoing
 * message, sent, only if the radio took it. Nothing acknowledges a datagram.
 */
Err     SessionSendChannelData(const VmConv *conv, UInt16 type, const UInt8 *data, UInt16 len,
                               const Char *text, UInt16 *index);

/*
 * Logs into a room (or repeater) by its full key: waits for the answer over
 * the mesh (vmErrLoginFailed for a wrong password, vmErrNoReply if none).
 */
Err     SessionLogin(const UInt8 *pubKey, const Char *password, Boolean *isAdmin);
Boolean SessionIsLoggedIn(const UInt8 *prefix6);
Boolean SessionIsAdmin(const UInt8 *prefix6);
/* Sends a request whose first reply is RESP_SENT (CLI, status, telemetry); the answer comes later as a push. */
Err     SessionRequestSent(const UInt8 *frame, UInt16 len, VmSent *sent);
/* VM_CMD_RESET_PATH, VM_CMD_REMOVE_CONTACT, VM_CMD_LOGOUT for a full key; needs RESP_OK. */
Err     SessionKeyCommand(UInt8 code, const UInt8 *pubKey);
/* Adds a contact the radio hasn't heard yet, by its full key (unknown path). */
Err     SessionAddContact(const UInt8 *pubKey, UInt8 type, const Char *name);

#endif
