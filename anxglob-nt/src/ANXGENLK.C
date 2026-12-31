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

/* A function of ANXGLFIX.DLL. */
FARPROC
find_fixer(
CHAR *name)
{
     HMODULE fixer;

     fixer=GetModuleHandle("ANXGLFIX");
     if (fixer == NULL) {
          return(NULL);
     }
     return(GetProcAddress(fixer,name));
}

/* Register a global command handler. */
INT
anxglobalfix(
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

/* Add or remove a routine that is. */
INT
anxgenfunc(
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

/* Value of a text variable. */
CHAR *
anxevaltvar(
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
