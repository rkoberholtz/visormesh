/*
 * Taking a message out of VisorMesh: its text to the clipboard, or a new memo
 * in Memo Pad with the text, who sent it, where and when.
 */
#ifndef VM_MSG_COPY_H
#define VM_MSG_COPY_H

#include <PalmOS.h>
#include "sections.h"

void MsgCopyText(UInt16 index) VM_SECT6;
/* Says that it was saved, or why not. */
void MsgSaveMemo(UInt16 index) VM_SECT6;

#endif
