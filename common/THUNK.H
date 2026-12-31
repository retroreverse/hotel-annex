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
     DWORD target; /* +0x02 Address operand of the indirect call. */
     BYTE ret;                     /*   RET                                */
};

#pragma pack(pop)

struct thunk {
     VOID *oldrou;                 /*   the routine that is replaced       */
     VOID *newrou;                 /*   and the one that replaces it       */
     BYTE saved[sizeof(struct jumpcode)]; /* Original instruction bytes restored when disabling the thunk. */
     BYTE patch[sizeof(struct jumpcode)]; /* Replacement instruction bytes installed when enabling the thunk. */
};

BOOL EXPORT ThunkInOut(struct thunk *thunk,INT in);
struct thunk * EXPORT ThunkCreate(VOID *oldrou,VOID *newrou,INT in);
VOID EXPORT ThunkDestroy(struct thunk *thunk);

#endif
