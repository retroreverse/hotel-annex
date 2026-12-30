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
#define ACTTIMES   9              /* steps of the decoding */
#define ACTADD     30059          
#define ACTMASK    32767          
#define ACTMUL     151            
#define ACTEPOCH   5844            /* first day of the dates in a code */
#define ACTKEY1    546            
#define ACTKEY2    1092           
#define ACTKEY3    273            
#define ACTDEMO    366             /* longest demo */
#define ACTNEWER   731             /* longest time that updates are free */
#define ACTFULL    65535           /* value of activated */

                                   /* codes of the first kind (oldcode())  */
#define OLDDIVIDE  32768L
#define OLDEPOCH   5479L            /*   first day of the dates            */
#define OLDDEMO    365L              /*   longest demo                      */
#define OLDLAST    6056             /*   last day that they are taken      */

#endif
