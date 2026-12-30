/***************************************************************************
 *                                                                         *
 *   ANXVERS.H                                                             *
 *                                                                         *
 *   What every Annex module answers when it is asked for its version.     *
 *                                                                         *
 ***************************************************************************/

#ifndef __ANXVERS_H
#define __ANXVERS_H

struct anxversion {
     SHORT spare;
     CHAR name[32];
     CHAR version[8];
     CHAR registered;
     CHAR date[12];                /*   when it was compiled               */
     CHAR time[9];
     SHORT bbs;                    /*   Worldgroup version                 */
     SHORT compiler;               /*   Borland C++ version                */
};

#define WGVERSION 0x300

                                   /* anxrequest__me(): what is wanted     */
#define ASKUSERS  1                /*   who is in this module?             */
#define ASKBUSY   2                /*   can it be unloaded?                */
#define ASKSTOP   3                /*   let nobody in                      */
#define ASKGO     4                /*   let users in again                 */
#define ASKVERS   5                /*   version                            */
#define ASKNOP    6
                                   /* and the answers                      */
#define ASKOK     -4
#define ASKNO     -3
#define ASKFAIL   -2
#define ASKWHAT   -1

#endif
