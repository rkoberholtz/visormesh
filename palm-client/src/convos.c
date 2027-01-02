#include <PalmOS.h>
#include "text_find.h"
#include "protocol.h"
#include "ui/glyphs.h"
#include "ui/text.h"
#include "channels.h"
#include "contacts.h"
#include "messages.h"
#include "mco_view.h"
#include "sq1_view.h"
#include "convos.h"
#include "mutes.h"
#include "pins.h"

/* In the second code segment: see sections.h for the rules. */
static void HexPrefix(const UInt8 *p, Char *out) VM_SECT2;
static Char ChannelMarker(const VmChannel *c) VM_SECT2;
static void ChannelDisplayName(const VmChannel *c, Char *out, UInt16 size) VM_SECT2;
static void AddSection(VmConvRow *rows, UInt16 *n, UInt16 max, const Char *label) VM_SECT2;
static VmConvRow *AddConv(VmConvRow *rows, UInt16 *n, UInt16 max, const VmConv *conv, Char marker, const Char *name) VM_SECT2;
static VmConvRow *FindRow(VmConvRow *rows, UInt16 n, const VmConv *conv) VM_SECT2;
static void SetPreview(VmConvRow *r, const VmMsgHeader *h) VM_SECT2;

static void HexPrefix(const UInt8 *p, Char *out)
{
	TxtHex(p, 4, out);
}

void ContactNameForPrefix(const UInt8 *prefix, Char *out, UInt16 size)
{
	VmContact c;

	if (ContactsFindByPrefix(prefix, &c)) {
		StrNCopy(out, c.name, size - 1);
		out[size - 1] = 0;
	} else if (size > 8) {
		HexPrefix(prefix, out);
	} else {
		out[0] = 0;
	}
}

/* Channel names: "#foo" shows as marker '#' + "foo"; slot 0 / Public as '@'; others are private. */
static Char ChannelMarker(const VmChannel *c)
{
	switch (ChannelKind(c)) {
	case VM_CHAN_HASHTAG: return '#';
	case VM_CHAN_PUBLIC:  return '@';
	default:              return GLYPH_LOCK;
	}
}

static void ChannelDisplayName(const VmChannel *c, Char *out, UInt16 size)
{
	const Char *n = c->name[0] == '#' ? c->name + 1 : c->name;

	if (!*n)
		StrPrintF(out, "Channel %u", c->idx);
	else {
		StrNCopy(out, n, size - 1);
		out[size - 1] = 0;
	}
}

void ConvName(const VmConv *conv, Char *out, UInt16 size)
{
	VmChannel c;

	if (conv->type == VM_CONV_DIRECT) {
		ContactNameForPrefix(conv->key, out, size);
	} else if (ChannelsFindSlot(conv->channel, &c)) {
		ChannelDisplayName(&c, out, size);
	} else {
		StrPrintF(out, "Channel %u", conv->channel);
	}
}

static void AddSection(VmConvRow *rows, UInt16 *n, UInt16 max, const Char *label)
{
	if (*n >= max)
		return;
	MemSet(&rows[*n], sizeof(VmConvRow), 0);
	rows[*n].kind = VM_ROW_SECTION;
	StrCopy(rows[*n].name, label);
	(*n)++;
}

static VmConvRow *AddConv(VmConvRow *rows, UInt16 *n, UInt16 max, const VmConv *conv, Char marker,
                          const Char *name)
{
	VmConvRow *r;

	if (*n >= max)
		return NULL;
	r = &rows[(*n)++];
	MemSet(r, sizeof(VmConvRow), 0);
	r->kind = VM_ROW_CONV;
	r->conv = *conv;
	r->marker = marker;
	StrNCopy(r->name, name, VM_NAME_SIZE - 1);
	return r;
}

static VmConvRow *FindRow(VmConvRow *rows, UInt16 n, const VmConv *conv)
{
	UInt16 i;

	for (i = 0; i < n; i++)
		if (rows[i].kind == VM_ROW_CONV && ConvEqual(&rows[i].conv, conv))
			return &rows[i];
	return NULL;
}

static void SetPreview(VmConvRow *r, const VmMsgHeader *h)
{
	const Char *text = (const Char *)(h + 1), *label;
	UInt16 len = 0;

	if (h->dir == VM_DIR_OUT) {
		r->preview[0] = GLYPH_SELF;
		r->preview[1] = ' ';
		len = 2;
	}
	label = McoViewLabel(text, h->textLen);       /* a picture: its name, not its Base91 */
	if (!label && Sq1ViewKind(text, h->textLen) == SQ1_ONLY)
		label = "[song]";                          /* a song likewise */
	/* not who sent it: there's room for a dozen characters, and names took them all */
	StrNCopy(r->preview + len, label ? label : text + TextAfterMentions(text, h->textLen), VM_PREVIEW_LEN - 1 - len);
	r->preview[VM_PREVIEW_LEN - 1] = 0;
	for (len = 0; r->preview[len]; len++)        /* one line: breaks become spaces */
		if (r->preview[len] == '\n' || r->preview[len] == '\r')
			r->preview[len] = ' ';
}

UInt16 ConvosBuild(VmConvRow *rows, UInt16 max)
{
	VmChannel ch;
	VmContact ct;
	VmConv conv;
	VmConvRow *r, tmp;
	UInt16 n = 0, i, j, directStart, count, pass;
	Char name[VM_NAME_SIZE];

	ChannelsOpen();
	ContactsOpen();
	MessagesOpen();

	AddSection(rows, &n, max, "Channels");
	count = ChannelsCount();
	for (i = 0; i < count; i++) {
		if (!ChannelsGet(i, &ch))
			continue;
		MemSet(&conv, sizeof(conv), 0);
		conv.type = VM_CONV_CHANNEL;
		conv.channel = ch.idx;
		ChannelDisplayName(&ch, name, sizeof(name));
		r = AddConv(rows, &n, max, &conv, ChannelMarker(&ch), name);
		if (r) {
			r->muted = ChannelMuted(&ch);
			r->pinned = Pinned(VM_CONV_CHANNEL, ch.secret);
		}
	}

	AddSection(rows, &n, max, "Direct");
	directStart = n;
	/*
	 * One pass over the messages, newest first: the first of a conversation is
	 * its preview. This comes before the contacts, so with more of them than
	 * rows, the conversations are what's listed.
	 */
	for (i = MessagesCount(); i > 0; i--) {
		const VmMsgHeader *h = MessagesLock(i - 1);

		if (!h)
			continue;
		r = FindRow(rows, n, &h->conv);
		if (!r && h->conv.type == VM_CONV_DIRECT && n < max) {
			ContactNameForPrefix(h->conv.key, name, sizeof(name));
			r = AddConv(rows, &n, max, &h->conv, GLYPH_COMPANION, name);     /* has history */
		}
		if (r) {
			if (h->received > r->last) {
				r->last = h->received;
				SetPreview(r, h);
			}
			if (h->unread)
				r->unread++;
			if (h->unread == VM_UNREAD_MENTION)
				r->mention = true;
			/* only the newest outgoing message counts: a later send that worked clears it */
			if (h->dir == VM_DIR_OUT && h->received > r->lastOut) {
				r->lastOut = h->received;
				r->failed = h->status == VM_ST_FAILED;
				r->waiting = h->status == VM_ST_WAITING;
			}
		}
		MessagesRelease(i - 1);
	}

	/* the people without messages, as far as there's room: the pinned, then the rest in Contacts' order */
	count = ContactsCount();
	for (pass = 0; pass < 2; pass++) {
		for (i = 0; i < count && n < max; i++) {
			if (!ContactsGet(i, &ct) || ct.type != VM_ADV_TYPE_CHAT || Pinned(VM_CONV_DIRECT, ct.pubKey) != (pass == 0))
				continue;
			MemSet(&conv, sizeof(conv), 0);
			conv.type = VM_CONV_DIRECT;
			MemMove(conv.key, ct.pubKey, 6);
			if (!FindRow(rows, n, &conv))
				AddConv(rows, &n, max, &conv, GLYPH_UNKNOWN, ct.name);
		}
	}

	for (i = directStart; i < n; i++)
		rows[i].pinned = Pinned(VM_CONV_DIRECT, rows[i].conv.key);
	/* direct: most recent first; those without messages keep their (alphabetical) order */
	for (i = directStart + 1; i < n; i++) {
		tmp = rows[i];
		for (j = i; j > directStart && rows[j - 1].last < tmp.last; j--)
			rows[j] = rows[j - 1];
		rows[j] = tmp;
	}
	return PinsGroup(rows, n, max);
}

UInt16 ConvosUnread(const VmConvRow *rows, UInt16 n)
{
	UInt16 i, total = 0;

	for (i = 0; i < n; i++)
		if (!rows[i].muted)
			total += rows[i].unread;
	return total;
}
