/*
 * Our channel messages heard again as repeaters pass them on. The radio logs
 * every packet it hears, but not which are ours, so each message sent is
 * encrypted here as the firmware does it (BaseChatMesh::sendGroupMessage:
 * AES-128 with the channel's secret) and its first ciphertext bytes are
 * looked for in the log. Kept for the last VM_ECHO_MSGS sent since the app
 * started. Plain C, tested on the host.
 */
#ifndef VM_ECHO_H
#define VM_ECHO_H

#include "sections.h"
#include "protocol.h"

#define VM_ECHO_MSGS   4
#define VM_ECHO_HASHES 16      /* different repeaters counted for one message */

/* The repeaters that passed on a message: how many, and the first few's hashes. */
typedef struct {
	UInt8 count;
	UInt8 hashSize;
	UInt8 pathBytes;            /* in path */
	UInt8 path[VM_RX_PATH_MAX];
} VmEcho;

/* AES-128, one block. */
void   VmAesBlock(const UInt8 key[16], const UInt8 in[16], UInt8 out[16]) VM_SECT8;

/* A message about to go out. id isn't 0; a retry (same id and time) keeps what was heard. */
void   EchoExpect(UInt32 id, const UInt8 *secret, UInt32 timestamp, const UInt8 *name, const UInt8 *text, UInt16 textLen) VM_SECT8;
/* A packet heard: the id of the message it's a copy of, with out filled in, if it adds a repeater; else 0. */
UInt32 EchoHeard(const VmRxLog *rx, VmEcho *out) VM_SECT8;

#endif
