/*
 * SB-LoRa Springboard module, rev 2: the TL16C2550 UART (channel A) on
 * csSlot1 (hardware/sb-lora/rev2/design-notes.md, "Radio link"). Rev 1's SC16IS740 behind
 * bus SPI isn't supported any more.
 *
 * The UART's A0-A2 are the slot's A1-A3 and its data is on D0-D7, so register
 * r is the low byte of the 16-bit word at csSlot1 + 2r. Each access is one
 * bus cycle, so the interrupt handler and the app need no lock between them.
 *
 * From the datasheet (TI SLWS161E), where it differs from other 16550s:
 * - No sleep mode: IER bits 4-7 are always 0, and it draws up to 4 mA for as
 *   long as the slot is powered.
 * - Its register map has no EFR. Never write LCR = 0xBF: here that's only the
 *   divisor latch and a break on TX.
 * - No FIFO level registers: LSR says "a byte is there" and "TX is empty".
 * - INT floats until MCR bit 3 is set (R5 on the board pulls it low).
 * - Reading IIR clears the THR empty interrupt, which SbIrq holds IRQ* with,
 *   so only the self-test reads it (SbTransportIrqTest).
 *
 * Plain C, so it also builds on the host, where tests/test_sblora.c supplies
 * SimBusRead() and SimBusWrite(), a simulated module, and stand-ins for the
 * two Handspring calls the interrupt handler makes.
 *
 * The functions without VM_SECT3 (SbCoreStart to SbCoreEnd in sb_uart.c) are
 * the interrupt-context core. They use only the SbRing they're given, make
 * no calls outside the block except system traps, and sit together in the
 * first segment, so transport_sb.c can copy the block into memory that
 * outlives the app (SbWakeArm) and run it while the app is closed.
 * tools/check_sections.py fails the build if the block refers outside itself.
 */
#ifndef VM_SB_UART_H
#define VM_SB_UART_H

#include "protocol.h"   /* UInt8 etc. on the host */

/*
 * csSlot0 base and the default 16 MB chip-select size (Springboard Dev Guide
 * §2.1). Used until SbSetBase(); on the Visor, transport_sb.c passes what
 * HsCardAttrGet reports.
 */
#define SB_CS0_BASE  0x28000000UL
#define SB_CS_SIZE   0x01000000UL

/* Registers. DLL and DLM need LCR bit 7. */
#define SB_RBR       0   /* read */
#define SB_THR       0   /* write */
#define SB_IER       1
#define SB_FCR       2   /* write */
#define SB_IIR       2   /* read */
#define SB_LCR       3
#define SB_MCR       4
#define SB_LSR       5
#define SB_SCR       7
#define SB_DLL       0
#define SB_DLM       1

#define SB_FIFO_SIZE 16
#define SB_IER_RX    0x01   /* interrupt on RX data (trigger level, or a pause) */
#define SB_IER_THRE  0x02   /* interrupt while the TX FIFO is empty, i.e. at once */
#define SB_LCR_8N1   0x03
#define SB_LCR_DLAB  0x80
/*
 * FIFOs on and emptied, RX trigger at 4 bytes: 12 more fit, about 1 ms at
 * 115200, before the handler has to have run.
 */
#define SB_FCR_INIT  0x47
#define SB_MCR_INT   0x08   /* INT driven */
#define SB_MCR_LOOP  0x10   /* TX goes straight to RX inside the chip */
#define SB_IIR_NONE  0x01   /* no interrupt pending */
#define SB_LSR_DR    0x01   /* a received byte is waiting */
#define SB_LSR_OE    0x02   /* overrun: bytes were lost */
#define SB_LSR_THRE  0x20   /* the TX FIFO is empty */
#define SB_LSR_TEMT  0x40   /* ... and so is the shift register */
/* All ones is an undriven bus: with parity off, a real LSR never has bit 2 set. */
#define SB_LSR_NONE  0xFF

/* The most one SbDrainRx call reads, so a fault on the bus can't trap the interrupt handler. */
#define SB_DRAIN_MAX 64

/* The radio's PUSH_MSG_WAITING frame: '>', length 1 (LE), code 0x83. */
#define SB_WAITING_LEN 4

/* Ticks the Visor stays awake after a wake, for the app to sync (100 a second). */
#define SB_AWAKE_TICKS 1000

/* The handlers' 32-bit parameter (a pointer); pointer-sized on the host. */
#ifdef __palmos__
typedef UInt32 SbParam;
#else
#include <stdint.h>
typedef uintptr_t SbParam;
#endif

/*
 * Received bytes, filled by the interrupt handler (SbDrainRx) and read by the
 * app. head is only written by the handler and tail only by the app, so the
 * two need no locking (16-bit writes are atomic on the 68k).
 */
#define SB_RING_SIZE 8192   /* a power of two: about 700 ms at 115200, since nothing can pause the radio */
typedef struct {
	UInt32           uart;      /* the UART's address (a copy, so the handler needs no globals) */
	volatile UInt16  head;
	volatile UInt16  tail;
	volatile UInt16  lostUart;  /* times the UART overran: the handler ran too late */
	volatile UInt16  lostRing;  /* bytes dropped with buf full: the app read too late */
	/* Waking for a new message (SbIrq) */
	UInt8            ier;       /* the IER to keep: SB_IER_RX, or 0 after a low-voltage shutdown */
	UInt8            match;     /* bytes of a PUSH_MSG_WAITING frame seen so far */
	volatile Boolean waiting;   /* one arrived: wake the Visor */
	Boolean          woke;      /* the Visor was asleep and SbIrq woke it */
	Boolean          resident;  /* the app is closed: post a card event to start the check */
	volatile UInt16  calls;     /* how many times SbIrq ran */
	volatile UInt16  wakes;     /* how many times it woke for a message */
	UInt16           appCard;   /* the app, for SbWakeEvt's alarm */
	Char             appName[32];
	UInt8            buf[SB_RING_SIZE];
} SbRing;

/* csSlot0's address and the size of each chip select; the UART is at csSlot1, right after csSlot0. */
void    SbSetBase(UInt32 cs0, UInt32 csSize) VM_SECT3;

/* The UART's address, to put in an SbRing. */
UInt32  SbUartBase(void) VM_SECT3;

/*
 * Finds the UART by writing 0x55 then 0xAA to its scratch register; got[] is
 * what read back. Turns its interrupts off. Returns whether both matched.
 */
Boolean SbProbe(UInt8 got[2]) VM_SECT3;

/*
 * 115200 8N1 (14.7456 MHz crystal, divisor 8), FIFOs on and empty, INT driven
 * but every interrupt off. Sets every register it relies on, since the chip
 * has no software reset.
 */
void    SbUartInit(void) VM_SECT3;

/* Stops the UART interrupting, for when the link is closed. It keeps drawing its current: there's no sleep mode. */
void    SbUartQuiet(void) VM_SECT3;

/*
 * Internal loopback (needs SbUartInit first): sends n bytes (at most a FIFO's
 * worth) with the chip's TX looped to its RX, reads back what arrives into
 * in[] and turns loopback off again. Returns how many came back.
 */
UInt16  SbLoopback(const UInt8 *out, UInt16 n, UInt8 *in) VM_SECT3;

/* Writes what fits now and returns how much: up to a FIFO's worth once the TX FIFO is empty, otherwise 0. */
UInt16  SbWriteSome(const UInt8 *buf, UInt16 n) VM_SECT3;

/* Reads what has arrived, up to max bytes, without the interrupt handler. */
UInt16  SbReadSome(UInt8 *buf, UInt16 max) VM_SECT3;

UInt8   SbReadReg(UInt8 reg) VM_SECT3;
void    SbWriteReg(UInt8 reg, UInt8 val) VM_SECT3;

/*
 * Moves what's in the RX FIFO into r, up to SB_DRAIN_MAX bytes; if more is
 * left, the UART interrupts again. Safe in the slot interrupt handler,
 * even before the system is awake: it uses only r and plain bus reads, and
 * it's in the first segment (no VM_SECT3) so calling it needs no A5.
 */
void    SbDrainRx(SbRing *r);

/*
 * The slot interrupt handler, open app and closed alike: drains the RX FIFO
 * into r and, when a PUSH_MSG_WAITING frame went by, wakes the Visor. As the
 * Springboard guide says, it does that by keeping IRQ* asserted (the THR
 * empty interrupt) and setting *sysAwakeP; once the system is up it's called
 * again, releases IRQ* and keeps the Visor awake SB_AWAKE_TICKS (screen
 * off). With r->resident it also posts a card event for SbWakeEvt.
 */
void    SbIrq(SbParam cardParam, Boolean *sysAwakeP);

/*
 * The card event handler while the app is closed: sets the app's alarm for
 * now, so the closed-app check (bgcheck.c) connects, syncs and alerts. With
 * the battery at the OS's warning level it turns the wake off instead.
 */
Boolean SbWakeEvt(SbParam cardParam, UInt16 evtNum, UInt16 evtParam);

/*
 * The slot power handler. On a low-voltage shutdown it stops the chip
 * interrupting, so the module can't keep waking a Visor whose batteries are
 * failing (the board doesn't use LOWBAT*, as the Springboard guide would
 * have it). The Neo's OS never reports that reason, so SbWakeEvt and
 * BgArmWake also check the battery themselves.
 */
#define SB_PWR_LOW_VOLTAGE 1
void    SbPwr(SbParam cardParam, Boolean sleep, UInt16 reason);

/* The ends of the block SbWakeArm copies. */
void    SbCoreStart(void);
void    SbCoreEnd(void);

#ifdef __palmos__
#define SB_BUS_READ(addr)       (*(volatile UInt16 *)(addr))
#define SB_BUS_WRITE(addr, val) (*(volatile UInt16 *)(addr) = (val))
#else
UInt16 SimBusRead(UInt32 addr);
void   SimBusWrite(UInt32 addr, UInt16 val);
#define SB_BUS_READ(addr)       SimBusRead(addr)
#define SB_BUS_WRITE(addr, val) SimBusWrite(addr, val)
#ifndef true
#define true  1
#define false 0
#endif
typedef UInt16 Err;
#define hsCardSlot 1
/* supplied by the test */
Err HsCardEventPost(UInt16 cardNo, UInt16 evtNum, UInt16 evtParam);
Err HsEvtResetAutoOffTimer(Int32 stayAwakeTicks, Boolean userOn);
#endif

#endif
