/***************************************************************************
 *                                                                         *
 *   ANXACT.C                                                              *
 *                                                                         *
 *   Activation of the Annex modules.  Its constants are in LICENSE.H.     *
 *                                                                         *
 ***************************************************************************/

#include "gcomm.h"
#include "majorbbs.h"
#include "anxact.h"
#include "license.h"

#define ACTOK     1                /* values of actchecked                 */
#define ACTNONE   2                /*   no valid code                      */
#define ACTWRONG  3                /*   code of another product or BBS     */
#define ACTOVER   4                /*   the demo is over                   */
#define ACTOLD    5                /*   code of an older version           */

extern long anxproductid;

int actchecked=0;                  /* what checkact() found                */
int activated=0;                   /* may everybody use the module?        */
int demodays=0;                    /* days left of a demo                  */
int updatedays=0;                  /* days left before an update is needed */
char actdigits[]=ACTDIGITS;

int
digit(                             /* value of a digit of a code           */
char *digits,
char letter)
{
     int i;

     for (i=0 ; i < 32 ; i++) {
          if (toupper(letter) == digits[i]) {
               return(i);
          }
     }
     return(0);
}

int
decode(                            /* get the three numbers in a code      */
char *code,
long *first,
long *second,
long *third,
long number)
{
     long a=0L;
     long b=0L;
     long c=0L;
     long mask;
     char *cp;
     int i;

     cp=code+8;
     for (i=0 ; i < 3 ; i++) {
          c=(c<<5)+digit(actdigits,*cp--);
          b=(b<<5)+digit(actdigits,*cp--);
          a=(a<<5)+digit(actdigits,*cp--);
     }
     if (!(a|b|c)) {
          return(0);
     }
     a=(a*ACTTIMES+ACTADD)&ACTMASK;
     b=(b*ACTTIMES+ACTADD)&ACTMASK;
     c=(c*ACTTIMES+ACTADD)&ACTMASK;
     scramble(&number);
     mask=((number>>15)^number)&ACTMASK;
     mask=(mask*ACTMUL)&ACTMASK;
     a=a^mask;
     mask=(mask*ACTMUL)&ACTMASK;
     b=b^mask;
     mask=(mask*ACTMUL)&ACTMASK;
     c=c^mask;
     *second=a^c;
     *third=a^b;
     *first=*second^a^*third;
     return(1);
}

void
checkbbs(                          /* is this The Major BBS?               */
char *module)                      /*   its menus are not in BBSMENU.DAT   */
{
     struct ffblk fb;

     if (!fnd1st(&fb,"bbsmenu.dat",0)) {
          catastro("You are running the Worldgroup version of %s.\rYou should replace it with the 6.25 version.\rSee the manual for details.\r",module);
     }
}

void
checkact(                          /* check the code of the sysop          */
char *actcode,
char *product)
{
     unsigned now;
     long id;
     long version;
     long day;
     long prodid;
     long prodver;
     long prodday;
     long last;
     long mask;

     now=cofdat(today())-ACTEPOCH;
     actchecked=activated=demodays=updatedays=0;
     if (!decode(actcode,&id,&version,&day,atol(bturno))) {
          actchecked=ACTNONE;
          return;
     }
     if (!decode(product,&prodid,&prodver,&prodday,anxproductid)) {
          activated=ACTFULL;
          actchecked=ACTOK;
          return;
     }
     id^=ACTKEY1;
     version^=ACTKEY2;
     mask=((prodday&16)/4+1)*ACTKEY3;
     prodid^=mask;
     prodver^=mask*2;
     if (id != prodid || (version&7) != (prodver&7)) {
          actchecked=ACTWRONG;
          return;
     }
     last=((version>>3)<<2)+(day&3);
     if (last) {
          if (now > last) {
               actchecked=ACTOVER;
          }
          else if (now+ACTDEMO < last) {
               actchecked=ACTWRONG;
          }
          if (actchecked) {
               return;
          }
          demodays=last+1-now;
     }
     last=((prodver>>3)<<2)+(prodday&3);
     if (last > 0 && now > last) {
          actchecked=ACTOLD;
          return;
     }
     if (now+ACTNEWER < last) {
          activated=ACTFULL;
          actchecked=ACTOK;
          return;
     }
     updatedays=last+1-now;
     actchecked=ACTOK;
     activated=1;
}

void
showact(                           /* tell the sysop on the main console   */
char *module,
char *note)
{
     int channel;
     char title[40];

     channel=usrnum;
     switch (actchecked) {
     case 0:
          return;
     case ACTOK:
          if (demodays > 0 && demodays < 4) {
               sprintf(title,"%s DEMO ALMOST UP!",module);
               usrnum=-1;
               shocst(title,"(%d days left - call us at 1-800-GO-ANNEX to buy me!)",demodays);
               usrnum=channel;
          }
          else if (updatedays > 0 && updatedays < 30) {
               sprintf(title,"%s IS OUT OF DATE!",module);
               usrnum=-1;
               shocst(title,"(%d days left - please upgrade to a newer version!)",updatedays);
               usrnum=channel;
          }
          return;
     case ACTOLD:
          sprintf(title,"%s IS OUT OF DATE!",module);
          usrnum=-1;
          shocst(title,"(Call us at 1-800-GO-ANNEX for a newer version!)");
          usrnum=channel;
          return;
     case ACTNONE:
          sprintf(title,"%s UNREGISTERED!",module);
          break;
     case ACTOVER:
          sprintf(title,"%s DEMO EXPIRED!",module);
          break;
     case ACTWRONG:
          sprintf(title,"%s SERIAL INVALID!",module);
          break;
     }
     usrnum=-1;
     shocst(title,note);
     usrnum=channel;
}

int
oldcode(                           /* check a code of the first kind       */
char *actcode,                     /*   0=ok, 1=too old, 2=wrong, 3=none   */
char *product)                     /*   three letters and a digit          */
{
     long a,b,c;
     long id;
     long version;
     long day;
     long number;
     long given;
     long wanted;
     long last;
     long now;
     char *cp;
     int i;

     now=cofdat(today());
     cp=actcode+8;
     if (actcode == NULL || *actcode == '\0') {
          return(3);
     }
     a=b=c=0L;
     for (i=2 ; i >= 0 ; i--) {
          a=(a<<5)+digit(actdigits,*cp--);
          b=(b<<5)+digit(actdigits,*cp--);
          c=(c<<5)+digit(actdigits,*cp--);
     }
     a=(a*ACTTIMES+ACTADD)&ACTMASK;
     b=(b*ACTTIMES+ACTADD)&ACTMASK;
     c=(c*ACTTIMES+ACTADD)&ACTMASK;
     number=atol(bturno);
     number=((number/OLDDIVIDE)^number)&ACTMASK;
     number=(number*ACTMUL)&ACTMASK;
     a^=number;
     number=(number*ACTMUL)&ACTMASK;
     b^=number;
     number=(number*ACTMUL)&ACTMASK;
     c^=number;
     version=a^c;
     day=a^b;
     id=a^version^day;
     given=(id<<3)+(version&7);
     last=version>>3;
     wanted=0L;
     for (i=0 ; i < 3 ; i++) {
          wanted=wanted*26+product[i]-'A';
     }
     wanted=wanted*10+product[3]-'0';
     if (given != wanted) {
          return(2);
     }
     if (last == 0L) {
          return(0);
     }
     if (now-OLDEPOCH > last) {
          return(1);
     }
     if (now-OLDEPOCH+OLDDEMO < last) {
          return(2);
     }
     return(0);
}

int
oldact(                            /* is there a code of the first kind,   */
char *actcode,                     /*   and may it still be used?          */
char *product,
char *module)
{
     int channel;
     int daysleft;
     char title[40];
     char note[]="(Please call us at 1-800-GO-ANNEX for a FREE new actcode!)";

     channel=usrnum;
     daysleft=OLDLAST-cofdat(today());
     if (oldcode(actcode,product) == 0) {
          if (daysleft >= 0) {
               sprintf(title,"%s ACTCODE IS OLD!",module);
               usrnum=-1;
               shocst(title,note);
               usrnum=channel;
               return(1);
          }
          sprintf(title,"%s ACTCODE DIED!",module);
          usrnum=-1;
          shocst(title,note);
          usrnum=channel;
     }
     return(0);
}
