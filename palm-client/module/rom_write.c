#include "rom_write.h"

#define SIG_WORD   4             /* the header's signature: words 4 and 5 */
#define SIG_HIGH   0xFEED
#define SIG_LOW    0xBEEF
#define VER_WORD   40
#define SECTOR     (SB_FLASH_SECTOR >> 1)
#define PIECE      (ROM_CHUNK >> 1)

/* of the progress bar */
#define ERASED     20
#define WRITTEN    90

static UInt16 Get(UInt32 cs0, UInt32 word)
{
	return SB_BUS_READ(cs0 + (word << 1));
}

static UInt16 ImageWord(const UInt8 *p, UInt32 i)
{
	return (UInt16)((p[2 * i] << 8) | p[2 * i + 1]);
}

Boolean RomPresent(UInt32 cs0, UInt16 *version)
{
	*version = Get(cs0, VER_WORD);
	return Get(cs0, SIG_WORD) == SIG_HIGH && Get(cs0, SIG_WORD + 1) == SIG_LOW;
}

/* Zeros need no erase, so this works whatever is there. */
static UInt8 Cancel(UInt32 cs0)
{
	UInt16 version;
	Boolean done;

	if (!RomPresent(cs0, &version))
		return ROM_OK;
	done = SbFlashProgram(cs0, SIG_WORD, 0);
	if (Get(cs0, SIG_WORD) == SIG_HIGH)
		return ROM_LOCKED;
	return done ? ROM_OK : ROM_PROGRAM;
}

/* Writes the image, or with write false compares it, all but the signature. */
static UInt8 Pass(UInt32 cs0, UInt32 words, Boolean write, UInt32 *at)
{
	const UInt8 *p;
	UInt32 base, word, i, n;
	UInt16 piece = 0, val;
	UInt8 result = ROM_OK;

	for (base = 0; base < words && result == ROM_OK; base += PIECE, piece++) {
		n = words - base < PIECE ? words - base : PIECE;
		p = RomLock(piece);
		if (!p) {
			*at = base << 1;
			return write ? ROM_PROGRAM : ROM_VERIFY;   /* not BAD_IMAGE: the flash is erased */
		}
		for (i = 0; i < n; i++) {
			word = base + i;
			val = ImageWord(p, i);
			if (word == SIG_WORD || word == SIG_WORD + 1)
				val = 0xFFFF;
			if (write) {
				if (val == 0xFFFF || SbFlashProgram(cs0, word, val))
					continue;
				result = ROM_PROGRAM;
			} else {
				if (Get(cs0, word) == val)
					continue;
				result = ROM_VERIFY;
			}
			*at = word << 1;
			break;
		}
		RomUnlock(piece);
		RomProgress((UInt16)(write ? ERASED + (WRITTEN - ERASED) * (base + n) / words
		                           : WRITTEN + (100 - WRITTEN) * (base + n) / words));
	}
	return result;
}

/* Every piece is there and the first one starts with a card header. */
static Boolean ImageGood(UInt32 words)
{
	const UInt8 *p;
	UInt16 piece, count = (UInt16)((words + PIECE - 1) / PIECE);
	Boolean good;

	for (piece = 0; piece < count; piece++) {
		p = RomLock(piece);
		if (!p)
			return false;
		good = piece > 0 || (ImageWord(p, SIG_WORD) == SIG_HIGH && ImageWord(p, SIG_WORD + 1) == SIG_LOW);
		RomUnlock(piece);
		if (!good)
			return false;
	}
	return true;
}

UInt8 RomWrite(UInt32 cs0, UInt32 size, UInt32 *at)
{
	UInt32 words = size >> 1, sector;
	UInt16 version;
	UInt8 result;

	*at = 0;
	if ((size & 1) || size < 512 || size > ROM_MAX_SIZE || !ImageGood(words))
		return ROM_BAD_IMAGE;
	RomProgress(0);
	*at = SIG_WORD << 1;
	result = Cancel(cs0);
	if (result != ROM_OK)
		return result;
	for (sector = 0; sector < words; sector += SECTOR) {
		*at = sector << 1;
		if (!SbFlashErase(cs0, sector))
			return ROM_ERASE;
		RomProgress((UInt16)(ERASED * (sector + SECTOR) / (words + SECTOR)));
	}
	result = Pass(cs0, words, true, at);
	if (result == ROM_OK)
		result = Pass(cs0, words, false, at);
	if (result != ROM_OK)
		return result;
	*at = SIG_WORD << 1;
	if (!SbFlashProgram(cs0, SIG_WORD, SIG_HIGH) || !SbFlashProgram(cs0, SIG_WORD + 1, SIG_LOW))
		return ROM_PROGRAM;
	return RomPresent(cs0, &version) ? ROM_OK : ROM_VERIFY;
}
