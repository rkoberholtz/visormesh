#include <PalmOS.h>
#include "rowflash.h"

#define FLASHES    2
#define STEP_TICKS (SysTicksPerSecond() / 20)    /* between looks for a tap */
#define STEPS      3                             /* to each change: long enough for the Visor's slow screen */

static void Invert(const RowList *list, RowSelectableFn flash) VM_SECT8;

static void Invert(const RowList *list, RowSelectableFn flash)
{
	FormType *form = FrmGetActiveForm();
	RectangleType area, row;
	UInt16 i, visible = RowListVisibleRows(list);

	FrmGetObjectBounds(form, FrmGetObjectIndex(form, list->gadgetId), &area);
	for (i = 0; i < visible && list->top + i < list->count; i++) {
		if (!flash(list->top + i, list->ctx))
			continue;
		RctSetRectangle(&row, area.topLeft.x, area.topLeft.y + i * list->rowH, area.extent.x, list->rowH);
		WinInvertRectangle(&row, 0);
	}
}

void RowListFlash(const RowList *list, RowSelectableFn flash)
{
	UInt16 i, step;
	Boolean tapped = false;

	if (WinGetActiveWindow() != FrmGetWindowHandle(FrmGetActiveForm()))
		return;
	/* an even number of changes, whatever happens: the rows end as they were */
	for (i = 0; i < 2 * FLASHES && !(tapped && i % 2 == 0); i++) {
		Invert(list, flash);
		for (step = 0; step < STEPS && !tapped && i + 1 < 2 * FLASHES; step++) {
			SysTaskDelay(STEP_TICKS);
			tapped = EvtSysEventAvail(true);
		}
	}
}
