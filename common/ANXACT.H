/***************************************************************************
 *                                                                         *
 *   ANXACT.H                                                              *
 *                                                                         *
 *   Activation of the Annex modules (ANXACT.C).                           *
 *                                                                         *
 ***************************************************************************/

#ifndef __ANXACT_H
#define __ANXACT_H

extern SHORT actchecked;           /* has the code been checked?           */
extern SHORT activated;            /* may everybody use the module?        */

VOID scramble(ULONG *number);
VOID checkact(CHAR *actcode,CHAR *product);
VOID showact(CHAR *module,CHAR *note);

#endif
