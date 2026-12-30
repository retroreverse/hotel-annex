/***************************************************************************
 *                                                                         *
 *   ANXGENLK.C                                                            *
 *                                                                         *
 *   Link to the Annex Global Handler Fix (ANXGLFIX.DLL), as ANXGFLNK.C,   *
 *   but for a later version of it, which has routines for the logon.      *
 *                                                                         *
 ***************************************************************************/

#include "gcomm.h"
#include "majorbbs.h"
#include "anxloalk.h"
#include "anxgenlk.h"
#include <windows.h>

FARPROC
find_fixer(                        /* a function of ANXGLFIX.DLL           */
CHAR *name)
{
     HMODULE fixer;

     fixer=GetModuleHandle("ANXGLFIX");
     if (fixer == NULL) {
          return(NULL);
     }
     return(GetProcAddress(fixer,name));
}

INT
anxglobalfix(                      /* register a global command handler    */
globcmd rouptr,
USHORT prio)
{
     INT (*globalfixcmd)(globcmd rouptr,USHORT prio);

     globalfixcmd=(INT (*)(globcmd,USHORT))find_fixer("_GlobalFixCmd");
     if (globalfixcmd == NULL) {
          globalcmd(rouptr);
          return(1);
     }
     return((*globalfixcmd)(rouptr,prio));
}

INT
anxgenfunc(                        /* add or remove a routine that is      */
USHORT what,                       /*   called at the logon                */
genrou rouptr,
USHORT prio)
{
     INT (*globalfixgenfunc)(USHORT what,genrou rouptr,USHORT prio);

     globalfixgenfunc=(INT (*)(USHORT,genrou,USHORT))find_fixer("_GlobalFixGenfunc");
     if (globalfixgenfunc == NULL) {
          return(2);
     }
     return((*globalfixgenfunc)(what,rouptr,prio));
}

CHAR *
anxevaltvar(                       /* value of a text variable             */
CHAR *name)
{
     CHAR *(*evaltvar)(CHAR *name);
     INT i;

     evaltvar=(CHAR *(*)(CHAR *))find_fixer("_evaltvar");
     if (evaltvar == NULL) {
          i=findtvar(name);
          if (i < 0) {
               return("");
          }
          return((*txtvars[i].varrou)());
     }
     return((*evaltvar)(name));
}
