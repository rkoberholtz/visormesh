#include "sb_flash.h"
#ifdef __palmos__
#include <PalmOS.h>
#define SB_TICKS() TimGetTicks()
#else
#define SB_TICKS() SimTicks()
#endif

/* In the fifth code segment: see sections.h for the rules. */
static UInt16 Get(UInt32 cs0, UInt32 word) VM_SECT5;
static void Put(UInt32 cs0, UInt32 word, UInt16 val) VM_SECT5;
static void Command(UInt32 cs0, UInt16 cmd) VM_SECT5;
static Boolean Wait(UInt32 cs0, UInt32 word, UInt32 ticks) VM_SECT5;
static Boolean ImageThere(UInt32 cs0) VM_SECT5;
static Boolean Erase(UInt32 cs0, UInt32 base) VM_SECT5;
static UInt8 SpareState(UInt32 cs0, UInt32 base, UInt16 seen, UInt32 *bad) VM_SECT5;
static UInt8 DataLines(UInt32 cs0, UInt32 base, UInt32 *bad) VM_SECT5;
static UInt8 AddrLines(UInt32 cs0, UInt32 base, UInt16 upper, UInt32 *bad) VM_SECT5;

#define CMD_RESET    0xF0
#define CMD_ID       0x90
#define CMD_PROGRAM  0xA0
#define CMD_ERASE    0x80
#define CMD_SECTOR   0x30

#define DQ6          0x40
#define PROGRAM_WAIT 3       /* ticks; the most a word takes is 256 us */
#define ERASE_WAIT   1000    /* half a second is typical, 8 s the most */

#define WORDS        (SB_FLASH_SECTOR >> 1)
#define SECTOR_BITS  15      /* address lines inside the sector; the ones above choose it */
#define COMPARE      32      /* words that tell the tested sector from any other */

static UInt16 Get(UInt32 cs0, UInt32 word)
{
	return SB_BUS_READ(cs0 + (word << 1));
}

static void Put(UInt32 cs0, UInt32 word, UInt16 val)
{
	SB_BUS_WRITE(cs0 + (word << 1), val);
}

static void Command(UInt32 cs0, UInt16 cmd)
{
	Put(cs0, 0x555, 0xAA);
	Put(cs0, 0x2AA, 0x55);
	Put(cs0, 0x555, cmd);
}

/*
 * DQ6 changes on every read until the chip has finished. Unlike DQ7 polling
 * this needs no expected value, so a bad data line can't stall it; DQ6 itself
 * was seen both ways in the IDs. On a timeout the chip is put back to reading.
 */
static Boolean Wait(UInt32 cs0, UInt32 word, UInt32 ticks)
{
	UInt32 start = SB_TICKS();
	UInt16 a, b;

	for (;;) {
		a = Get(cs0, word);
		b = Get(cs0, word);
		if (!((a ^ b) & DQ6))
			return true;
		if (SB_TICKS() - start > ticks) {
			Put(cs0, 0, CMD_RESET);
			return false;
		}
	}
}

Boolean SbFlashProgram(UInt32 cs0, UInt32 word, UInt16 val)
{
	Command(cs0, CMD_PROGRAM);
	Put(cs0, word, val);
	return Wait(cs0, word, PROGRAM_WAIT);
}

Boolean SbFlashErase(UInt32 cs0, UInt32 sector)
{
	Command(cs0, CMD_ERASE);
	Put(cs0, 0x555, 0xAA);
	Put(cs0, 0x2AA, 0x55);
	Put(cs0, sector, CMD_SECTOR);
	return Wait(cs0, sector, ERASE_WAIT);
}

/* A module image starts with a card header: its signature (module/rom_write.c). */
static Boolean ImageThere(UInt32 cs0)
{
	return Get(cs0, 4) == 0xFEED && Get(cs0, 5) == 0xBEEF;
}

static Boolean Erase(UInt32 cs0, UInt32 base)
{
	return SbFlashErase(cs0, base) && Get(cs0, base) == 0xFFFF;
}

Boolean SbFlashId(UInt32 cs0, UInt16 id[2])
{
	Put(cs0, 0, CMD_RESET);
	Command(cs0, CMD_ID);
	id[0] = Get(cs0, 0);
	id[1] = Get(cs0, 1);
	Put(cs0, 0, CMD_RESET);
	return id[0] == SB_FLASH_MFR && (id[1] == SB_FLASH_AL008 || id[1] == SB_FLASH_AL016);
}

/*
 * OK: safe to write, and blank. PROGRAM: safe, but an earlier test was cut
 * short, so erase it first. That test only ever writes the sector's first
 * word and the words one address line away from it.
 *
 * A data line stuck low makes a blank sector read the same wrong value
 * everywhere: that's DATA, unless the IDs (seen) had a 1 on that line, which
 * means the sector really holds it.
 */
static UInt8 SpareState(UInt32 cs0, UInt32 base, UInt16 seen, UInt32 *bad)
{
	UInt16 first = Get(cs0, base), v;
	UInt32 i;
	Boolean same = true, ours = true, blank = true;

	for (i = 0; i < WORDS && (same || ours); i++) {
		v = Get(cs0, base + i);
		if (v != first)
			same = false;
		if (v != 0xFFFF) {
			blank = false;
			if (i & (i - 1))
				ours = false;
		}
	}
	if (ours)
		return blank ? SB_FLASH_OK : SB_FLASH_PROGRAM;
	first = (UInt16)~first;
	if (same && !(first & seen)) {
		*bad = first;
		return SB_FLASH_DATA;
	}
	return SB_FLASH_USED;
}

/*
 * Clears one word a bit at a time, D0 first. A program can only turn 1s into
 * 0s, so this needs no erase in between, and one address is enough: a fault
 * on an address line can't look like one here. It ends at 0, which AddrLines
 * relies on.
 */
static UInt8 DataLines(UInt32 cs0, UInt32 base, UInt32 *bad)
{
	UInt16 want = 0xFFFF, got, i;
	Boolean done;

	for (i = 0; i < 16; i++) {
		want <<= 1;
		done = SbFlashProgram(cs0, base, want);
		got = Get(cs0, base);
		if (got != want) {
			*bad = (UInt16)(got ^ want);
			return SB_FLASH_DATA;
		}
		if (!done)
			return SB_FLASH_PROGRAM;
	}
	return SB_FLASH_OK;
}

/*
 * The sector's first word is 0 and the rest is blank. A word one line away
 * must still be blank: if not, that line doesn't reach the chip, or is
 * shorted to one tried before it. Lines above the sector are only read: if
 * changing one gives the same words back, it makes no difference to the chip.
 */
static UInt8 AddrLines(UInt32 cs0, UInt32 base, UInt16 upper, UInt32 *bad)
{
	UInt32 word;
	UInt16 line, i;

	for (line = 0; line < SECTOR_BITS; line++) {
		word = base + (1UL << line);
		if (Get(cs0, word) != 0xFFFF) {
			*bad |= 2UL << line;
			continue;
		}
		if (!SbFlashProgram(cs0, word, 0) || Get(cs0, word) != 0)
			return SB_FLASH_PROGRAM;
	}
	for (line = SECTOR_BITS; line < upper; line++) {
		word = base ^ (1UL << line);
		for (i = 0; i < COMPARE; i++)
			if (Get(cs0, word + i) != Get(cs0, base + i))
				break;
		if (i == COMPARE)
			*bad |= 2UL << line;
	}
	return *bad ? SB_FLASH_ADDR : SB_FLASH_OK;
}

UInt8 SbFlashTest(UInt32 cs0, UInt32 csSize, const UInt16 id[2], UInt32 *bad)
{
	UInt16 upper = id[1] == SB_FLASH_AL016 ? 20 : 19;
	UInt32 base = (ImageThere(cs0) ? SB_FLASH_LAST : SB_FLASH_SPARE) >> 1;   /* in words */
	UInt8 result;

	*bad = 0;
	if (csSize < (2UL << upper))
		return SB_FLASH_WINDOW;
	result = SpareState(cs0, base, id[0] | id[1], bad);
	if (result == SB_FLASH_PROGRAM)
		result = Erase(cs0, base) ? SB_FLASH_OK : SB_FLASH_ERASE;
	if (result != SB_FLASH_OK)
		return result;
	result = DataLines(cs0, base, bad);
	if (result == SB_FLASH_OK)
		result = AddrLines(cs0, base, upper, bad);
	if (!Erase(cs0, base) && result == SB_FLASH_OK)
		result = SB_FLASH_ERASE;
	return result;
}
