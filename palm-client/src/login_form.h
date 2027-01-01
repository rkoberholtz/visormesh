/*
 * Logging in to a repeater or room: with its remembered password
 * (passwords.h) if there is one, else asking, with a box to remember it. A
 * remembered one that's refused is asked for again, and only changed once
 * the new one works.
 */
#ifndef VM_LOGIN_FORM_H
#define VM_LOGIN_FORM_H

#include <PalmOS.h>
#include "sections.h"
#include "protocol.h"
#include "app.h"

/* Says what went wrong itself. status shows progress; "" when it's over. */
Boolean LoginTo(const VmContact *c, AppStatusFn status) VM_SECT8;

#endif
