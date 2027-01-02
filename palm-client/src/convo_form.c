/*
 * One conversation, MeshTerm's chat screen: day dividers, a name chip when
 * the sender changes (ours is "* Name"), then the time and wrapped text, with
 * SNR after received messages and the delivery mark after ours. Compose field
 * with a byte counter at the bottom; tap a failed message to retry it.
 */
#include <PalmOS.h>
#include "resources.h"
#include "protocol.h"
#include "session.h"
#include "messages.h"
#include "convos.h"
#include "app.h"
#include "ui/draw.h"
#include "ui/title.h"
#include "ui/text.h"
#include "ui/rowlist.h"
#include "ui/emoji.h"
#include "msg_menu.h"
#include "names.h"
#include "convo_extra.h"
#include "msg_delete.h"
#include "drafts.h"
#include "outbox.h"
#include "mcoimg.h"
#include "protocol2.h"
#include "mco_view.h"
#include "greys.h"
#include "sq1_view.h"
#include "song_strip.h"
#include "song_form.h"
#include "convo_form.h"

/* In the second code segment: see sections.h for the rules. */
static UInt16 TextWidth(void) VM_SECT2;
static void SenderOf(const VmMsgHeader *h, Char *out, UInt16 size) VM_SECT2;
static void SuffixOf(const VmMsgHeader *h, Char *out) VM_SECT2;
static UInt32 LocalDay(UInt32 utc) VM_SECT2;
static void AddLine(UInt8 kind, UInt16 msg, UInt16 off, UInt16 len, Boolean first, Boolean last, UInt32 day) VM_SECT2;
static void Build(void) VM_SECT2;
static Int16 TextWithMentions(const Char *text, UInt16 len, Coord x, Coord y, Coord hitX) VM_SECT2;
static void DrawRows(void) VM_SECT2;
static void DrawLine(UInt16 row, const RectangleType *b, void *ctx) VM_SECT2;
static void DrawCounter(void) VM_SECT2;
static void DrawStatus(void) VM_SECT2;
static UInt8 ConnState(void) VM_SECT2;
static UInt32 FirstUnread(void) VM_SECT2;
static void ScrollToNew(void) VM_SECT2;
static UInt16 ShowForFound(void) VM_SECT2;
static void Refresh(Boolean toEnd) VM_SECT2;
static void Send(FormType *form) VM_SECT2;
static void SaveDraft(FormType *form) VM_SECT2;
static Boolean IsWaiting(UInt16 msg) VM_SECT2;
static void DontSend(UInt16 msg) VM_SECT2;
static void InsertMention(const Char *sender) VM_SECT2;
static void Tapped(UInt16 row, Coord penX) VM_SECT2;
static Boolean AllocLines(void) VM_SECT2;
static void ShowEarlier(void) VM_SECT2;
static Boolean TappedEmoji(UInt16 row, Coord penX) VM_SECT2;
static void MessageMenu(UInt16 msg, const RectangleType *b) VM_SECT2;
static Boolean Hold(UInt16 row, const RectangleType *b, void *ctx) VM_SECT2;
static void ShowImage(UInt16 msg) VM_SECT2;
static void PlaySong(UInt16 msg) VM_SECT2;

#define MAX_MSGS    40        /* newest messages shown; "Earlier messages" adds as many again */
#define LINES_PER   5         /* lines to begin with per message shown; AddLine makes room for more */
#define LINES_MORE  100
#define LINE_H      VM_CHIP_H /* chips need the extra 2 px */
#define TIME_X      2
#define TEXT_X      (gTxtLarge ? 30 : 26)   /* clear of "HH:MM" in either font */

#define L_DAY   0
#define L_CHIP  1
#define L_TEXT  2
#define L_NEW   3      /* "── new ──" before the first message unread when the screen opened */
#define L_MORE  4      /* at the top when older messages aren't shown: tap for more */
#define L_REACT 5      /* under a message: its reactions (off, len: in msg_menu's summaries) */
#define L_IMAGE 6      /* a row of an MCOimg picture (off: which row; mco_view.h) */
#define L_SONG  7      /* a message that is one sq1 song: off: which of its rows (song_strip.h) */
#define NO_NEW  0

typedef struct {
	UInt8  kind;
	UInt8  first;      /* first text line of a message: draw its time */
	UInt8  last;       /* last line of a message: draw its SNR / delivery mark */
	UInt8  suffixLeft; /* ...in the time column, which is free after a message's first line */
	UInt16 msg;        /* message record */
	UInt16 off, len;   /* the text on this line */
	UInt32 day;        /* L_DAY: local day number */
} Line;

static VmConv  gConv;               /* the one shown: gAppConv can be the next one by the time this closes */
static Line   *gLines = NULL;
static Boolean gPictures = false;    /* one is drawn, so the screen needs greys */
static UInt16  gCount = 0;
static UInt16  gRoom = 0;           /* lines gLines has room for */
static UInt16  gShow = MAX_MSGS;    /* messages shown (the newest) */
static RowList gList;
static Coord   gTitleEnd;       /* where the title's tab ends */
static UInt8   gShownState;     /* what DrawStatus showed: ConnState() */
static UInt32  gFound = 0;          /* unique ID of the message a search opened this at: its time is marked */
static UInt32  gNewFrom = NO_NEW;   /* unique ID of the first message unread at open */

static const Char *kDays[] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
static const Char *kMonths[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                 "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };

static UInt16 TextWidth(void)
{
	RectangleType r;
	FormType *form = FrmGetActiveForm();

	FrmGetObjectBounds(form, FrmGetObjectIndex(form, ConvoGadget), &r);
	return (UInt16)(r.extent.x - TEXT_X - 1);
}

/* The sender name a message is filed under (for chips and grouping). */
static void SenderOf(const VmMsgHeader *h, Char *out, UInt16 size)
{
	if (h->dir == VM_DIR_OUT)
		StrPrintF(out, "%c %s", GLYPH_SELF, SessionSelf()->name[0] ? SessionSelf()->name : "you");
	else if (h->conv.type == VM_CONV_CHANNEL)
		StrNCopy(out, h->sender[0] ? h->sender : "?", size - 1);
	else if (h->sender[0])               /* a room post: its author */
		StrNCopy(out, h->sender, size - 1);
	else
		ContactNameForPrefix(h->conv.key, out, size);
	out[size - 1] = 0;
}

/*
 * SNR after a received message, the delivery mark after ours. A channel
 * message has none until repeaters are heard passing it on: then a tick and
 * how many.
 */
static void SuffixOf(const VmMsgHeader *h, Char *out)
{
	out[0] = 0;
	if (h->dir == VM_DIR_IN) {
		TxtFormatSnr(out, h->snrQuarterDb);
		return;
	}
	switch (h->status) {
	case VM_ST_WAITING:
	case VM_ST_PENDING: out[0] = GLYPH_ELLIPSIS; out[1] = 0; break;
	case VM_ST_SENT:
		if (h->conv.type == VM_CONV_DIRECT) {
			out[0] = GLYPH_PENDING;
			out[1] = 0;
		} else if (h->pathLen) {
			StrPrintF(out, "%c%u", GLYPH_ACKED, h->pathLen);
		}
		break;
	case VM_ST_ACKED:   out[0] = GLYPH_ACKED; out[1] = 0; break;
	case VM_ST_FAILED:  out[0] = GLYPH_FAILED; out[1] = 0; break;
	}
}

static UInt32 LocalDay(UInt32 utc)
{
	return SessionLocalPalm(utc) / 86400UL;
}

static void AddLine(UInt8 kind, UInt16 msg, UInt16 off, UInt16 len, Boolean first, Boolean last, UInt32 day)
{
	Line *l;

	if (gCount >= gRoom) {
		/* pictures take many: without room, the newest messages would be the ones missing */
		l = MemPtrNew(sizeof(Line) * (gRoom + LINES_MORE));
		if (!l)
			return;
		MemMove(l, gLines, sizeof(Line) * gCount);
		MemPtrFree(gLines);
		gLines = l;
		gRoom += LINES_MORE;
	}
	l = &gLines[gCount++];
	l->kind = kind;
	l->msg = msg;
	l->off = off;
	l->len = len;
	l->first = first;
	l->last = last;
	l->suffixLeft = false;
	l->day = day;
}

static void Build(void)
{
	UInt16 *idx = MemPtrNew(gShow * sizeof(UInt16));
	UInt16 nIdx = 0, i, n = MessagesCount(), width = TextWidth();
	Boolean more = false;
	Int16 react;
	UInt32 day, lastDay = 0;
	Char sender[VM_NAME_SIZE + 2], lastSender[VM_NAME_SIZE + 2], suffix[8];
	FontID old = FntSetFont(vmSmallFont);

	gCount = 0;
	gPictures = false;
	lastSender[0] = 0;
	MsgReactLoad();
	if (!idx) {
		FntSetFont(old);
		return;
	}
	/* the newest gShow of this conversation, oldest first, and whether there are older ones */
	for (i = n; i > 0 && !more; i--) {
		const VmMsgHeader *h = MessagesLock(i - 1);

		if (h) {
			if (ConvEqual(&h->conv, &gAppConv)) {
				if (nIdx < gShow)
					idx[nIdx++] = i - 1;
				else
					more = true;
			}
			MessagesRelease(i - 1);
		}
	}
	if (more && nIdx)
		AddLine(L_MORE, idx[nIdx - 1], 0, 0, false, false, 0);
	while (nIdx > 0) {
		UInt16 m = idx[--nIdx], off = 0, len, used, rows;
		Boolean firstText = true;
		const VmMsgHeader *h = MessagesLock(m);
		const Char *text;

		if (!h)
			continue;
		text = (const Char *)(h + 1);
		day = LocalDay(h->received);
		if (day != lastDay) {
			AddLine(L_DAY, m, 0, 0, false, false, day);
			lastDay = day;
			lastSender[0] = 0;
		}
		if (gNewFrom != NO_NEW && MessagesUniqueId(m) == gNewFrom) {
			AddLine(L_NEW, m, 0, 0, false, false, 0);
			lastSender[0] = 0;      /* start the new part with a sender chip */
		}
		SenderOf(h, sender, sizeof(sender));
		if (StrCompare(sender, lastSender) != 0) {
			AddLine(L_CHIP, m, 0, 0, false, false, 0);
			StrCopy(lastSender, sender);
		}
		SuffixOf(h, suffix);
		rows = McoViewRows(MessagesUniqueId(m), text, h->textLen, (Coord)width, LINE_H);
		if (!rows && Sq1ViewKind(text, h->textLen) == SQ1_ONLY) {
			/* a song: its label, its notes, then its text and the SNR / mark */
			for (i = SONG_LABEL; i <= SONG_END; i++)
				if (i < SONG_END || suffix[0] || Sq1ViewMessage(text, h->textLen))
					AddLine(L_SONG, m, i, 0, i == SONG_LABEL, false, 0);
		} else if (rows) {
			/* a picture: its rows, then the SNR / mark on a line of its own */
			for (i = 0; i < rows; i++)
				AddLine(L_IMAGE, m, i, 0, i == 0, false, 0);
			if (rows > 1)
				gPictures = true;
			if (suffix[0])
				AddLine(L_TEXT, m, h->textLen, 0, false, false, 0);
		} else {
			do {
				len = TxtWrap(text + off, h->textLen - off, width, TxtSmallWidth, &used);
				AddLine(L_TEXT, m, off, len, firstText, false, 0);
				firstText = false;
				off += used;
			} while (off < h->textLen && used > 0);
		}
		/* the SNR / mark goes after the last line if it fits, else in its time column, else on a line of its own */
		if (!rows && suffix[0] && gCount > 0 && gLines[gCount - 1].kind == L_TEXT) {
			Line *l = &gLines[gCount - 1];
			Int16 lineW = TxtWidth(text + l->off, l->len, TxtSmallWidth);

			if (lineW + 4 + TxtWidth(suffix, StrLen(suffix), TxtSmallWidth) > (Int16)width) {
				if (!l->first && l->kind == L_TEXT)
					l->suffixLeft = true;
				else
					AddLine(L_TEXT, m, h->textLen, 0, false, false, 0);
			}
		}
		if (gCount > 0)
			gLines[gCount - 1].last = true;
		MessagesRelease(m);
		react = MsgReactSummary(m, &len);
		if (react >= 0)
			AddLine(L_REACT, m, (UInt16)react, len, false, false, 0);
	}
	MemPtrFree(idx);
	FntSetFont(old);
}

/*
 * Draws a line of message text, with each complete @[Name] mention as a chip
 * (MeshTerm's mention chip, @ dropped). A chip is never wider than the raw
 * "@[Name]" it replaces (2 px pads vs three 4 px characters), so the line still
 * fits the width it was wrapped to.
 */
/*
 * A line's text with "@[name]" mentions drawn as chips. With hitX < 0 it
 * draws; otherwise it only lays the line out and returns the index of the
 * plain character under hitX (-1 if none, or a chip), so taps line up with
 * what's drawn.
 */
static Int16 TextWithMentions(const Char *text, UInt16 len, Coord x, Coord y, Coord hitX)
{
	Char name[VM_NAME_SIZE];
	UInt16 i = 0, start = 0, end = 0, n = 0, k;
	Coord w;

	for (;;) {
		/* find the next mention (or the end) */
		for (; i + 2 < len; i++) {
			if (text[i] != '@' || text[i + 1] != '[')
				continue;
			for (end = i + 2; end < len && text[end] != ']'; end++)
				;
			n = end - (i + 2);
			if (end < len && n > 0 && n < sizeof(name))
				break;
		}
		if (i + 2 >= len)
			i = len;
		/* the plain text before it */
		if (hitX < 0) {
			WinDrawChars(text + start, i - start, x, y);
			x += FntCharsWidth(text + start, i - start);
		} else {
			for (k = start; k < i; k++, x += w) {
				w = FntCharWidth(text[k]);
				if (hitX < x + w)
					return hitX >= x ? (Int16)k : -1;
			}
		}
		if (i >= len)
			return -1;
		MemMove(name, text + i + 2, n);
		name[n] = 0;
		w = hitX < 0 ? DrawChip(name, x, y - 1) : ChipWidth(name);
		if (hitX >= 0 && hitX < x + w)
			return -1;
		x += w;
		i = start = end + 1;
	}
}

static void DrawLine(UInt16 row, const RectangleType *b, void *ctx)
{
	const Line *l = &gLines[row];
	const VmMsgHeader *h = MessagesLock(l->msg);
	FontID old = FntSetFont(vmSmallFont);
	Coord x = b->topLeft.x, y = b->topLeft.y + 1;
	Char buf[VM_NAME_SIZE + 4];
	DateTimeType dt;
	RectangleType r;

	if (!h) {
		FntSetFont(old);
		return;
	}
	if (l->kind == L_NEW) {
		DrawSection("new", x, y, b->extent.x);
	} else if (l->kind == L_MORE) {
		DrawSection("tap for earlier messages", x, y, b->extent.x);
	} else if (l->kind == L_DAY) {
		TimSecondsToDateTime(l->day * 86400UL, &dt);
		StrPrintF(buf, "%s %s %u", kDays[DayOfWeek(dt.month, dt.day, dt.year)], kMonths[dt.month - 1], dt.day);
		DrawSection(buf, x, y, b->extent.x);
	} else if (l->kind == L_CHIP) {
		SenderOf(h, buf, sizeof(buf));
		DrawChip(buf, x + 1, b->topLeft.y);
	} else if (l->kind == L_REACT) {
		WinDrawChars(MsgReactText(l->off), l->len, x + TEXT_X, y);
	} else {
		const Char *text = (const Char *)(h + 1) + l->off;

		if (l->first) {
			TimSecondsToDateTime(SessionLocalPalm(h->received), &dt);
			StrPrintF(buf, "%02u:%02u", dt.hour, dt.minute);
			WinDrawChars(buf, StrLen(buf), x + TIME_X, y);
			if (gFound && MessagesUniqueId(l->msg) == gFound) {
				RctSetRectangle(&r, x + 1, b->topLeft.y, FntCharsWidth(buf, StrLen(buf)) + 1, LINE_H - 1);
				WinInvertRectangle(&r, 0);
			}
		}
		if (l->kind == L_IMAGE) {
			McoViewDrawSlice(MessagesUniqueId(l->msg), (const Char *)(h + 1), h->textLen, l->off,
			                 x + TEXT_X, b->topLeft.y, (Coord)TextWidth(), LINE_H);
		} else if (l->kind == L_SONG) {
			SuffixOf(h, buf);
			SongDrawRow(MessagesUniqueId(l->msg), (const Char *)(h + 1), h->textLen, l->off, x + TEXT_X,
			            b->topLeft.y, (Coord)TextWidth(), LINE_H, buf);
		} else
			TextWithMentions(text, l->len, x + TEXT_X, y, -1);
		if (l->last && l->kind == L_TEXT) {
			SuffixOf(h, buf);
			if (buf[0])
				WinDrawChars(buf, StrLen(buf), l->suffixLeft ? x + TIME_X :
				             x + TEXT_X + FntCharsWidth(text, l->len) + (l->len ? 4 : 0), y);
		}
	}
	MessagesRelease(l->msg);
	FntSetFont(old);
}

/* "12/130" bytes used, bottom right. */
static void DrawCounter(void)
{
	FormType *form = FrmGetActiveForm();
	FieldType *field = FrmGetObjectPtr(form, FrmGetObjectIndex(form, ConvoField));
	const Char *t = FldGetTextPtr(field);
	UInt16 limit = gAppConv.type == VM_CONV_CHANNEL ? VM_MAX_CHANNEL_TEXT : VM_MAX_DM_TEXT;
	UInt8 utf8[VM_MAX_DM_TEXT + 4];
	UInt16 used = t ? NamesTextToUtf8(t, StrLen(t), utf8, sizeof(utf8)) : 0;
	RectangleType r;
	Char buf[12];
	FontID old = FntSetFont(vmSmallFont);

	if (t && *t && used == 0)
		used = sizeof(utf8);       /* over even our buffer */
	StrPrintF(buf, "%u/%u", used, limit);
	RctSetRectangle(&r, 100, 148, 46, 8);
	WinEraseRectangle(&r, 0);
	DrawRight(buf, 146, 149);
	FntSetFont(old);
}

static UInt8 ConnState(void)
{
	return SessionIsConnected() ? 1 : SessionConnecting() ? 2 : 0;
}

/* Online or offline at the right of the title; redraws the title if "Connecting..." covered its end. */
static void DrawStatus(void)
{
	Boolean over = TitleStatusLeft() < gTitleEnd;

	gShownState = ConnState();
	TitleConnState("");
	if (over)
		TitleNameDraw(FrmGetActiveForm(), true);
}

/* The oldest unread message of this conversation, or NO_NEW. */
static UInt32 FirstUnread(void)
{
	UInt16 i, n = MessagesCount();
	UInt32 found = NO_NEW;

	for (i = n; i > 0; i--) {
		const VmMsgHeader *h = MessagesLock(i - 1);

		if (h) {
			if (h->unread && ConvEqual(&h->conv, &gAppConv))
				found = MessagesUniqueId(i - 1);
			MessagesRelease(i - 1);
		}
	}
	return found;
}

/* How many messages to show for the found one to be among them. */
static UInt16 ShowForFound(void)
{
	UInt16 i, back = 0, show = MAX_MSGS;
	Boolean at = false;

	for (i = MessagesCount(); i > 0 && gFound && !at; i--) {
		const VmMsgHeader *h = MessagesLock(i - 1);

		if (h) {
			if (ConvEqual(&h->conv, &gAppConv))
				back++;
			at = MessagesUniqueId(i - 1) == gFound;
			MessagesRelease(i - 1);
		}
	}
	while (at && show < back)
		show += MAX_MSGS;
	return show > VM_MAX_MESSAGES ? VM_MAX_MESSAGES : show;
}

/* Opens at the message a search found, at the "new" divider (one line of context above it), or at the end. */
static void ScrollToNew(void)
{
	UInt16 i;

	for (i = 0; i < gCount && gFound; i++) {
		if (gLines[i].kind != L_MORE && MessagesUniqueId(gLines[i].msg) == gFound) {
			RowListScrollTo(&gList, i > 0 ? i - 1 : 0);
			return;
		}
	}
	for (i = 0; i < gCount; i++) {
		if (gLines[i].kind == L_NEW) {
			RowListScrollTo(&gList, i > 0 ? i - 1 : 0);
			return;
		}
	}
	RowListScrollToEnd(&gList);
}

/* The transcript; or everything, if its first picture just came and the screen went to greys. */
static void DrawRows(void)
{
	if (gPictures && GreysOn())
		FrmUpdateForm(ConvoForm, frmRedrawUpdateCode);
	else
		RowListDraw(&gList);
}

static void Refresh(Boolean toEnd)
{
	MessagesMarkRead(&gAppConv);
	Build();
	RowListSetCount(&gList, gCount);
	if (toEnd)
		RowListScrollToEnd(&gList);
	DrawRows();
}

static void Send(FormType *form)
{
	FieldType *field = FrmGetObjectPtr(form, FrmGetObjectIndex(form, ConvoField));
	const Char *t = FldGetTextPtr(field);
	UInt16 limit = gAppConv.type == VM_CONV_CHANNEL ? VM_MAX_CHANNEL_TEXT : VM_MAX_DM_TEXT;
	UInt8 utf8[VM_MAX_DM_TEXT];
	UInt16 index;
	Char msg[48];
	Err err;

	if (!t || !*t)
		return;
	if (NamesTextToUtf8(t, StrLen(t), utf8, limit) == 0) {
		StrPrintF(msg, "That's over the %u-byte limit.", limit);
		FrmCustomAlert(SettingsErrorAlert, msg, "", "");
		return;
	}
	if (!SessionIsConnected()) {
		index = FrmAlert(OfflineSendAlert);      /* 0 connect, 1 later, 2 cancel */
		if (index == 2 || (index == 0 && AppConnect(TitleStatus, false) != errNone)) {
			DrawStatus();
			return;
		}
	} else {
		index = 0;
	}
	err = index == 1 ? OutboxAdd(&gAppConv, t) : SessionSend(&gAppConv, t, &index);
	if (err == serErrNotOpen || err == dmErrMemError || err == memErrNotEnoughSpace) {
		AppErrorText(err, msg);         /* not stored: the text stays here */
		FrmCustomAlert(SettingsErrorAlert, msg, "", "");
		return;
	}
	FldDelete(field, 0, FldGetTextLength(field));
	DraftSave(&gConv, NULL);
	DrawCounter();
	Refresh(true);
	DrawStatus();       /* offline now if the radio didn't answer */
	if (err == vmErrNoReply || (err != errNone && err != vmErrRadio)) {
		AppErrorText(err, msg);
		FrmCustomAlert(SettingsErrorAlert, msg, "", "");
	}
}

static void SaveDraft(FormType *form)
{
	DraftSave(&gConv, FldGetTextPtr(FrmGetObjectPtr(form, FrmGetObjectIndex(form, ConvoField))));
}

static Boolean IsWaiting(UInt16 msg)
{
	const VmMsgHeader *h = MessagesLock(msg);
	Boolean waiting = false;

	if (h) {
		waiting = h->dir == VM_DIR_OUT && h->status == VM_ST_WAITING;
		MessagesRelease(msg);
	}
	return waiting;
}

/*
 * A message waiting for a connection: say so, and take it back if asked, to
 * the compose line if that's empty. A picture can't go back there, and its
 * alert says so.
 */
static void DontSend(UInt16 msg)
{
	FormType *form = FrmGetActiveForm();
	FieldType *field = FrmGetObjectPtr(form, FrmGetObjectIndex(form, ConvoField));
	const VmMsgHeader *h = MessagesLock(msg);
	Boolean picture;
	UInt16 pick;

	if (!h)
		return;
	picture = McoKind((const Char *)(h + 1), h->textLen) == MCO_IM4;
	MessagesRelease(msg);
	pick = FrmAlert(picture ? WaitingPictureAlert : WaitingAlert);      /* 0 OK, 1 don't send, 2 view */
	if (pick == 2)
		ShowImage(msg);
	if (pick != 1)
		return;
	h = MessagesLock(msg);
	if (!h)
		return;
	if (!picture && FldGetTextLength(field) == 0)
		FldInsert(field, (const Char *)(h + 1), h->textLen);
	MessagesRelease(msg);
	MessagesDelete(msg);
	DrawCounter();
	Refresh(false);
}

/* Inserts "@[Name] " at the cursor, to reply to someone in a channel (MeshTerm's Enter on a message). */
static void InsertMention(const Char *sender)
{
	FormType *form = FrmGetActiveForm();
	FieldType *field = FrmGetObjectPtr(form, FrmGetObjectIndex(form, ConvoField));
	Char buf[VM_NAME_SIZE + 5];

	StrPrintF(buf, "@[%s] ", sender);
	FrmSetFocus(form, FrmGetObjectIndex(form, ConvoField));
	FldInsert(field, buf, StrLen(buf));
	DrawCounter();
}

/* An emoji (or its neighbour, they're narrow) under the pen: show it enlarged; a #hashtag: join or open it. */
static Boolean TappedEmoji(UInt16 row, Coord penX)
{
	FormType *form = FrmGetActiveForm();
	const Line *l = &gLines[row];
	const VmMsgHeader *h;
	const Char *text;
	RectangleType b;
	FontID old;
	Int16 k;
	Char c[3], tag[VM_NAME_SIZE];
	UInt16 n = 0, i;
	Boolean isTag = false;

	if (l->kind != L_TEXT)
		return false;
	h = MessagesLock(l->msg);
	if (!h)
		return false;
	FrmGetObjectBounds(form, FrmGetObjectIndex(form, ConvoGadget), &b);
	text = (const Char *)(h + 1) + l->off;
	old = FntSetFont(vmSmallFont);
	k = TextWithMentions(text, l->len, b.topLeft.x + TEXT_X, 0, penX);
	FntSetFont(old);
	if (k >= 0) {
		c[n++] = text[k];
		if (k > 0)
			c[n++] = text[k - 1];
		if (k + 1 < (Int16)l->len)
			c[n++] = text[k + 1];
		isTag = VmHashtagAt(text, l->len, (UInt16)k, tag, sizeof(tag));
	}
	MessagesRelease(l->msg);
	if (isTag) {
		ConvoOpenHashtag(tag);
		return true;
	}
	for (i = 0; i < n; i++)
		if (EmojiShow(c[i]))
			return true;
	return false;
}

/*
 * Tap an emoji to see it enlarged, a failed message of ours to retry it, or
 * someone's channel message to reply to them.
 */
/* Room for the lines of gShow messages. */
static Boolean AllocLines(void)
{
	Line *p = MemPtrNew(sizeof(Line) * gShow * LINES_PER);

	if (!p)
		return false;
	if (gLines)
		MemPtrFree(gLines);
	gLines = p;
	gRoom = gShow * LINES_PER;
	return true;
}

/* Shows MAX_MSGS more older messages, staying at the top. */
static void ShowEarlier(void)
{
	gShow += MAX_MSGS;
	if (gShow > VM_MAX_MESSAGES || !AllocLines()) {
		gShow -= MAX_MSGS;
		return;
	}
	Build();
	RowListSetCount(&gList, gCount);
	RowListScrollTo(&gList, 0);
	DrawRows();
}

static void Tapped(UInt16 row, Coord penX)
{
	const VmMsgHeader *h;
	Boolean failed, waiting, reply;
	Char sender[VM_NAME_SIZE];

	if (gLines[row].kind == L_MORE) {
		ShowEarlier();
		return;
	}
	if (gLines[row].kind == L_REACT) {
		if (MsgReactWho(gLines[row].msg))
			Refresh(false);
		return;
	}
	if (gLines[row].kind == L_IMAGE) {
		if (IsWaiting(gLines[row].msg))
			DontSend(gLines[row].msg);
		else
			ShowImage(gLines[row].msg);
		return;
	}
	if (gLines[row].kind == L_SONG) {
		if (gLines[row].off == SONG_LABEL) {
			PlaySong(gLines[row].msg);
			RowListDraw(&gList);
		} else {
			SongFormOpen(gLines[row].msg);
		}
		return;
	}
	if (TappedEmoji(row, penX))
		return;
	h = MessagesLock(gLines[row].msg);
	if (!h)
		return;
	failed = h->dir == VM_DIR_OUT && h->status == VM_ST_FAILED;
	waiting = h->dir == VM_DIR_OUT && h->status == VM_ST_WAITING;
	reply = h->dir == VM_DIR_IN && h->conv.type == VM_CONV_CHANNEL && h->sender[0];
	if (reply)
		StrCopy(sender, h->sender);
	MessagesRelease(gLines[row].msg);
	if (failed && FrmAlert(RetryAlert) == 0) {
		SessionRetry(gLines[row].msg);
		Refresh(false);
	} else if (waiting) {
		DontSend(gLines[row].msg);
	} else if (reply) {
		InsertMention(sender);
	}
}

/* The actions popup for a message (b: its row; NULL from the menu), then what it changed. */
static void MessageMenu(UInt16 msg, const RectangleType *b)
{
	UInt16 r = MsgMenuOpen(msg, b, ConvoActionList, ConvoGadget, ConvoField);

	if (r == MSG_MENU_REFRESH) {
		Refresh(false);
		DrawStatus();
	} else if (r == MSG_MENU_TEXT) {
		DrawCounter();
	}
}

/* Plays a song message, or stops it. */
static void PlaySong(UInt16 msg)
{
	const VmMsgHeader *h = MessagesLock(msg);

	if (h) {
		Sq1ViewToggle(MessagesUniqueId(msg), (const Char *)(h + 1), h->textLen);
		MessagesRelease(msg);
	}
}

/* The playing song's rows that change, if they're in view: the notes, and the label with the time. */
void ConvoSongMoved(Boolean label)
{
	RectangleType r;
	UInt16 i, n = RowListVisibleRows(&gList);
	const Line *l;

	if (!gLines)
		return;
	FrmGetObjectBounds(FrmGetActiveForm(), FrmGetObjectIndex(FrmGetActiveForm(), ConvoGadget), &r);
	r.extent.y = LINE_H;
	for (i = gList.top; n && i < gCount; i++, n--, r.topLeft.y += LINE_H) {
		l = &gLines[i];
		if (l->kind != L_SONG || l->off == SONG_END || (l->off == SONG_LABEL && !label) ||
		    !Sq1ViewPlaying(MessagesUniqueId(l->msg)))
			continue;
		if (l->off == SONG_LABEL)
			WinEraseRectangle(&r, 0);
		DrawLine(i, &r, NULL);
	}
}

/* A picture message enlarged, until a tap. */
static void ShowImage(UInt16 msg)
{
	const VmMsgHeader *h = MessagesLock(msg);

	if (h) {
		McoViewShow(MessagesUniqueId(msg), (const Char *)(h + 1), h->textLen);
		MessagesRelease(msg);
	}
}

static Boolean Hold(UInt16 row, const RectangleType *b, void *ctx)
{
	UInt8 kind = gLines[row].kind;

	if (kind != L_TEXT && kind != L_CHIP && kind != L_REACT && kind != L_IMAGE && kind != L_SONG)
		return false;
	MessageMenu(gLines[row].msg, b);
	return true;
}

Boolean ConvoFormHandleEvent(EventType *event)
{
	FormType *form = FrmGetActiveForm();
	Char name[VM_NAME_SIZE], draft[VM_DRAFT_MAX];
	Int16 tapped = -1;

	switch (event->eType) {
	case frmOpenEvent:
		gFound = gAppFoundMsg;
		gAppFoundMsg = 0;
		gShow = ShowForFound();
		if (!AllocLines()) {
			gShow = MAX_MSGS;       /* no memory to go back that far */
			if (!AllocLines())
				return false;
		}
		gConv = gAppConv;
		ConvName(&gAppConv, name, sizeof(name));
		gTitleEnd = TitleName(form, name, true);
		TitleStatusReset();
		UiFieldSetFont(form, ConvoField);
		RowListInit(&gList, ConvoGadget, ConvoScroll, LINE_H, DrawLine, NULL, NULL);
		gList.hold = Hold;
		gNewFrom = FirstUnread();
		Build();
		MessagesMarkRead(&gAppConv);
		RowListSetCount(&gList, gCount);
		ScrollToNew();
		if (SongFormBack())
			gFound = 0;             /* back where it was, not a search's find */
		if (gPictures)
			GreysOn();
		FrmDrawForm(form);
		TitleNameDraw(form, false);
		RowListDraw(&gList);
		FrmSetFocus(form, FrmGetObjectIndex(form, ConvoField));
		if (DraftLoad(&gConv, draft))
			FldInsert(FrmGetObjectPtr(form, FrmGetObjectIndex(form, ConvoField)), draft, StrLen(draft));
		DrawCounter();
		DrawStatus();
		return true;

	case frmCloseEvent:
		SaveDraft(form);
		if (gLines) {
			MemPtrFree(gLines);
			gLines = NULL;
		}
		MsgReactFree();
		McoViewFlush();
		SongStripFlush();
		if (!SongFormOpening())
			Sq1ViewStop();
		GreysOff();
		return false;

	case frmUpdateEvent:
		if (!gLines)
			return false;
		if (event->data.frmUpdate.updateCode == frmRedrawUpdateCode) {
			/* e.g. after the on-screen keyboard: redraw everything, not just the transcript */
			FrmDrawForm(form);
			TitleNameDraw(form, false);
			RowListDraw(&gList);
			DrawCounter();
			TitleStatusReset();
			DrawStatus();
			return true;
		}
		Refresh(gList.top + RowListVisibleRows(&gList) >= gCount);   /* follow new messages if at the end */
		DrawStatus();
		return true;

	case fldChangedEvent:
		DrawCounter();
		return false;

	case ctlSelectEvent:
		switch (event->data.ctlSelect.controlID) {
		case ConvoSendButton:
			Send(form);
			return true;
		case ConvoBackButton:
			FrmGotoForm(gAppBackForm);
			return true;
		}
		break;

	case penDownEvent:
		if (TitleStatusTapped(event))
			return true;
		break;

	case menuEvent:
		if (event->data.menu.itemID == MainMenuMention) {
			if (ConvoMentionPick(ConvoMentionList, ConvoField, false))
				DrawCounter();
			return true;
		}
		if (event->data.menu.itemID == MainMenuEmoji) {
			Char c = EmojiPick("Insert");

			if (c)
				FldInsert(FrmGetObjectPtr(form, FrmGetObjectIndex(form, ConvoField)), &c, 1);
			DrawCounter();
			return true;
		}
		if (event->data.menu.itemID == MainMenuClear) {
			if (gLines && ConvClearAsk(&gAppConv))
				Refresh(true);
			return true;
		}
		if (event->data.menu.itemID == MainMenuPicture) {
			FrmGotoForm(SketchForm);
			return true;
		}
		if (event->data.menu.itemID == MainMenuMessage) {
			UInt16 msg;

			if (gLines && MsgMenuNewest(&msg))
				MessageMenu(msg, NULL);
			return true;
		}
		break;

	case keyDownEvent:
		if (event->data.keyDown.chr == linefeedChr) {    /* Graffiti return sends */
			Send(form);
			return true;
		}
		if (event->data.keyDown.chr == '@' && FrmGetFocus(form) == FrmGetObjectIndex(form, ConvoField)) {
			if (ConvoMentionPick(ConvoMentionList, ConvoField, true))
				DrawCounter();
			return true;
		}
		break;

	default:
		break;
	}

	if (gLines && RowListHandleEvent(&gList, event, &tapped)) {
		if (tapped >= 0)
			Tapped((UInt16)tapped, event->screenX);
		return true;
	}
	return false;
}

void ConvoFormIdle(void)
{
	if (gLines) {
		DrawCounter();
		if (ConnState() != gShownState)
			DrawStatus();
	}
}
