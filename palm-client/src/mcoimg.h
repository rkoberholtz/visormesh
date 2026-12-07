/*
 * MCOimg v3 ("im3:") images: small pixel-art pictures sent as one ordinary
 * text message, from HDDen's meshcore-open (MIT, (c) 2025 zjs81). The text is
 * "im3:" and Base91 of 0x13 and a bit-packed body; the decoder follows
 * docs/mcoimg_v3_reference.md and its JS port (mcoimg-v3-codec.global.js) there.
 *
 * Pixels come out as profile-local colour references (for dynamic profiles too,
 * where upstream maps them to its 512-colour table: the mapping is one-to-one,
 * so nothing here needs it). McoGrey turns a reference into a Palm grey.
 *
 * Decoding is strict, like upstream's: a damaged or non-canonical image is
 * rejected, never drawn half right. It reads and writes only inside the buffers
 * it's given, whatever the input.
 *
 * Plain C with no Palm OS calls, so it also builds on the host for tests.
 */
#ifndef VM_MCOIMG_H
#define VM_MCOIMG_H

#include "sections.h"   /* this module is in the sixth code segment */
#include "protocol.h"   /* Palm types, or their host stand-ins */

#define MCO_MAX_TEXT    512           /* longer messages aren't taken as images (MeshMonitor's limit) */
#define MCO_MAX_SIDE    128           /* bigger images are MCO_TOO_BIG: the Visor's heap */
#define MCO_MAX_PIXELS  (128U * 128U)

/* What a message body is. */
#define MCO_NOT_IMAGE   0   /* ordinary text */
#define MCO_OK          1   /* an im3: image, decoded */
#define MCO_TOO_BIG     2   /* an im3: image over MCO_MAX_SIDE (info has its size) */
#define MCO_INVALID     3   /* starts "im3:" but doesn't decode */
#define MCO_IM4         4   /* "im4:": MCOimg v4, not supported */

typedef struct {
	UInt16 width, height;
	UInt8  profile;          /* 0..15, upstream's PaletteProfile */
	Boolean hasTransparent;
	UInt16 transparent;      /* profile-local reference drawn as background */
} McoInfo;

/* Scratch space for one decode (about 3 KB): keep it off the 68k stack. */
typedef struct {
	UInt8  bytes[(MCO_MAX_TEXT * 14) / 16 + 2];  /* Base91-decoded payload: at most 14 bits per 2 chars */
	UInt16 pal[512];         /* a block's local palette */
	UInt16 shared[512];      /* a regions stream's shared palette */
	UInt8  seen[64];         /* duplicate check: one bit per profile colour */
} McoWork;

/* Which kind of body text[len] is, without decoding it (cheap: a prefix check). */
UInt8   McoKind(const Char *text, UInt16 len) VM_SECT6;

/*
 * Reads the image's header into info. MCO_OK when it's an im3: image of
 * MCO_MAX_SIDE or less, so McoDecode can be given width * height pixels.
 */
UInt8   McoProbe(const Char *text, UInt16 len, McoInfo *info, McoWork *work) VM_SECT6;

/*
 * Decodes text[len] into pixels (row-major, width * height references), with
 * tmp as scratch of the same size. max is the pixel count both hold; an image
 * bigger than that is MCO_TOO_BIG.
 */
UInt8   McoDecode(const Char *text, UInt16 len, McoInfo *info, UInt16 *pixels,
                  UInt16 *tmp, UInt16 max, McoWork *work) VM_SECT6;

/*
 * The same from bytes, for a v3 body carried inside something else (an MCOimg
 * v4 raster layer): 0x13, the nonce, the header and the rest, as the text
 * form decodes to. At most sizeof(McoWork.bytes).
 */
UInt8   McoProbeData(const UInt8 *bytes, UInt16 n, McoInfo *info, McoWork *work) VM_SECT6;
UInt8   McoDecodeData(const UInt8 *bytes, UInt16 n, McoInfo *info, UInt16 *pixels,
                      UInt16 *tmp, UInt16 max, McoWork *work) VM_SECT6;

/* Base91 (as MCOimg uses it) into out: the byte count, or 0 with *ok false. */
UInt16  McoBase91(const Char *s, UInt16 n, UInt8 *out, UInt16 max, Boolean *ok) VM_SECT6;

/* The profile's own white and black (references), as upstream picks them. */
UInt16  McoWhite(UInt8 profile) VM_SECT6;
UInt16  McoBlack(UInt8 profile) VM_SECT6;

/* The Palm grey (0 white .. 15 black) of a colour reference in a profile. */
UInt8   McoGrey(UInt8 profile, UInt16 ref) VM_SECT6;

/*
 * A picture sent as channel data (type 0x0120): senderNameLen (LEB128),
 * senderName (UTF-8), then 0x13 (v3) or 0x14 (v4) and the body. Writes it as
 * the text a text-fallback picture arrives as, "Name: im3:<Base91>", so the
 * rest of the app treats both alike. Returns its length, or 0 if it isn't an
 * MCOimg picture or doesn't fit in max.
 */
#define MCO_DATA_TEXT   240           /* enough for any channel datagram (163 bytes) */
UInt16  McoTextFromData(const UInt8 *data, UInt16 len, Char *out, UInt16 max) VM_SECT6;

/*
 * The other way: a v4 (version 4) or v3 (3) body in the channel-data
 * envelope, sent under name (UTF-8, nameLen bytes). Returns its length, or
 * 0 if it doesn't fit max. For v3 the body starts after its 0x13.
 */
UInt16  McoDataFromBody(const Char *name, UInt16 nameLen, UInt8 version, const UInt8 *body, UInt16 len,
                        UInt8 *out, UInt16 max) VM_SECT6;

/* basE91 of len bytes (len > 0) into out: the character count, or 0 if it doesn't fit max. */
UInt16  McoBase91Encode(const UInt8 *data, UInt16 len, Char *out, UInt16 max) VM_SECT6;

#endif
