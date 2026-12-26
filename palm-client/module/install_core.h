/*
 * What the module's Welcome app does when the module goes in: puts VisorMesh
 * in the Visor's memory if it's missing or older than the module's, and says
 * which copy to open.
 *
 * What it guarantees: a VisorMesh that was there stays until the new copy is
 * complete and matches the module's. The copy has another name and type until
 * then, so a half-made one can't be opened; one left by a reset or a pulled
 * module is deleted next time. Messages, contacts and settings are in other
 * databases and aren't touched.
 *
 * Plain C: installer.c supplies the Ins calls below on the Visor, and
 * tests/test_install.c in the tests.
 */
#ifndef VM_INSTALL_CORE_H
#define VM_INSTALL_CORE_H

#ifdef __palmos__
#include <PalmOS.h>
#else
#include "../src/protocol.h"   /* the Palm types on the host */
typedef UInt32 LocalID;
#endif

/* InstallRun results */
#define INS_CURRENT   0   /* the one in memory is as new, or newer */
#define INS_INSTALLED 1
#define INS_NO_SOURCE 2   /* no VisorMesh on the module */
#define INS_NO_ROOM   3
#define INS_FAILED    4   /* couldn't copy it, or replace the old one */
#define INS_MISMATCH  5   /* the copy differs from the module's */

/* Sets *app to the copy to open, 0 if there's none, whatever the result. */
UInt8 InstallRun(LocalID *app);

/* VisorMesh in memory (card 0). */
Boolean InsFindApp(LocalID *id, UInt16 *version);
/* VisorMesh on the module. */
Boolean InsFindSource(LocalID *id, UInt16 *version);
/* Deletes unfinished copies. False: one is still there. */
Boolean InsDropUnfinished(void);
/* Whether memory has space for a copy next to what's there. */
Boolean InsRoom(LocalID source);
/* Copies it under the temporary name and type. */
Boolean InsCopy(LocalID source, LocalID *copy);
Boolean InsSame(LocalID source, LocalID copy);
Boolean InsDelete(LocalID id);
/* Gives a finished copy VisorMesh's name and type. */
Boolean InsFinish(LocalID copy);
/* Tells the new VisorMesh it was installed, as HotSync would. */
void InsNotify(LocalID id);

#endif
