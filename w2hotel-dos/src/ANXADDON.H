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
#include "anxact.h"

                                   /* for the activation check (ANXACT.C): */
                                   /* this module needs no code            */
#define ANXFREE \
void \
scramble( \
unsigned long *number) \
{ \
     *number=*number; \
}

                                   /* what module is this?                 */
#define ANXVERSION(modname,modversion) \
int EXPORT \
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
                                   /* add-ons never have users of their own */
#define ANXREQUEST \
int EXPORT \
anxrequest__me( \
int what, \
void *answer) \
{ \
     int rc; \
 \
     switch (what) { \
     case ASKUSERS: \
          setmem(answer,nterms*sizeof(int),0); \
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
int EXPORT \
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
int EXPORT \
anxrequest__me( \
int what, \
void *answer) \
{ \
     int rc; \
 \
     switch (what) { \
     case ASKUSERS: \
          setmem(answer,nterms*sizeof(int),0); \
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
