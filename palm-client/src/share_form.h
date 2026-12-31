/*
 * Telemetry sharing: who the radio answers a telemetry request from. The
 * radio-wide dialog sets Nobody / Contacts I allow / Everyone for each kind
 * (base: battery and temperature; location; environment sensors); the
 * contact dialog sets which kinds one contact is allowed, for the kinds set
 * to "Contacts I allow". Both are modal dialogs over the screen in front and
 * need a connected radio; both write the radio's saved settings, nothing
 * goes out on the mesh.
 */
#ifndef VM_SHARE_FORM_H
#define VM_SHARE_FORM_H

#include <PalmOS.h>
#include "sections.h"   /* this module is in the sixth code segment */
#include "protocol.h"

void    ShareRadioDialog(void) VM_SECT6;
/* True if the contact's permissions changed (c is then re-read from the radio). */
Boolean ShareContactDialog(VmContact *c) VM_SECT6;
/*
 * Sets the flags in mask (VM_SHARE_*, VM_CONTACT_FAVOURITE) of a contact on
 * the radio to bits. True if it did (c is then re-read); says why if not.
 */
Boolean ContactSetFlags(VmContact *c, UInt8 mask, UInt8 bits) VM_SECT6;

#endif
