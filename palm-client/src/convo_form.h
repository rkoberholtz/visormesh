#ifndef VM_CONVO_FORM_H
#define VM_CONVO_FORM_H

#include <PalmOS.h>
#include "sections.h"

Boolean ConvoFormHandleEvent(EventType *event);
/* Called on idle while the form is up (keeps the byte counter current). */
void    ConvoFormIdle(void);
/* Moves the playing song's playhead; label: its time changed too. */
void    ConvoSongMoved(Boolean label) VM_SECT2;

#endif
