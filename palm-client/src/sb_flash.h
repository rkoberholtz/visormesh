/*
 * SB-LoRa rev 2's NOR flash on csSlot0 (S29AL008J, or the S29AL016J that fits
 * the same pads), for the module self-test: its IDs, and whether every data
 * and address line reaches it.
 *
 * SbFlashTest writes to one 64 KB sector, and only if that holds nothing:
 * blank, or what an earlier test left. It leaves it blank. The sector is
 * SB_FLASH_SPARE, half-way up, or if there's a module image SB_FLASH_LAST,
 * which no image reaches. If the sector holds something anyway the test
 * refuses rather than erase it.
 *
 * Addresses are bytes from csSlot0; the chip is 16 bits wide, so its address
 * pin An is the slot's A(n+1). Plain C: tests/test_sbflash.c supplies the bus
 * and the clock.
 */
#ifndef VM_SB_FLASH_H
#define VM_SB_FLASH_H

#include "sections.h"
#include "sb_uart.h"   /* the bus macros */

#define SB_FLASH_MFR      0x0001   /* AMD, Spansion, Infineon */
#define SB_FLASH_AL008    0x22DA   /* S29AL008J, top boot: 1 MB */
#define SB_FLASH_AL016    0x22C4   /* S29AL016J, top boot: 2 MB */

/*
 * A whole 64 KB sector on both chips. Of the lines that choose a sector only
 * A19 is high here, so a short between any two of them (a 0 winning) shows.
 */
#define SB_FLASH_SPARE    0x80000UL
/*
 * The last whole sector on the 1 MB chip. A17-A19 are all high here, so a
 * short between two of those goes unnoticed; but then the image wouldn't have
 * read back right when it was written.
 */
#define SB_FLASH_LAST     0xE0000UL
#define SB_FLASH_SECTOR   0x10000UL

/* SbFlashTest results */
#define SB_FLASH_OK       0
#define SB_FLASH_USED     1   /* the spare sector holds something: nothing was written */
#define SB_FLASH_DATA     2   /* bad: the data lines that read wrong, bit n = Dn */
#define SB_FLASH_ADDR     3   /* bad: the address lines, bit n = the slot's An */
#define SB_FLASH_PROGRAM  4   /* a word didn't program */
#define SB_FLASH_ERASE    5   /* the sector didn't erase, so it isn't blank now */
#define SB_FLASH_WINDOW   6   /* the chip select is too small to reach the sector */

/* Reads the manufacturer and device IDs. Returns whether it's one of the two chips above. */
Boolean SbFlashId(UInt32 cs0, UInt16 id[2]) VM_SECT5;

/*
 * Tests the lines. Only call it once SbFlashId has returned true, with the
 * IDs it gave. Takes about a second, 20 s if the chip stops answering. Of
 * two lines shorted together it may name only one, and a short between two of
 * A16-A18 or A20 in which a 1 wins goes unnoticed.
 */
UInt8   SbFlashTest(UInt32 cs0, UInt32 csSize, const UInt16 id[2], UInt32 *bad) VM_SECT5;

/*
 * For the module updater (module/rom_write.c). word: from csSlot0, in 16-bit
 * words; sector: a word in the 64 KB sector to erase. False: the chip didn't
 * finish, and is back to reading. Neither checks what was written.
 */
Boolean SbFlashProgram(UInt32 cs0, UInt32 word, UInt16 val) VM_SECT5;
Boolean SbFlashErase(UInt32 cs0, UInt32 sector) VM_SECT5;

#ifndef __palmos__
UInt32 SimTicks(void);         /* supplied by the test: 100 a second */
#endif

#endif
