/*
 * Writes the module image (tools/make_rom.py) to the SB-LoRa flash.
 *
 * What it guarantees: until the whole image is in and has read back right,
 * the flash holds no card signature, so the Visor treats the module as
 * unprogrammed instead of mounting half an image. It cancels the old
 * signature before erasing anything and writes the new one last. Stopped at
 * any point (power, the module pulled), it can be run again.
 *
 * Plain C: tests/test_romwrite.c supplies the bus, the clock and the image.
 */
#ifndef VM_ROM_WRITE_H
#define VM_ROM_WRITE_H

#include "../src/sb_flash.h"

#define ROM_CHUNK     0x8000UL   /* bytes in each piece of the image but the last (make_rom.py) */
#define ROM_MAX_SIZE  SB_FLASH_LAST   /* make_rom.py's MAX_SIZE */

/* RomWrite results */
#define ROM_OK        0
#define ROM_BAD_IMAGE 1   /* nothing was changed */
#define ROM_LOCKED    2   /* the chip ignored the first write: nothing was changed */
#define ROM_ERASE     3   /* from here on the module is left unprogrammed */
#define ROM_PROGRAM   4
#define ROM_VERIFY    5

/* Whether a header the Visor would mount is there, and its version. */
Boolean RomPresent(UInt32 cs0, UInt16 *version);

/*
 * Only once SbFlashId has returned true. size: the image's, in bytes. On an
 * error *at is the address, in bytes from csSlot0.
 */
UInt8 RomWrite(UInt32 cs0, UInt32 size, UInt32 *at);

/* Supplied by the caller. One piece is locked at a time. */
const UInt8 *RomLock(UInt16 piece);
void RomUnlock(UInt16 piece);
void RomProgress(UInt16 percent);

#endif
