/*
 * The Visor's own Find: lists the stored messages with a word starting with
 * the text, or a sender's name with one, newest first. The launch has no
 * globals unless VisorMesh is the app in front, so this stays in the first
 * segment and uses none. Tapping a result brings sysAppLaunchCmdGoTo, whose
 * matchCustom is the message's unique ID (search_form.h opens it).
 */
#ifndef VM_SYS_FIND_H
#define VM_SYS_FIND_H

#include <PalmOS.h>

void SysFind(FindParamsPtr p);

#endif
