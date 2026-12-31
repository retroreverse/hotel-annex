/***************************************************************************
 *                                                                         *
 *   THUNK.C                                                               *
 *                                                                         *
 *   Put a routine in the place of another one, in memory: the first       *
 *   bytes of the old routine become a call of the new one.                *
 *                                                                         *
 ***************************************************************************/

#include "gctypdef.h"
#include "thunk.h"
#include <stdlib.h>
#include <string.h>

#define CALLIND   0x15ff           /* CALL DWORD PTR [address]             */
#define NEARRET   0xc3             /* RET                                  */

/* Put the new routine in, or the old. */
BOOL EXPORT
ThunkInOut(
struct thunk *thunk,
INT in)
{
     DWORD access;

     if (thunk == NULL) {
          return(FALSE);
     }
     if (!VirtualProtect(thunk->oldrou,sizeof(struct jumpcode),PAGE_EXECUTE_READWRITE,&access)) {
          return(FALSE);
     }
     memcpy(thunk->oldrou,in ? thunk->patch : thunk->saved,sizeof(struct jumpcode));
     if (!VirtualProtect(thunk->oldrou,sizeof(struct jumpcode),PAGE_EXECUTE,&access)) {
          return(FALSE);
     }
     return(TRUE);
}

/* Prepare it, and put it in if "in". */
struct thunk * EXPORT
ThunkCreate(
VOID *oldrou,
VOID *newrou,
INT in)
{
     struct thunk *thunk;
     struct jumpcode code={CALLIND,0,NEARRET};

     if (oldrou == NULL || newrou == NULL) {
          return(NULL);
     }
     thunk=calloc(1,sizeof(struct thunk));
     thunk->oldrou=oldrou;
     thunk->newrou=newrou;
     memcpy(thunk->saved,oldrou,sizeof(struct jumpcode));
     memcpy(thunk->patch,&code,sizeof(struct jumpcode));
     ((struct jumpcode *)thunk->patch)->target=(DWORD)&thunk->newrou;
     if (in && !ThunkInOut(thunk,TRUE)) {
          free(thunk);
          return(NULL);
     }
     return(thunk);
}

/* Release the executable storage allocated for a thunk. */
VOID EXPORT
ThunkDestroy(
struct thunk *thunk)
{
     if (thunk != NULL) {
          ThunkInOut(thunk,FALSE);
          free(thunk);
     }
}
