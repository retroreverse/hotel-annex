/***************************************************************************
 *                                                                         *
 *   ANXGFLNK.C                                                            *
 *                                                                         *
 *   Link to the Annex Global Handler Fix (ANXGLFIX.DLL).                  *
 *                                                                         *
 ***************************************************************************/

#include "gcomm.h"
#include "majorbbs.h"
#include "anxloalk.h"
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

/* Add or remove a cycle routine. */
INT
anxcycfunc(
voidrou rouptr,
USHORT what)
{
     INT (*globalfixcycfunc)(voidrou rouptr,USHORT what);

     globalfixcycfunc=(INT (*)(voidrou,USHORT))find_fixer("_GlobalFixCycfunc");
     if (globalfixcycfunc == NULL) {
          return(2);
     }
     return((*globalfixcycfunc)(rouptr,what));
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
