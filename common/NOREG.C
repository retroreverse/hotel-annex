/***************************************************************************
 *                                                                         *
 *   NOREG.C                                                               *
 *                                                                         *
 *   Stands in for the scrambling of the activation check (ANXACT.C) in    *
 *   the modules that come with HOTELeconference and need no code.         *
 *                                                                         *
 ***************************************************************************/

#include "gcomm.h"
#include "anxact.h"

VOID
scramble(                          /* leaves the number as it is           */
ULONG *number)
{
     *number=*number;
}
