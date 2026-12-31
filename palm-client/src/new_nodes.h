/*
 * Nodes heard that the radio didn't add to its contacts: it was told not to
 * (auto_add.h), they're too far away, or its list is full. It reports each of
 * their adverts, so this also says which are the first. Kept until the app
 * closes. Pure C, tested in tests/test_new_nodes.c.
 */
#ifndef VM_NEW_NODES_H
#define VM_NEW_NODES_H

#include "protocol.h"
#include "sections.h"

#define VM_NEW_NODES_MAX  12      /* kept to add from, the latest heard */
#define VM_NEW_NODES_SEEN 64      /* remembered, by the start of their keys, as heard already */

/* Notes an advert; c's name is in the Visor's character set. True the first time a node is heard. */
Boolean NewNodesNote(const VmContact *c) VM_SECT5;
UInt16  NewNodesCount(void) VM_SECT5;
/* The i-th, latest heard first; NULL past the end. */
const VmContact *NewNodesGet(UInt16 i) VM_SECT5;
/* It's a contact now. */
void    NewNodesDrop(const UInt8 *pubKey) VM_SECT5;

#endif
