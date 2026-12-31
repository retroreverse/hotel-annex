/***************************************************************************
 *                                                                         *
 *   ANXGLFIX.C                                                            *
 *                                                                         *
 *   Annex Global Handler Fix 1.02 for Worldgroup DOS, 1 August 1996.      *
 *                                                                         *
 *   Keeps the global command handlers of all modules in the order of a    *
 *   priority (1=first, 1000=last): the one that a module asks for, or     *
 *   the one that ANXGLFIX.CFG gives to the module's DLL.                  *
 *                                                                         *
 *   Rebuilt from ANXGLFIX.DLL: the names of the exported functions are    *
 *   the original ones, the others and the comments are ours.              *
 *                                                                         *
 ***************************************************************************/

#include "gcomm.h"
#include "majorbbs.h"
#include "phapi.h"
#include "anxvers.h"

#define CFGFILE   "ANXGLFIX.CFG"   /* priorities of the modules            */
#define BLANKS    " \t\r\n"
#define MAXCMDS   50               /* most global command handlers         */
#define PRIOMIN   1                /* priorities                           */
#define PRIOMAX   1000
#define PRIODEF   500
#define PRIOMASK  0x3ff
#define PRIOASKED 0x400            /*   flag: the module asked for it      */
#define RESORT    60               /* seconds between looks at globs[]     */

struct prioentry {                 /* a global command handler             */
     int prio;
     int (*rouptr)();
};

void resort_handlers(void);

char dllversion[]="[[[DLLVERSION=1.02]]]"; /* Embedded DLL version marker. */
int ncommands=0;
struct prioentry commands[MAXCMDS]={0};      /* the handlers in their order */

/* What module is this? */
int EXPORT
anxversion__anxglfix(
struct anxversion *answer)
{
     if (answer == NULL) {
          return(0);
     }
     stzcpy(answer->name,"Annex Global Handler Fix",sizeof(answer->name));
     stzcpy(answer->version,"1.02",sizeof(answer->version));
     answer->registered=0;
     stzcpy(answer->date,__DATE__,sizeof(answer->date));
     stzcpy(answer->time,__TIME__,sizeof(answer->time));
     answer->bbs=WGVERSION;
     answer->compiler=__BORLANDC__;
     return(1);
}

/* Install the global command, cycle and text-variable hooks. */
void EXPORT
init__anxglfix(void)
{
     usrnum=-1;
     rtkick(1,resort_handlers);
     shocst("Annex Global Handler Fix 1.02","(compiled with WG & BC4.5)");
}

/* Release the global command fixer's shutdown resources. */
void
finish_up(void)
{
}

/* Priority of a handler in the file. */
int
config_priority(
int (*rouptr)())
{
     unsigned selector;
     char dllname[9];
     int prio=PRIODEF;
     FILE *fp;
     char *word;
     char line[80];

     for (selector=(unsigned)((long)rouptr>>16) ; selector > 7 ; selector-=8) {
          if (DosGetModName(selector,sizeof(line),line) == 0) {
               break;
          }
     }
     if (selector <= 7) {
          return(PRIODEF);
     }
     stzcpy(dllname,fnroot(line),sizeof(dllname));
     fp=fopen(CFGFILE,"rt");
     if (fp == NULL) {
          return(PRIODEF);
     }
     while (fgets(line,sizeof(line)-1,fp) != NULL) {
          word=strtok(line,BLANKS);
          if (word != NULL && sameas(word,dllname)) {
               word=strtok(NULL,BLANKS);
               prio=(word != NULL) ? atol(word) : PRIODEF;
               break;
          }
     }
     fclose(fp);
     if (prio < PRIOMIN || prio > PRIOMAX) {
          prio=PRIODEF;
     }
     return(prio);
}

/* Put a handler in its place. */
void
insert_handler(
int (*rouptr)(),
int prio)
{
     int i,j;

     if (ncommands < MAXCMDS) {
          for (i=0 ; i < ncommands ; i++) {
               if ((commands[i].prio&PRIOMASK) > (prio&PRIOMASK)) {
                    break;
               }
          }
          for (j=ncommands ; j > i ; j--) {
               commands[j]=commands[j-1];
          }
          commands[i].prio=prio;
          commands[i].rouptr=rouptr;
          ncommands++;
     }
}

/* Remove a handler and close the gap in the command table. */
void
remove_handler(
int number)
{
     int i;

     if (ncommands == 0) {
          return;
     }
     ncommands--;
     for (i=number ; i < ncommands ; i++) {
          commands[i]=commands[i+1];
     }
}

/* Bring globs[] in our order. */
void
sort_handlers(void)
{
     int i,j;

     for (i=0 ; i < ncommands ; i++) {
          for (j=0 ; j < nglobs ; j++) {
               if (globs[j] == commands[i].rouptr) {
                    break;
               }
          }
          if (j >= nglobs) {
               remove_handler(i--);
          }
     }
     for (j=0 ; j < nglobs ; j++) {
          for (i=0 ; i < ncommands ; i++) {
               if (globs[j] == commands[i].rouptr) {
                    break;
               }
          }
          if (i >= ncommands) {
               insert_handler(globs[j],config_priority(globs[j]));
          }
     }
     for (i=0 ; i < ncommands ; i++) {
          globs[i]=commands[i].rouptr;
     }
     nglobs=ncommands;
}

/* Once a minute. */
void
resort_handlers(void)
{
     sort_handlers();
     rtkick(RESORT,resort_handlers);
}

/* Register a handler with a priority. */
int EXPORT
GlobalFixCmd(
int (*rouptr)(),
int prio)
{
     if (prio < PRIOMIN || prio > PRIOMAX) {
          shocst("ERROR: INVALID GLOBAL PRIO","(globalcmd with prio %d not registered)",prio);
          return(3);
     }
     globalcmd(rouptr);
     insert_handler(rouptr,prio|PRIOASKED);
     sort_handlers();
     return(0);
}

/* The handlers and their priorities. */
struct prioentry * EXPORT
GlobalCmdList(
int *count)
{
     *count=ncommands;
     return(commands);
}
