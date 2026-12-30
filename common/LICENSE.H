/***************************************************************************
 *                                                                         *
 *   LICENSE.H                                                             *
 *                                                                         *
 *   Constants of the activation check (ANXACT.C, ANXREG.C).               *
 *   They stand in a file of their own so that they can be left out of a   *
 *   published copy.  Do not publish or commit this file.                  *
 *                                                                         *
 ***************************************************************************/

#ifndef __LICENSE_H
#define __LICENSE_H

#define ACTDIGITS  "ABCDEFGHIJKLMNPQRSTUVWXYZ3456789"/* the digits of a code */
#define ACTTIMES   9L              /* steps of the decoding */
#define ACTADD     30059L          
#define ACTMASK    32767L          
#define ACTMUL     151L            
#define ACTEPOCH   5844            /* first day of the dates in a code */
#define ACTKEY1    546L            
#define ACTKEY2    1092L           
#define ACTKEY3    273L            
#define ACTDEMO    366             /* longest demo */
#define ACTNEWER   731             /* longest time that updates are free */
#define ACTFULL    65535           /* value of activated */

#endif
