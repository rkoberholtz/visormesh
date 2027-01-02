/* Host-side tests for Home's conversation list (src/convos.c, src/pins.c). Run with `make test`. */
#include <PalmOS.h>
#include <stdlib.h>
#include "ui/glyphs.h"
#include "../src/convos.h"
#include "../src/fresh.h"
#include "../src/channels.h"
#include "../src/contacts.h"
#include "../src/mutes.h"
#include "../src/pins.h"
#include "../src/mco_view.h"
#include "../src/sq1_view.h"

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } \
} while (0)

#define ROWS 64

typedef struct {
	VmMsgHeader h;
	Char text[24];        /* straight after the header, as stored */
	UInt32 id;
} Msg;

static VmContact  gContacts[300];
static UInt16     gContactN, gChannelN, gMsgN;
static Msg        gMsgs[500];
static VmConvRow  gRows[ROWS + 1];      /* one past the end, to see it's left alone */
static UInt32     gLookups, gLastId;

/* ---- what convos.c and pins.c call ---- */

Int16  PrefGetAppPreferences(UInt32 creator, UInt16 id, void *p, UInt16 *size, Boolean saved)
{
	(void)creator; (void)id; (void)p; (void)size; (void)saved;
	return noPreferenceFound;
}
void   PrefSetAppPreferences(UInt32 creator, UInt16 id, Int16 version, void *p, UInt16 size, Boolean saved)
{
	(void)creator; (void)id; (void)version; (void)p; (void)size; (void)saved;
}
UInt16 FrmCustomAlert(UInt16 id, const Char *a, const Char *b, const Char *c)
{
	(void)id; (void)a; (void)b; (void)c;
	return 0;
}
Err     ChannelsOpen(void) { return errNone; }
UInt16  ChannelsCount(void) { return gChannelN; }
Boolean ChannelsGet(UInt16 i, VmChannel *out)
{
	memset(out, 0, sizeof(*out));
	out->idx = (UInt8)i;
	out->secret[0] = (UInt8)(i + 1);
	sprintf(out->name, "#chan%d", i);
	return i < gChannelN;
}
Boolean ChannelsFindSlot(UInt8 slot, VmChannel *out) { return ChannelsGet(slot, out); }
UInt8   ChannelKind(const VmChannel *c) { (void)c; return VM_CHAN_HASHTAG; }
Boolean ChannelMuted(const VmChannel *c) { (void)c; return 0; }
Err     ContactsOpen(void) { return errNone; }
UInt16  ContactsCount(void) { return gContactN; }
Boolean ContactsGet(UInt16 i, VmContact *out)
{
	if (i >= gContactN)
		return 0;
	*out = gContacts[i];
	return 1;
}
Boolean ContactsFindByPrefix(const UInt8 *prefix6, VmContact *out)
{
	UInt16 i;

	gLookups++;
	for (i = 0; i < gContactN; i++)
		if (memcmp(gContacts[i].pubKey, prefix6, 6) == 0)
			return ContactsGet(i, out);
	return 0;
}
Err     MessagesOpen(void) { return errNone; }
UInt16  MessagesCount(void) { return gMsgN; }
const VmMsgHeader *MessagesLock(UInt16 i) { return i < gMsgN ? &gMsgs[i].h : 0; }
void    MessagesRelease(UInt16 i) { (void)i; }
UInt32  MessagesUniqueId(UInt16 i) { return gMsgs[i].id; }
Boolean ConvEqual(const VmConv *a, const VmConv *b)
{
	if (a->type != b->type)
		return 0;
	return a->type == VM_CONV_CHANNEL ? a->channel == b->channel : memcmp(a->key, b->key, 6) == 0;
}
const Char *McoViewLabel(const Char *text, UInt16 len) { (void)text; (void)len; return 0; }
UInt8   Sq1ViewKind(const Char *text, UInt16 len) { (void)text; (void)len; return SQ1_NONE; }

/* ---- */

/* n people, "p000" on, in the order Contacts has them. */
static void People(UInt16 n)
{
	UInt16 i;

	memset(gContacts, 0, sizeof(gContacts));
	for (i = 0; i < n; i++) {
		gContacts[i].type = VM_ADV_TYPE_CHAT;
		gContacts[i].pubKey[0] = (UInt8)(i >> 8);
		gContacts[i].pubKey[1] = (UInt8)i;
		gContacts[i].pubKey[2] = 9;
		sprintf(gContacts[i].name, "p%03d", i);
	}
	gContactN = n;
	gMsgN = 0;
}

static Msg *Dm(UInt16 person, UInt32 when, Boolean out, const char *text)
{
	Msg *m = &gMsgs[gMsgN++];

	memset(m, 0, sizeof(*m));
	m->id = ++gLastId;
	m->h.conv.type = VM_CONV_DIRECT;
	m->h.conv.key[0] = (UInt8)(person >> 8);
	m->h.conv.key[1] = (UInt8)person;
	m->h.conv.key[2] = 9;
	m->h.dir = out ? VM_DIR_OUT : VM_DIR_IN;
	m->h.unread = !out;
	m->h.received = when;
	m->h.textLen = (UInt16)strlen(text);
	strcpy(m->text, text);
	return m;
}

static const VmConvRow *Row(UInt16 n, const char *name)
{
	UInt16 i;

	for (i = 0; i < n; i++)
		if (gRows[i].kind == VM_ROW_CONV && strcmp(gRows[i].name, name) == 0)
			return &gRows[i];
	return 0;
}

static UInt16 Build(void)
{
	UInt16 n;

	memset(gRows, 0x5A, sizeof(gRows));
	gLookups = 0;
	n = ConvosBuild(gRows, ROWS);
	CHECK(n <= ROWS && gRows[ROWS].kind == 0x5A);
	return n;
}

int main(void)
{
	UInt16 n, i;
	Msg *m;
	const VmConvRow *r;
	UInt8 id[6] = { 0, 180, 9 };

	gChannelN = 3;
	/* few people: channels, then those with messages, latest first, then the rest in Contacts' order */
	People(4);
	gContacts[1].type = VM_ADV_TYPE_REPEATER;
	Dm(3, 100, 0, "first");
	Dm(0, 200, 0, "hello");
	m = Dm(3, 300, 1, "answer");
	m->h.status = VM_ST_FAILED;
	Dm(77, 250, 0, "who");
	n = Build();
	CHECK(n == 9);
	CHECK(gRows[0].kind == VM_ROW_SECTION && strcmp(gRows[0].name, "Channels") == 0);
	CHECK(gRows[4].kind == VM_ROW_SECTION && strcmp(gRows[4].name, "Direct") == 0);
	CHECK(strcmp(gRows[5].name, "p003") == 0 && gRows[5].unread == 1 && gRows[5].failed && gRows[5].last == 300);
	CHECK(gRows[5].preview[0] == GLYPH_SELF && strcmp(gRows[5].preview + 1, " answer") == 0);
	CHECK(strncmp(gRows[6].name, "004d09", 6) == 0);        /* not a contact: the start of its key */
	CHECK(strcmp(gRows[7].name, "p000") == 0 && strcmp(gRows[7].preview, "hello") == 0);
	CHECK(strcmp(gRows[8].name, "p002") == 0 && gRows[8].last == 0);
	/* a channel's preview is what was said: not who said it, nor who to */
	m = Dm(0, 260, 0, "@[Al] go bird");
	strcpy(m->h.sender, "WatertightMesh");
	Build();
	CHECK((r = Row(n, "p000")) != 0 && strcmp(r->preview, "go bird") == 0);
	/* a later send that worked clears the mark; of two in one second, the one stored later shows */
	Dm(3, 400, 1, "again");
	Dm(3, 400, 1, "and again");
	n = Build();
	CHECK(!gRows[5].failed && gRows[5].preview[0] == GLYPH_SELF && strcmp(gRows[5].preview + 1, " and again") == 0);

	/* more people than rows: a conversation far down Contacts is still listed, and once */
	People(208);
	for (i = 0; i < 40; i++)
		Dm(200, 1000 + i, 0, "psst");
	n = Build();
	r = Row(n, "p200");
	CHECK(r && r->unread == 40 && r->last == 1039);
	CHECK(r == &gRows[5]);
	CHECK(n == ROWS && Row(n, "p000") && !Row(n, "p207"));
	CHECK(gLookups < 5);                                    /* not one search of Contacts a message */
	for (i = 5, r = 0; i < n; i++)
		if (strcmp(gRows[i].name, "p200") == 0) {
			CHECK(!r);
			r = &gRows[i];
		}
	/* pinned, without messages: kept too */
	CHECK(PinToggle(VM_CONV_DIRECT, id));
	n = Build();
	CHECK(n == ROWS && strcmp(gRows[0].name, "Pinned") == 0 && strcmp(gRows[1].name, "p180") == 0 && Row(n, "p200"));
	PinToggle(VM_CONV_DIRECT, id);

	/* more conversations than rows: the latest ones */
	gMsgN = 0;
	for (i = 0; i < 100; i++)
		Dm(i, 5000 + i, 0, "x");
	n = Build();
	CHECK(n == ROWS && strcmp(gRows[5].name, "p099") == 0 && Row(n, "p050") && !Row(n, "p000"));

	/* a mention among the unread, and once it's read */
	People(4);
	Dm(1, 100, 0, "hey you")->h.unread = VM_UNREAD_MENTION;
	Dm(1, 101, 0, "and more");
	Dm(2, 102, 0, "plain");
	n = Build();
	CHECK(Row(n, "p001")->mention && Row(n, "p001")->unread == 2 && !Row(n, "p002")->mention);
	gMsgs[0].h.unread = 0;
	n = Build();
	CHECK(!Row(n, "p001")->mention && Row(n, "p001")->unread == 1);

	/* which rows have news since the last look */
	People(4);
	Dm(1, 100, 0, "old");
	FreshSeen();
	n = Build();
	CHECK(FreshMark(gRows, n) == 0);                        /* unread, but not news */
	Dm(2, 200, 0, "hello");
	Dm(2, 200, 0, "you there?");
	Dm(3, 201, 1, "mine");
	n = Build();
	CHECK(FreshMark(gRows, n) == 1 && Row(n, "p002")->fresh && !Row(n, "p001")->fresh && !Row(n, "p003")->fresh);
	n = Build();
	CHECK(FreshMark(gRows, n) == 0 && !Row(n, "p002")->fresh);      /* once */
	/* the store is full: the oldest goes as one comes, and the unread count stays the same */
	memmove(&gMsgs[0], &gMsgs[1], sizeof(Msg) * --gMsgN);
	Dm(1, 300, 0, "new");
	n = Build();
	CHECK(FreshMark(gRows, n) == 1 && Row(n, "p001")->unread == 1 && Row(n, "p001")->fresh);
	/* a channel's, and a muted one's */
	Dm(0, 400, 0, "in a channel")->h.conv.type = VM_CONV_CHANNEL;
	gMsgs[gMsgN - 1].h.conv.channel = 1;
	n = Build();
	CHECK(FreshMark(gRows, n) == 1 && Row(n, "chan1")->fresh);
	Dm(0, 401, 0, "in a channel")->h.conv.type = VM_CONV_CHANNEL;
	gMsgs[gMsgN - 1].h.conv.channel = 1;
	n = Build();
	for (i = 0; i < n; i++)
		gRows[i].muted = 1;
	CHECK(FreshMark(gRows, n) == 0);
	/* the first message of all, and after they're all cleared */
	gMsgN = 0;
	FreshSeen();
	n = Build();
	CHECK(FreshMark(gRows, n) == 0);
	Dm(1, 500, 0, "first");
	n = Build();
	CHECK(FreshMark(gRows, n) == 1 && Row(n, "p001")->fresh);

	if (failures) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	printf("convos: all tests passed\n");
	return 0;
}
