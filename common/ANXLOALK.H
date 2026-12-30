/***************************************************************************
 *                                                                         *
 *   ANXLOALK.H                                                            *
 *                                                                         *
 *   Link to the Annex Module Reloader: a module that can be unloaded      *
 *   registers itself through these pointers.                              *
 *                                                                         *
 ***************************************************************************/

#ifndef __ANXLOALK_H
#define __ANXLOALK_H

#include "gcspsrv.h"

typedef INT (*undorou)();
typedef CHAR *(*textvar)();
typedef INT (*globcmd)();
typedef VOID (*voidrou)(VOID);

#define ANYPRIO   500              /* usual priority of a global handler   */

extern undorou anxUnregisterTextvar;
extern undorou anxUnregisterGlobal;
extern undorou anxUnregisterModule;
extern undorou anxUnregisterAgent;
extern undorou anxUnHookVoid;
extern undorou anxUnHookAnnounce;
extern INT (*anxRegisterTextvar)(CHAR *name,textvar varrou);
extern INT (*anxRegisterGlobal)(globcmd rouptr);
extern INT (*anxRegisterGlobalFix)(globcmd rouptr,USHORT prio);
extern INT (*anxRegisterModule)(struct module *mod);
extern GBOOL (*anxDclvda)(INT size);
extern GBOOL (*anxDclmrq)(INT size);
extern GBOOL (*anxRegisterAgent)(struct agent *agdptr);
extern GBOOL (*anxHookVoid)(INT handle,voidrou rouptr);
extern GBOOL (*anxHookAnnounce)(voidrou annorou);
extern GBOOL anxreloader;          /* is the reloader there?               */

GBOOL EXPORT anxLoaderInit(VOID);
CHAR *anxstgopt(INT msgnum);
INT anxglobalfix(globcmd rouptr,USHORT prio);
INT anxcycfunc(voidrou rouptr,USHORT what);
CHAR *anxevaltvar(CHAR *name);

#endif
