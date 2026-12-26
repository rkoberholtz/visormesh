/*
 * Host-side tests for the module updater's write (module/rom_write.c). Run
 * with `make test`. The bus is an S29AL008J that can lose power at any bus
 * write, including half-way through an erase.
 */
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../module/rom_write.h"

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } \
} while (0)

#define CS0   0x28000000UL
#define WORDS 0x80000UL
#define SECT  (SB_FLASH_SECTOR >> 1)

static UInt16 mem[WORDS];
static UInt32 clock10us;
static int step, busy, toggle, stuck;
static UInt16 cmd;

/* faults */
static int locked;                 /* WE# doesn't reach the chip */
static long cutAt;                 /* power goes at this bus write; 0: never */
static UInt32 badProgram, badErase;/* this word or sector never finishes; ~0: none */
static UInt32 flipWord;            /* reads back wrong once written; ~0: none */
static long writes;
static UInt32 highest;             /* the last word erased or programmed */
static jmp_buf power;

static UInt8 image[ROM_MAX_SIZE];
static UInt32 imageSize;
static int locks, missing, missingAfter;   /* missing: that piece can't be locked, after so many locks */
static UInt16 lastPercent;

UInt32 SimTicks(void) { return clock10us / 1000; }

UInt16 SimBusRead(UInt32 addr)
{
	UInt32 a = (addr - CS0) >> 1;

	clock10us++;
	if (addr < CS0 || a >= WORDS || (addr & 1)) {
		printf("FAIL: read at 0x%08lx\n", (unsigned long)addr);
		exit(1);
	}
	if (stuck || busy > 0) {
		if (!stuck)
			busy--;
		toggle ^= 0x40;
		return (UInt16)toggle;
	}
	return a == flipWord ? mem[a] & 0xFFFE : mem[a];
}

void SimBusWrite(UInt32 addr, UInt16 val)
{
	UInt32 a = (addr - CS0) >> 1, c = a & 0x7FF, i;
	UInt8 b = (UInt8)val;
	int cut = ++writes == cutAt;

	if (locked)
		return;
	if (busy > 0) {
		printf("FAIL: a write while the chip was busy\n");
		failures++;
	}
	if (cmd == 0xA0) {
		if (a > highest)
			highest = a;
		stuck = a == badProgram || (val & ~mem[a]);
		mem[a] &= cut ? (UInt16)(val | 0x0F0F) : val;   /* cut short: some bits */
		busy = stuck ? 0 : 3;
		step = cmd = 0;
	} else if (b == 0xF0) {
		step = cmd = stuck = 0;
	} else if (stuck) {
		;
	} else if (step == 0 && c == 0x555 && b == 0xAA) {
		step = 1;
	} else if (step == 1 && c == 0x2AA && b == 0x55) {
		step = 2;
	} else if (step == 2 && cmd == 0x80 && b == 0x30) {
		a &= ~(SECT - 1);
		if (a + SECT - 1 > highest)
			highest = a + SECT - 1;
		stuck = a == badErase;
		for (i = 0; !stuck && i < SECT; i++)
			mem[a + i] = cut && (i & 1) ? mem[a + i] : 0xFFFF;   /* cut short: half the words, old ones intact */
		busy = stuck ? 0 : 3;
		step = cmd = 0;
	} else if (step == 2 && c == 0x555) {
		cmd = b;
		step = 0;
	} else {
		step = cmd = 0;
	}
	if (cut)
		longjmp(power, 1);
}

const UInt8 *RomLock(UInt16 piece)
{
	if (locks != 0) {
		printf("FAIL: two pieces locked\n");
		failures++;
	}
	if (missing == piece && missingAfter-- <= 0)
		return NULL;
	locks++;
	return image + piece * ROM_CHUNK;
}

void RomUnlock(UInt16 piece) { (void)piece; locks--; }

void RomProgress(UInt16 percent)
{
	CHECK(percent >= lastPercent && percent <= 100);
	lastPercent = percent;
}

static void Restart(void)      /* the chip after power comes back */
{
	step = cmd = stuck = busy = locks = 0;
	lastPercent = 0;
}

static void Setup(UInt32 size)
{
	UInt32 i;

	Restart();
	locked = 0;
	cutAt = writes = 0;
	badProgram = badErase = flipWord = (UInt32)~0UL;
	missing = -1;
	missingAfter = 0;
	highest = 0;
	srand(1);
	imageSize = size;
	for (i = 0; i < size; i++)
		image[i] = i % 1000 < 100 ? 0xFF : (UInt8)rand();
	memcpy(image + 8, "\xFE\xED\xBE\xEF", 4);
	memcpy(image + 80, "\x00\xC8", 2);
}

static void Old(void)          /* another image already in the flash */
{
	UInt32 i;

	for (i = 0; i < WORDS; i++)
		mem[i] = (UInt16)(i * 7 + 1);
	mem[4] = 0xFEED;
	mem[5] = 0xBEEF;
	mem[40] = 100;
}

static int Written(void)
{
	UInt32 i;

	for (i = 0; i < imageSize / 2; i++)
		if (mem[i] != ((image[2 * i] << 8) | image[2 * i + 1]))
			return 0;
	return 1;
}

static int Mountable(void)
{
	return mem[4] == 0xFEED && mem[5] == 0xBEEF;
}

static UInt8 Write(void)
{
	UInt32 at;

	return RomWrite(CS0, imageSize, &at);
}

#define SIZE 0x1A002UL         /* two sectors, four pieces, the last short */

static void test_good(void)
{
	static const UInt32 sizes[] = { 512, ROM_CHUNK, SB_FLASH_SECTOR, SB_FLASH_SECTOR + 2, SIZE, ROM_MAX_SIZE };
	unsigned k;
	UInt16 version;

	for (k = 0; k < sizeof(sizes) / sizeof(sizes[0]); k++) {
		Setup(sizes[k]);
		memset(mem, 0xFF, sizeof(mem));
		CHECK(!RomPresent(CS0, &version));
		CHECK(Write() == ROM_OK && Written() && lastPercent == 100);
		CHECK(RomPresent(CS0, &version) && version == 200);
		CHECK(highest < SB_FLASH_SPARE >> 1);   /* the SB-LoRa Test's sector and above */
		CHECK(highest - (sizes[k] / 2 - 1) < SECT);
		Old();
		Restart();
		CHECK(Write() == ROM_OK && Written());
		Restart();
		CHECK(Write() == ROM_OK && Written());   /* over itself */
	}
}

/* Refused before the flash is touched. */
static void test_refused(void)
{
	static const UInt32 sizes[] = { 0, 2, 510, SIZE + 1, ROM_MAX_SIZE + 2, 0xFFFFFFFEUL };
	unsigned k;

	Old();
	for (k = 0; k < sizeof(sizes) / sizeof(sizes[0]); k++) {
		Setup(SIZE);
		imageSize = sizes[k];
		CHECK(Write() == ROM_BAD_IMAGE && writes == 0 && Mountable());
	}
	Setup(SIZE);
	image[9] = 0;
	CHECK(Write() == ROM_BAD_IMAGE && writes == 0);
	for (k = 0; k < 4; k++) {
		Setup(SIZE);
		missing = (int)k;
		CHECK(Write() == ROM_BAD_IMAGE && writes == 0 && locks == 0);
	}
	Setup(SIZE);
	locked = 1;
	CHECK(Write() == ROM_LOCKED && Mountable());
}

/* After any failure the module must not be mountable, and a second try must work. */
static void Failed(UInt8 want)
{
	UInt8 got = Write();

	if (got != want)
		printf("  got %d, want %d\n", got, want);
	CHECK(got == want && !Mountable() && locks == 0);
	badProgram = badErase = flipWord = (UInt32)~0UL;
	missing = -1;
	Restart();
	CHECK(Write() == ROM_OK && Written());
}

static void test_failures(void)
{
	static const UInt32 words[] = { 0, 60, SECT + 700, SIZE / 2 - 1 };
	unsigned k;

	for (k = 0; k < sizeof(words) / sizeof(words[0]); k++) {
		Setup(SIZE);
		image[2 * words[k]] = image[2 * words[k] + 1] = 0x11;
		Old();
		badProgram = words[k];
		Failed(ROM_PROGRAM);
		Setup(SIZE);
		image[2 * words[k]] = image[2 * words[k] + 1] = 0x11;
		Old();
		flipWord = words[k];
		Failed(ROM_VERIFY);
	}
	for (k = 0; k < 2; k++) {
		Setup(SIZE);
		Old();
		badErase = k * SECT;
		Failed(ROM_ERASE);
	}
	for (k = 4; k < 6; k++) {      /* the signature itself; blank, so not the cancelling */
		Setup(SIZE);
		memset(mem, 0xFF, sizeof(mem));
		badProgram = k;
		CHECK(Write() == ROM_PROGRAM);
	}
	for (k = 0; k < 4; k++) {      /* a piece goes missing after the erase: it must not say nothing changed */
		Setup(SIZE);
		Old();
		missing = (int)k;
		missingAfter = 1;
		Failed(ROM_PROGRAM);
		Setup(SIZE);
		Old();
		missing = (int)k;
		missingAfter = 2;
		Failed(ROM_VERIFY);
	}
}

static void CutHere(long at)
{
	Setup(SIZE);
	Old();
	cutAt = at;
	if (setjmp(power) == 0)
		Write();
	/* either still the old image, untouched, or not mountable, or all there */
	if (Mountable() && !Written()) {
		UInt32 i, changed = 0;

		for (i = 6; i < WORDS; i++)
			if (i != 40 && mem[i] != (UInt16)(i * 7 + 1))
				changed++;
		if (changed)
			printf("  cut at write %ld\n", at);
		CHECK(changed == 0);
	}
	cutAt = 0;
	Restart();
	CHECK(Write() == ROM_OK && Written());
}

static void test_power(void)
{
	long total, at;

	Setup(SIZE);
	Old();
	CHECK(Write() == ROM_OK);
	total = writes;
	for (at = 1; at <= 40; at++)
		CutHere(at);
	for (at = total - 40; at <= total; at++)
		CutHere(at);
	for (at = 41; at < total - 40; at += total / 97)
		CutHere(at);
}

int main(void)
{
	test_good();
	test_refused();
	test_failures();
	test_power();
	if (failures) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	printf("rom write: all tests passed\n");
	return 0;
}
