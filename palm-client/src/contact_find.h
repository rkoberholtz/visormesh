/*
 * Narrowing the contact list: by type, and by text anywhere in the name,
 * upper or lower case alike (accented letters too). Pure C, tested in
 * tests/test_contact_find.c.
 */
#ifndef VM_CONTACT_FIND_H
#define VM_CONTACT_FIND_H

#include "protocol.h"
#include "sections.h"

#define VM_FIND_ANY  0      /* every type; otherwise a VM_ADV_TYPE_* */

/* name and find are in the Visor's character set. An empty find matches every name. */
Boolean ContactMatches(const Char *name, UInt8 type, const Char *find, UInt8 wantType) VM_SECT3;

#endif
