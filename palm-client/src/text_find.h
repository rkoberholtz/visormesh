/*
 * Finding text in names and messages: anywhere, upper or lower case alike
 * (accented letters too), in the Visor's character set. Pure C, tested in
 * tests/test_text_find.c.
 */
#ifndef VM_TEXT_FIND_H
#define VM_TEXT_FIND_H

#include "protocol.h"
#include "sections.h"

#define TEXT_NOT_FOUND 0xFFFF

/* Where find first is in s, or TEXT_NOT_FOUND. An empty find is found at 0. */
UInt16 TextFind(const Char *s, UInt16 len, const Char *find) VM_SECT3;

/*
 * Where a message's own words start, past the "@[Name] " it opens with; 0 if
 * that's all there is.
 */
UInt16 TextAfterMentions(const Char *s, UInt16 len) VM_SECT3;

/*
 * Where a message's readable text starts: past a picture's or song's code
 * ("im3:...", "sq1:..."), whose letters would match at random. len if there's
 * nothing else. In the first segment: the launch for the Visor's Find uses it.
 */
UInt16 TextReadable(const Char *s, UInt16 len);

/*
 * One line of s for a list of results, with the match at pos (0 for none)
 * among its first characters: from the start, or from a little before the
 * match after an ellipsis. Line breaks become spaces.
 */
#define TEXT_SNIPPET 48
void   TextSnippet(Char *out, const Char *s, UInt16 len, UInt16 pos) VM_SECT3;

#endif
