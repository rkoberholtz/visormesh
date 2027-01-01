/*
 * Companion commands added after protocol.c filled its segment: trace paths,
 * the radio's stats and battery, a contact's route, plus the meshcore://
 * share links (as MeshCore One and the other apps write them) and finding a
 * #hashtag in text. Same rules as protocol.h: plain C, little-endian fields
 * byte by byte, builders return a '<' frame's length or 0.
 */
#ifndef VM_PROTOCOL2_H
#define VM_PROTOCOL2_H

#include "protocol.h"   /* this module is in the fifth code segment */

#define VM_CMD_GET_BATT_AND_STORAGE 20
#define VM_CMD_GET_CONTACT_BY_KEY   30
#define VM_CMD_SEND_TRACE_PATH      36
#define VM_CMD_FIND_PATH            52
#define VM_CMD_GET_STATS            56
#define VM_CMD_SET_AUTOADD          58
#define VM_CMD_GET_AUTOADD          59
#define VM_RESP_AUTOADD             25
#define VM_CMD_SEND_CHANNEL_DATA    62
#define VM_RESP_BATT_AND_STORAGE    12
#define VM_RESP_STATS               24
#define VM_PUSH_TRACE_DATA          0x89
#define VM_PUSH_FOUND_PATH          0x8D
#define VM_RESP_CHANNEL_DATA        27      /* from SYNC_NEXT_MESSAGE, like a channel message */
#define VM_DATA_TYPE_MCO            0x0120  /* MCO Advanced app data: MCOimg pictures */
#define VM_DATA_TYPE_SQ1            0x0180  /* meshseq's sq1 songs (sq1.h) */

#define VM_STATS_CORE    0
#define VM_STATS_RADIO   1
#define VM_STATS_PACKETS 2

#define VM_CONTACT_FRAME_LEN 148   /* RESP_CONTACT: code, key, type, flags, path len, path[64], name[32], 4 x 4 */
#define VM_TRACE_MAX     32        /* hash bytes in a trace path we send */

/* A command that's only its code (GET_BATT_AND_STORAGE). */
UInt16 VmBuildCode(UInt8 *out, UInt16 outSize, UInt8 code) VM_SECT5;
UInt16 VmBuildGetStats(UInt8 *out, UInt16 outSize, UInt8 type) VM_SECT5;
UInt16 VmBuildGetContactByKey(UInt8 *out, UInt16 outSize, const UInt8 *pubKey) VM_SECT5;
/*
 * SEND_TRACE_PATH: hashSize bytes (1, 2 or 4) per hop. The trace is sent
 * direct along the path, each hop adding the SNR it heard it at; whoever
 * hears it after the last hop reports it (PUSH_TRACE_DATA). For an answer,
 * the path must lead back to us: A B A.
 */
UInt16 VmBuildTrace(UInt8 *out, UInt16 outSize, UInt32 tag, UInt8 hashSize, const UInt8 *path, UInt16 pathBytes) VM_SECT5;

typedef struct {
	UInt32 tag;
	UInt8  hashSize;
	UInt8  hops;
	UInt8  hashes[64];
	Int8   snrQ[65];        /* per hop: the SNR it was heard at, quarter dB; snrQ[hops]: ours */
} VmTrace;
Boolean VmParseTrace(const UInt8 *p, UInt16 len, VmTrace *out) VM_SECT5;

typedef struct {
	UInt16  battMv;
	Boolean hasStorage;
	UInt32  usedKb, totalKb;
} VmBattery;
Boolean VmParseBattery(const UInt8 *p, UInt16 len, VmBattery *out) VM_SECT5;

/*
 * CHANNEL_DATA_RECV, a binary datagram on a channel: code, snr, rsv, rsv,
 * channel_idx, path_len (0xFF direct), data_type (LE), data_len, data. It
 * carries no timestamp.
 */
typedef struct {
	Int8         snrQuarterDb;
	UInt8        channelIdx;
	UInt8        pathLen;
	UInt16       dataType;
	const UInt8 *data;           /* points into the payload */
	UInt16       dataLen;
} VmChannelData;
Boolean VmParseChannelData(const UInt8 *p, UInt16 len, VmChannelData *out) VM_SECT5;

/*
 * SEND_CHANNEL_DATA: a datagram on a channel, flooded: code, channel_idx,
 * path_len 0xFF, data_type (LE), data. The radio answers OK, or ERR (no such
 * channel, data too long, or its queue full). Nothing acknowledges it.
 */
#define VM_MAX_CHANNEL_DATA 163    /* the firmware's MAX_FRAME_SIZE - 9 */
UInt16 VmBuildChannelData(UInt8 *out, UInt16 outSize, UInt8 channelIdx, UInt16 dataType,
                          const UInt8 *data, UInt16 len) VM_SECT5;

/* GET_STATS replies: each fills its own part and sets its flag. */
typedef struct {
	Boolean hasCore, hasRadio, hasPackets;
	UInt16  battMv;
	UInt32  uptimeSecs;
	UInt16  errFlags;
	UInt8   queueLen;
	Int16   noiseFloor;     /* dBm */
	Int8    lastRssi;
	Int8    lastSnrQ;
	UInt32  txAirSecs, rxAirSecs;
	UInt32  recv, sent, sentFlood, sentDirect, recvFlood, recvDirect;
} VmStats;
Boolean VmParseStats(const UInt8 *p, UInt16 len, VmStats *out) VM_SECT5;

/*
 * What the radio adds to its contacts by itself. It keeps this in two places:
 * bit 0 of SELF_INFO's manual_add (clear: it adds every kind), and the
 * auto-add config, whose kinds count only while that bit is set.
 */
#define VM_AUTOADD_KINDS  4
#define VM_AUTOADD_ALL    0x0F
typedef struct {
	UInt8   kinds;       /* bit 0 companions, 1 repeaters, 2 rooms, 3 sensors */
	Boolean replace;     /* when full, a new one replaces the contact changed longest ago that isn't a favourite */
	UInt8   maxHops;     /* 0: any distance; n: up to n - 1 hops away */
	UInt8   other;       /* the config's bits this doesn't know, kept as they were */
} VmAutoAdd;
Boolean VmParseAutoAdd(const UInt8 *p, UInt16 len, UInt8 manualAdd, VmAutoAdd *out) VM_SECT5;
UInt16  VmBuildSetAutoAdd(UInt8 *out, UInt16 outSize, const VmAutoAdd *a) VM_SECT5;
/* The manual_add to go with it, from the one the radio has. */
UInt8   VmAutoAddManual(const VmAutoAdd *a, UInt8 manualAdd) VM_SECT5;

/* A RESP_CONTACT's route: the path length byte (VM_PATH_*) and its bytes (up to 64). */
Boolean VmContactPath(const UInt8 *p, UInt16 len, UInt8 *pathLen, UInt8 *path) VM_SECT5;
/*
 * SEND_PATH_DISCOVERY_REQ: floods a telemetry request to a contact, whose
 * answer brings the route it took each way. So only a node that gives us
 * telemetry answers: a person who shares it, or a repeater or room we're
 * logged into. The radio doesn't keep the route.
 */
UInt16 VmBuildFindPath(UInt8 *out, UInt16 outSize, const UInt8 *pubKey) VM_SECT5;
typedef struct {
	UInt8 key[6];
	UInt8 outLen, backLen;              /* path length bytes (VM_PATH_*) */
	UInt8 out[VM_MAX_PATH_SIZE];        /* to the contact, from our end */
	UInt8 back[VM_MAX_PATH_SIZE];       /* from it, from its end */
} VmFoundPath;
Boolean VmParseFoundPath(const UInt8 *p, UInt16 len, VmFoundPath *f) VM_SECT5;
/*
 * ADD_UPDATE_CONTACT from a RESP_CONTACT with a new route: hops of hashSize
 * bytes (0 hops: a neighbour, sent direct). Everything else is kept as the
 * radio had it.
 */
UInt16 VmBuildContactRoute(UInt8 *out, UInt16 outSize, const UInt8 *contact, UInt16 len,
                           UInt8 hashSize, const UInt8 *path, UInt8 hops) VM_SECT5;

/*
 * Hop codes typed as hex, separated by spaces or commas ("3f2a, 91c0"): all
 * the same size (1, 2, 3 or 4 bytes). Fills out (up to max bytes) and returns
 * how many hops, with the size in *size; -1 if they don't parse.
 */
Int16  VmParseHopCodes(const Char *s, UInt8 *out, UInt16 max, UInt8 *size) VM_SECT5;
/* A route as such codes, then key's own (a repeater's, NULL for none). False if size cut it, at a whole hop. */
Boolean VmHopsText(Char *out, UInt16 size, UInt8 pathLen, const UInt8 *path, const UInt8 *key) VM_SECT5;

#define VM_SHARE_NONE    0
#define VM_SHARE_CONTACT 1
#define VM_SHARE_CHANNEL 2
typedef struct {
	UInt8  kind;
	UInt8  type;                          /* contact: VM_ADV_TYPE_* */
	UInt8  key[VM_PUB_KEY_SIZE];
	UInt8  secret[VM_CHANNEL_SECRET_SIZE];
	UInt8  name[VM_NAME_SIZE];            /* UTF-8, not NUL-terminated */
	UInt16 nameLen;
} VmShare;
/* meshcore://contact/add?name=..&public_key=<64 hex>&type=N; returns the length (no NUL), 0 if it won't fit. */
UInt16 VmShareContact(Char *out, UInt16 size, const UInt8 *name, UInt16 nameLen, const UInt8 *key, UInt8 type) VM_SECT5;
/* meshcore://channel/add?name=..&secret=<32 hex> */
UInt16 VmShareChannel(Char *out, UInt16 size, const UInt8 *name, UInt16 nameLen, const UInt8 *secret) VM_SECT5;
Boolean VmShareParse(const Char *s, UInt16 len, VmShare *out) VM_SECT5;

/*
 * The #hashtag (MeshCore One's pattern: '#', a letter or digit, then letters,
 * digits and '-') that character k of text is in, lowercased with its '#',
 * into out (NUL-terminated); false if k isn't in one or it won't fit.
 */
Boolean VmHashtagAt(const Char *text, UInt16 len, UInt16 k, Char *out, UInt16 size) VM_SECT5;

/*
 * One line of a repeater's "neighbors" reply, "a1b2c3d4:120:-14": a
 * neighbour's first 4 key bytes, seconds since heard, SNR in quarter dB.
 * len stops at the line's end; returns false if it isn't one.
 */
Boolean VmParseNeighbour(const Char *s, UInt16 len, UInt8 *prefix4, UInt32 *secsAgo, Int16 *snrQ) VM_SECT5;

#endif
