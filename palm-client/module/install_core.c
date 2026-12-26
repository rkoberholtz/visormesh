#include "install_core.h"

UInt8 InstallRun(LocalID *app)
{
	LocalID old = 0, source, copy;
	UInt16 oldVersion = 0, version;
	Boolean clean = InsDropUnfinished();

	*app = 0;
	if (InsFindApp(&old, &oldVersion))
		*app = old;
	if (!InsFindSource(&source, &version))
		return *app ? INS_CURRENT : INS_NO_SOURCE;
	if (*app && oldVersion >= version)
		return INS_CURRENT;
	if (!clean)
		return INS_FAILED;
	if (!InsRoom(source))
		return INS_NO_ROOM;
	if (!InsCopy(source, &copy)) {
		InsDropUnfinished();
		return INS_FAILED;
	}
	if (!InsSame(source, copy)) {
		InsDropUnfinished();
		return INS_MISMATCH;
	}
	if (*app) {
		if (!InsDelete(old)) {
			InsDropUnfinished();
			return INS_FAILED;
		}
		*app = 0;
	}
	/* a failure here leaves no VisorMesh: the next run has it to install again */
	if (!InsFinish(copy)) {
		InsDropUnfinished();
		return INS_FAILED;
	}
	*app = copy;
	InsNotify(copy);
	return INS_INSTALLED;
}
