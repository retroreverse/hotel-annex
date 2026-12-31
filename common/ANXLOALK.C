/***************************************************************************
 *                                                                         *
 *   ANXLOALK.C                                                            *
 *                                                                         *
 *   Link to the Annex Module Reloader (ANXLOADR.DLL).  Without it the     *
 *   functions of Worldgroup itself are used, and nothing can be undone.   *
 *                                                                         *
 ***************************************************************************/

#include "gcomm.h"
#include "majorbbs.h"
#include "anxloalk.h"
#include <windows.h>

#define OPTSIZ    61               /* longest text of anxstgopt()          */

VOID EXPORT anxloalk_end_funcs(VOID);
INT no_undo();
GBOOL plain_dclvda(INT size);
INT plain_registerglobal(globcmd rouptr);
INT plain_registerglobalfix(globcmd rouptr,USHORT prio);
INT plain_registertextvar(CHAR *name,textvar varrou);
INT plain_registermodule(struct module *mod);
GBOOL plain_dclmrq(INT size);
GBOOL plain_registeragent(struct agent *agdptr);
GBOOL plain_hookannounce(voidrou annorou);
GBOOL plain_hookvoid(INT handle,voidrou rouptr);

undorou anxUnregisterTextvar=no_undo;
undorou anxUnregisterGlobal=no_undo;
undorou anxUnregisterModule=no_undo;
undorou anxUnregisterAgent=no_undo;
undorou anxUnHookVoid=no_undo;
undorou anxUnHookAnnounce=no_undo;
INT (*anxRegisterTextvar)(CHAR *name,textvar varrou)=plain_registertextvar;
INT (*anxRegisterGlobal)(globcmd rouptr)=plain_registerglobal;
INT (*anxRegisterGlobalFix)(globcmd rouptr,USHORT prio)=plain_registerglobalfix;
INT (*anxRegisterModule)(struct module *mod)=plain_registermodule;
GBOOL (*anxDclvda)(INT size)=plain_dclvda;
GBOOL (*anxDclmrq)(INT size)=plain_dclmrq;
GBOOL (*anxRegisterAgent)(struct agent *agdptr)=plain_registeragent;
GBOOL (*anxHookVoid)(INT handle,voidrou rouptr)=plain_hookvoid;
GBOOL (*anxHookAnnounce)(voidrou annorou)=plain_hookannounce;
CHAR anxcompatible[]="ANNEX RELOADER-COMPATIBLE DLL";
GBOOL anxreloader=FALSE;           /* is the reloader there?               */

/* Look for the reloader. */
GBOOL EXPORT
anxLoaderInit(VOID)
{
     HMODULE loader;
     GBOOL (*inform)(VOID);

     if (GetFileAttributes("anxloadr.mdf") == (DWORD)-1) {
          return(0);
     }
     loader=LoadLibrary("anxloadr");
     if (loader == NULL) {
          return(0);
     }
     inform=(GBOOL (*)(VOID))GetProcAddress(loader,"_anxInformInit");
     if (inform == NULL || !(*inform)()) {
          return(0);
     }
     anxRegisterModule=(INT (*)(struct module *))GetProcAddress(loader,"_anxRegisterModule");
     anxUnregisterModule=(undorou)GetProcAddress(loader,"_anxUnregisterModule");
     anxRegisterGlobal=(INT (*)(globcmd))GetProcAddress(loader,"_anxRegisterGlobal");
     anxRegisterGlobalFix=(INT (*)(globcmd,USHORT))GetProcAddress(loader,"_anxRegisterGlobalFix");
     anxUnregisterGlobal=(undorou)GetProcAddress(loader,"_anxUnregisterGlobal");
     anxRegisterTextvar=(INT (*)(CHAR *,textvar))GetProcAddress(loader,"_anxRegisterTextvar");
     anxUnregisterTextvar=(undorou)GetProcAddress(loader,"_anxUnregisterTextvar");
     anxRegisterAgent=(GBOOL (*)(struct agent *))GetProcAddress(loader,"_anxRegisterAgent");
     anxUnregisterAgent=(undorou)GetProcAddress(loader,"_anxUnregisterAgent");
     anxDclvda=(GBOOL (*)(INT))GetProcAddress(loader,"_anxDclvda");
     anxDclmrq=(GBOOL (*)(INT))GetProcAddress(loader,"_anxDclmrq");
     anxHookVoid=(GBOOL (*)(INT,voidrou))GetProcAddress(loader,"_anxHookVoid");
     anxUnHookVoid=(undorou)GetProcAddress(loader,"_anxUnHookVoid");
     anxHookAnnounce=(GBOOL (*)(voidrou))GetProcAddress(loader,"_anxHookAnnounce");
     anxUnHookAnnounce=(undorou)GetProcAddress(loader,"_anxUnHookAnnounce");
     anxreloader=TRUE;
     return(1);
}

/* Stgopt() without memory to be freed. */
CHAR *
anxstgopt(
INT msgnum)
{
     static CHAR option[OPTSIZ];
     CHAR *cp;

     cp=stgopt(msgnum);
     stzcpy(option,cp,OPTSIZ);
     free(cp);
     return(option);
}

/* Worldgroup can't take anything back. */
INT
no_undo()
{
     return(0);
}

/* Reserve per-user volatile data through the standard host API. */
GBOOL
plain_dclvda(
INT size)
{
     dclvda(size);
     return(1);
}

/* Register a global command with the default priority. */
INT
plain_registerglobal(
globcmd rouptr)
{
     return(anxglobalfix(rouptr,ANYPRIO));
}

/* Register a global command with the supplied priority. */
INT
plain_registerglobalfix(
globcmd rouptr,
USHORT prio)
{
     return(anxglobalfix(rouptr,prio));
}

/* Register a text variable through the standard host API. */
INT
plain_registertextvar(
CHAR *name,
textvar varrou)
{
     return(register_textvar(name,varrou));
}

/* Register a module through the standard host API. */
INT
plain_registermodule(
struct module *mod)
{
     return(register_module(mod));
}

/* Reserve storage for a module request through the host API. */
GBOOL
plain_dclmrq(
INT size)
{
     dclmrq(size);
     return(1);
}

/* Register a client/server agent through the host API. */
GBOOL
plain_registeragent(
struct agent *agdptr)
{
     register_agent(agdptr);
     return(1);
}

/* Register a callback for system announcements. */
GBOOL
plain_hookannounce(
voidrou annorou)
{
     hook_announce(annorou);
     return(1);
}

/* Append a callback to the host hook array. */
GBOOL
plain_hookvoid(
INT handle,
voidrou rouptr)
{
     add2arr(handle,&rouptr);
     return(1);
}

/* Mark the end of the loader compatibility routines. */
VOID EXPORT
anxloalk_end_funcs(VOID)
{
}
