/*
 * The right end of a form's title bar: an @ on black while a mention of us is
 * unread somewhere (MessagesMention), the radio's battery (battery.h), then
 * the connection state ("online",
 * "offline", "connecting" during a reconnect in steps, "Connecting..." during
 * one in one go), drawn in the UI font. Tapping
 * it while offline is the same as Options > Connect. Call TitleStatusReset
 * when the form opens.
 */
#ifndef VM_TITLE_H
#define VM_TITLE_H

#include <PalmOS.h>
#include "../sections.h"

void    TitleStatusReset(void) VM_SECT3;
/* Draws text there, erasing back to where the previous text started. */
void    TitleStatus(const Char *text) VM_SECT3;
/*
 * "online", "connecting" or "offline", after prefix (may be empty), with the
 * battery to its left once it's known, and the @ left of that.
 */
void    TitleConnState(const Char *prefix) VM_SECT3;
/* The left edge of what's drawn there now (160: nothing). */
Coord   TitleStatusLeft(void) VM_SECT3;
/* A tap on it while offline: queues Options > Connect. */
Boolean TitleStatusTapped(const EventType *event) VM_SECT3;
/*
 * A name as the form's title, its emoji included: cut with an ellipsis to fit
 * the screen, or with status so its tab ends before the @ and "connecting",
 * which is wider than the battery and "online". Returns where the tab ends. Call it
 * when the form opens, and TitleNameDraw each time the form has been drawn.
 */
Coord   TitleName(FormType *form, const Char *name, Boolean status) VM_SECT3;
/* The name's emoji, which the system can't draw; with text, the title itself first. */
void    TitleNameDraw(FormType *form, Boolean text) VM_SECT3;

#endif
