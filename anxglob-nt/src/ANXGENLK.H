/***************************************************************************
 *                                                                         *
 *   ANXGENLK.H                                                            *
 *                                                                         *
 *   Routines that a later ANXGLFIX.DLL calls at the logon (ANXGENLK.C).   *
 *                                                                         *
 ***************************************************************************/

#ifndef __ANXGENLK_H
#define __ANXGENLK_H

typedef INT (*genrou)();

#define GENLOGGEDON 5              /* the user is logged on                */
#define GENCHECK    7              /* may this user (CHAR *userid) log on? */
#define GENREMOVE   1              /*   added to them: remove the routine  */
#define GENPRIO     300            /* priority of our routines             */

INT anxgenfunc(USHORT what,genrou rouptr,USHORT prio);

#endif
