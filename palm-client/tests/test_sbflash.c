/*
 * Host-side tests for the SB-LoRa flash test (src/sb_flash.c). Run with
 * `make test`. The bus here is an S29AL008J or S29AL016J (AMD command set),
 * with faults put on its data and address lines.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/sb_flash.h"
#include "../src/sb_pins.h"

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } \
} while (0)

#define CS0   0x28000000UL
static UInt32 SPARE = SB_FLASH_SPARE >> 1;     /* the sector the test should use */
#define SECT  (SB_FLASH_SECTOR >> 1)

static UInt16 mem[0x100000];   /* words */
static UInt32 words;
static UInt16 device;

/* faults, on the lines between the slot and the chip */
static UInt32 addrLow, addrHigh;      /* stuck address lines (chip pins) */
static UInt32 addrShort;              /* two shorted: both low if either is */
static UInt16 dataLow, dataHigh, dataShort;
static int noWrite;                   /* JP2 cut */
static int noChip;
static int badErase, badProgram;      /* the operation never finishes */
static int cutErase;                  /* erase does nothing but says it's done */

/* the chip */
static int step, idMode, busyReads, stuck, toggle;
static UInt16 cmd;
static UInt32 clock10us;
static int programs, erases, lowest;  /* lowest: a write outside the spare sector */

UInt32 SimTicks(void) { return clock10us / 1000; }

static UInt32 Addr(UInt32 a)
{
	if (a < CS0 || a >= CS0 + 0x01000000UL || (a & 1)) {
		printf("FAIL: bus access at 0x%08lx\n", (unsigned long)a);
		exit(1);
	}
	a = ((a - CS0) >> 1) & (words - 1);
	a = (a & ~addrLow) | (addrHigh & (words - 1));
	if (addrShort && (a & addrShort) != addrShort)
		a &= ~addrShort;
	return a;
}

static UInt16 Data(UInt16 d)
{
	d = (UInt16)((d & ~dataLow) | dataHigh);
	if (dataShort && (d & dataShort) != dataShort)
		d &= (UInt16)~dataShort;
	return d;
}

UInt16 SimBusRead(UInt32 addr)
{
	UInt32 a = Addr(addr);

	clock10us++;
	if (noChip)
		return 0xFFFF;
	if (stuck || busyReads > 0) {
		if (!stuck)
			busyReads--;
		toggle ^= 0x40;
		return Data((UInt16)toggle);
	}
	if (idMode)
		return Data((a & 0xFF) == 0 ? 0x0001 : (a & 0xFF) == 1 ? device : 0);
	return Data(mem[a]);
}

static void Reset(void)
{
	step = idMode = stuck = 0;
	cmd = 0;
}

void SimBusWrite(UInt32 addr, UInt16 val)
{
	UInt32 a = Addr(addr), c = a & 0x7FF, i;
	UInt8 b;

	if (noWrite || noChip)
		return;
	val = Data(val);
	b = (UInt8)val;
	if (busyReads > 0) {
		printf("FAIL: a write while the chip was busy\n");
		failures++;
		return;
	}
	if (cmd == 0xA0) {                       /* program: the data */
		if (a < SPARE || a >= SPARE + SECT)
			lowest++;
		programs++;
		stuck = badProgram || (val & ~mem[a]);   /* 0 to 1 needs an erase */
		mem[a] &= val;
		busyReads = stuck ? 0 : 5;
		step = 0;
		cmd = 0;
		return;
	}
	if (b == 0xF0) { Reset(); return; }
	if (stuck)
		return;
	if (step == 0 && c == 0x555 && b == 0xAA) { step = 1; return; }
	if (step == 1 && c == 0x2AA && b == 0x55) { step = 2; return; }
	if (step == 2 && cmd == 0x80 && b == 0x30) {
		a &= ~(SECT - 1);
		if (a != SPARE)
			lowest++;
		erases++;
		stuck = badErase;
		for (i = 0; !cutErase && !badErase && i < SECT; i++)
			mem[a + i] = 0xFFFF;
		busyReads = stuck ? 0 : 5;
		step = 0;
		cmd = 0;
		return;
	}
	if (step == 2 && c == 0x555) {
		cmd = b;
		idMode = b == 0x90;
		step = 0;
		return;
	}
	Reset();
}

static void Chip(UInt16 dev)
{
	device = dev;
	words = dev == SB_FLASH_AL016 ? 0x100000 : 0x80000;
	memset(mem, 0xFF, sizeof(mem));
	addrLow = addrHigh = addrShort = 0;
	dataLow = dataHigh = dataShort = 0;
	noWrite = noChip = badErase = badProgram = cutErase = 0;
	Reset();
	busyReads = programs = erases = lowest = 0;
}

static int Blank(void)
{
	UInt32 i;

	for (i = 0; i < SECT; i++)
		if (mem[SPARE + i] != 0xFFFF)
			return 0;
	return 1;
}

static UInt8 Test(UInt32 *bad)
{
	UInt16 id[2];

	if (!SbFlashId(CS0, id))
		return 0xFF;
	return SbFlashTest(CS0, SB_CS_SIZE, id, bad);
}

/* An app image from the bottom up, as the module will have. */
static void Image(void)
{
	UInt32 i;

	srand(1);
	for (i = 0; i < 0x20000; i++)
		mem[i] = (UInt16)rand();
}

/* As VM Updater writes it: a card header at the start, the world map past the middle of the chip. */
static void Programmed(void)
{
	UInt32 i;

	srand(3);
	for (i = 0; i < (SB_FLASH_LAST >> 1); i++)
		mem[i] = (UInt16)rand();
	mem[4] = 0xFEED;
	mem[5] = 0xBEEF;
}

static void test_id(void)
{
	UInt16 id[2];

	Chip(SB_FLASH_AL008);
	Image();
	CHECK(SbFlashId(CS0, id) && id[0] == 0x0001 && id[1] == 0x22DA);
	CHECK(!idMode && programs == 0 && erases == 0);
	Chip(SB_FLASH_AL016);
	CHECK(SbFlashId(CS0, id) && id[1] == 0x22C4);
	Chip(0x225B);     /* the bottom-boot part */
	CHECK(!SbFlashId(CS0, id));
	Chip(SB_FLASH_AL008);
	noWrite = 1;
	CHECK(!SbFlashId(CS0, id) && id[0] == 0xFFFF);
	Chip(SB_FLASH_AL008);
	noChip = 1;
	CHECK(!SbFlashId(CS0, id));
}

static void test_good(void)
{
	static UInt16 before[0x20000];
	UInt32 bad;
	int i;

	for (i = 0; i < 2; i++) {
		Chip(i ? SB_FLASH_AL016 : SB_FLASH_AL008);
		Image();
		memcpy(before, mem, sizeof(before));
		CHECK(Test(&bad) == SB_FLASH_OK && bad == 0);
		CHECK(Blank() && lowest == 0 && programs == 31 && erases == 1);
		CHECK(memcmp(before, mem, sizeof(before)) == 0);
		CHECK(!idMode && !stuck);
		CHECK(Test(&bad) == SB_FLASH_OK);     /* Run Again */
	}
}

/* With an image there the test moves to the top sector, and still finds a bad line. */
static void test_programmed(void)
{
	static UInt16 before[0x100000];
	UInt32 bad;
	UInt8 r;
	int d, line;

	SPARE = SB_FLASH_LAST >> 1;
	for (d = 0; d < 2; d++) {
		UInt16 dev = d ? SB_FLASH_AL016 : SB_FLASH_AL008;

		Chip(dev);
		Programmed();
		memcpy(before, mem, sizeof(before));
		CHECK(Test(&bad) == SB_FLASH_OK && bad == 0 && lowest == 0 && programs == 31);
		CHECK(memcmp(before, mem, sizeof(before)) == 0);
		for (line = 11; line < (d ? 20 : 19); line++) {
			Chip(dev);
			Programmed();
			memcpy(before, mem, sizeof(before));
			addrLow = 1UL << line;
			r = Test(&bad);
			CHECK(r != SB_FLASH_OK);
			CHECK(memcmp(before, mem, sizeof(before)) == 0);      /* never at the image's cost */
			Chip(dev);
			Programmed();
			memcpy(before, mem, sizeof(before));
			addrHigh = 1UL << line;
			CHECK(Test(&bad) != SB_FLASH_OK);
			CHECK(memcmp(before, mem, sizeof(before)) == 0);
		}
	}
	Chip(SB_FLASH_AL008);
	Programmed();
	mem[SPARE + 100] = 0x1234;
	CHECK(Test(&bad) == SB_FLASH_USED && programs == 0 && erases == 0);
	SPARE = SB_FLASH_SPARE >> 1;
}

/* Whatever is in the sector stays, unless it's what this test writes. */
static void test_used(void)
{
	static const UInt16 fills[] = { 0x0000, 0xFF00, 0xFFFE, 0x4E75 };
	UInt32 bad, i;
	unsigned k;

	Chip(SB_FLASH_AL008);
	mem[SPARE + 3] = 0x1234;
	CHECK(Test(&bad) == SB_FLASH_USED && mem[SPARE + 3] == 0x1234);
	CHECK(programs == 0 && erases == 0);
	Chip(SB_FLASH_AL008);
	mem[SPARE + SECT - 1] = 0;
	CHECK(Test(&bad) == SB_FLASH_USED && programs == 0 && erases == 0);

	for (k = 0; k < sizeof(fills) / sizeof(fills[0]); k++) {   /* padding */
		Chip(SB_FLASH_AL008);
		for (i = 0; i < SECT; i++)
			mem[SPARE + i] = fills[k];
		CHECK(Test(&bad) == SB_FLASH_USED && programs == 0 && erases == 0);
	}

	Chip(SB_FLASH_AL008);      /* cut short: during the data lines, and the address lines */
	mem[SPARE] = 0xFFF0;
	CHECK(Test(&bad) == SB_FLASH_OK && Blank() && erases == 2);
	mem[SPARE] = mem[SPARE + 1] = mem[SPARE + 0x4000] = 0;
	CHECK(Test(&bad) == SB_FLASH_OK && Blank());
}

static void test_data_lines(void)
{
	UInt32 bad;
	UInt8 r;
	int i, j;

	for (i = 0; i < 16; i++) {
		Chip(SB_FLASH_AL008);
		dataHigh = (UInt16)(1 << i);
		CHECK(Test(&bad) == 0xFF);         /* the IDs have a 0 on every line */
		Chip(SB_FLASH_AL008);
		dataLow = (UInt16)(1 << i);
		r = Test(&bad);
		CHECK(r == 0xFF || (r == SB_FLASH_DATA && bad == (1UL << i)));
		CHECK(programs == 0 && lowest == 0);
		for (j = i + 1; j < 16; j++) {
			Chip(SB_FLASH_AL008);
			dataShort = (UInt16)(1 << i | 1 << j);
			r = Test(&bad);
			CHECK(r == 0xFF || (r == SB_FLASH_DATA && bad && !(bad & ~(UInt32)dataShort)));
			CHECK(r == 0xFF || Blank());
			CHECK(lowest == 0);
		}
	}
}

/* Named when the IDs still read; the command addresses need A1-A11 themselves. */
static void test_addr_lines(void)
{
	UInt32 bad, line;
	UInt8 r;
	int d, n, i, j, named = 0;

	for (d = 0; d < 2; d++) {
		n = d ? 20 : 19;
		for (i = 0; i < n; i++) {
			line = 1UL << i;
			Chip(d ? SB_FLASH_AL016 : SB_FLASH_AL008);
			addrLow = line;
			r = Test(&bad);
			CHECK(r == 0xFF || (r == SB_FLASH_ADDR && bad == line << 1));
			named += r == SB_FLASH_ADDR;
			CHECK(i < 11 || r == SB_FLASH_ADDR);
			Chip(d ? SB_FLASH_AL016 : SB_FLASH_AL008);
			addrHigh = line;
			r = Test(&bad);
			CHECK(r == 0xFF || (r == SB_FLASH_ADDR && bad == line << 1));
			CHECK(i < 11 || r == SB_FLASH_ADDR);
			for (j = i + 1; j < n; j++) {
				Chip(d ? SB_FLASH_AL016 : SB_FLASH_AL008);
				addrShort = line | 1UL << j;
				r = Test(&bad);
				CHECK(r == 0xFF || (r == SB_FLASH_ADDR && bad && !(bad & ~(addrShort << 1))));
			}
		}
	}
	CHECK(named >= 17);
}

/* With a line that picks the sector stuck, the writes land in another one: it's that one's contents that count. */
static void test_addr_image(void)
{
	static UInt16 before[0x80000];
	UInt32 bad, i;
	int line;

	for (line = 15; line < 19; line++) {
		Chip(SB_FLASH_AL008);
		for (i = 0; i < SPARE; i++)
			mem[i] = (UInt16)(i * 7919);
		memcpy(before, mem, sizeof(before));
		addrLow = 1UL << line;
		Test(&bad);
		CHECK(memcmp(before, mem, sizeof(before)) == 0);
	}
}

static void test_failures(void)
{
	UInt32 bad, start;
	UInt16 id[2];

	Chip(SB_FLASH_AL008);
	badProgram = 1;
	start = SimTicks();
	CHECK(Test(&bad) == SB_FLASH_PROGRAM);
	CHECK(SimTicks() - start < 2200);          /* gave up in time */
	Chip(SB_FLASH_AL008);
	badErase = 1;
	start = SimTicks();
	CHECK(Test(&bad) == SB_FLASH_ERASE);
	CHECK(SimTicks() - start < 2200 && !stuck);
	Chip(SB_FLASH_AL008);
	cutErase = 1;                              /* a protected sector, say */
	CHECK(Test(&bad) == SB_FLASH_ERASE);

	Chip(SB_FLASH_AL008);
	CHECK(SbFlashId(CS0, id));
	CHECK(SbFlashTest(CS0, 0x80000UL, id, &bad) == SB_FLASH_WINDOW && programs == 0);
	CHECK(SbFlashTest(CS0, 0x100000UL, id, &bad) == SB_FLASH_OK);
}

/* The interrupt trace: only a bit that follows every time counts, either way up. */
static void test_pins(void)
{
	SbPins p;
	UInt8 on[SB_PIN_BYTES], off[SB_PIN_BYTES];
	Char port;
	UInt16 bit;
	int i, k;

	srand(2);
	for (k = 0; k < 3; k++) {
		SbPinsReset(&p);
		for (i = 0; i < 16; i++) {
			memset(on, 0xA5, sizeof(on));
			memset(off, 0xA5, sizeof(off));
			on[1] = (UInt8)rand();             /* a noisy port */
			off[1] = (UInt8)rand();
			on[2] = off[2] = i & 1 ? 0xFF : 0; /* one that changes, but not with it */
			if (k == 1) { on[3] = 0x25; on[SB_PIN_PORTS + 1] = 0xAD; }     /* D7 falls */
			if (k == 2) on[9] = 0xA7;          /* M1 rises */
			SbPinsAdd(&p, 0, off);
			SbPinsAdd(&p, 1, on);
		}
		if (k == 0) CHECK(!SbPinsPort(&p, &port, &bit));
		if (k == 1) CHECK(SbPinsPort(&p, &port, &bit) && port == 'D' && bit == 7 && SbPinsFollow(&p, SB_PIN_PORTS + 1) == 0x08);
		if (k == 2) CHECK(SbPinsPort(&p, &port, &bit) && port == 'M' && bit == 1);
		CHECK(SbPinsFollow(&p, 1) == 0 && SbPinsFollow(&p, 2) == 0 && SbPinsFollow(&p, SB_PIN_PORTS + 3) == 0);
	}
}

int main(void)
{
	test_pins();
	test_id();
	test_good();
	test_programmed();
	test_used();
	test_data_lines();
	test_addr_lines();
	test_addr_image();
	test_failures();
	if (failures) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	printf("sbflash: all tests passed\n");
	return 0;
}
