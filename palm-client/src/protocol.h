/*
 * MeshCore companion protocol: framing, command builders and reply parsers.
 *
 * App -> radio:  '<' len_lo len_hi payload[len]
 * Radio -> app:  '>' len_lo len_hi payload[len]
 *
 * Layouts follow examples/companion_radio/MyMesh.cpp in MeshCore (the commit
 * pinned in firmware/Makefile). Multi-byte fields are little-endian; the
 * Visor's 68k is big-endian, so fields are assembled byte by byte, never
 * copied with memcpy.
 *
 * Plain C with no Palm OS calls, so it also builds on the host for tests.
 */
#ifndef VM_PROTOCOL_H
#define VM_PROTOCOL_H

#include "sections.h"   /* this module is in the second code segment */

#ifdef __palmos__
#include <PalmTypes.h>
#else
#include <stdint.h>
#ifndef VM_HOST_TYPES
#define VM_HOST_TYPES
typedef uint8_t  UInt8;
typedef uint16_t UInt16;
typedef uint32_t UInt32;
typedef int8_t   Int8;
typedef int16_t  Int16;
typedef int32_t  Int32;
typedef uint8_t  Boolean;
typedef char     Char;
#endif
#endif

#define VM_FRAME_TO_RADIO   0x3C    /* '<' */
#define VM_FRAME_FROM_RADIO 0x3E    /* '>' */
#define VM_MAX_FRAME        172     /* MeshCore MAX_FRAME_SIZE (payload bytes) */
#define VM_HEADER_LEN       3

#define VM_APP_TARGET_VER   0x03    /* we understand the v3 message frames */
#define VM_PUB_KEY_SIZE     32
#define VM_NAME_SIZE        32      /* contact names: 31 chars + NUL */
#define VM_MAX_PATH_SIZE    64
#define VM_CHANNEL_SECRET_SIZE 16

/* Commands (app -> radio) */
#define VM_CMD_APP_START          1
#define VM_CMD_SEND_TXT_MSG       2
#define VM_CMD_SEND_CHANNEL_TXT_MSG 3
#define VM_CMD_GET_CONTACTS       4
#define VM_CMD_GET_DEVICE_TIME    5
#define VM_CMD_SET_DEVICE_TIME    6
#define VM_CMD_SEND_SELF_ADVERT   7
#define VM_CMD_SET_ADVERT_NAME    8
#define VM_CMD_ADD_UPDATE_CONTACT 9
#define VM_CMD_SYNC_NEXT_MESSAGE  10
#define VM_CMD_SET_RADIO_PARAMS   11
#define VM_CMD_SET_RADIO_TX_POWER 12
#define VM_CMD_RESET_PATH         13
#define VM_CMD_REMOVE_CONTACT     15
#define VM_CMD_REBOOT             19
#define VM_CMD_SEND_LOGIN         26
#define VM_CMD_LOGOUT             29
#define VM_CMD_DEVICE_QUERY       22
#define VM_CMD_GET_CONTACT_BY_KEY 30
#define VM_CMD_GET_CHANNEL        31
#define VM_CMD_SET_CHANNEL        32
#define VM_CMD_SET_OTHER_PARAMS   38
#define VM_CMD_SET_PATH_HASH_MODE 61

/* Replies (radio -> app) */
#define VM_RESP_OK                0
#define VM_RESP_ERR               1
#define VM_RESP_CONTACTS_START    2
#define VM_RESP_CONTACT           3
#define VM_RESP_END_OF_CONTACTS   4
#define VM_RESP_SELF_INFO         5
#define VM_RESP_SENT              6
#define VM_RESP_CURR_TIME         9
#define VM_RESP_NO_MORE_MESSAGES  10
#define VM_RESP_DEVICE_INFO       13
#define VM_RESP_CONTACT_MSG_V3    16
#define VM_RESP_CHANNEL_MSG_V3    17
#define VM_RESP_CHANNEL_INFO      18

/* Pushes (radio -> app, unsolicited) */
#define VM_PUSH_ADVERT            0x80
#define VM_PUSH_PATH_UPDATED      0x81
#define VM_PUSH_SEND_CONFIRMED    0x82
#define VM_PUSH_MSG_WAITING       0x83
#define VM_PUSH_LOGIN_SUCCESS     0x85
#define VM_PUSH_LOGIN_FAIL        0x86
#define VM_PUSH_LOG_RX            0x88
#define VM_PUSH_NEW_ADVERT        0x8A   /* a node that isn't a contact, laid out as a CONTACT */
#define VM_PUSH_CONTACT_DELETED   0x8F   /* replaced by a new one, as the list was full: its key */
#define VM_PUSH_CONTACTS_FULL     0x90   /* no room for a node just heard */
#define VM_IS_PUSH(code)          ((code) >= 0x80)

/* Advert types (contact.type) */
#define VM_ADV_TYPE_CHAT          1
#define VM_ADV_TYPE_REPEATER      2
#define VM_ADV_TYPE_ROOM          3
#define VM_ADV_TYPE_SENSOR        4

/*
 * Path length bytes (contact out_path_len, message path_len): bits 7-6 are
 * the path hash size - 1, bits 5-0 the hop count; 0xFF = no known path.
 */
#define VM_PATH_UNKNOWN           0xFF
#define VM_PATH_HOPS(len)         ((UInt8)((len) & 0x3F))
#define VM_PATH_HASH_BYTES(len)   ((UInt8)(((len) >> 6) + 1))

#define VM_TXT_TYPE_PLAIN         0
#define VM_TXT_TYPE_CLI_DATA      1
#define VM_TXT_TYPE_SIGNED_PLAIN  2

typedef struct {
	UInt8  state;
	Boolean skipped;         /* set when bytes between frames were dropped: something was lost. The caller clears it */
	UInt16 len;
	UInt16 pos;
	UInt8  payload[VM_MAX_FRAME];
} VmFrameDecoder;

typedef struct {
	UInt8  fwVerCode;        /* companion protocol version the firmware speaks */
	UInt16 maxContacts;
	UInt8  maxChannels;
	Char   buildDate[13];
	Char   manufacturer[41];
	Char   version[21];
	Boolean hasRepeat;       /* firmware v9+ reports client repeat */
	Boolean repeatEnabled;
	Boolean hasPathHashMode; /* firmware v10+ reports the path hash mode */
	UInt8  pathHashMode;     /* path hash size in bytes = mode + 1 */
} VmDeviceInfo;

typedef struct {
	UInt8  idx;
	Char   name[VM_NAME_SIZE + 1];
	UInt8  secret[VM_CHANNEL_SECRET_SIZE];
} VmChannel;

typedef struct {
	Boolean flood;           /* sent as a flood (no known path) */
	UInt32  expectedAck;     /* matches a later PUSH_SEND_CONFIRMED; 0 = none expected */
	UInt32  timeoutMs;       /* the radio's estimate of how long the ack may take */
} VmSent;

/* Limits the firmware enforces (MyMesh.cpp); checked before sending. */
#define VM_FREQ_MIN_KHZ   150000UL
#define VM_FREQ_MAX_KHZ   2500000UL
#define VM_BW_MIN_HZ      7000UL
#define VM_BW_MAX_HZ      500000UL
#define VM_SF_MIN         5
#define VM_SF_MAX         12
#define VM_CR_MIN         5
#define VM_CR_MAX         8
#define VM_TX_POWER_MIN   (-9)
#define VM_NAME_MAX       31
#define VM_MAX_DM_TEXT       150   /* UTF-8 bytes, as MeshTerm limits them */
#define VM_MAX_CHANNEL_TEXT  130   /* channel text also carries "Name: " */
#define VM_PATH_HASH_MODE_MAX 2

typedef struct {
	UInt8  advType;
	Int8   txPowerDbm;      /* can be negative (down to -9) */
	UInt8  maxTxPowerDbm;
	UInt8  pubKey[VM_PUB_KEY_SIZE];
	Int32  latE6;            /* degrees * 1e6 */
	Int32  lonE6;
	UInt32 freqKHz;
	UInt32 bwHz;
	UInt8  sf;
	UInt8  cr;
	UInt8  multiAcks;        /* these four go back unchanged in SET_OTHER_PARAMS */
	UInt8  advertLocPolicy;
	UInt8  telemetryModes;   /* env << 4 | location << 2 | base; each VM_TELEM_* */
	UInt8  manualAdd;
	Char   name[VM_NAME_SIZE];
} VmSelfInfo;

/* Telemetry sharing (NodePrefs.h): who the radio answers a telemetry request from, per kind. */
#define VM_TELEM_DENY      0
#define VM_TELEM_CONTACTS  1   /* contacts whose flags allow it */
#define VM_TELEM_ALL       2
#define VM_TELEM_BASE_SHIFT 0  /* battery and MCU temperature */
#define VM_TELEM_LOC_SHIFT  2
#define VM_TELEM_ENV_SHIFT  4
/* A contact's flags: bit 0 favourite, then one permission bit per kind (VM_SHARE_*). */
#define VM_CONTACT_FAVOURITE 0x01
#define VM_SHARE_BASE        0x02
#define VM_SHARE_LOC         0x04
#define VM_SHARE_ENV         0x08
#define VM_SHARE_MASK        0x0E

typedef struct {
	UInt8  pubKey[VM_PUB_KEY_SIZE];
	UInt8  type;
	UInt8  flags;
	UInt8  outPathLen;       /* 0xFF = no known path (flood) */
	Char   name[VM_NAME_SIZE];
	UInt32 lastAdvert;
	Int32  latE6;
	Int32  lonE6;
	UInt32 lastMod;
} VmContact;

typedef struct {
	Boolean      isChannel;
	Int8         snrQuarterDb;   /* SNR * 4 */
	UInt8        channelIdx;     /* channel messages */
	UInt8        senderPrefix[6];/* contact messages: first 6 bytes of the sender's key */
	UInt8        pathLen;        /* 0xFF = direct */
	UInt8        txtType;
	Boolean      hasSigner;      /* signed text (e.g. a room post): signer is the author's key prefix */
	UInt8        signer[4];
	UInt32       timestamp;      /* sender's clock, seconds since 1970 */
	const UInt8 *text;           /* points into the payload; not NUL-terminated */
	UInt16       textLen;
} VmMessage;

/*
 * Fixed-point decimals without floating point (the 68k has no FPU):
 * VmParseDecimal("910.525", 3) = 910525, ("62.5", 3) = 62500, ("921", 3) = 921000.
 * Returns false on anything but digits with at most one '.' and 'scale' decimals.
 * VmFormatDecimal(910525, 3) = "910.525", (62500, 3) = "62.5", (921000, 3) = "921".
 */
Boolean VmParseDecimal(const Char *s, UInt16 scale, UInt32 *out) VM_SECT2;
void    VmFormatDecimal(Char *out, UInt32 value, UInt16 scale) VM_SECT2;
/* Optional leading '-', then digits. */
Boolean VmParseInt(const Char *s, Int32 *out) VM_SECT2;
/* Exactly 2*n hex digits (spaces ignored) into n bytes. */
Boolean VmParseHex(const Char *s, UInt8 *out, UInt16 n) VM_SECT2;

/* Framing */
UInt16  VmEncodeFrame(UInt8 *out, UInt16 outSize, const UInt8 *payload, UInt16 len) VM_SECT2;
void    VmDecoderReset(VmFrameDecoder *d) VM_SECT2;
Boolean VmDecoderFeed(VmFrameDecoder *d, UInt8 byte) VM_SECT2;
/* Gives up on the frame coming in and makes what there is of it the payload; false if none of it came. */
Boolean VmDecoderPartial(VmFrameDecoder *d) VM_SECT2;
/* Takes what it can of a frame's payload in one go, never its last byte; returns how many. The rest go to VmDecoderFeed. */
UInt16  VmDecoderTake(VmFrameDecoder *d, const UInt8 *p, UInt16 n) VM_SECT2;

/* Command builders: each writes a complete '<' frame and returns its length, or 0 if it won't fit. */
UInt16 VmBuildDeviceQuery(UInt8 *out, UInt16 outSize) VM_SECT2;
UInt16 VmBuildAppStart(UInt8 *out, UInt16 outSize, const Char *appName) VM_SECT2;
UInt16 VmBuildGetContacts(UInt8 *out, UInt16 outSize, UInt32 since) VM_SECT2;
UInt16 VmBuildSyncNextMessage(UInt8 *out, UInt16 outSize) VM_SECT2;
UInt16 VmBuildSetAdvertName(UInt8 *out, UInt16 outSize, const Char *name) VM_SECT2;
UInt16 VmBuildSetRadioParams(UInt8 *out, UInt16 outSize, UInt32 freqKHz, UInt32 bwHz, UInt8 sf, UInt8 cr,
                             Boolean includeRepeat, Boolean repeat) VM_SECT2;
UInt16 VmBuildSetTxPower(UInt8 *out, UInt16 outSize, Int8 dbm) VM_SECT2;
UInt16 VmBuildSetPathHashMode(UInt8 *out, UInt16 outSize, UInt8 mode) VM_SECT2;
UInt16 VmBuildGetChannel(UInt8 *out, UInt16 outSize, UInt8 idx) VM_SECT2;
/* CMD_SET_CHANNEL: name (UTF-8, up to 31 bytes) and 16-byte secret; empty name + zero secret deletes. */
UInt16 VmBuildSetChannel(UInt8 *out, UInt16 outSize, UInt8 idx, const UInt8 *name, UInt16 nameLen,
                         const UInt8 *secret) VM_SECT2;
/* Direct message: text is UTF-8 bytes, prefix the first 6 bytes of the recipient's key. */
UInt16 VmBuildSendTxt(UInt8 *out, UInt16 outSize, const UInt8 *prefix6, UInt32 timestamp, UInt8 attempt,
                      const UInt8 *text, UInt16 textLen) VM_SECT2;
UInt16 VmBuildSendChannelTxt(UInt8 *out, UInt16 outSize, UInt8 channelIdx, UInt32 timestamp,
                             const UInt8 *text, UInt16 textLen) VM_SECT2;
UInt16 VmBuildGetTime(UInt8 *out, UInt16 outSize) VM_SECT2;
UInt16 VmBuildSetTime(UInt8 *out, UInt16 outSize, UInt32 unixSeconds) VM_SECT2;
UInt16 VmBuildSendAdvert(UInt8 *out, UInt16 outSize, Boolean flood) VM_SECT2;
/* Room/repeater login: the full 32-byte key and a password (UTF-8, may be empty). Reply SENT, then a login push. */
UInt16 VmBuildLogin(UInt8 *out, UInt16 outSize, const UInt8 *pubKey, const UInt8 *password, UInt16 pwLen) VM_SECT2;
/* Commands that take only a full 32-byte key: VM_CMD_LOGOUT, VM_CMD_RESET_PATH, VM_CMD_REMOVE_CONTACT. */
UInt16 VmBuildKeyCommand(UInt8 *out, UInt16 outSize, UInt8 code, const UInt8 *pubKey) VM_SECT2;
/* CMD_ADD_UPDATE_CONTACT for a node we only know by key: unknown path, no advert time yet. */
UInt16 VmBuildAddContact(UInt8 *out, UInt16 outSize, const UInt8 *pubKey, UInt8 type,
                         const UInt8 *name, UInt16 nameLen) VM_SECT2;
/* CMD_SET_OTHER_PARAMS: all four prefs at once, so pass the others back as SELF_INFO gave them. */
UInt16 VmBuildSetOtherParams(UInt8 *out, UInt16 outSize, UInt8 manualAdd, UInt8 telemetryModes,
                             UInt8 advertLocPolicy, UInt8 multiAcks) VM_SECT2;
/* CMD_ADD_UPDATE_CONTACT from the radio's own CONTACT reply (payload, code first) with new flags.
 * Everything else (path, raw name, position) goes back as the radio sent it; lastmod is left
 * out so the radio stamps the change. 0 if the reply is too short. */
UInt16 VmBuildContactFlags(UInt8 *out, UInt16 outSize, const UInt8 *contact, UInt16 len, UInt8 flags) VM_SECT2;
/* CMD_REBOOT: the radio restarts without replying. */
UInt16 VmBuildReboot(UInt8 *out, UInt16 outSize) VM_SECT2;

/* Reply parsers: take a decoded payload (code byte first). Return true if it has the expected code and length. */
Boolean VmParseDeviceInfo(const UInt8 *p, UInt16 len, VmDeviceInfo *out) VM_SECT2;
Boolean VmParseSelfInfo(const UInt8 *p, UInt16 len, VmSelfInfo *out) VM_SECT2;
Boolean VmParseContactsStart(const UInt8 *p, UInt16 len, UInt32 *count) VM_SECT2;
Boolean VmParseContact(const UInt8 *p, UInt16 len, VmContact *out) VM_SECT2;
Boolean VmParseEndOfContacts(const UInt8 *p, UInt16 len, UInt32 *lastMod) VM_SECT2;
Boolean VmParseMessage(const UInt8 *p, UInt16 len, VmMessage *out) VM_SECT2;
/*
 * Parses a message that came while the link was losing bytes, which the radio
 * can't send again. partial: from VmDecoderPartial. A frame that lost some
 * takes as many from the start of the next one, so without those it's whole.
 * Otherwise *cut is set, out->text stops at the next frame, and it's false
 * unless the time sent is within VM_SALVAGE_SECS of now: with bytes missing
 * before it, the conversation would be wrong as well.
 */
#define VM_SALVAGE_SECS (60UL * 86400UL)
Boolean VmSalvageMessage(const UInt8 *p, UInt16 len, Boolean partial, UInt32 now, VmMessage *out, Boolean *cut) VM_SECT2;
Boolean VmParseChannelInfo(const UInt8 *p, UInt16 len, VmChannel *out) VM_SECT2;
Boolean VmParseSent(const UInt8 *p, UInt16 len, VmSent *out) VM_SECT2;
Boolean VmParseSendConfirmed(const UInt8 *p, UInt16 len, UInt32 *ack, UInt32 *tripMs) VM_SECT2;
Boolean VmParseCurrTime(const UInt8 *p, UInt16 len, UInt32 *unixSeconds) VM_SECT2;
/*
 * PUSH_LOG_RX: a packet the radio received, with its signal. 'from' names the
 * node we heard it from directly, when that's known: the advertiser of a
 * zero-hop advert (fromLen 6, its key prefix), or the last repeater on a
 * flooded packet's path (fromLen = the path hash size, 1-3 bytes).
 */
typedef struct {
	Int16   snrQ;           /* SNR in quarter dB */
	Int8    rssi;           /* dBm */
	UInt8   payloadType;    /* 4 = advert */
	UInt8   hops;
	Boolean isAdvert;
	UInt8   advertKey[6];   /* the advertiser (any hop count), if isAdvert */
	UInt8   fromLen;        /* 0 = not known */
	UInt8   from[6];
	Boolean flood;
	UInt8   hashSize;       /* bytes per path hash */
	UInt8   pathBytes;      /* kept in path: the first VM_RX_PATH_MAX */
	UInt8   path[16];       /* flood: the repeaters it came through, first to last */
	UInt8   payloadLen;     /* kept in payload, up to 8: tells copies of one packet apart */
	UInt8   payload[8];
} VmRxLog;
#define VM_RX_PATH_MAX     16
#define VM_PAYLOAD_TXT     2
#define VM_PAYLOAD_ADVERT  4
#define VM_PAYLOAD_GRP_TXT 5
Boolean VmParseRxLog(const UInt8 *p, UInt16 len, VmRxLog *out) VM_SECT2;

/* PUSH_LOGIN_SUCCESS / PUSH_LOGIN_FAIL: which node (key prefix) and, on success, whether we're admin. */
Boolean VmParseLoginResult(const UInt8 *p, UInt16 len, Boolean *ok, Boolean *isAdmin, UInt8 *prefix6) VM_SECT2;

#endif
