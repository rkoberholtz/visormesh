/*
 * SB-LoRa Test: each step's result is a line on the screen, and a step that
 * fails ends the test, since the ones after it depend on it (but not on the
 * flash). The bus is only
 * touched once the OS says a module is in the slot: with the slot empty, a
 * bus access is a bus error that resets the Visor.
 */
#include <PalmOS.h>
#include "resources.h"
#include "session.h"
#include "transport.h"
#include "sb_uart.h"
#include "sb_flash.h"
#include "sb_pins.h"
#include "hs_card.h"
#include "screen_fmt.h"
#include "protocol.h"
#include "ui/draw.h"
#include "ui/text.h"
#include "sb_test.h"

static void Add(const Char *s) VM_SECT5;
static void Hex32(Char *out, UInt32 v) VM_SECT5;
static Boolean TestSlot(void) VM_SECT5;
static void TestFlash(void) VM_SECT5;
static Boolean TestScratch(void) VM_SECT5;
static Boolean TestUart(void) VM_SECT5;
static Boolean TestLoopback(void) VM_SECT5;
static UInt32 CpuLong(UInt32 addr) VM_SECT5;
static void Snapshot(UInt8 *seen) VM_SECT5;
static void TraceInterrupt(void) VM_SECT5;
static Boolean TestInterrupt(void) VM_SECT5;
static void TestRadio(void) VM_SECT5;
static void Run(void) VM_SECT5;
static void Draw(void) VM_SECT5;

#define TEST_LINES   14
#define TEST_LINE    SCR_LINE
#define TEST_BYTES   64
#define RADIO_WAIT   (2 * SysTicksPerSecond())

static Char  gLines[TEST_LINES][TEST_LINE];
static UInt16 gCount;
static UInt8 gPattern[SB_FIFO_SIZE], gBack[TEST_BYTES];
static VmFrameDecoder gDecoder;

static void Add(const Char *s)
{
	if (gCount < TEST_LINES)
		StrNCopy(gLines[gCount++], s, TEST_LINE - 1);
	gLines[gCount - 1][TEST_LINE - 1] = 0;
	Draw();
}

/* StrPrintF's %lx prints zeros on the Visor */
static void Hex32(Char *out, UInt32 v)
{
	UInt8 b[4];

	b[0] = (UInt8)(v >> 24);
	b[1] = (UInt8)(v >> 16);
	b[2] = (UInt8)(v >> 8);
	b[3] = (UInt8)v;
	TxtHex(b, 4, out);
}

static Boolean TestSlot(void)
{
	UInt32 base = 0, size = 0;
	Char line[TEST_LINE], hex[10];

	switch (SbSlotState(&base, &size)) {
	case SB_SLOT_NONE:
		Add("No Springboard slot on this device.");
		return false;
	case SB_SLOT_EMPTY:
		Add("Slot: empty. Insert the module and Run.");
		return false;
	case SB_SLOT_NO_CS:
		Add("Slot: a module, but no chip selects.");
		return false;
	default:
		break;
	}
	Hex32(hex, base);
	StrPrintF(line, "Slot: CS0 at %s, %lu KB", hex, size / 1024);
	Add(line);
	return true;
}

/*
 * The flash first: it's on every address and data line, so it can name a bad
 * one. The UART doesn't depend on it, so a failure here doesn't end the test.
 */
static void TestFlash(void)
{
	UInt32 base = 0, size = 0, bad;
	UInt16 id[2];
	UInt8 b[4];
	Char line[TEST_LINE], hex[10];
	Boolean ok;

	if (SbSlotState(&base, &size) != SB_SLOT_READY)
		return;
	ok = SbFlashId(base, id);
	b[0] = (UInt8)(id[0] >> 8);
	b[1] = (UInt8)id[0];
	b[2] = (UInt8)(id[1] >> 8);
	b[3] = (UInt8)id[1];
	TxtHex(b, 4, hex);
	StrPrintF(line, "Flash ID: %s%s", hex, ok ? ", ok" : "");
	Add(line);
	if (!ok) {
		Add("Expected 000122DA. CS0*, OE*, WE*, JP2?");
		return;
	}
	switch (SbFlashTest(base, size, id, &bad)) {
	case SB_FLASH_OK:
		Add("Flash data and address lines: ok");
		break;
	case SB_FLASH_USED:
		Add("Flash lines: not tested, sector in use.");
		break;
	case SB_FLASH_DATA:
		ScrFlashLines(line, 'D', bad);
		Add(line);
		break;
	case SB_FLASH_ADDR:
		ScrFlashLines(line, 'A', bad);
		Add(line);
		break;
	case SB_FLASH_PROGRAM:
		Add("Flash: a word didn't program.");
		break;
	case SB_FLASH_ERASE:
		Add("Flash: the sector didn't erase.");
		break;
	default:
		Add("Flash lines: chip select too small.");
		break;
	}
}

static Boolean TestScratch(void)
{
	UInt8 got[2];
	Char line[TEST_LINE], hex[6];
	Boolean ok = SbProbe(got);

	TxtHex(got, 2, hex);
	StrPrintF(line, "UART scratch: 55AA read %s%s", hex, ok ? ", ok" : "");
	Add(line);
	if (!ok)
		Add("No answer from the UART (rev 2 board?).");
	return ok;
}

/* Once set up: 8N1, interrupt output on, nothing received, the transmitter idle. */
static Boolean TestUart(void)
{
	UInt8 r[3];
	Char line[TEST_LINE], hex[8];
	Boolean ok;

	SbUartInit();
	r[0] = SbReadReg(SB_LCR);
	r[1] = SbReadReg(SB_LSR);
	r[2] = SbReadReg(SB_MCR);
	ok = r[0] == SB_LCR_8N1 && (r[1] & (SB_LSR_THRE | SB_LSR_TEMT)) == (SB_LSR_THRE | SB_LSR_TEMT) &&
	     r[1] != SB_LSR_NONE && r[2] == SB_MCR_INT;
	TxtHex(r, 3, hex);
	StrPrintF(line, "UART: LCR LSR MCR %s%s", hex, ok ? ", ok" : "");
	Add(line);
	if (!ok)
		Add("Expected 036008.");
	return ok;
}

static Boolean TestLoopback(void)
{
	UInt16 got, wrong = 0, i;
	Char line[TEST_LINE];

	for (i = 0; i < SB_FIFO_SIZE; i++)
		gPattern[i] = (UInt8)(i * 37 + 1);
	got = SbLoopback(gPattern, SB_FIFO_SIZE, gBack);
	for (i = 0; i < got; i++)
		if (gBack[i] != gPattern[i])
			wrong++;
	if (got == SB_FIFO_SIZE && wrong == 0) {
		Add("Loopback: 16 bytes back, ok");
		return true;
	}
	StrPrintF(line, "Loopback: %u of 16 back, %u wrong", got, wrong);
	Add(line);
	return false;
}

/* DragonBall VZ registers, only ever read: interrupt mask and pending, and the port data bytes. */
#define CPU_IMR      0xFFFFF304UL
#define CPU_IPR      0xFFFFF310UL
#define CPU_PORTS    0xFFFFF401UL   /* A-G, 8 apart; then J, K and M from 0x439 */
#define TRACE_ROUNDS 16

static UInt32 CpuLong(UInt32 addr)
{
	return *(volatile UInt32 *)addr;
}

static void Snapshot(UInt8 *seen)
{
	UInt32 pending;
	UInt16 i;

	for (i = 0; i < SB_PIN_PORTS; i++)
		seen[i] = *(volatile UInt8 *)(CPU_PORTS + (UInt32)i * 8);
	pending = CpuLong(CPU_IPR);
	seen[SB_PIN_PORTS] = (UInt8)(pending >> 24);
	seen[SB_PIN_PORTS + 1] = (UInt8)(pending >> 16);
	seen[SB_PIN_PORTS + 2] = (UInt8)(pending >> 8);
	seen[SB_PIN_PORTS + 3] = (UInt8)pending;
}

/*
 * Where the interrupt stops. With it masked, the UART's is switched on and
 * off while the processor's inputs are read: if none follows, the signal
 * isn't getting there, and if one does, the fault is in the software. The
 * mask line shows which interrupt the OS opens for the slot.
 */
static void TraceInterrupt(void)
{
	UInt8 enable, seen[SB_PIN_BYTES], b[4], ier = SbReadReg(SB_IER);
	UInt16 i, k, bit, raised = 0;
	UInt32 shut, open;
	SbPins pins;
	Char line[TEST_LINE], hex[10], port;

	enable = false;
	HsCardAttrSet(hsCardSlot, hsCardAttrIntEnable, &enable);
	shut = CpuLong(CPU_IMR);
	SbWriteReg(SB_IER, 0);
	enable = true;
	HsCardAttrSet(hsCardSlot, hsCardAttrIntEnable, &enable);
	open = CpuLong(CPU_IMR);
	enable = false;
	HsCardAttrSet(hsCardSlot, hsCardAttrIntEnable, &enable);
	Hex32(hex, shut ^ open);
	StrPrintF(line, "Slot mask bit: %s", hex);
	Add(line);

	SbPinsReset(&pins);
	for (i = 0; i < TRACE_ROUNDS; i++) {
		SbWriteReg(SB_IER, 0);
		for (k = 0; k < 8; k++)
			(void)SbReadReg(SB_SCR);     /* time to settle */
		Snapshot(seen);
		SbPinsAdd(&pins, false, seen);
		SbWriteReg(SB_IER, SB_IER_THRE);
		for (k = 0; k < 8; k++)
			(void)SbReadReg(SB_SCR);
		Snapshot(seen);
		SbPinsAdd(&pins, true, seen);
		if (!(SbReadReg(SB_IIR) & SB_IIR_NONE))
			raised++;                    /* reading it also clears it */
	}
	SbWriteReg(SB_IER, ier);
	enable = true;
	HsCardAttrSet(hsCardSlot, hsCardAttrIntEnable, &enable);

	for (i = 0; i < 4; i++)
		b[i] = SbPinsFollow(&pins, SB_PIN_PORTS + i);
	TxtHex(b, 4, hex);
	if (SbPinsPort(&pins, &port, &bit))
		StrPrintF(line, "Pin %c%u follows, pending %s, %u/16", port, bit, hex, raised);
	else
		StrPrintF(line, "No pin follows, pending %s, %u/16", hex, raised);
	Add(line);
}

/*
 * Not in loopback: that also turns off the UART's interrupt output. Without
 * the interrupt the radio is still tried, by polling, so the two results
 * don't depend on each other.
 */
static Boolean TestInterrupt(void)
{
	if (SbTransportOpen() != errNone) {
		Add("Interrupt: the link wouldn't open.");
		return false;
	}
	switch (SbTransportIrqTest()) {
	case SB_IRQ_OK:
		Add("Interrupt: ok");
		return true;
	case SB_IRQ_LOST:
		Add("Interrupt: raised, but didn't arrive.");
		TraceInterrupt();
		break;
	case SB_IRQ_STUCK:
		Add("Interrupt: arrived, but the handler didn't end it.");
		break;
	case SB_IRQ_NONE:
		Add("Interrupt: the UART didn't raise it.");
		break;
	default:
		Add("Interrupt: the handler didn't install.");
		break;
	}
	SbTransportPoll();
	return true;
}

/* DEVICE_QUERY over the real UART: the radio's answer, nothing on the air. */
static void TestRadio(void)
{
	UInt8 frame[VM_HEADER_LEN + 2];
	UInt16 len = VmBuildDeviceQuery(frame, sizeof(frame)), n, i, total = 0;
	UInt32 until;
	VmDeviceInfo info;
	Err err;
	Char line[TEST_LINE];

	while (SbTransportRecv(gBack, TEST_BYTES, 0, &err))
		;
	VmDecoderReset(&gDecoder);
	if (SbTransportSend(frame, len) != errNone) {
		Add("Radio: sending stuck (TX FIFO).");
		return;
	}
	until = TimGetTicks() + RADIO_WAIT;
	while ((Int32)(until - TimGetTicks()) > 0) {
		n = SbTransportRecv(gBack, TEST_BYTES, until - TimGetTicks(), &err);
		total += n;
		for (i = 0; i < n; i++) {
			if (!VmDecoderFeed(&gDecoder, gBack[i]) || gDecoder.len == 0 ||
			    gDecoder.payload[0] != VM_RESP_DEVICE_INFO)
				continue;
			if (VmParseDeviceInfo(gDecoder.payload, gDecoder.len, &info)) {
				StrPrintF(line, "Radio: %s %s", info.manufacturer, info.version);
				Add(line);
			} else {
				Add("Radio: answered, but the reply didn't parse.");
			}
			return;
		}
	}
	if (total == 0) {
		Add("Radio: nothing received. Powered? D6, D7?");
		return;
	}
	StrPrintF(line, "Radio: %u bytes, but no answer in them", total);
	Add(line);
}

static void Run(void)
{
	gCount = 0;
	Draw();
	if (TransportGetPort() == VM_PORT_SBLORA && (SessionIsConnected() || SessionConnecting())) {
		Add("The Slot link is in use: Disconnect first.");
		return;
	}
	if (!TestSlot())
		return;
	TestFlash();
	if (!TestScratch() || !TestUart() || !TestLoopback())
		return;
	if (TestInterrupt())
		TestRadio();
	SbTransportClose();
	Add("Done.");
}

static void Draw(void)
{
	FontID old = FntSetFont(vmSmallFont);
	RectangleType r;
	Coord y = 18;
	UInt16 i;

	RctSetRectangle(&r, 0, 16, 160, 128);
	WinEraseRectangle(&r, 0);
	if (gCount == 0)
		DrawWrap("Testing...", 3, y, 154);
	for (i = 0; i < gCount; i++)
		y = DrawWrap(gLines[i], 3, y, 154);
	FntSetFont(old);
}

Boolean SbTestFormHandleEvent(EventType *event)
{
	FormType *form = FrmGetActiveForm();

	switch (event->eType) {
	case frmOpenEvent:
		FrmDrawForm(form);
		Run();
		return true;
	case frmUpdateEvent:
		if (event->data.frmUpdate.updateCode == frmRedrawUpdateCode) {
			FrmDrawForm(form);
			Draw();
		}
		return true;
	case ctlSelectEvent:
		if (event->data.ctlSelect.controlID == SbTestDoneButton) {
			FrmGotoForm(MainForm);
			return true;
		}
		if (event->data.ctlSelect.controlID == SbTestRunButton) {
			Run();
			return true;
		}
		break;
	default:
		break;
	}
	return false;
}
