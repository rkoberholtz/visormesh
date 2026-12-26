/*
 * For the SB-LoRa Test when the slot interrupt doesn't arrive: which of the
 * processor's inputs follow the module's IRQ*. The caller switches the
 * interrupt on and off and hands over a snapshot of the inputs each time; a
 * bit counts only if it's one way at every "on" and the other at every
 * "off", so timers and keys drop out. Pure C (tests/test_sbflash.c).
 */
#ifndef VM_SB_PINS_H
#define VM_SB_PINS_H

#include "sections.h"
#include "sb_uart.h"   /* UInt8, true and false on the host */

#define SB_PIN_PORTS  10                 /* ports A-G, J, K and M */
#define SB_PIN_BYTES  (SB_PIN_PORTS + 4) /* ... then the pending interrupts, high byte first */

typedef struct {
	UInt8   onSet[SB_PIN_BYTES], onClear[SB_PIN_BYTES];     /* bits always 1, always 0, while on */
	UInt8   offSet[SB_PIN_BYTES], offClear[SB_PIN_BYTES];   /* ... while off */
} SbPins;

void   SbPinsReset(SbPins *p) VM_SECT5;
void   SbPinsAdd(SbPins *p, Boolean on, const UInt8 seen[SB_PIN_BYTES]) VM_SECT5;
/* The bits of byte i that followed the interrupt. */
UInt8  SbPinsFollow(const SbPins *p, UInt16 i) VM_SECT5;
/* The first port bit that did: *port as its letter, *bit 0-7. Returns false if none. */
Boolean SbPinsPort(const SbPins *p, Char *port, UInt16 *bit) VM_SECT5;

#endif
