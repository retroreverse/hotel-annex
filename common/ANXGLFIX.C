/***************************************************************************
 *                                                                         *
 *   ANXGLFIX.C                                                            *
 *                                                                         *
 *   Annex Global Handler Fix 3.10 for Worldgroup NT, 22 March 1998.       *
 *                                                                         *
 *   Keeps the global command handlers of all modules in the order of a    *
 *   priority (1=first, 1000=last): the one that a module asks for, or     *
 *   the one that ANXGLFIX.CFG gives to the module's DLL.  It also lets    *
 *   modules hook the cycle routines, and replaces the server's            *
 *   replacement of text variables, grbtxv(), by a faster one.             *
 *                                                                         *
 *   Rebuilt from ANXGLFIX.DLL: the names of the exported functions are    *
 *   the original ones, the others and the comments are ours.              *
 *                                                                         *
 ***************************************************************************/

#include "gcomm.h"
#include "majorbbs.h"
#include "anxvers.h"
#include "thunk.h"
#include <windows.h>
#include <stdarg.h>
#include <time.h>

#define CFGFILE   "ANXGLFIX.CFG"   /* priorities of the modules            */
#define BLANKS    " \t\r\n"
#define MAXCMDS   50               /* most global command handlers         */
#define PRIOMIN   1                /* priorities                           */
#define PRIOMAX   1000
#define PRIODEF   500
#define PRIOMASK  0x3ff
#define PRIOASKED 0x400            /*   flag: the module asked for it      */
#define RESORT    60               /* seconds between looks at globs[]     */
#define TEXTSIZ   0x4000           /* longest text of a text variable      */

typedef CHAR *(*textvar)(CHAR *name);

struct prioentry {                 /* a global command handler             */
     USHORT prio;
     INT (*rouptr)();
};

struct routines {                  /* a list of cycle routines             */
     VOID (**list)(VOID);
     USHORT count;
};

#define CYCADDCHN 0                /* GlobalFixCycfunc(): add to chncyc    */
#define CYCDELCHN 1                /*   remove from it                     */
#define CYCADDSYS 2                /*   add to syscyc                      */
#define CYCDELSYS 3                /*   remove from it                     */

INT EXPORT our_grbtxv(INT unused,CHAR *text);
SHORT EXPORT anxversion__anxglfix(struct anxversion *answer);
VOID EXPORT init__anxglfix(VOID);
INT EXPORT GlobalFixCmd(INT (*rouptr)(),USHORT prio);
struct prioentry * EXPORT GlobalCmdList(USHORT *count);
INT EXPORT GlobalFixCycfunc(VOID (*rouptr)(VOID),USHORT what);
CHAR * EXPORT evaltvar(CHAR *name);
VOID EXPORT end_funcs(VOID);
GBOOL debug_print(CHAR *format,...);
VOID finish_up(VOID);
INT visible_length(CHAR *text);
VOID resort_handlers(VOID);
VOID channel_cycle(VOID);
VOID system_cycle(VOID);

USHORT ncommands=0;
struct routines chnroutines={NULL,0};
struct routines sysroutines={NULL,0};
CHAR *vartext=NULL;                /* value of a text variable             */

struct prioentry commands[MAXCMDS];/* the handlers in their order          */
VOID (*old_chncyc)(VOID);
VOID (*old_syscyc)(VOID);
INT varwidth;                      /*   its width on the screen            */
INT varlength;                     /*   its length in bytes                */
INT varspare;                      /*   (not used)                         */
struct thunk *grbtxv_thunk;

/* Write a line to the debug file. */
GBOOL
debug_print(
CHAR *format,...)                  /*   (not used)                         */
{
     va_list args;
     FILE *fp;
     time_t clock;
     struct tm *t;

     fp=fopen("ANXGLFIX.OUT","at");
     if (fp == NULL) {
          return(FALSE);
     }
     clock=time(NULL);
     t=localtime(&clock);
     fprintf(fp,"%2d/%02d/%02d %2d:%02d:%02d  ",t->tm_mon+1,t->tm_mday,t->tm_year,t->tm_hour,t->tm_min,t->tm_sec);
     va_start(args,format);
     vfprintf(fp,format,args);
     fclose(fp);
     return(TRUE);
}

/* What module is this? */
SHORT EXPORT
anxversion__anxglfix(
struct anxversion *answer)
{
     if (answer == NULL) {
          return(0);
     }
     stzcpy(answer->name,"Annex Global Handler Fix",sizeof(answer->name));
     stzcpy(answer->version,"3.10",sizeof(answer->version));
     answer->registered=0;
     stzcpy(answer->date,__DATE__,sizeof(answer->date));
     stzcpy(answer->time,__TIME__,sizeof(answer->time));
     answer->bbs=WGVERSION;
     answer->compiler=__BORLANDC__;
     return(1);
}

/* Install the global command, cycle and text-variable hooks. */
VOID EXPORT
init__anxglfix(VOID)
{
     HMODULE server;

     server=GetModuleHandle("wgserver.exe");
     usrnum=-1;
     rtkick(1,resort_handlers);
     old_chncyc=chncyc;
     chncyc=channel_cycle;
     old_syscyc=syscyc;
     syscyc=system_cycle;
     grbtxv_thunk=ThunkCreate(GetProcAddress(server,"_grbtxv"),our_grbtxv,TRUE);
     shocst("Annex Global Handler Fix 3.10","");
}

/* Release the global command fixer's shutdown resources. */
VOID
finish_up(VOID)
{
     if (vartext != NULL) {
          free(vartext);
          vartext=NULL;
     }
}

/* The module that holds an address. */
HMODULE
module_at(
CHAR *address)
{
     HMODULE module;
     HMODULE here;
     CHAR *at;
     MEMORY_BASIC_INFORMATION info;
     CHAR name[128];

     at=NULL;
     module=NULL;
     while (VirtualQuery(at,&info,sizeof(info)) == sizeof(info)) {
          here=(HMODULE)info.BaseAddress;

          if (GetModuleFileName(here,name,sizeof(name))) {
               module=here;
          }
          if (at <= address && info.RegionSize+(DWORD)at >= (DWORD)address) {
               return(module);
          }
          at+=info.RegionSize;
     }
     return(NULL);
}

/* Priority of a handler in the file. */
USHORT
config_priority(
INT (*rouptr)())
{
     CHAR line[80];
     CHAR dllname[9];
     HMODULE module;
     USHORT prio=PRIODEF;
     CHAR *word;
     FILE *fp;

     module=module_at((CHAR *)rouptr);
     if (module == NULL) {
          return(PRIODEF);
     }
     GetModuleFileName(module,line,sizeof(line));
     fileparts(GCPART_FILE,line,dllname,sizeof(dllname));
     fp=fopen(CFGFILE,"rt");
     if (fp == NULL) {
          return(PRIODEF);
     }
     while (fgets(line,sizeof(line)-1,fp) != NULL) {
          word=strtok(line,BLANKS);
          if (word == NULL || !sameas(word,dllname)) {
               continue;
          }
          word=strtok(NULL,BLANKS);
          if (word != NULL) {
               prio=atol(word);
          }
          else {
               prio=PRIODEF;
          }
          break;
     }
     fclose(fp);
     if (prio < PRIOMIN || prio > PRIOMAX) {
          prio=PRIODEF;
     }
     return(prio);
}

/* Put a handler in its place. */
VOID
insert_handler(
INT (*rouptr)(),
USHORT prio)
{
     INT i,j;

     if (ncommands < MAXCMDS) {
          for (i=0 ; i < ncommands ; i++) {
               if ((prio&PRIOMASK) < (commands[i].prio&PRIOMASK)) {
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
VOID
remove_handler(
INT number)
{
     INT i;

     if (ncommands == 0) {
          return;
     }
     ncommands--;
     for (i=number ; i < ncommands ; i++) {
          commands[i]=commands[i+1];
     }
}

/* Bring globs[] in our order. */
VOID
sort_handlers(VOID)
{
     INT i,j;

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
VOID
resort_handlers(VOID)
{
     sort_handlers();
     rtkick(RESORT,resort_handlers);
}

/* Register a handler with a priority. */
INT EXPORT
GlobalFixCmd(
INT (*rouptr)(),
USHORT prio)
{
     if (prio < PRIOMIN || prio > PRIOMAX) {
          shocst("ERROR: INVALID GLOBAL PRIO","(globalcmd with prio %d not registered)",prio);
          return(3);
     }
     globalcmd(rouptr);
     prio|=PRIOASKED;
     insert_handler(rouptr,prio);
     sort_handlers();
     return(0);
}

/* The handlers and their priorities. */
struct prioentry * EXPORT
GlobalCmdList(
USHORT *count)
{
     *count=ncommands;
     return(commands);
}

/* Append a callback to a dynamically sized cycle list. */
VOID
add_routine(
struct routines *routines,
VOID (*rouptr)(VOID))
{
     routines->list=alcrsz(routines->list,routines->count*sizeof(rouptr),(routines->count+1)*sizeof(rouptr));
     routines->list[routines->count++]=rouptr;
}

/* Remove a registered callback from a cycle list. */
VOID
remove_routine(
struct routines *routines,
VOID (*rouptr)(VOID))
{
     INT i;

     for (i=0 ; i < routines->count ; i++) {
          if (routines->list[i] == rouptr) {
               break;
          }
     }
     if (i < routines->count) {
          for ( ; i < routines->count-1 ; i++) {
               routines->list[i]=routines->list[i+1];
          }
          if (routines->count > 1) {
               routines->list=alcrsz(routines->list,routines->count*sizeof(rouptr),(routines->count-1)*sizeof(rouptr));
               routines->count--;
          }
          else {
               free(routines->list);
               routines->list=NULL;
               routines->count=0;
          }
     }
}

/* Add or remove a cycle routine. */
INT EXPORT
GlobalFixCycfunc(
VOID (*rouptr)(VOID),
USHORT what)
{
     if (rouptr == NULL) {
          return(2);
     }
     switch (what) {
     case CYCADDCHN:
          add_routine(&chnroutines,rouptr);
          return(0);
     case CYCDELCHN:
          remove_routine(&chnroutines,rouptr);
          return(0);
     case CYCADDSYS:
          add_routine(&sysroutines,rouptr);
          return(0);
     case CYCDELSYS:
          remove_routine(&sysroutines,rouptr);
          return(0);
     }
     return(2);
}

/* Call registered channel callbacks and then the original cycle
 * handler. */
VOID
channel_cycle(VOID)
{
     INT i;

     for (i=0 ; i < chnroutines.count ; i++) {
          (*chnroutines.list[i])();
     }
     if (old_chncyc != NULL) {
          (*old_chncyc)();
     }
}

/* Call registered system callbacks and then the original cycle handler. */
VOID
system_cycle(VOID)
{
     INT i;

     for (i=0 ; i < sysroutines.count ; i++) {
          (*sysroutines.list[i])();
     }
     if (old_syscyc != NULL) {
          (*old_syscyc)();
     }
}

/* Number of a text variable, or -1. */
INT
find_textvar(
CHAR *name)
{
     INT i;

     if (name == NULL) {
          return(-1);
     }
     for (i=0 ; i < ntvars ; i++) {
          if (sameas(txtvars[i].name,name)) {
               return(i);
          }
     }
     for (i=0 ; i < ntvars ; i++) {
          if (txtvars[i].name[0] == '_' && sameto(txtvars[i].name,name)) {
               return(i);
          }
     }
     return(-1);
}

/* Value of a text variable. */
CHAR * EXPORT
evaltvar(
CHAR *name)
{
     textvar varrou;
     INT i;

     i=find_textvar(name);
     if (i < 0) {
          return("");
     }
     varrou=(textvar)txtvars[i].varrou;
     return((*varrou)(name));
}

/* Columns of a text (not used). */
INT
visible_length(
CHAR *text)
{
     CHAR *cp;
     INT length=0;

     for (cp=text ; *cp != '\0' ; cp++) {
          if (*cp == '\x1b') {
               for (cp++ ; *cp != '\0' && !isalpha(*cp) ; cp++) {
               }
          }
          else if (*cp == '%' && cp[1] == '%') {
               cp++;
               length++;
          }
          else if (*cp > '\1') {
               length++;
          }
     }
     return(length);
}

/* Copy a value, count what is seen. */
CHAR *
copy_value(
CHAR *value,
INT width)                         /*   most columns, or 0                 */
{
     CHAR *cp;
     INT start;

     if (vartext == NULL) {
          vartext=alczer(TEXTSIZ);
     }
     else {
          setmem(vartext,TEXTSIZ,0);
     }
     varwidth=varlength=0;
     for (cp=value ; *cp != '\0' ; cp++) {
          start=varlength;
          if (width && width <= varwidth) {
               break;
          }
          if (*cp == '%') {        /* prf() wants them twice               */
               vartext[varlength++]='%';
               vartext[varlength++]='%';
               varwidth++;
               if (cp[1] == '%') {
                    cp++;
               }
          }
          else if (*cp == '\x1b') {
               for ( ; *cp != '\0' ; cp++) {
                    vartext[varlength++]=*cp;
                    if (isalpha(*cp)) {
                         break;
                    }
               }
               if (*cp == '\0') {
                    varlength=start;
               }
          }
          else {
               vartext[varlength++]=*cp;
               varwidth++;
          }
     }
     vartext[varlength]='\0';
     return(vartext);
}

/* Replaces the server's grbtxv(). */
INT EXPORT
our_grbtxv(
INT unused,
CHAR *text)                        /*   , kind, width+32, name,        */
{
     CHAR kind,width;
     CHAR *name;
     INT blanks=0;
     INT i;
     CHAR *cp;
     CHAR *value;

     kind=toupper(text[1]);
     width=text[2]-' ';
     name=text+3;
     for (cp=name ; *cp != '' ; cp++) {
          if (*cp == ' ') {
               *text=' ';
               return(0);
          }
     }
     *cp++=' ';
     i=find_textvar(name);
     if (width > 79 || i < 0 || (kind != 'R' && kind != 'L' && kind != 'C' && kind != 'N')) {
          movmem(cp,text,strlen(cp)+1);
          return(0);
     }
     value=(*(textvar)txtvars[i].varrou)(name);
     copy_value(value,kind == 'N' ? 0 : width);
     if (kind != 'N') {
          blanks=width-varwidth;
     }
     movmem(cp,text+varlength+blanks,strlen(cp)+1);
     setmem(text,varlength+blanks,' ');
     switch (kind) {
     case 'L':
     case 'N':
          movmem(vartext,text,varlength);
          break;
     case 'R':
          movmem(vartext,text+blanks,varlength);
          break;
     case 'C':
          movmem(vartext,text+blanks/2,varlength);
          break;
     }
     return(varlength+blanks);
}

/* Mark the end of the module routines. */
VOID EXPORT
end_funcs(VOID)
{
}
