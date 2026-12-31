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

#define OPTSIZ    61               /* longest text of anxstgopt()          */
#define ANYTIME   500              /* default place in the global commands */

int no_undo();
int plain_dclvda(int size);
int plain_registerglobal(globcmd rouptr);
int plain_registerglobalfix(globcmd rouptr,int place);
int plain_registertextvar(char *name,textvar varrou);
int plain_registermodule(struct module *mod);
int plain_dclmrq(int size);
int plain_registeragent(struct agent *agdptr);
int plain_hookannounce(voidrou annorou);
int plain_hookvoid(int handle,voidrou rouptr);

int (*anxUnregisterTextvar)(textvar varrou)=no_undo;
int (*anxUnregisterGlobal)(globcmd rouptr)=no_undo;
int (*anxUnregisterModule)(struct module *mod)=no_undo;
int (*anxUnregisterAgent)(struct agent *agdptr)=no_undo;
int (*anxUnHookVoid)(int handle,voidrou rouptr)=no_undo;
int (*anxUnHookAnnounce)(voidrou annorou)=no_undo;
int (*anxDclvda)(int size)=plain_dclvda;
int (*anxRegisterTextvar)(char *name,textvar varrou)=plain_registertextvar;
int (*anxRegisterGlobal)(globcmd rouptr)=plain_registerglobal;
int (*anxRegisterGlobalFix)(globcmd rouptr,int place)=plain_registerglobalfix;
int (*anxRegisterModule)(struct module *mod)=plain_registermodule;
int (*anxDclmrq)(int size)=plain_dclmrq;
int (*anxRegisterAgent)(struct agent *agdptr)=plain_registeragent;
int (*anxHookVoid)(int handle,voidrou rouptr)=plain_hookvoid;
int (*anxHookAnnounce)(voidrou annorou)=plain_hookannounce;
char anxcompatible[]="ANNEX RELOADER-COMPATIBLE DLL";
int anxreloader=0;                 /* is the reloader there?               */

/* Look for the reloader. */
int EXPORT
anxLoaderInit(void)
{
     HMODULE loader;
     int (*inform)(void)=NULL;

     if (DosGetModHandle("ANXLOADR",&loader)) {
          loader=0;
          return(0);
     }
     if (DosGetProcAddr(loader,"_ANXINFORMINIT",(PFN *)&inform)) {
          return(0);
     }
     if (!(*inform)()) {
          return(0);
     }
     if (DosGetProcAddr(loader,"_ANXUNREGISTERTEXTVAR",(PFN *)&anxUnregisterTextvar)
      || DosGetProcAddr(loader,"_ANXUNREGISTERGLOBAL",(PFN *)&anxUnregisterGlobal)
      || DosGetProcAddr(loader,"_ANXUNREGISTERMODULE",(PFN *)&anxUnregisterModule)
      || DosGetProcAddr(loader,"_ANXDCLVDA",(PFN *)&anxDclvda)
      || DosGetProcAddr(loader,"_ANXREGISTERTEXTVAR",(PFN *)&anxRegisterTextvar)
      || DosGetProcAddr(loader,"_ANXREGISTERGLOBAL",(PFN *)&anxRegisterGlobal)
      || DosGetProcAddr(loader,"_ANXREGISTERGLOBALFIX",(PFN *)&anxRegisterGlobalFix)
      || DosGetProcAddr(loader,"_ANXREGISTERMODULE",(PFN *)&anxRegisterModule)
      || DosGetProcAddr(loader,"_ANXDCLMRQ",(PFN *)&anxDclmrq)
      || DosGetProcAddr(loader,"_ANXUNREGISTERAGENT",(PFN *)&anxUnregisterAgent)
      || DosGetProcAddr(loader,"_ANXREGISTERAGENT",(PFN *)&anxRegisterAgent)
      || DosGetProcAddr(loader,"_ANXHOOKVOID",(PFN *)&anxHookVoid)
      || DosGetProcAddr(loader,"_ANXUNHOOKVOID",(PFN *)&anxUnHookVoid)
      || DosGetProcAddr(loader,"_ANXHOOKANNOUNCE",(PFN *)&anxHookAnnounce)
      || DosGetProcAddr(loader,"_ANXUNHOOKANNOUNCE",(PFN *)&anxUnHookAnnounce)) {
          return(0);
     }
     anxreloader=1;
     return(1);
}

/* Stgopt() without memory to be freed. */
char *
anxstgopt(
int msgnum)
{
     static char option[OPTSIZ];
     char *cp;

     cp=stgopt(msgnum);
     stzcpy(option,cp,OPTSIZ);
     free(cp);
     return(option);
}

/* Worldgroup can't take anything back. */
int
no_undo()
{
     return(0);
}

/* Reserve per-user volatile data through the standard host API. */
int
plain_dclvda(
int size)
{
     dclvda(size);
     return(1);
}

/* Register a global command with the default priority. */
int
plain_registerglobal(
globcmd rouptr)
{
     anxglobalfix(rouptr,ANYTIME);
     return(1);
}

/* Register a global command with the supplied priority. */
int
plain_registerglobalfix(
globcmd rouptr,
int place)
{
     anxglobalfix(rouptr,place);
     return(1);
}

/* Register a text variable through the standard host API. */
int
plain_registertextvar(
char *name,
textvar varrou)
{
     register_textvar(name,varrou);
     return(1);
}

/* Register a module through the standard host API. */
int
plain_registermodule(
struct module *mod)
{
     return(register_module(mod));
}

/* Reserve storage for a module request through the host API. */
int
plain_dclmrq(
int size)
{
     dclmrq(size);
     return(1);
}

/* Register a client/server agent through the host API. */
int
plain_registeragent(
struct agent *agdptr)
{
     register_agent(agdptr);
     return(1);
}

/* Register a callback for system announcements. */
int
plain_hookannounce(
voidrou annorou)
{
     hook_announce(annorou);
     return(1);
}

/* Append a callback to the host hook array. */
int
plain_hookvoid(
int handle,
voidrou rouptr)
{
     add2arr(handle,&rouptr);
     return(1);
}

/* Mark the end of the loader compatibility routines. */
void EXPORT
anxloalk_end_funcs(void)
{
}
