#include "sb_uart.h"
#ifdef __palmos__
#include "hs_card.h"
#endif

/*
 * The core, SbCoreStart to SbCoreEnd, is in the first segment and uses only
 * the SbRing it's given: the interrupt handler runs it, which can't reach
 * globals or call into vmcode3 (both need A5), and SbWakeArm copies it as one
 * block. Keep every function without VM_SECT3 between the two.
 */
static UInt8 GetReg(UInt32 uart, UInt8 reg);
static void PutReg(UInt32 uart, UInt8 reg, UInt8 val);
static void Scan(SbRing *r, const UInt8 *p, UInt16 n);

static UInt32 gUart = SB_CS0_BASE + SB_CS_SIZE;

void SbCoreStart(void)
{
}

static UInt8 GetReg(UInt32 uart, UInt8 reg)
{
	return (UInt8)SB_BUS_READ(uart + ((UInt32)reg << 1));
}

/*
 * val stays a variable: for a constant 0 the compiler could use CLR, which on
 * this 68k reads the address first, and a read of THR's address takes a
 * received byte.
 */
static void PutReg(UInt32 uart, UInt8 reg, UInt8 val)
{
	SB_BUS_WRITE(uart + ((UInt32)reg << 1), val);
}

/* Watches for '>' 01 00 83 across reads. A frame's payload could hold the same bytes: that only costs a check. */
static void Scan(SbRing *r, const UInt8 *p, UInt16 n)
{
	UInt8 m = r->match, c;

	while (n--) {
		c = *p++;
		if ((m == 0 && c == 0x3E) || (m == 1 && c == 0x01) || (m == 2 && c == 0x00)) {
			m++;
		} else if (m == 3 && c == 0x83) {
			r->waiting = true;
			m = 0;
		} else {
			m = c == 0x3E;
		}
	}
	r->match = m;
}

/*
 * Emptying the RX FIFO also releases IRQ* (it's level-triggered). Bytes that
 * don't fit in the ring are read and dropped.
 */
void SbDrainRx(SbRing *r)
{
	/* the radio can't be paused and this runs for every few bytes: keep it short */
	UInt32 lsrAt = r->uart + ((UInt32)SB_LSR << 1), rbrAt = r->uart + ((UInt32)SB_RBR << 1);
	UInt16 head = r->head, tail = r->tail, n;
	UInt8 lsr, c;

	for (n = SB_DRAIN_MAX; n; n--) {
		lsr = (UInt8)SB_BUS_READ(lsrAt);
		if (lsr == SB_LSR_NONE)
			break;
		if (lsr & SB_LSR_OE)
			r->lostUart++;         /* reading LSR cleared it */
		if (!(lsr & SB_LSR_DR))
			break;
		c = (UInt8)SB_BUS_READ(rbrAt);
		if (c == 0x3E || r->match)
			Scan(r, &c, 1);
		if ((UInt16)(head - tail) >= SB_RING_SIZE) {
			r->lostRing++;
			continue;
		}
		r->buf[head++ & (SB_RING_SIZE - 1)] = c;
	}
	r->head = head;
}

void SbIrq(SbParam cardParam, Boolean *sysAwakeP)
{
	SbRing *r = (SbRing *)cardParam;

	r->calls++;
	SbDrainRx(r);
	if (!(r->ier & SB_IER_RX))
		r->waiting = false;     /* shut down for low voltage (SbPwr): no more wakes */
	if (!r->waiting)
		return;
	if (!*sysAwakeP) {
		/* no system calls yet: hold IRQ*, and have the rest of the system woken */
		PutReg(r->uart, SB_IER, (UInt8)(r->ier | SB_IER_THRE));
		r->woke = true;
		*sysAwakeP = true;
		return;
	}
	PutReg(r->uart, SB_IER, r->ier);
	r->waiting = false;
	r->wakes++;
	if (r->resident)
		HsCardEventPost(hsCardSlot, 0, 0);
	if (r->woke)
		HsEvtResetAutoOffTimer(SB_AWAKE_TICKS, false);
	r->woke = false;
}

void SbPwr(SbParam cardParam, Boolean sleep, UInt16 reason)
{
	SbRing *r = (SbRing *)cardParam;

	if (!sleep || reason != SB_PWR_LOW_VOLTAGE)
		return;
	r->ier = 0;
	r->waiting = false;
	PutReg(r->uart, SB_IER, r->ier);
}

Boolean SbWakeEvt(SbParam cardParam, UInt16 evtNum, UInt16 evtParam)
{
#ifdef __palmos__
	SbRing *r = (SbRing *)cardParam;
	UInt16 warn = 0, volts = SysBatteryInfo(false, &warn, NULL, NULL, NULL, NULL, NULL);
	UInt8 off = false;
	LocalID id;

	if (warn && volts <= warn) {
		/* no more wakes until the app arms it again (BgArmWake checks the battery too) */
		r->ier = 0;
		PutReg(r->uart, SB_IER, r->ier);
		HsCardAttrSet(hsCardSlot, hsCardAttrIntEnable, &off);
		return true;
	}
	id = DmFindDatabase(r->appCard, r->appName);
	if (id)
		AlmSetAlarm(r->appCard, id, 0, TimGetSeconds(), true);
#else
	(void)cardParam;
#endif
	(void)evtNum;
	(void)evtParam;
	return true;
}

void SbSetBase(UInt32 cs0, UInt32 csSize)
{
	gUart = cs0 + csSize;
}

UInt32 SbUartBase(void)
{
	return gUart;
}

UInt8 SbReadReg(UInt8 reg)
{
	return GetReg(gUart, reg);
}

void SbWriteReg(UInt8 reg, UInt8 val)
{
	PutReg(gUart, reg, val);
}

/*
 * The write to IER in between leaves zeros on the data bus. Without it, a bus
 * nothing drives could still hold the pattern and pass for a UART.
 */
Boolean SbProbe(UInt8 got[2])
{
	SbWriteReg(SB_LCR, SB_LCR_8N1);   /* the divisor latch hides IER */
	SbWriteReg(SB_SCR, 0x55);
	SbWriteReg(SB_IER, 0);
	got[0] = SbReadReg(SB_SCR);
	SbWriteReg(SB_SCR, 0xAA);
	SbWriteReg(SB_IER, 0);
	got[1] = SbReadReg(SB_SCR);
	return got[0] == 0x55 && got[1] == 0xAA;
}

void SbUartInit(void)
{
	SbWriteReg(SB_LCR, SB_LCR_8N1);
	SbWriteReg(SB_IER, 0);            /* off until a handler is in */
	SbWriteReg(SB_LCR, SB_LCR_DLAB);
	SbWriteReg(SB_DLL, 8);            /* 14.7456 MHz / (16 * 8) = 115200 */
	SbWriteReg(SB_DLM, 0);
	SbWriteReg(SB_LCR, SB_LCR_8N1);
	SbWriteReg(SB_FCR, SB_FCR_INIT);
	SbWriteReg(SB_MCR, SB_MCR_INT);
	(void)SbReadReg(SB_LSR);          /* clears old errors */
}

void SbUartQuiet(void)
{
	SbWriteReg(SB_IER, 0);
	SbWriteReg(SB_MCR, 0);
}

UInt16 SbWriteSome(const UInt8 *buf, UInt16 n)
{
	UInt8 lsr = SbReadReg(SB_LSR);
	UInt16 i;

	if (lsr == SB_LSR_NONE || !(lsr & SB_LSR_THRE))
		return 0;
	if (n > SB_FIFO_SIZE)
		n = SB_FIFO_SIZE;
	for (i = 0; i < n; i++)
		SbWriteReg(SB_THR, buf[i]);
	return n;
}

UInt16 SbReadSome(UInt8 *buf, UInt16 max)
{
	UInt16 n = 0;
	UInt8 lsr;

	while (n < max) {
		lsr = SbReadReg(SB_LSR);
		if (lsr == SB_LSR_NONE || !(lsr & SB_LSR_DR))
			break;
		buf[n++] = SbReadReg(SB_RBR);
	}
	return n;
}

/*
 * 16 bytes at 115200 take 1.4 ms. A poll is at least a few microseconds of
 * calls, so this many is well past that without needing a timer.
 */
#define SB_LOOP_POLLS 20000

UInt16 SbLoopback(const UInt8 *out, UInt16 n, UInt8 *in)
{
	UInt16 got = 0, polls;

	if (n > SB_FIFO_SIZE)
		n = SB_FIFO_SIZE;
	SbWriteReg(SB_MCR, SB_MCR_INT | SB_MCR_LOOP);
	SbWriteReg(SB_FCR, SB_FCR_INIT);   /* empty both FIFOs */
	n = SbWriteSome(out, n);
	for (polls = 0; got < n && polls < SB_LOOP_POLLS; polls++)
		got += SbReadSome(in + got, n - got);
	SbWriteReg(SB_MCR, SB_MCR_INT);
	return got;
}

/* Last in the file: everything in the first segment comes before it. */
void SbCoreEnd(void)
{
}
