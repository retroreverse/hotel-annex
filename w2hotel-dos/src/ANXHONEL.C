/***************************************************************************
 *                                                                         *
 *   ANXHONEL.C                                                            *
 *                                                                         *
 *   HOTELeconference One-Liners 1.09 for Worldgroup DOS, 7 February 1997, *
 *   by annex.com, Inc. (Randall R. Spangler).                             *
 *                                                                         *
 *   Says a line, taken at random from a data base, in the rooms of the    *
 *   hotel.  Those who manage the lines list, add, delete, import and      *
 *   export them.                                                          *
 *                                                                         *
 *   Rebuilt from ANXHONEL.DLL: the names of the exported functions are    *
 *   the original ones, those of the messages come from ANXHONEL.MSG, the  *
 *   others and the comments are ours.                                     *
 *                                                                         *
 ***************************************************************************/

#include "gcomm.h"
#include "majorbbs.h"
#include "anxhonel.h"
#include "bbsutils.h"
#include "anxaddon.h"

#define LINESIZ   256              /* longest line                         */

struct line {                      /* record of ANXHONE2.DAT               */
     long number;                  /*   key                                */
     char text[LINESIZ]; /* Stored text of the one-liner. */
     char spare[60];
};

struct player {                    /* for every user                       */
     long last;                    /*   when used last; place in a list    */
     int flags;
};
#define WARNED    1                /*   user flags: too soon, told so;     */
#define CYCLING   2                /*   listing or importing               */

#define therec ((struct line *)lines->data)

void EXPORT init__anxhonel(void);
int EXPORT anxversion__me(struct anxversion *answer);
int EXPORT anxrequest__me(int what,void *answer);
void EXPORT reload__anxhonel(void);
int EXPORT anxreload__me(int again);
int EXPORT anxunload__me(int forgood);
void EXPORT oneliner_end_funcs(void);
void onel_finish(void);
void onel_hangup(void);
int onel_hook(long event,int arg,char *text);

char dllversion[]="[[[DLLVERSION=1.09]]]"; /* Embedded DLL version marker. */
unsigned long anxproductid=0L;             /* what the activation is for: nothing  */
char anxproduct[]=""; /* Product name exposed to the module loader. */

struct module onel_module={        /* module interface block               */
     "",                           /*   name used to refer to this module  */
     NULL,                         /*   user logon supplemental routine    */
     NULL,                         /*   input routine if selected          */
     NULL,                         /*   status-input routine if selected   */
     NULL,                         /*   "injoth" routine for this module     */
     NULL,                         /*   user logoff supplemental routine   */
     onel_hangup,                  /*   hangup (lost carrier) routine      */
     NULL,                         /*   midnight cleanup routine           */
     NULL,                         /*   delete-account routine             */
     onel_finish                   /*   finish-up (sys shutdown) routine   */
};

FILE *import_file=NULL;            /* being imported                       */

int onel_handle;                   /* our hook in the hotel                */
FILE *onel_mb;                     /* messages                             */
BTVFILE *lines;                    /* data base                            */
struct player *players;            /* every user                           */
int max_seconds;                   /* time between two lines of a user     */
char *use_key;                     /* key for a line                       */
char *manage_key;                  /* key for the data base                */
char *command; /* Configured one-liner command word. */
char *short_command; /* Shortcut for the one-liner command. */
int force_talk;                    /* say the line as if the user typed it */
char talk_prefix;                  /*   after this character               */
struct player *plrptr;             /* the current user                     */
int nimported; /* Number of one-liners imported in the current operation. */
long next_number;                  /* of an imported line                  */

ANXFREE

/* What module is this? */
int EXPORT
anxversion__me(
struct anxversion *answer)
{
     if (answer == NULL) {
          return(0);
     }
     stzcpy(answer->name,"HOTELeconference One-Liners",sizeof(answer->name));
     stzcpy(answer->version,"1.09",sizeof(answer->version));
     stzcpy(answer->date,__DATE__,sizeof(answer->date));
     stzcpy(answer->time,__TIME__,sizeof(answer->time));
     answer->bbs=WGVERSION;
     answer->compiler=__BORLANDC__;
     return(1);
}

/* Another module wants something. */
int EXPORT
anxrequest__me(
int what,
void *answer)
{
     int rc;

     switch (what) {
     case ASKUSERS:
          setmem(answer,nterms*sizeof(int),0);
          return(ASKOK);
     case ASKBUSY:
          if (!anxreloader) {
               return(ASKNO);
          }
          return(import_file != NULL ? ASKNO : ASKOK);
     case ASKSTOP:
     case ASKGO:
     case ASKNOP:
          return(ASKOK);
     case ASKVERS:
          rc=anxversion__me(answer);
          return(rc ? ASKOK : ASKFAIL);
     default:
          return(ASKWHAT);
     }
}

/* Release the options allocated from the module's message catalog. */
void
free_options(void)
{
     free(use_key);
     free(manage_key);
     free(command);
     free(short_command);
}

/* Read the options, at any time. */
void EXPORT
reload__anxhonel(void)
{
     static int loaded=FALSE;

     setmbk(onel_mb);
     if (loaded) {
          free_options();
     }
     else {
          loaded=TRUE;
     }
     max_seconds=numopt(MAXFREQ,0,32767);
     use_key=stgopt(KEYUSE);
     manage_key=stgopt(KEYMANAG);
     command=stgopt(CMDLONG);
     short_command=stgopt(CMDSHORT);
     force_talk=ynopt(FORCTALK);
     talk_prefix=chropt(PRFXTALK);
     rstmbk();
}

/* Attach the add-on to the Hotel when loaded and forget its link on
 * unload. */
int
anxdepend__anxhotel(
int loaded)
{
     long events=HOTINPUT;

     if (!loaded) {
          return(hotel_forget());
     }
     if (HotelInitialize()) {
          setmbk(onel_mb);
          onel_handle=(*HotelAddHook)(anxstgopt(ONELTYPE),events,onel_hook,"One-Liners 1.09");
          rstmbk();
          if (!onel_handle) {
               catastro("ONE-LINERS COULDN'T HOOK HOTELECONFERENCE");
          }
     }
     return(1);
}

/* Start, also when loaded again. */
int EXPORT
anxreload__me(
int again)
{
     if (!anxLoaderInit() && again) {
          return(0);
     }
     if (!(*anxDclvda)(sizeof(struct line))) {
          shocst("ANXHONEL RELOAD ERROR","(existing VDA is too small)");
          return(0);
     }
     checkbbs("ANXHONEL.DLL");
     stzcpy(onel_module.descrp,gmdnam("anxhonel.mdf"),MNMSIZ);
     (*anxRegisterModule)(&onel_module);
     players=(struct player *)alczer(nterms*sizeof(struct player));
     onel_mb=opnmsg("anxhonel.mcv");
     lines=opnbtv("anxhonel.dat",sizeof(struct line));
     reload__anxhonel();
     anxdepend__anxhotel(1);
     shocst("Hotel One-Liners 1.09","(command %s, compiled w. Hotel1.09 & WG & BC4.5)",command);
     return(1);
}

/* Run the module reload entry point for its initial load. */
void EXPORT
init__anxhonel(void)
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
     clsmsg(onel_mb);
     clsbtv(lines);
     if (import_file != NULL) {
          fclose(import_file);
          import_file=NULL;
     }
     if (hotellinked) {
          (*HotelRemoveHook)(onel_handle);
     }
     (*anxUnregisterModule)(&onel_module);
     return(1);
}

/* Unload the module from the host shutdown callback. */
void
onel_finish(void)
{
     anxunload__me(0);
}

/* Clear the caller's pending one-liner work when the carrier drops. */
void
onel_hangup(void)
{
     setmem(&players[usrnum],sizeof(struct player),0);
}

/* LIST: show the next line. */
int
list_cycle(
int abort)
{
     plrptr=&players[usrnum];
     if (abort) {
          plrptr->last=0;
          setmbk(onel_mb);
          prfmsg(LISTABRT);
          rstmbk();
          outprf(usrnum);
          (*HotelCaptureCycles)(NULL);
          plrptr->flags&=~CYCLING;
          (*HotelPrintPrompt)();
          return(1);
     }
     setbtv(lines);
     if (agtbtv(NULL,&plrptr->last,0)) {
          plrptr->last=therec->number;
          setmbk(onel_mb);
          prfmsg(LISTITEM,l2as(therec->number),therec->text);
          rstmbk();
          outprf(usrnum);
          rstbtv();
          return(1);
     }
     plrptr->last=0;
     setmbk(onel_mb);
     prfmsg(LISTTAIL);
     rstmbk();
     (*HotelPrintPrompt)();
     rstbtv();
     return(0);
}

/* IMPORT: read a line. */
int
import_cycle(
int abort)
{
     char *cp;
     int len;

     if (abort) {
          setmbk(onel_mb);
          prfmsg(IMPOABRT,nimported);
          rstmbk();
          outprf(usrnum);
          (*HotelCaptureCycles)(NULL);
          plrptr->flags&=~CYCLING;
          (*HotelPrintPrompt)();
          fclose(import_file);
          import_file=NULL;
          return(1);
     }
     if (fgets(vdatmp,LINESIZ,import_file) != NULL) {
          if (*vdatmp == ';') {
               return(1);
          }
          len=strlen(vdatmp)-1;
          if (len == 0) {
               return(1);
          }
          vdatmp[len]='\0';
          for (cp=vdatmp ; isspace(*cp) ; cp++) {
          }
          setmbk(onel_mb);
          prfmsg(IMPOITEM,l2as(next_number),cp);
          rstmbk();
          outprf(usrnum);
          setbtv(lines);
          therec->number=next_number;
          next_number++;
          stzcpy(therec->text,cp,LINESIZ);
          insbtv(NULL);
          rstbtv();
          nimported++;
          return(1);
     }
     setmbk(onel_mb);
     prfmsg(IMPOTAIL,nimported);
     rstmbk();
     (*HotelPrintPrompt)();
     fclose(import_file);
     import_file=NULL;
     return(0);
}

/* DEL number. */
void
delete_line(void)
{
     setbtv(lines);
     therec->number=atol(margv[2]);
     if (acqbtv(NULL,&therec->number,0)) {
          delbtv();
          prfmsg(DELLINE,margv[2]);
     }
     else {
          prfmsg(DELINVAL);
     }
     rstbtv();
}

/* ADD text. */
int
add_line(
char *text)
{
     setbtv(lines);
     therec->number=2147483647L;
     if (altbtv(NULL,&therec->number,0)) {
          therec->number++;
     }
     else {
          therec->number=1;
     }
     (*HotelUnColorizeString)(text);
     stzcpy(therec->text,text,LINESIZ);
     insbtv(NULL);
     prfmsg(ADDSUCC,l2as(therec->number));
     rstbtv();
     return(1);
}

/* IMPORT file. */
int
start_import(
char *filename)
{
     if (import_file != NULL) {
          prfmsg(IMPOBUSY);
          return(0);
     }
     import_file=fopen(filename,"rt");
     if (import_file == NULL) {
          prfmsg(IMPNOPEN,filename);
          return(0);
     }
     setbtv(lines);
     therec->number=2147483647L;
     if (altbtv(NULL,&therec->number,0)) {
          next_number=therec->number+1;
     }
     else {
          next_number=1;
     }
     rstbtv();
     nimported=0;
     prfmsg(IMPOHEAD,filename);
     (*HotelCaptureCycles)(import_cycle);
     plrptr->flags|=CYCLING;
     (*HotelDontPrintPrompt)();
     return(1);
}

/* EXPORT file. */
int
export_lines(
char *filename)
{
     FILE *fp;
     int nexported=0;

     fp=fopen(filename,"wt");
     if (fp == NULL) {
          prfmsg(EXPNOPEN,filename);
          return(0);
     }
     setbtv(lines);
     therec->number=0;
     while (agtbtv(NULL,&therec->number,0)) {
          fprintf(fp,"%s\n",therec->text);
          nexported++;
     }
     rstbtv();
     fclose(fp);
     prfmsg(EXPSUCC,nexported);
     return(1);
}

/* The command with something behind it. */
int
manage_input(void)
{
     char *cp;

     if (!haskey(manage_key)) {
          return(0);
     }
     if (margc >= 2 && sameas(margv[1],"LIST")) {
          plrptr->last=(margc == 2 ? -1 : atol(margv[2]));
          prfmsg(LISTHEAD);
          (*HotelCaptureCycles)(list_cycle);
          plrptr->flags|=CYCLING;
          (*HotelDontPrintPrompt)();
          return(1);
     }
     if (margc > 2) {
          if (sameas(margv[1],"ADD")) {
               cp=margv[2];
               rstrin();
               add_line(cp);
               return(1);
          }
          if (sameas(margv[1],"DEL")) {
               delete_line();
               return(1);
          }
          if (sameas(margv[1],"IMPORT")) {
               start_import(margv[2]);
               return(1);
          }
          if (sameas(margv[1],"EXPORT")) {
               export_lines(margv[2]);
               return(1);
          }
     }
     prfmsg(OLCMDERR);
     return(1);
}

/* The command alone: a line at random. */
int
say_line(void)
{
     long now;
     char *user;

     time((time_t *)&now);
     if (plrptr->last+max_seconds > now) {
          if (plrptr->flags&WARNED) {
               prfmsg(STILLNO);
               return(1);
          }
          prfmlt(TOOSOON,(*HotelUserPronoun)(usrnum,2,0,1));
          if (!(*HotelRoomOutput)(0,usrnum)) {
               prfmsg(ABUSER);
          }
          plrptr->flags|=WARNED;
          plrptr->last=now;
          return(1);
     }
     plrptr->last=now;
     plrptr->flags&=~WARNED;
     setbtv(lines);
     therec->number=2147483647L;
     if (!altbtv(NULL,&therec->number,0)) {
          prfmsg(NOLINERS);
          rstbtv();
          return(1);
     }
     therec->number=lngrnd(1L,therec->number);
     if (!agebtv(NULL,&therec->number,0)) {
          alebtv(NULL,&therec->number,0);
     }
     if (usrptr->flags&INVISB) {
          prfmsg(YOUINVIS);
          rstbtv();
          return(1);
     }
     if (therec->text[0] == '#') { /*   "#%s falls asleep"                 */
          user=(*HotelUserPronoun)(usrnum,2,0,1);
          sprintf(vdaptr,therec->text+1,user,user,user,user,user,user);
          (*HotelColorizeString)(vdaptr,vdasiz);
          prfmlt(EMOTESHL,vdaptr);
          if (!(*HotelRoomOutput)(0,usrnum)) {
               prfmsg(EMOTESHL,vdaptr);
          }
          rstbtv();
          return(1);
     }
     if (force_talk) {
          input[0]=talk_prefix;
          stzcpy(input+1,therec->text,INPSIZ-1);
     }
     else {
          stzcpy(input,therec->text,INPSIZ);
     }
     parsin();
     hdlinp();
     rstbtv();
     return(1);
}

/* Help about the lines. */
int
onel_help(
unsigned what,
int arg,
char *topic)
{
     char *word;

     switch (what) {
     case 1:
          if (topic != NULL) {
               word=topic;
               if (sameto(word,command) || sameto(word,short_command)) {
                    setmbk(onel_mb);
                    prfmsg(HELPONEL);
                    if (haskey(manage_key)) {
                         prfmsg(HELPMNGE);
                    }
                    rstmbk();
                    return(1);
               }
          }
          else {
               prf("  %s",command);
          }
          return(0);
     }
     return(0);
}

/* The hotel calls this. */
int
onel_hook(
long event,
int arg,
char *text)
{
     int rc;

     if (!haskey(use_key)) {
          return(0);
     }
     if (event&HOTHELP) {
          return(onel_help(event&0xFFFF,arg,text));
     }
     if (event&HOTINPUT) {
          if (!sameas(margv[0],command) && !sameas(margv[0],short_command)) {
               return(0);
          }
          plrptr=&players[usrnum];
          setmbk(onel_mb);
          if (margc == 1) {
               rc=say_line();
          }
          else {
               rc=manage_input();
          }
          rstmbk();
          return(rc);
     }
     return(0);
}

/* Mark the end of the module routines. */
void EXPORT
oneliner_end_funcs(void)
{
}
