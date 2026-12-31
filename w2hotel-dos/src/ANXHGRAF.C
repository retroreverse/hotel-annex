/***************************************************************************
 *                                                                         *
 *   ANXHGRAF.C                                                            *
 *                                                                         *
 *   Annex Graffiti 1.16 for Worldgroup DOS, 7 February 1997, by           *
 *   annex.com, Inc. (Randall R. Spangler).                                *
 *                                                                         *
 *   Walls that users write on: one in each room of the hotel of the type  *
 *   that the option GRAFTYPE names, and one for the module's menu page.   *
 *                                                                         *
 *   Rebuilt from ANXHGRAF.DLL: the names of the exported functions are    *
 *   the original ones, those of the messages come from ANXHGRAF.MSG, the  *
 *   others and the comments are ours.                                     *
 *                                                                         *
 ***************************************************************************/

#include "gcomm.h"
#include "majorbbs.h"
#include "datutils.h"
#include "anxhgraf.h"
#include "anxaddon.h"
#include "anxact.h"
#include "licgraf.h"

#define TEXTSIZ   256
#define LASTNO    0x7FFFFFFFL      /* higher than any number               */
#define NEWEST    999999999L
#define MAXWALLS  256              /* that the cleanup can count           */
#define NCOLUMNS  10               /* texts are moved to the right by 0-10 */

struct record {                    /* ANXHGRAF.DAT                         */
     long number;                  /*   key: number of the text            */
     int wall;                     /*     and of the wall                  */
     unsigned date;
     unsigned time;
     char userid[UIDSIZ];
     char text[TEXTSIZ];
     int color;
     int column;                   /*   how far to the left it stands      */
     char spare[20];
};
#define KEYLEN    6

struct player {                    /* for every user                       */
     int wall;                     /*   wall used for this room            */
     int max_texts;                /*   of a user in a day, 0=no limit     */
     int max_days;                 /*   that a text is kept, 0=no limit    */
     long number;                  /*   reading: the last text             */
     int count;                    /*     how many so far                  */
     int flags;
     int from;                     /*     oldest wanted; days since 1980   */
     int expire;                   /*     older ones are deleted           */
     char spare;
};
#define OLDFIRST  1                /*   flags: reading order               */
#define INSPECT   2                /*     INSPECT, not READ                */
#define TOOOLD    4                /*     reached the texts before "from"  */
#define CYCLING   8                /*     reading, or clearing the wall    */

#define NOKEY     0                /* states in our menu page: comes in,   */
#define ATMENU    1
#define READING   2
#define WRITING   3
#define CLEAR     4
#define CLEARALL  5

#define therec ((struct record *)graf_db->data)

void EXPORT init__anxhgraf(void);
int EXPORT anxversion__me(struct anxversion *answer);
int EXPORT anxrequest__me(int what,void *answer);
void EXPORT reload__anxhgraf(void);
int EXPORT anxreload__me(int again);
int EXPORT anxunload__me(int forgood);
void EXPORT graf_cycle_funcs(void);
void EXPORT graf_command_funcs(void);
void EXPORT graf_hook_funcs(void);
void EXPORT graf_menu_funcs(void);
void EXPORT graf_end_funcs(void);
int graf_input(void);
void graf_status(void);
void graf_cleanup(void);
void graf_finish(void);
int graf_hook(long event,int arg,char *text);
void show_menu(int how);

long lngrnd(long lowest,long highest);

char dllversion[]="[[[DLLVERSION=1.16]]]"; /* Embedded DLL version marker. */
unsigned long anxproductid=ACTPRODID;      /* what the activation is for           */
char anxproduct[]=ACTPRODUCT; /* Product name exposed to the module loader. */

struct module graf_module={        /* module interface block               */
     "",                           /*   name used to refer to this module  */
     NULL,                         /*   user logon supplemental routine    */
     graf_input,                   /*   input routine if selected          */
     graf_status,                  /*   status-input routine if selected   */
     NULL,                         /*   "injoth" routine for this module     */
     NULL,                         /*   user logoff supplemental routine   */
     NULL,                         /*   hangup (lost carrier) routine      */
     graf_cleanup,                 /*   midnight cleanup routine           */
     NULL,                         /*   delete-account routine             */
     graf_finish                   /*   finish-up (sys shutdown) routine   */
};

int blocked=FALSE;                 /* let nobody in                        */
char graf_entry[]="GRAF:";         /* in the hotel's "environment"         */
char graf_section[]="~~~%05d~~~";  /*   of a room                          */

int graf_state;                    /* number of the module                 */
int graf_handle;                   /* our hook in the hotel                */
FILE *graf_mb;                     /* messages                             */
BTVFILE *graf_db;                  /* data base                            */
struct player *players;            /* every user                           */
int max_lines;                     /* that the cleanup leaves on a wall    */
int max_check;                     /* looked at to count a user's texts    */
char *menu_key;                    /* keys for the menu page, to read, to  */
char *read_key;                    /*   write and to manage the walls      */
char *write_key; /* Key required to add graffiti. */
char *manage_key; /* Key required to manage the graffiti wall. */
char *read_command; /* Command for reading the graffiti wall. */
char *write_command; /* Command for writing on the graffiti wall. */
char *manage_command; /* Command for opening graffiti management. */
char *archive;                     /* file for the deleted texts           */
struct player *plrptr;             /* the current user                     */
unsigned room;                     /*   where he is                        */
char read_sex;                     /*   who may read this wall: M, F, B, N */
char write_sex;                    /*   and who may write on it            */
int in_hotel;                      /*   and not in our menu page           */

/* Used by ANXACT.C. */
void
scramble(
unsigned long *number)
{
     *number=*number+ACTPLUS;
}

ANXPRODVERSION("Annex Graffiti","1.16")

/* Another module wants something. */
int EXPORT
anxrequest__me(
int what,
void *answer)
{
     int i;

     switch (what) {
     case ASKUSERS:
          setmem(answer,nterms*sizeof(int),0);
          for (i=0 ; i < nterms ; i++) {
               if (user[i].class >= SUPLON && user[i].state == graf_state) {
                    ((int *)answer)[i]=1;
               }
          }
          return(ASKOK);
     case ASKBUSY:
          if (!anxreloader) {
               return(ASKNO);
          }
     case ASKNOP:
          return(ASKOK);
     case ASKSTOP:
          blocked=1;
          return(ASKOK);
     case ASKGO:
          blocked=0;
          return(ASKOK);
     case ASKVERS:
          i=anxversion__me(answer);
          return(i ? ASKOK : ASKFAIL);
     default:
          return(ASKWHAT);
     }
}

/* Release the options allocated from the module's message catalog. */
void
free_options(void)
{
     free(menu_key);
     free(read_key);
     free(write_key);
     free(manage_key);
     free(read_command);
     free(write_command);
     free(manage_command);
     free(archive);
}

/* Read the options, at any time. */
void EXPORT
reload__anxhgraf(void)
{
     static int loaded=FALSE;

     setmbk(graf_mb);
     if (loaded) {
          free_options();
     }
     else {
          loaded=TRUE;
     }
     max_lines=numopt(MAXLINES,16,32767);
     max_check=numopt(MAXCHECK,10,32767);
     menu_key=stgopt(KEYMENU);
     read_key=stgopt(KEYREAD);
     write_key=stgopt(KEYWRITE);
     manage_key=stgopt(KEYMANAG);
     read_command=stgopt(CMDREAD);
     write_command=stgopt(CMDWRITE);
     manage_command=stgopt(CMDMANAG);
     archive=stgopt(ARCHFILE);
     rstmbk();
}

/* Attach the add-on to the Hotel when loaded and forget its link on
 * unload. */
int
anxdepend__anxhotel(
int loaded)
{
     long events=HOTINPUT|HOTDESCR;

     if (!loaded) {
          return(hotel_forget());
     }
     if (HotelInitialize()) {
          setmbk(graf_mb);
          graf_handle=(*HotelAddHook)(anxstgopt(GRAFTYPE),events,graf_hook,"Graffiti Wall 1.16");
          rstmbk();
          if (!graf_handle) {
               catastro("GRAFFITI COULDN'T HOOK HOTELECONFERENCE");
          }
     }
     return(1);
}

/* Start, also when loaded again. */
int EXPORT
anxreload__me(
int again)
{
     static char no_code[]="(will only work for MASTER keyholders)";  /* (not used) */

     if (!anxLoaderInit() && again) {
          return(0);
     }
     if (!(*anxDclvda)(2*MAXWALLS*sizeof(unsigned))) {
          shocst("ANXREG RELOAD ERROR","(existing VDA is too small)");
          return(0);
     }
     checkbbs("ANXHGRAF.DLL");
     stzcpy(graf_module.descrp,gmdnam("anxhgraf.mdf"),MNMSIZ);
     graf_state=(*anxRegisterModule)(&graf_module);
     players=(struct player *)alczer(nterms*sizeof(struct player));
     graf_mb=opnmsg("anxhgraf.mcv");
     graf_db=opnbtv("anxhgraf.dat",sizeof(struct record));
     reload__anxhgraf();
     activated=actchecked=TRUE;    /* needs no code                        */
     anxdepend__anxhotel(1);
     shocst("Annex Graffiti 1.16","(init ok, compiled w. Hotel1.09 & WG & BC4.5)");
     return(1);
}

/* Run the module reload entry point for its initial load. */
void EXPORT
init__anxhgraf(void)
{
     usrnum=-1;
     anxreload__me(0);
}

/* Finish. */
int EXPORT
anxunload__me(
int forgood)
{
     int saved;
     int i;

     saved=usrnum;
     if (forgood) {
          for (i=0 ; i < nterms ; i++) {
               if (user[i].class >= SUPLON && players[i].flags&CYCLING) {
                    curusr(i);
                    (*HotelCaptureCycles)(NULL);
               }
          }
          curusr(saved);
     }
     free(players);
     free_options();
     clsmsg(graf_mb);
     clsbtv(graf_db);
     if (hotellinked) {
          (*HotelRemoveHook)(graf_handle);
     }
     (*anxUnregisterModule)(&graf_module);
     return(1);
}

/* Release the graffiti module resources at host shutdown. */
void
graf_finish(void)
{
     anxunload__me(0);
}

/* Write a text that will be deleted. */
void
put_archive(
char *why)
{
     FILE *fp;

     if (*archive == '\0' || isspace(*archive)) {
          return;
     }
     fp=fopen(archive,"at");
     if (fp == NULL) {
          return;
     }
     fprintf(fp,"%8s: wall%d msg%ld (%s)\n",ncdate(today()),therec->wall,therec->number,why);
     fprintf(fp,"\twritten %8s %8s by %s\n",ncdate(therec->date),nctime(therec->time),therec->userid);
     fprintf(fp,"\t%s\n",therec->text);
     fclose(fp);
}

/* Delete the oldest of each wall. */
void
graf_cleanup(void)
{
     int limit;
     unsigned *counts;
     unsigned *walls;
     int nwalls;
     int ndeleted;
     int saved;
     int i;

     counts=(unsigned *)vdatmp;
     walls=counts+MAXWALLS;
     nwalls=0;
     ndeleted=0;
     saved=usrnum;
     setmbk(graf_mb);
     setmem(vdatmp,2*MAXWALLS*sizeof(unsigned),0);
     usrnum=-1;
     limit=numopt(MAXLINES,0,32767);
     if (limit == 0) {
          shocst("Annex Graffiti cleanup not needed","(doing nothing - messages don't expire)");
          usrnum=saved;
          return;
     }
     setbtv(graf_db);
     if (!ahibtv(NULL,0)) {
          rstbtv();
          shocst("Annex Graffiti cleanup not needed","(all walls are empty)");
          usrnum=saved;
          return;
     }
     shocst("Annex Graffiti cleanup started","");
     do {
          for (i=0 ; i < nwalls ; i++) {
               if (walls[i] == therec->wall) {
                    break;
               }
          }
          if (i == nwalls) {
               walls[i]=therec->wall;
               if (nwalls == MAXWALLS) {
                    catastro("TOO MANY WALLS DEFINED IN ANNEX GRAFFITI");
               }
               nwalls++;
          }
          if (counts[i] == limit) {
               ndeleted++;
               put_archive("wall full");
               delbtv();
          }
          else {
               counts[i]++;
          }
     } while (aqpbtv(NULL));
     shocst("Annex Graffiti cleanup finished","(successful - removed %d messages)",ndeleted);
     usrnum=saved;
     rstbtv();
}

/* Settings of the wall in this room. */
void
get_wall(void)
{
     static char section[12];
     char *cp;

     if (usrptr->state == graf_state) {
          cp=NULL;
     }
     else {
          sprintf(section,graf_section,room);
          cp=(*HotelGetEnv)(section,graf_entry,"");
     }
     plrptr=&players[usrnum];
     if (cp != NULL && *cp != '\0') {
          read_sex=cp[0];
          write_sex=cp[1];
          plrptr->wall=atoi(cp+2);
          plrptr->max_texts=cp[7]-'A';
          plrptr->max_days=cp[8]-'A';
     }
     else {
          read_sex='B';
          write_sex='B';
          plrptr->wall=room;
          plrptr->max_texts=numopt(MAXUSER,0,50);
          plrptr->max_days=numopt(MAXDAYS,0,50);
     }
}

/* Save the current graffiti wall record. */
void
put_wall(void)
{
     static char section[30];
     static char text[10];

     sprintf(section,graf_section,room);
     sprintf(text,"%c%c%05d%c%c",read_sex,write_sex,plrptr->wall,plrptr->max_texts+'A',plrptr->max_days+'A');
     (*HotelPutEnv)(section,graf_entry,text);
}

/***************************************************************************
 *   Work done a bit at a time                                             *
 ***************************************************************************/

void EXPORT
graf_cycle_funcs(void)
{
}

/* Show the next text. */
int
read_cycle(
int abort)
{
     static char blanks[NCOLUMNS+1]="          ";
     static char *spaces;
     int day;

     plrptr=&players[usrnum];
     in_hotel=(usrptr->state == graf_state ? 0 : 1);
     if (abort) {
          btuclo(usrnum);
          setmbk(graf_mb);
          prfmsg(READABRT);
          rstmbk();
          outprf(usrnum);
          if (in_hotel) {
               (*HotelCaptureCycles)(NULL);
               (*HotelPrintPrompt)();
               plrptr->flags&=~CYCLING;
          }
          else {
               show_menu(-1);
          }
          return(1);
     }
     setbtv(graf_db);
     therec->wall=plrptr->wall;
     therec->number=plrptr->number;
     if (plrptr->flags&OLDFIRST) {
          day=agtbtv(NULL,therec,0);
     }
     else {
          day=altbtv(NULL,therec,0);
     }
     if (plrptr->flags&TOOOLD && !(plrptr->flags&OLDFIRST)) {
          day=0;
     }
     if (day && therec->wall == plrptr->wall) {
          plrptr->number=therec->number;
          day=cofdat(therec->date);
          if (day < plrptr->expire) {
               put_archive("expired");
               delbtv();
               rstbtv();
               return(1);
          }
          if (day < plrptr->from) {
               plrptr->flags|=TOOOLD;
               rstbtv();
               return(1);
          }
          setmbk(graf_mb);
          if (plrptr->count == 0) {
               if (plrptr->flags&INSPECT) {
                    prfmsg(READINSH,plrptr->wall);
               }
               else {
                    prfmsg(plrptr->flags&OLDFIRST ? READHDOL : READHDNW);
               }
          }
          spaces=blanks+(NCOLUMNS-therec->column);
          if (plrptr->flags&INSPECT) {
               prfmsg(READINSP,l2as(plrptr->number),prndat(20,therec->date,'-'),prntim(2,therec->time),therec->userid);
               spaces=blanks+NCOLUMNS;
          }
          prfmsg(READONEL,spaces,HotelAnsiColor(therec->color),therec->text);
          outprf(usrnum);
          plrptr->count++;
          rstmbk();
          rstbtv();
          return(1);
     }
     if (plrptr->count == 0) {
          setmbk(graf_mb);
          prfmsg(plrptr->flags&TOOOLD ? READDATE : READNONE);
          rstmbk();
     }
     else {
          setmbk(graf_mb);
          prfmsg(plrptr->flags&INSPECT ? READINST : READTAIL);
          rstmbk();
     }
     rstbtv();
     if (in_hotel) {
          (*HotelPrintPrompt)();
     }
     else {
          show_menu(-1);
     }
     return(0);
}

/* Delete the next text. */
int
clear_cycle(
int abort)
{
     plrptr=&players[usrnum];
     if (abort) {
          if (in_hotel) {
               (*HotelCaptureCycles)(NULL);
               (*HotelPrintPrompt)();
               plrptr->flags&=~CYCLING;
          }
          else {
               show_menu(-1);
          }
          return(1);
     }
     setbtv(graf_db);
     therec->wall=plrptr->wall;
     therec->number=plrptr->number;
     if (agtbtv(NULL,therec,0) && therec->wall == plrptr->wall) {
          plrptr->number=therec->number;
          put_archive("clear all");
          delbtv();
          plrptr->count++;
          prf(".");
          outprf(usrnum);
          rstbtv();
          return(1);
     }
     setmbk(graf_mb);
     prfmsg(CLEARED,plrptr->count);
     rstmbk();
     rstbtv();
     if (in_hotel) {
          (*HotelPrintPrompt)();
     }
     else {
          show_menu(-1);
     }
     return(0);
}

/***************************************************************************
 *   The commands                                                          *
 ***************************************************************************/

void EXPORT
graf_command_funcs(void)
{
}

/* CLEAR number, CLEAR ALL. */
void
clear_input(void)
{
     char *cp;

     if (in_hotel) {
          bgncnc();
          cncwrd();
          morcnc();
          cncwrd();
     }
     if (morcnc()) {
          cp=cncwrd();
     }
     else if (in_hotel) {
          prfmsg(CLEARINV);
          return;
     }
     else {
          usrptr->substt=CLEAR;
          prfmsg(MMCLPRMT);
          return;
     }
     if (sameas(cp,"ALL")) {
          prfmsg(CLEARING,plrptr->wall);
          plrptr->number=0;
          plrptr->count=0;
          if (in_hotel) {
               (*HotelCaptureCycles)(clear_cycle);
               (*HotelDontPrintPrompt)();
               plrptr->flags|=CYCLING;
          }
          else {
               usrptr->substt=CLEARALL;
               btuinj(usrnum,CYCLE);
               cncall();
          }
          return;
     }
     setbtv(graf_db);
     therec->wall=plrptr->wall;
     therec->number=(cp != NULL ? atol(cp) : 0L);
     if (acqbtv(NULL,therec,0)) {
          put_archive("cleared");
          delbtv();
          rstbtv();
          prfmsg(CLEARNUM,cp);
          if (!in_hotel) {
               show_menu(-1);
          }
          return;
     }
     rstbtv();
     if (in_hotel) {
          prfmsg(CLEARINV);
     }
     else {
          usrptr->substt=CLEAR;
          prfmsg(MMCLINV);
          prfmsg(MMCLPRMT);
     }
}

/* Read, with numbers, dates and users. */
void
inspect(void)
{
     plrptr->number=LASTNO;
     plrptr->count=0;
     plrptr->flags=INSPECT;
     plrptr->expire=(plrptr->max_days ? cofdat(today())-plrptr->max_days : 0);
     plrptr->from=0;
     if (in_hotel) {
          (*HotelCaptureCycles)(read_cycle);
          (*HotelDontPrintPrompt)();
          plrptr->flags|=CYCLING;
     }
     else {
          usrptr->substt=READING;
          btuinj(usrnum,CYCLE);
          cncall();
          prf("");
     }
}

/* The command to manage the wall. */
int
manage_input(void)
{
     int c;

     if (!activated && !(usrptr->flags&MASTER)) {
          return(0);
     }
     if (!haskey(manage_key)) {
          return(0);
     }
     get_wall();
     if (margc < 2) {
          prfmsg(GRSTATUS,plrptr->wall,read_sex,write_sex,plrptr->max_texts,plrptr->max_days);
          return(1);
     }
     if (margc == 2 && sameas(margv[1],"INSPECT")) {
          inspect();
          return(1);
     }
     if (margc > 2) {
          if (sameas(margv[1],"WALLNO")) {
               plrptr->wall=atoi(margv[2]);
               prfmsg(NEWWALLN,plrptr->wall);
               put_wall();
               return(1);
          }
          if (sameas(margv[1],"READSEX")) {
               c=toupper(margv[2][0]);
               if (c == 'M' || c == 'F' || c == 'B' || c == 'N') {
                    read_sex=c;
                    prfmsg(NEWRDSEX,c);
                    put_wall();
                    return(1);
               }
          }
          if (sameas(margv[1],"WRITESEX")) {
               c=toupper(margv[2][0]);
               if (c == 'M' || c == 'F' || c == 'B' || c == 'N') {
                    write_sex=c;
                    prfmsg(NEWWRSEX,c);
                    put_wall();
                    return(1);
               }
          }
          if (sameas(margv[1],"MAXUSER")) {
               plrptr->max_texts=max(0,min(50,atoi(margv[2])));
               prfmsg(NEWMAXUS,plrptr->max_texts);
               put_wall();
               return(1);
          }
          if (sameas(margv[1],"MAXDAYS")) {
               plrptr->max_days=max(0,min(50,atoi(margv[2])));
               prfmsg(NEWMAXDA,plrptr->max_days);
               put_wall();
               return(1);
          }
          if (sameas(margv[1],"CLEAR")) {
               clear_input();
               return(1);
          }
     }
     prfmsg(GRCMDERR);
     return(1);
}

/* READ [OLDEST|NEWEST] [TODAY|days]. */
int
read_input(void)
{
     char *cp;

     if (!activated && !(usrptr->flags&MASTER)) {
          return(0);
     }
     if (!haskey(read_key)) {
          return(0);
     }
     get_wall();
     if (in_hotel && read_sex != 'B' && usaptr->sex != read_sex) {
          prfmsg(READWRSX);
          return(1);
     }
     plrptr->number=NEWEST;
     plrptr->count=0;
     plrptr->flags=0;
     plrptr->expire=(plrptr->max_days ? cofdat(today())-plrptr->max_days : 0);
     plrptr->from=0;
     if (in_hotel) {
          bgncnc();
          cncwrd();
     }
     while (morcnc()) {
          cp=cncwrd();
          if (sameto(cp,"OLDEST")) {
               plrptr->flags|=OLDFIRST;
               plrptr->number=0;
          }
          else if (sameto(cp,"NEWEST")) {
               plrptr->flags&=~OLDFIRST;
               plrptr->number=NEWEST;
          }
          else if (sameto(cp,"TODAY")) {
               plrptr->from=cofdat(today());
          }
          else if (atoi(cp) != 0) {
               plrptr->from=cofdat(today())-atoi(cp);
          }
     }
     if (in_hotel) {
          (*HotelCaptureCycles)(read_cycle);
          (*HotelDontPrintPrompt)();
          plrptr->flags|=CYCLING;
     }
     else {
          usrptr->substt=READING;
          btuinj(usrnum,CYCLE);
          cncall();
     }
     return(1);
}

/* WRITE text. */
int
write_input(void)
{
     char *cp;
     int i=0;
     int mine=0;
     unsigned date;

     date=today();
     if (!activated && !(usrptr->flags&MASTER)) {
          return(0);
     }
     if (!haskey(write_key)) {
          return(0);
     }
     get_wall();
     if (write_sex != 'B' && usaptr->sex != write_sex) {
          prfmsg(WRITWRSX);
          return(1);
     }
     setbtv(graf_db);
     therec->wall=plrptr->wall;
     therec->number=LASTNO;
     if (plrptr->max_texts) {
          while (altbtv(NULL,therec,0)) {
               if (date != therec->date || therec->wall != plrptr->wall) {
                    break;
               }
               if (sameas(therec->userid,usaptr->userid)) {
                    mine++;
               }
               i++;
               if (i > max_check) {
                    break;
               }
          }
          if (plrptr->max_texts <= mine) {
               rstbtv();
               if (in_hotel) {
                    prfmsg(NOTTODAY);
               }
               else {
                    prfmsg(MMNTODAY);
                    show_menu(-1);
               }
               return(1);
          }
     }
     rstbtv();
     if (in_hotel) {
          bgncnc();
          cncwrd();
     }
     if (!morcnc()) {
          prfmsg(in_hotel ? WRITEWHT : MMWRPRMT);
          if (!in_hotel) {
               usrptr->substt=WRITING;
          }
          return(1);
     }
     cp=cncall();
     setbtv(graf_db);
     therec->wall=plrptr->wall;
     therec->number=LASTNO;
     if (altbtv(NULL,therec,0) && therec->wall == plrptr->wall) {
          therec->number++;
     }
     else {
          therec->wall=plrptr->wall;
          therec->number=1;
     }
     setmem((char *)therec+KEYLEN,sizeof(struct record)-sizeof(therec->spare)-KEYLEN,0);
     therec->date=today();
     therec->time=now();
     stzcpy(therec->userid,usaptr->userid,UIDSIZ);
     stzcpy(therec->text,cp,TEXTSIZ);
     therec->color=lngrnd(2L,8L);
     therec->column=lngrnd(0L,NCOLUMNS);
     insbtv(NULL);
     rstbtv();
     if (in_hotel) {
          prfmsg(WRITESUC);
     }
     else {
          prfmsg(MMWRITOK);
          show_menu(-1);
     }
     return(1);
}

/***************************************************************************
 *   The hotel                                                             *
 ***************************************************************************/

void EXPORT
graf_hook_funcs(void)
{
}

/* Help, and settings of a room. */
int
graf_help(
unsigned what,
int arg,
char *text)
{
     static char section[12];
     char *cp;

     switch (what) {
     case 1:                       /*   help                               */
          if (text != NULL) {
               cp=text;
               if (sameto(cp,manage_command) || sameto(cp,write_command) || sameto(cp,read_command)) {
                    setmbk(graf_mb);
                    prfmsg(HELPGRAF);
                    if (haskey(manage_key)) {
                         prfmsg(HELPMNGE);
                    }
                    rstmbk();
                    return(1);
               }
          }
          else {
               prf("  %s",manage_command);
          }
          return(0);
     case 3:                       /*   export room "arg"                  */
          sprintf(section,graf_section,(unsigned)arg);
          cp=(*HotelGetEnv)(section,graf_entry,"");
          if (*cp != '\0') {
               sprintf(vdatmp,"ANXHGRAF %s",cp);
               (*HotelReplyExport)(vdatmp);
          }
          return(0);
     case 4:                       /*   import a line of it                */
          cp=text;
          if (!sameto("ANXHGRAF ",cp)) {
               return(0);
          }
          sprintf(section,graf_section,(unsigned)arg);
          (*HotelPutEnv)(section,graf_entry,cp+9);
          return(1);
     }
     return(0);
}

/* The hotel calls this. */
int
graf_hook(
long event,
int arg,
char *text)
{
     int rc;
     int may;

     in_hotel=1;
     if (event&HOTHELP) {
          return(graf_help(event&0xFFFF,arg,text));
     }
     if (event&HOTINPUT) {
          room=arg;
          plrptr=&players[usrnum];
          if (sameas(margv[0],manage_command)) {
               setmbk(graf_mb);
               rc=manage_input();
               rstmbk();
               return(rc);
          }
          if (sameas(margv[0],read_command)) {
               setmbk(graf_mb);
               rc=read_input();
               rstmbk();
               return(rc);
          }
          if (sameas(margv[0],write_command)) {
               setmbk(graf_mb);
               rc=write_input();
               rstmbk();
               return(rc);
          }
          return(0);
     }
     if (event&HOTDESCR) {
          room=arg;
          plrptr=&players[usrnum];
          setmbk(graf_mb);
          if (haskey(read_key)) {
               get_wall();
               may=0;
               if (read_sex == 'B' || usaptr->sex == read_sex) {
                    may|=1;
               }
               if (write_sex == 'B' || usaptr->sex == write_sex) {
                    may|=2;
               }
               prfmsg(GRAFDESC+may);
          }
          rstmbk();
          return(0);
     }
     return(0);
}

/***************************************************************************
 *   The menu page                                                         *
 ***************************************************************************/

void EXPORT
graf_menu_funcs(void)
{
}

/* Handle terminal status while the graffiti module owns the channel. */
void
graf_status(void)
{
     int more;

     if (status != CYCLE) {
          dfsthn();
          return;
     }
     if (btuoba(usrnum) < 500) {
          btuinj(usrnum,CYCLE);
          return;
     }
     setmbk(graf_mb);
     switch (usrptr->substt) {
     case READING:
          more=read_cycle(0);
          break;
     case CLEARALL:
          more=clear_cycle(0);
          break;
     default:
          more=0;
          break;
     }
     rstmbk();
     if (more) {
          btuinj(usrnum,CYCLE);
     }
}

/* Display the graffiti menu or just its input prompt. */
void
show_menu(
int how)                           /*   -1=prompt only, 1=clear the screen */
{
     usrptr->substt=ATMENU;
     if (how > 0) {
          prf("\x1b[0m\x1b[2J");
     }
     setmbk(graf_mb);
     if (how >= 0) {
          prfmsg(haskey(manage_key) ? MMMENU2 : MMMENU);
     }
     prfmsg(MMPROMPT);
     rstmbk();
     outprf(usrnum);
     clrprf();
}

/* Handle line input in the graffiti menu. */
int
graf_input(void)
{
     int leave=FALSE;
     int injected=FALSE;

     setmbk(graf_mb);
     plrptr=&players[usrnum];
     in_hotel=0;
     room=0;
     if (!activated && !(usrptr->flags&MASTER)) {
          prfmsg(MMDEMO);
          outprf(usrnum);
          return(0);
     }
     if (!haskey(menu_key)) {
          prfmsg(MMDENY);
          outprf(usrnum);
          return(0);
     }
     if (margc == 1 && sameas(margv[0],"x")) {
          leave=TRUE;
     }
     if (usrptr->flags&INJOIP) {
          usrptr->flags&=~INJOIP;
          injected=TRUE;
     }
     bgncnc();
     switch (usrptr->substt) {
     case NOKEY:
          if (blocked) {
               prfmsg(BLOCKED);
               outprf(usrnum);
               return(0);
          }
          rstrxf();
          btumil(usrnum,INPSIZ-1);
          prfmsg(MMHELLO);
          cncchr();
     case ATMENU:
          if (!morcnc()) {
               if (injected) {
                    show_menu(-1);
               }
               else {
                    show_menu(usrptr->substt == NOKEY ? 0 : 1);
               }
               outprf(usrnum);
               return(1);
          }
          if (leave) {
               prfmsg(MMBYEBYE);
               rstrxf();
               outprf(usrnum);
               return(0);
          }
          switch (cncchr()) {
          case '?':
               prfmsg(MMHELP);
               outprf(usrnum);
               return(1);
          case 'R':
               if (read_input()) {
                    outprf(usrnum);
                    return(1);
               }
               break;
          case 'W':
               if (write_input()) {
                    outprf(usrnum);
                    return(1);
               }
               break;
          case 'M':
               if (haskey(manage_key)) {
                    prfmsg(MMHELP2);
                    outprf(usrnum);
                    return(1);
               }
               break;
          case 'I':
               if (haskey(manage_key)) {
                    inspect();
                    outprf(usrnum);
                    return(1);
               }
               break;
          case 'C':
               if (haskey(manage_key)) {
                    clear_input();
                    outprf(usrnum);
                    return(1);
               }
               break;
          }
          prfmsg(MMINVAL);
          cncall();
          break;
     case READING:
          if (!injected || usrptr->flags&ABOIP) {
               read_cycle(1);
          }
          return(1);
     case WRITING:
          if (leave) {
               show_menu(1);
               return(1);
          }
          write_input();
          break;
     case CLEAR:
          if (leave) {
               show_menu(1);
               return(1);
          }
          clear_input();
          break;
     case CLEARALL:
          if (!injected) {
               clear_cycle(1);
          }
          return(1);
     default:
          return(0);
     }
     outprf(usrnum);
     endcnc();
     return(1);
}

/* Mark the end of the module routines. */
void EXPORT
graf_end_funcs(void)
{
}
