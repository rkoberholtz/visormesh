/*
 * Byte-stream link to the companion radio. One implementation per transport:
 *   transport_srm.c  Serial Manager: the cradle serial port, or the Visor's
 *                    USB data port bridged to a radio by tools/visor_bridge.py
 *   transport_sb.c   SB-LoRa Springboard module (rev 2) via its UART; picked
 *                    with VM_PORT_SBLORA, which transport_srm.c hands over
 */
#ifndef VM_TRANSPORT_H
#define VM_TRANSPORT_H

#include <PalmOS.h>

/* Serial Manager ports (see the Ports screen for what a device has). */
#define VM_PORT_SERIAL  serPortCradlePort
#define VM_PORT_USB     'HsUd'      /* Handspring "USB" driver: the Visor's GENERIC USB port */
#define VM_PORT_SBLORA  'SbLo'      /* not a Serial Manager port: transport_sb.c */

#define vmErrNoModule   (appErrorClass | 6)   /* no SB-LoRa module answered (session.h has 1-5, 7 and 8) */
#define vmErrPartSent   (appErrorClass | 9)   /* the link stopped part way through a frame */

void   TransportSetPort(UInt32 port);   /* takes effect on the next TransportOpen */
UInt32 TransportGetPort(void);

Err    TransportOpen(void);
void   TransportClose(void);
/*
 * serErrTimeOut means nothing was sent (USB host away, TX FIFO stuck), so
 * the frame can be sent again; vmErrPartSent means some of it went.
 */
Err    TransportSend(const UInt8 *buf, UInt16 len);
/* One attempt, and none over USB while the host isn't reading: for a reconnect that mustn't hold up the app. */
Err    TransportSendOnce(const UInt8 *buf, UInt16 len);

/*
 * Waits up to timeoutTicks for data, then returns whatever is available,
 * up to max bytes. Returns 0 on timeout.
 */
UInt16 TransportRecv(UInt8 *buf, UInt16 max, Int32 timeoutTicks, Err *errP);
/*
 * What the Slot link has lost since it was opened: UART overruns, and bytes
 * dropped with the buffer full. Frames have no checksum, so a change means
 * whatever arrived meanwhile can't be trusted. Always 0 on the other ports.
 */
void   TransportLost(UInt16 *uart, UInt16 *ring);

Err    SbTransportOpen(void);
void   SbTransportClose(void);
Err    SbTransportSend(const UInt8 *buf, UInt16 len);
UInt16 SbTransportRecv(UInt8 *buf, UInt16 max, Int32 timeoutTicks, Err *errP);
void   SbTransportLost(UInt16 *uart, UInt16 *ring);
/* Whether receiving is interrupt-driven (the slot handler installed) rather than polled. */
Boolean SbTransportIrq(void);
/*
 * For the module self-test, with the link open: has the UART raise an
 * interrupt (TX empty: nothing is sent) and sees whether the handler ran.
 */
#define SB_IRQ_OK       0
#define SB_IRQ_LOST     1   /* the UART has one pending, but the handler never ran */
#define SB_IRQ_NONE     2   /* the UART never raised it */
#define SB_IRQ_STUCK    4   /* the handler ran but didn't end it */
#define SB_IRQ_POLLING  3   /* no handler installed */
UInt8  SbTransportIrqTest(void);
/* Takes the handler out, so receiving polls until the link is next opened. */
void   SbTransportPoll(void);

/*
 * What's in the Springboard slot, without touching the bus. With
 * SB_SLOT_READY, base and size are the module's chip selects, and the UART
 * driver uses them.
 */
/*
 * Waking for messages while the app is closed: on, leaves the slot interrupt
 * handler running on its own so a
 * waiting message sets the app's alarm at once; off removes it. The app
 * calls it as it closes, and the closed-app check as it ends. Opening the
 * link removes it.
 */
void   SbWakeArm(Boolean on);

#define SB_SLOT_NONE   0   /* not a Handspring device */
#define SB_SLOT_EMPTY  1
#define SB_SLOT_NO_CS  2   /* a module, but the OS gave no chip-select window */
#define SB_SLOT_READY  3
UInt8  SbSlotState(UInt32 *base, UInt32 *size);

#endif
