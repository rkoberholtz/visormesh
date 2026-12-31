/*
 * The right end of a form's title bar: the radio's battery (battery.h), then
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
 * battery to its left once it's known.
 */
void    TitleConnState(const Char *prefix) VM_SECT3;
/* The left edge of what's drawn there now (160: nothing). */
Coord   TitleStatusLeft(void) VM_SECT3;
/* A tap on it while offline: queues Options > Connect. */
Boolean TitleStatusTapped(const EventType *event) VM_SECT3;
/*
 * Cuts title with an ellipsis so its tab ends before "connecting", which is
 * wider than the battery and "online"; returns where the tab ends.
 */
Coord   TitleFit(Char *title) VM_SECT3;

#endif
