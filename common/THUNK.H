/***************************************************************************
 *                                                                         *
 *   THUNK.H                                                               *
 *                                                                         *
 *   Put a routine in the place of another one, in memory (THUNK.C).       *
 *                                                                         *
 ***************************************************************************/

#ifndef __THUNK_H
#define __THUNK_H

#include <windows.h>

#pragma pack(push,1)

struct jumpcode {                  /* what is written over the routine     */
     WORD callind;                 /*   CALL DWORD PTR [target]            */
     DWORD target;
     BYTE ret;                     /*   RET                                */
};

#pragma pack(pop)

struct thunk {
     VOID *oldrou;                 /*   the routine that is replaced       */
     VOID *newrou;                 /*   and the one that replaces it       */
     BYTE saved[sizeof(struct jumpcode)];
     BYTE patch[sizeof(struct jumpcode)];
};

BOOL EXPORT ThunkInOut(struct thunk *thunk,INT in);
struct thunk * EXPORT ThunkCreate(VOID *oldrou,VOID *newrou,INT in);
VOID EXPORT ThunkDestroy(struct thunk *thunk);

#endif
