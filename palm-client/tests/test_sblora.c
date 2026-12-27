/*
 * Host-side tests for the SB-LoRa rev 2 UART driver (src/sb_uart.c). Run with
 * `make test`. SimBusRead() and SimBusWrite() model a TL16C2550 channel on
 * csSlot1, following its datasheet (TI SLWS161E): 16-byte FIFOs, the interrupt
 * sources and what clears each, INT floating until MCR bit 3, no sleep bit
 * and no EFR.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "../src/sb_uart.h"

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } \
} while (0)

/* The slot */
enum { ABSENT_HIGH, ABSENT_HOLDS, PRESENT };
static int module;         /* nothing driving the bus (pulled high, or holding the last value), or the UART */
static UInt32 csSize = SB_CS_SIZE;
static UInt16 busLast;
static long reads;

/* The UART */
static UInt8 ier, lcr, mcr, scr, dll, dlm, oe, fcr;
static UInt8 rxq[SB_FIFO_SIZE];
static int rxn;
static int rxTimeout;      /* the RX pause interrupt is pending */
static int threPending;    /* the THR empty interrupt is pending */
static UInt8 txlog[256];
static int txn;
static int txq;            /* bytes in the TX FIFO */
static int txStuck;        /* it never empties (no clock) */
static int loopBroken;     /* bit 0 of every looped byte flips */
static int flood;          /* a new byte arrives after every read */

static void Rx(UInt8 c)
{
	if (rxn == SB_FIFO_SIZE)
		oe = 1;
	else
		rxq[rxn++] = c;
}

/* The line going quiet for four characters. */
static void Quiet(void)
{
	rxTimeout = rxn > 0;
}

static int Trigger(void)
{
	static const int level[] = { 1, 4, 8, 14 };

	return level[fcr >> 6];
}

/* IRQ* asserted? INT floats low (R5) without MCR bit 3, and so, it seems from the first board, in loopback. */
static int Irq(void)
{
	if (!(mcr & SB_MCR_INT) || (mcr & SB_MCR_LOOP))
		return 0;
	return ((ier & SB_IER_RX) && (rxn >= Trigger() || rxTimeout)) || ((ier & SB_IER_THRE) && threPending);
}

static UInt8 RegRead(int reg)
{
	UInt8 v;

	if ((lcr & SB_LCR_DLAB) && reg <= 1)
		return reg ? dlm : dll;
	switch (reg) {
	case SB_RBR:
		v = rxn ? rxq[0] : 0;
		if (rxn)
			memmove(rxq, rxq + 1, (size_t)--rxn);
		rxTimeout = 0;
		if (flood)
			Rx(0x55);
		return v;
	case SB_IER: return ier;
	case SB_FCR:                 /* IIR */
		threPending = 0;
		return 0xC1;
	case SB_LCR: return lcr;
	case SB_MCR: return mcr;
	case SB_LSR:
		v = (UInt8)((rxn ? SB_LSR_DR : 0) | (oe ? SB_LSR_OE : 0));
		if (!txStuck) {
			v |= SB_LSR_THRE | SB_LSR_TEMT;
			txq = 0;
		} else if (!txq) {
			v |= SB_LSR_THRE;
		}
		oe = 0;
		return v;
	case SB_SCR: return scr;
	default:     return 0;       /* MSR */
	}
}

static void RegWrite(int reg, UInt8 val)
{
	if ((lcr & SB_LCR_DLAB) && reg <= 1) {
		*(reg ? &dlm : &dll) = val;
		return;
	}
	switch (reg) {
	case SB_THR:
		if (txq == SB_FIFO_SIZE) {
			printf("FAIL: the TX FIFO was overfilled\n");
			failures++;
			return;
		}
		txq++;
		threPending = 0;
		if (mcr & SB_MCR_LOOP) {
			if (!txStuck)
				Rx(loopBroken ? val ^ 1 : val);
		} else if (txn < (int)sizeof(txlog)) {
			txlog[txn++] = val;
		}
		return;
	case SB_IER:
		if ((val & SB_IER_THRE) && !(ier & SB_IER_THRE) && !txq)
			threPending = 1;
		ier = val & 0x0F;        /* bits 4-7 are always 0 */
		return;
	case SB_FCR:
		if (!(val & 1) || (val & 0x02)) {
			rxn = 0;
			rxTimeout = 0;
		}
		if (!(val & 1) || (val & 0x04))
			txq = 0;
		fcr = val;
		return;
	case SB_LCR:
		CHECK(!(val & 0x40));    /* a break on TX: 0xBF is not an EFR access here */
		lcr = val;
		return;
	case SB_MCR: mcr = val & 0x3F; return;
	case SB_SCR: scr = val; return;
	default:
		printf("FAIL: write to read-only register %d\n", reg);
		failures++;
	}
}

static int Decode(UInt32 addr)
{
	UInt32 off = addr - (SB_CS0_BASE + csSize);

	/* the driver has no business outside csSlot1's first eight words: csSlot0 is the flash */
	if (addr < SB_CS0_BASE + csSize || off >= 16 || (off & 1)) {
		printf("FAIL: bus access at 0x%08lx\n", (unsigned long)addr);
		failures++;
		return -1;
	}
	return (int)(off >> 1);
}

UInt16 SimBusRead(UInt32 addr)
{
	int reg = Decode(addr);

	if (++reads > 1000000) {
		printf("FAIL: endless bus reads\n");
		exit(1);
	}
	if (reg < 0 || module == ABSENT_HIGH)
		return 0xFFFF;
	if (module == ABSENT_HOLDS)
		return busLast;
	busLast = (UInt16)(0xA500 | RegRead(reg));   /* D8-D15 aren't the UART's */
	return busLast;
}

void SimBusWrite(UInt32 addr, UInt16 val)
{
	int reg = Decode(addr);

	busLast = val;
	if (reg >= 0 && module == PRESENT)
		RegWrite(reg, (UInt8)val);
}

/* Power-up: the reset values, and junk where the datasheet says a reset has no effect. */
static void SimInsert(void)
{
	module = PRESENT;
	csSize = SB_CS_SIZE;
	SbSetBase(SB_CS0_BASE, SB_CS_SIZE);
	ier = lcr = mcr = fcr = oe = 0;
	scr = 0x12; dll = 0x34; dlm = 0x56;
	rxn = txn = txq = 0;
	rxTimeout = threPending = txStuck = loopBroken = flood = 0;
	reads = 0;
}

static void RingInit(SbRing *r)
{
	memset(r, 0, sizeof(*r));
	r->uart = SbUartBase();
	r->ier = SB_IER_RX;
}

static void Inject(int n, UInt8 first)
{
	while (n--)
		Rx(first++);
}

static void Push(const UInt8 *p, int n)
{
	while (n--)
		Rx(*p++);
}

static void test_probe(void)
{
	UInt8 got[2];

	SimInsert();
	CHECK(SbProbe(got) && got[0] == 0x55 && got[1] == 0xAA);

	/* whatever state the last session left it in */
	lcr = 0x83;
	ier = SB_IER_RX;
	CHECK(SbProbe(got) && ier == 0);

	/* nothing there, including a bus that keeps the value last written */
	module = ABSENT_HIGH;
	CHECK(!SbProbe(got) && got[0] == 0xFF);
	module = ABSENT_HOLDS;
	CHECK(!SbProbe(got));

	/* smaller chip selects, as a flash with a valid header may set */
	SimInsert();
	csSize = 0x00200000UL;
	SbSetBase(SB_CS0_BASE, csSize);
	CHECK(SbProbe(got));
}

static void test_init(void)
{
	SimInsert();
	ier = 0x0F;
	mcr = SB_MCR_LOOP;
	Inject(20, 1);             /* old bytes and an overrun */
	SbUartInit();
	CHECK(dll == 8 && dlm == 0);
	CHECK(lcr == SB_LCR_8N1);
	CHECK(ier == 0);
	CHECK(mcr == SB_MCR_INT);
	CHECK((fcr & 1) && Trigger() == 4);
	CHECK(rxn == 0 && !oe);
	CHECK(!Irq());

	SbWriteReg(SB_IER, SB_IER_RX);
	Inject(4, 1);
	CHECK(Irq());
	SbUartQuiet();
	CHECK(!Irq() && ier == 0);
}

static void test_write(void)
{
	UInt8 frame[40];
	int i;

	for (i = 0; i < 40; i++)
		frame[i] = (UInt8)(i + 1);
	SimInsert();
	SbUartInit();
	CHECK(SbWriteSome(frame, 5) == 5);
	CHECK(txn == 5 && memcmp(txlog, frame, 5) == 0);

	/* never more than the FIFO holds, and nothing until it's empty again */
	SimInsert();
	SbUartInit();
	txStuck = 1;
	CHECK(SbWriteSome(frame, 40) == SB_FIFO_SIZE);
	CHECK(SbWriteSome(frame + 16, 24) == 0);
	txStuck = 0;
	CHECK(SbWriteSome(frame + 16, 24) == SB_FIFO_SIZE);
	CHECK(SbWriteSome(frame + 32, 8) == 8);
	CHECK(txn == 40 && memcmp(txlog, frame, 40) == 0);

	/* sending doesn't take a received byte */
	Inject(3, 0x70);
	CHECK(SbWriteSome(frame, 1) == 1 && rxn == 3);

	/* no module: not "sent" */
	module = ABSENT_HIGH;
	CHECK(SbWriteSome(frame, 5) == 0);
}

static void test_read(void)
{
	UInt8 buf[32];

	SimInsert();
	SbUartInit();
	CHECK(SbReadSome(buf, sizeof(buf)) == 0);
	Inject(12, 0xA0);
	CHECK(SbReadSome(buf, 5) == 5 && rxn == 7);
	CHECK(buf[0] == 0xA0 && buf[4] == 0xA4);
	CHECK(SbReadSome(buf, sizeof(buf)) == 7 && buf[6] == 0xAB);
	module = ABSENT_HIGH;
	CHECK(SbReadSome(buf, sizeof(buf)) == 0);
}

static void test_drain(void)
{
	static SbRing r;
	int i;

	SimInsert();
	SbUartInit();
	RingInit(&r);
	SbWriteReg(SB_IER, SB_IER_RX);

	/* below the trigger nothing comes until the line goes quiet */
	Inject(3, 0x10);
	CHECK(!Irq());
	Quiet();
	CHECK(Irq());
	SbDrainRx(&r);
	CHECK(!Irq() && rxn == 0 && r.head == 3 && r.tail == 0 && !r.lostUart && !r.lostRing);

	/* a full FIFO */
	Inject(16, 0x13);
	CHECK(Irq());
	SbDrainRx(&r);
	CHECK(!Irq() && rxn == 0 && r.head == 19 && !r.lostUart && !r.lostRing);
	for (i = 0; i < 19; i++)
		CHECK(r.buf[i] == (UInt8)(0x10 + i));

	/* the UART losing bytes is counted */
	Inject(17, 0x40);
	SbDrainRx(&r);
	CHECK(r.head == 35 && r.lostUart == 1 && !r.lostRing);

	/* wraps at the end of the ring, and the counters at 64K */
	r.lostUart = 0;
	r.head = r.tail = SB_RING_SIZE - 6;
	Inject(16, 0x60);
	SbDrainRx(&r);
	CHECK(r.head == SB_RING_SIZE + 10);
	CHECK(r.buf[SB_RING_SIZE - 6] == 0x60 && r.buf[SB_RING_SIZE - 1] == 0x65);
	CHECK(r.buf[0] == 0x66 && r.buf[9] == 0x6F);
	r.head = r.tail = 0xFFFE;
	Inject(4, 0x60);
	SbDrainRx(&r);
	CHECK(r.head == 2 && (UInt16)(r.head - r.tail) == 4 && !r.lostUart && !r.lostRing);

	/* a full ring keeps what fits, drops the rest, and still empties the FIFO */
	r.tail = 0;
	r.head = SB_RING_SIZE - 5;
	r.buf[0] = 0xEE;
	Inject(16, 0x80);
	SbDrainRx(&r);
	CHECK(rxn == 0 && !Irq());
	CHECK(r.head == SB_RING_SIZE && r.lostRing == 11 && !r.lostUart);
	CHECK(r.buf[SB_RING_SIZE - 5] == 0x80 && r.buf[SB_RING_SIZE - 1] == 0x84);
	CHECK(r.buf[0] == 0xEE);
}

/* The handler must always return: the module pulled out, or bytes that never stop. */
static void test_drain_bounded(void)
{
	static SbRing r;

	SimInsert();
	SbUartInit();
	RingInit(&r);
	SbWriteReg(SB_IER, SB_IER_RX);

	module = ABSENT_HIGH;
	SbDrainRx(&r);
	CHECK(r.head == 0);

	module = PRESENT;
	flood = 1;
	Inject(8, 1);
	reads = 0;
	SbDrainRx(&r);
	CHECK(r.head == SB_DRAIN_MAX && reads <= 2 * SB_DRAIN_MAX);
	CHECK(Irq());              /* the rest isn't forgotten */
	flood = 0;
	SbDrainRx(&r);
	CHECK(r.head == SB_DRAIN_MAX + 8 && !Irq());
}

/* Stand-ins for the Handspring calls SbIrq makes. */
static int posts, resets;

Err HsCardEventPost(UInt16 cardNo, UInt16 evtNum, UInt16 evtParam)
{
	(void)cardNo; (void)evtNum; (void)evtParam;
	posts++;
	return 0;
}

Err HsEvtResetAutoOffTimer(Int32 stayAwakeTicks, Boolean userOn)
{
	(void)stayAwakeTicks; (void)userOn;
	resets++;
	return 0;
}

static const UInt8 kWaiting[] = { 0x3E, 0x01, 0x00, 0x83 };

static void test_waiting(void)
{
	static SbRing r;
	static const UInt8 advert[] = { 0x3E, 0x05, 0x00, 0x80, 0x3E, 0x01, 0x00, 0x82 };
	int i;

	SimInsert();
	SbUartInit();
	RingInit(&r);

	/* other frames, and near misses, don't count */
	Push(advert, sizeof(advert));
	SbDrainRx(&r);
	CHECK(!r.waiting);

	/* split across two reads */
	Push(kWaiting, 2);
	SbDrainRx(&r);
	CHECK(!r.waiting);
	Push(kWaiting + 2, 2);
	SbDrainRx(&r);
	CHECK(r.waiting);

	/* after a stray '>' */
	r.waiting = false;
	Inject(1, 0x3E);
	Push(kWaiting, sizeof(kWaiting));
	SbDrainRx(&r);
	CHECK(r.waiting);

	/* seen even when the ring is full */
	r.waiting = false;
	r.tail = 0;
	r.head = SB_RING_SIZE;
	for (i = 0; i < 2; i++)
		Push(kWaiting, sizeof(kWaiting));
	SbDrainRx(&r);
	CHECK(r.waiting && r.head == SB_RING_SIZE);
}

static void test_wake(void)
{
	static SbRing r;
	Boolean awake;

	SimInsert();
	SbUartInit();
	RingInit(&r);
	r.resident = 1;
	SbWriteReg(SB_IER, r.ier);
	posts = resets = 0;

	/* asleep, nothing for us: drained, and the Visor stays asleep */
	Inject(10, 0x20);
	awake = 0;
	SbIrq((SbParam)&r, &awake);
	CHECK(!awake && rxn == 0 && posts == 0);
	CHECK(ier == SB_IER_RX && !Irq());

	/* asleep, a message waiting: IRQ* held, the rest of the system asked for */
	Push(kWaiting, sizeof(kWaiting));
	awake = 0;
	SbIrq((SbParam)&r, &awake);
	CHECK(awake);
	CHECK(rxn == 0 && Irq());
	CHECK(posts == 0 && resets == 0);

	/* called again once awake: IRQ* released, the check started, kept awake */
	awake = 1;
	SbIrq((SbParam)&r, &awake);
	CHECK(ier == SB_IER_RX && !Irq());
	CHECK(posts == 1 && resets == 1 && r.wakes == 1 && !r.waiting && !r.woke);

	/* the self-test's interrupt (SbTransportIrqTest): one call ends it, even with bytes waiting */
	r.resident = 0;
	r.waiting = 1;
	Inject(2, 0x20);
	SbWriteReg(SB_IER, SB_IER_RX | SB_IER_THRE);
	CHECK(Irq());
	awake = 1;
	SbIrq((SbParam)&r, &awake);
	CHECK(!Irq() && ier == SB_IER_RX && r.wakes == 2 && posts == 1 && resets == 1);
	r.wakes = 1;

	/* the app open and the Visor on: nothing to wake or post */
	Push(kWaiting, sizeof(kWaiting));
	awake = 1;
	SbIrq((SbParam)&r, &awake);
	CHECK(posts == 1 && resets == 1 && r.wakes == 2);
}

static void test_power(void)
{
	static SbRing r;
	Boolean awake;

	SimInsert();
	SbUartInit();
	RingInit(&r);
	SbWriteReg(SB_IER, r.ier);

	/* a normal sleep or wake changes nothing */
	SbPwr((SbParam)&r, 1, 0);
	SbPwr((SbParam)&r, 0, 0);
	CHECK(r.ier == SB_IER_RX && ier == r.ier);

	/* a low-voltage shutdown: no interrupt any more, and a pending wake is dropped */
	r.waiting = 1;
	SbPwr((SbParam)&r, 1, SB_PWR_LOW_VOLTAGE);
	Inject(8, 1);
	CHECK(ier == 0 && !r.waiting && !Irq());

	/* and a later interrupt (one already in flight) leaves it that way */
	posts = resets = 0;
	Push(kWaiting, sizeof(kWaiting));
	awake = 0;
	SbIrq((SbParam)&r, &awake);
	CHECK(!awake && posts == 0 && rxn == 0);
	CHECK(ier == 0);
}

static void test_loopback(void)
{
	UInt8 pat[64], back[64];
	int i;

	for (i = 0; i < 64; i++)
		pat[i] = (UInt8)(i * 37 + 1);
	SimInsert();
	SbUartInit();
	Inject(3, 0x40);   /* stale bytes are flushed first */
	CHECK(SbLoopback(pat, 64, back) == SB_FIFO_SIZE);
	CHECK(memcmp(pat, back, SB_FIFO_SIZE) == 0);
	CHECK(mcr == SB_MCR_INT);
	CHECK(txn == 0);   /* nothing went to the radio */
	loopBroken = 1;
	CHECK(SbLoopback(pat, 16, back) == 16);
	CHECK(memcmp(pat, back, 16) != 0);
	loopBroken = 0;

	/* no clock, or no module: it gives up */
	txStuck = 1;
	CHECK(SbLoopback(pat, 16, back) == 0);
	CHECK(mcr == SB_MCR_INT);
	module = ABSENT_HIGH;
	CHECK(SbLoopback(pat, 16, back) == 0);
}

int main(void)
{
	test_probe();
	test_init();
	test_write();
	test_read();
	test_drain();
	test_drain_bounded();
	test_waiting();
	test_wake();
	test_power();
	test_loopback();
	if (failures) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	printf("sblora: all tests passed\n");
	return 0;
}
