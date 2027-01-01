/*
 * Passwords of repeaters and rooms the user chose to remember, by the node's
 * full key. They're stored as typed, so anyone holding the Visor can log in
 * with them; HotSync doesn't copy the database (a full backup made with
 * another tool can), and they're never shown or logged. One is only replaced
 * or dropped by the user, or when its contact is removed.
 */
#ifndef VM_PASSWORDS_H
#define VM_PASSWORDS_H

#include <PalmOS.h>
#include "sections.h"
#include "protocol.h"

/* pw needs VM_NAME_SIZE. True if one is remembered; it can be empty (a guest's). */
Boolean PasswordGet(const UInt8 *pubKey, Char *pw) VM_SECT8;
Boolean PasswordPut(const UInt8 *pubKey, const Char *pw) VM_SECT8;
Boolean PasswordForget(const UInt8 *pubKey) VM_SECT8;
void    PasswordsClose(void) VM_SECT8;

#endif
