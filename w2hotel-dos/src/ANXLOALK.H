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

#include "phapi.h"
#include "gcspsrv.h"

typedef char *(*textvar)();
typedef int (*globcmd)();
typedef void (*voidrou)(void);

extern int (*anxUnregisterTextvar)(textvar varrou);
extern int (*anxUnregisterGlobal)(globcmd rouptr);
extern int (*anxUnregisterModule)(struct module *mod);
extern int (*anxUnregisterAgent)(struct agent *agdptr);
extern int (*anxUnHookVoid)(int handle,voidrou rouptr);
extern int (*anxUnHookAnnounce)(voidrou annorou);
extern int (*anxRegisterTextvar)(char *name,textvar varrou);
extern int (*anxRegisterGlobal)(globcmd rouptr);
extern int (*anxRegisterGlobalFix)(globcmd rouptr,int place);
extern int (*anxRegisterModule)(struct module *mod);
extern int (*anxDclvda)(int size);
extern int (*anxDclmrq)(int size);
extern int (*anxRegisterAgent)(struct agent *agdptr);
extern int (*anxHookVoid)(int handle,voidrou rouptr);
extern int (*anxHookAnnounce)(voidrou annorou);
extern int anxreloader;            /* is the reloader there?               */

int EXPORT anxLoaderInit(void);
char *anxstgopt(int msgnum);
int anxglobalfix(globcmd rouptr,int place);

#endif
