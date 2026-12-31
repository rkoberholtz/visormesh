#include <PalmOS.h>
#include "resources.h"
#include "protocol.h"
#include "convos.h"
#include "reactions.h"
#include "sq1_view.h"
#include "msg_delete.h"

Boolean MsgDeleteAsk(UInt16 index)
{
	if (FrmAlert(DeleteMessageAlert) != 0)
		return false;
	if (Sq1ViewPlaying(MessagesUniqueId(index)))
		Sq1ViewStop();
	return MessagesDelete(index);
}

Boolean ConvClearAsk(const VmConv *conv)
{
	VmConv c = *conv;      /* the caller's row may go with the list */
	UInt16 n = MessagesCountIn(&c);
	Char name[VM_NAME_SIZE], count[8];

	ConvName(&c, name, sizeof(name));
	if (!n) {
		FrmCustomAlert(NoteAlert, "There are no messages to clear.", "", "");
		return false;
	}
	StrPrintF(count, "%u", n);
	if (FrmCustomAlert(ClearMessagesAlert, count, name, "") != 0)
		return false;
	Sq1ViewStop();
	ReactionsClear(&c);
	return MessagesDeleteIn(&c) > 0;
}
