/***************************************************************************
 *                                                                         *
 *   ANXADDON.H                                                            *
 *                                                                         *
 *   What the add-on modules of HOTELeconference have in common.           *
 *                                                                         *
 ***************************************************************************/

#ifndef __ANXADDON_H
#define __ANXADDON_H

#include "anxloalk.h"
#include "anxvers.h"
#include "hotlink.h"



                                   /* what module is this?                 */
#define ANXVERSION(modname,modversion) \
SHORT EXPORT \
anxversion__me( \
struct anxversion *answer) \
{ \
     if (answer == NULL) { \
          return(0); \
     } \
     stzcpy(answer->name,modname,sizeof(answer->name)); \
     stzcpy(answer->version,modversion,sizeof(answer->version)); \
     answer->registered=0; \
     stzcpy(answer->date,__DATE__,sizeof(answer->date)); \
     stzcpy(answer->time,__TIME__,sizeof(answer->time)); \
     answer->bbs=WGVERSION; \
     answer->compiler=__BORLANDC__; \
     return(1); \
}

                                   /* another module wants something: the  */
                                   /* add-ons never have users of their own*/
#define ANXREQUEST \
INT EXPORT \
anxrequest__me( \
INT what, \
VOID *answer) \
{ \
     INT rc; \
 \
     switch (what) { \
     case ASKUSERS: \
          memset(answer,0,nterms*sizeof(SHORT)); \
          return(ASKOK); \
     case ASKBUSY: \
     case ASKSTOP: \
     case ASKGO: \
     case ASKNOP: \
          return(ASKOK); \
     case ASKVERS: \
          rc=anxversion__me(answer); \
          return(rc ? ASKOK : ASKFAIL); \
     default: \
          return(ASKWHAT); \
     } \
}

                                   /* the same for the add-ons that have a */
                                   /* product number of their own          */
#define ANXPRODVERSION(modname,modversion) \
SHORT EXPORT \
anxversion__me( \
struct anxversion *answer) \
{ \
     if (answer == NULL) { \
          return(0); \
     } \
     stzcpy(answer->name,modname,sizeof(answer->name)); \
     stzcpy(answer->version,modversion,sizeof(answer->version)); \
     if (actchecked) { \
          answer->registered=(activated ? 'Y' : 'N'); \
     } \
     else { \
          answer->registered=0; \
     } \
     stzcpy(answer->date,__DATE__,sizeof(answer->date)); \
     stzcpy(answer->time,__TIME__,sizeof(answer->time)); \
     answer->bbs=WGVERSION; \
     answer->compiler=__BORLANDC__; \
     return(1); \
}

#define ANXPRODREQUEST \
INT EXPORT \
anxrequest__me( \
INT what, \
VOID *answer) \
{ \
     INT rc; \
 \
     switch (what) { \
     case ASKUSERS: \
          memset(answer,0,nterms*sizeof(SHORT)); \
          return(ASKOK); \
     case ASKBUSY: \
          if (!anxreloader) { \
               return(ASKNO); \
          } \
     case ASKSTOP: \
     case ASKGO: \
     case ASKNOP: \
          return(ASKOK); \
     case ASKVERS: \
          rc=anxversion__me(answer); \
          return(rc ? ASKOK : ASKFAIL); \
     default: \
          return(ASKWHAT); \
     } \
}

#endif
