/*
 * Transport over the SB-LoRa Springboard module, rev 2 (sb_uart.c).
 *
 * Receiving is interrupt-driven: the UART raises the slot IRQ* when its RX
 * FIFO reaches 4 bytes or goes quiet, and SbIrq drains it into gRing. Without
 * the handler the 16-byte FIFO lasts about 1.4 ms at 115200, so anything that
 * arrived while the app was busy elsewhere would be lost. If the handler
 * can't be installed, it falls back to polling the FIFO.
 *
 * Only the handler reads received bytes while it's installed, and only the
 * app writes. Each register access is one bus cycle, so sends don't mask the
 * interrupt.
 *
 * The handler is SbIrq (sb_uart.c), which also wakes the Visor when the radio
 * says a message is waiting. SbWakeArm leaves a copy of it running after the
 * app closes, in memory of its own, so a message starts the closed-app check
 * at once instead of at the next alarm.
 */
#include <PalmOS.h>
#include "transport.h"
#include "sb_uart.h"
#include "hs_card.h"
#include "app.h"

#define SB_IRQ_TICKS  20    /* the self-test's interrupt comes at once or not at all */
#define SB_SEND_TICKS 200   /* give up if the TX FIFO doesn't drain for 2 s */

static Boolean gOpen = false;
static Boolean gIrq = false;     /* the interrupt handler is installed */
static SbRing  gRing;


static Boolean ModuleInstalled(void)
{
	UInt8 installed = 0;

	return HsCardAttrGet(hsCardSlot, hsCardAttrHwInstalled, &installed) == errNone && installed;
}

/*
 * Asks the OS whether a module is in the slot and where its chip selects
 * are. A bus read with the slot empty is a bus error, which resets the Visor.
 */
UInt8 SbSlotState(UInt32 *base, UInt32 *size)
{
	UInt32 version;

	if (FtrGet(hsFtrCreator, hsFtrIDVersion, &version) != errNone)
		return SB_SLOT_NONE;   /* not a Handspring device: no slot */
	if (!ModuleInstalled())
		return SB_SLOT_EMPTY;
	if (HsCardAttrGet(hsCardSlot, hsCardAttrCsBase, base) != errNone ||
	    HsCardAttrGet(hsCardSlot, hsCardAttrCsSize, size) != errNone)
		return SB_SLOT_NO_CS;
	SbSetBase(*base, *size);
	return SB_SLOT_READY;
}

static Boolean ModulePresent(void)
{
	UInt32 base, size;

	return SbSlotState(&base, &size) == SB_SLOT_READY;
}

Boolean SbTransportIrq(void)
{
	return gIrq;
}

static void IrqEnable(Boolean on)
{
	UInt8 enable = on;

	if (gIrq)
		HsCardAttrSet(hsCardSlot, hsCardAttrIntEnable, &enable);
}

static Boolean InstallHandler(void)
{
	UInt32 param = (UInt32)&gRing;
	HsCardIntHandlerPtr handler = SbIrq;
	HsCardEvtHandlerPtr evt = NULL;
	HsCardPwrHandlerPtr pwr = SbPwr;
	UInt8 enable = true;

	MemSet(&gRing, sizeof(gRing) - SB_RING_SIZE, 0);
	gRing.uart = SbUartBase();
	gRing.ier = SB_IER_RX;
	if (HsCardAttrSet(hsCardSlot, hsCardAttrCardParam, &param) != errNone ||
	    HsCardAttrSet(hsCardSlot, hsCardAttrIntHandler, &handler) != errNone)
		return false;
	HsCardAttrSet(hsCardSlot, hsCardAttrEvtHandler, &evt);
	HsCardAttrSet(hsCardSlot, hsCardAttrPwrHandler, &pwr);
	SbWriteReg(SB_IER, SB_IER_RX);
	/* interrupts start disabled; the guide says to enable them after installing */
	if (HsCardAttrSet(hsCardSlot, hsCardAttrIntEnable, &enable) != errNone) {
		SbWriteReg(SB_IER, 0);
		handler = NULL;
		HsCardAttrSet(hsCardSlot, hsCardAttrIntHandler, &handler);
		return false;
	}
	return true;
}

static void RemoveHandler(void)
{
	HsCardIntHandlerPtr handler = NULL;
	HsCardPwrHandlerPtr pwr = NULL;

	IrqEnable(false);
	HsCardAttrSet(hsCardSlot, hsCardAttrIntHandler, &handler);
	HsCardAttrSet(hsCardSlot, hsCardAttrPwrHandler, &pwr);
	gIrq = false;
}

/*
 * Goes through the wake path: with r->waiting set, SbIrq puts IER back, which
 * ends the interrupt. The slot interrupt is masked while setting up, or a
 * received byte could use up r->waiting first and leave this one asserted
 * for good.
 */
UInt8 SbTransportIrqTest(void)
{
	UInt16 before = gRing.wakes, calls = gRing.calls;
	UInt32 start;
	UInt8 iir;

	if (!gOpen || !gIrq)
		return SB_IRQ_POLLING;
	IrqEnable(false);
	gRing.waiting = true;
	SbWriteReg(SB_IER, SB_IER_RX | SB_IER_THRE);
	IrqEnable(true);
	start = TimGetTicks();
	while (gRing.wakes == before && TimGetTicks() - start < SB_IRQ_TICKS)
		;
	if (gRing.wakes != before)
		return SB_IRQ_OK;
	IrqEnable(false);
	iir = SbReadReg(SB_IIR);
	SbWriteReg(SB_IER, SB_IER_RX);
	gRing.waiting = false;
	IrqEnable(true);
	if (gRing.calls != calls)
		return SB_IRQ_STUCK;
	return (iir & SB_IIR_NONE) ? SB_IRQ_NONE : SB_IRQ_LOST;
}

void SbTransportPoll(void)
{
	if (!gOpen || !gIrq)
		return;
	RemoveHandler();
	SbWriteReg(SB_IER, 0);
}

Err SbTransportOpen(void)
{
	UInt8 got[2];

	if (gOpen)
		return errNone;
	SbWakeArm(false);   /* the app's own handler takes over */
	if (!ModulePresent() || !SbProbe(got))
		return vmErrNoModule;
	SbUartInit();
	gIrq = InstallHandler();
	gOpen = true;
	return errNone;
}

void SbTransportClose(void)
{
	if (!gOpen)
		return;
	if (gIrq)
		RemoveHandler();
	if (ModuleInstalled())     /* pulled out: the bus is gone */
		SbUartQuiet();
	gOpen = false;
}

Err SbTransportSend(const UInt8 *buf, UInt16 len)
{
	UInt32 deadline = TimGetTicks() + SB_SEND_TICKS;
	UInt16 n, total = len;

	if (!gOpen)
		return serErrNotOpen;
	if (!ModuleInstalled())
		return vmErrNoModule;
	while (len) {
		n = SbWriteSome(buf, len);
		if (n == 0) {
			if (TimGetTicks() >= deadline)
				return len < total ? vmErrPartSent : serErrTimeOut;
			continue;
		}
		buf += n;
		len -= n;
		deadline = TimGetTicks() + SB_SEND_TICKS;
	}
	return errNone;
}

/* Bytes dropped can leave a frame that still parses, with fields from the wrong place: callers must check. */
void SbTransportLost(UInt16 *uart, UInt16 *ring)
{
	*uart = gRing.lostUart;
	*ring = gRing.lostRing;
}

static UInt16 RingRead(UInt8 *buf, UInt16 max)
{
	UInt16 tail = gRing.tail, n = (UInt16)(gRing.head - tail), i;

	if (n > max)
		n = max;
	for (i = n; i; i--)
		*buf++ = gRing.buf[tail++ & (SB_RING_SIZE - 1)];
	gRing.tail = tail;
	return n;
}

/*
 * With the handler, waits on the ring (a tick at a time: it fills on its own).
 * Without it, busy-polls the UART, since a one-tick sleep is longer than the
 * FIFO lasts.
 */
UInt16 SbTransportRecv(UInt8 *buf, UInt16 max, Int32 timeoutTicks, Err *errP)
{
	UInt32 deadline = TimGetTicks() + (timeoutTicks > 0 ? timeoutTicks : 0);
	UInt16 n;

	*errP = errNone;
	if (!gOpen) {
		*errP = serErrNotOpen;
		return 0;
	}
	if (gIrq) {
		while (gRing.head == gRing.tail) {
			if (TimGetTicks() >= deadline)
				return 0;
			SysTaskDelay(1);
		}
		return RingRead(buf, max);
	}
	while ((n = SbReadSome(buf, max)) == 0 && TimGetTicks() < deadline)
		;
	return n;
}

#define VM_FTR_WAKE 3   /* feature: the SbWakeArm block's address while it's in */

/*
 * The block is an SbRing (resident) followed by a copy of sb_uart.c's core,
 * in a dynamic-heap chunk owned by the system so it stays when the app
 * quits. The handlers point into the copy, not the app's code: a HotSync
 * can replace the app while the block runs.
 */
void SbWakeArm(Boolean on)
{
	/* through pointer variables: GCC 2.95 can't take PC-relative function addresses into arithmetic */
	void (*start)(void) = SbCoreStart, (*end)(void) = SbCoreEnd;
	HsCardIntHandlerPtr irq = SbIrq;
	HsCardEvtHandlerPtr evtFn = SbWakeEvt;
	HsCardPwrHandlerPtr pwrFn = SbPwr, pwr = NULL;
	UInt32 addr, param, coreLen;
	SbRing *r;
	UInt8 *code;
	UInt8 enable = false;
	HsCardIntHandlerPtr handler = NULL;
	HsCardEvtHandlerPtr evt = NULL;
	LocalID self;
	UInt16 card;
	UInt8 got[2];

	if (FtrGet(VM_CREATOR, VM_FTR_WAKE, &addr) == errNone) {
		HsCardAttrSet(hsCardSlot, hsCardAttrIntEnable, &enable);
		HsCardAttrSet(hsCardSlot, hsCardAttrIntHandler, &handler);
		HsCardAttrSet(hsCardSlot, hsCardAttrEvtHandler, &evt);
		HsCardAttrSet(hsCardSlot, hsCardAttrPwrHandler, &pwr);
		MemPtrFree((MemPtr)addr);
		FtrUnregister(VM_CREATOR, VM_FTR_WAKE);
		if (!on && ModuleInstalled())
			SbUartQuiet();
	}
	if (!on || gOpen || !ModulePresent() || !SbProbe(got))
		return;
	coreLen = (UInt32)end - (UInt32)start;
	r = (SbRing *)MemPtrNew(sizeof(SbRing) + coreLen);
	if (!r)
		return;
	MemPtrSetOwner(r, 0);
	MemSet(r, sizeof(SbRing) - SB_RING_SIZE, 0);
	r->uart = SbUartBase();
	r->ier = SB_IER_RX;
	r->resident = true;
	SysCurAppDatabase(&card, &self);
	r->appCard = card;
	DmDatabaseInfo(card, self, r->appName, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL);
	code = (UInt8 *)(r + 1);
	MemMove(code, (void *)start, (Int32)coreLen);
	FtrSet(VM_CREATOR, VM_FTR_WAKE, (UInt32)r);

	SbUartInit();
	SbWriteReg(SB_IER, r->ier);
	param = (UInt32)r;
	handler = (HsCardIntHandlerPtr)(code + ((UInt32)irq - (UInt32)start));
	evt = (HsCardEvtHandlerPtr)(code + ((UInt32)evtFn - (UInt32)start));
	pwr = (HsCardPwrHandlerPtr)(code + ((UInt32)pwrFn - (UInt32)start));
	enable = true;
	if (HsCardAttrSet(hsCardSlot, hsCardAttrCardParam, &param) != errNone ||
	    HsCardAttrSet(hsCardSlot, hsCardAttrIntHandler, &handler) != errNone ||
	    HsCardAttrSet(hsCardSlot, hsCardAttrEvtHandler, &evt) != errNone ||
	    HsCardAttrSet(hsCardSlot, hsCardAttrPwrHandler, &pwr) != errNone ||
	    HsCardAttrSet(hsCardSlot, hsCardAttrIntEnable, &enable) != errNone)
		SbWakeArm(false);
}
