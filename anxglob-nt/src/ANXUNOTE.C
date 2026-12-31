/***************************************************************************
 *                                                                         *
 *   ANXUNOTE.C                                                            *
 *                                                                         *
 *   Annex User Notes 1.00 for Worldgroup NT, 12 April 1998, by            *
 *   annex.com, Inc. (Randall R. Spangler).                                *
 *                                                                         *
 *   Notes of the staff on the users, a record for each user in            *
 *   ANXUNOTE.DAT.                                                         *
 *                                                                         *
 *   Rebuilt from ANXUNOTE.DLL: the names of the exported functions are    *
 *   the original ones, those of the messages come from ANXUNOTE.MSG, the  *
 *   others and the comments are ours.                                     *
 *                                                                         *
 ***************************************************************************/

#include "gcomm.h"
#include "majorbbs.h"
#include "anxunote.h"
#include "anxaddon.h"
#include "anxact.h"
#include "licunote.h"
#include "brkthu.h"

#define VERSION   "1.00"
#define TEXTSIZ   8192             /* longest notes on a user              */
#define TOPSIZ    30               /* topic in the editor                  */
#define WORDSIZ   80               /* line with the words to search for    */
#define NWORDS    5                /*   and how many                       */
#define FILSIZ    32               /* file name                            */
#define LINSIZ    512              /* line of a file                       */

#define MENU      1                /* substates                            */
#define EDITNAME  2                /*   whose notes?                       */
#define EDITNEW   3                /*   create new notes?                  */
#define NUKENAME  4
#define LOOKNAME  5
#define SRCHQDAYS 6                /*   search: how old?                   */
#define SRCHQWORD 7                /*   which words?                       */
#define SRCHQFULL 8                /*   show everything?                   */
#define SEARCHING 9
#define DIRNAME   10               /*   directory: from which name?        */
#define LISTING   11
#define EXPORTING 12
#define IMPORTING 13

#define EXACT     0                /* get_notes(): the notes on that user  */
#define ABOVE     1                /*   the next ones                      */

struct notes {                     /* a record of ANXUNOTE.DAT             */
     CHAR userid[UIDSIZ];          /*   on whom (key 0)                    */
     USHORT date;                  /*   when they were changed             */
     CHAR author[UIDSIZ];          /*   and by whom                        */
     CHAR spare[16];
     CHAR text[TEXTSIZ]; /* Stored note text. */
     SHORT unused;
};

#define HDRSIZ    (sizeof(struct notes)-TEXTSIZ)

struct work {                      /* the volatile data of a user          */
     CHAR userid[UIDSIZ];          /*   where a search or listing is       */
     SHORT since;                  /*   search: not changed before         */
     CHAR words[WORDSIZ];          /*   these must all be in the notes     */
     CHAR *word[NWORDS]; /* Pointers to the words in the current search. */
     SHORT nwords; /* Number of words in the current search. */
     CHAR full;                    /*   show the notes?                    */
     CHAR file[FILSIZ];            /*   export and import                  */
     LONG position; /* Current position in the import or export file. */
     struct notes notes;           /*   being edited or read from a file   */
     CHAR spare[256];
};

#define found     ((struct notes *)vdatmp)        /* record that was read  */
#define wrk       ((struct work *)vdaptr)

VOID EXPORT init__anxunote(VOID);
SHORT EXPORT anxversion__me(struct anxversion *answer);
INT EXPORT anxrequest__me(INT what,VOID *answer);
VOID EXPORT reload__anxunote(VOID);
SHORT EXPORT anxreload__me(SHORT again);
SHORT EXPORT anxunload__me(SHORT forgood);
VOID EXPORT text_vars(VOID);
VOID EXPORT database_funcs(VOID);
VOID EXPORT lookup_funcs(VOID);
VOID EXPORT global_funcs(VOID);
VOID EXPORT input_funcs(VOID);
VOID EXPORT edit_funcs(VOID);
VOID EXPORT export_funcs(VOID);
VOID EXPORT end_funcs(VOID);
SHORT notes_input(VOID);
VOID notes_status(VOID);
VOID notes_hangup(VOID);
VOID notes_finish(VOID);
CHAR *tv_command(VOID);
CHAR *tv_other(VOID);
SHORT directory_step(VOID);
SHORT search_step(VOID);
SHORT look_at(CHAR *name);
INT notes_command(VOID);
SHORT main_menu(VOID);
SHORT edit_question(CHAR *name);
SHORT new_question(CHAR *answer);
SHORT edit_done(SHORT aborted);
SHORT file_input(CHAR *text);
SHORT export_to(CHAR *file);
SHORT import_from(CHAR *file);
SHORT export_step(VOID);
SHORT import_step(VOID);

CHAR dllversion[]="[[[DLLVERSION=1.00]]]"; /* Embedded DLL version marker. */
ULONG anxproductid=ACTPRODID;      /* what the activation is for           */
CHAR anxproduct[]=ACTPRODUCT; /* Product name exposed to the module loader. */

struct module notes_module={       /* module interface block               */
     "",                           /*   name used to refer to this module  */
     NULL,                         /*   user logon supplemental routine      */
     notes_input,                  /*   input routine if selected            */
     notes_status,                 /*   status-input routine if selected     */
     NULL,                         /*   "injoth" routine for this module     */
     NULL,                         /*   user logoff supplemental routine     */
     notes_hangup,                 /*   hangup (lost carrier) routine        */
     NULL,                         /*   midnight cleanup routine             */
     NULL,                         /*   delete-account routine               */
     notes_finish                  /*   finish-up (sys shutdown) routine     */
};

GBOOL blocked=FALSE;               /* keep users out?                      */
GBOOL unused_flag=FALSE;           /*   (nothing uses this one)            */

INT notes_state;                   /* our module number                    */
CHAR *look_command;                /* global commands: to read notes       */
CHAR *add_command;                 /*   and to add one                     */
HMCVFILE notes_mb;                 /* messages                             */
DFAFILE *notes_dat; /* Btrieve file holding user notes. */
CHAR *editing;                     /* for every user: is in the editor?    */

/* Used by ANXACT.C. */
VOID
scramble(
ULONG *number)
{
     *number=*number*ACTSTEP-ACTMINUS;
}

ANXPRODVERSION("Annex User Notes",VERSION)

/* Another module wants something. */
INT EXPORT
anxrequest__me(
INT what,
VOID *answer)
{
     INT i;

     switch (what) {
     case ASKUSERS:
          memset(answer,0,nterms*sizeof(INT));
          for (i=0 ; i < nterms ; i++) {
               if (usroff(i)->usrcls < SUPLON) {
                    continue;
               }
               if (usroff(i)->state == notes_state) {
                    ((SHORT *)answer)[i]=1;
               }
               else if (editing[i]) {
                    ((SHORT *)answer)[i]=3;
               }
          }
          return(ASKOK);
     case ASKBUSY:
          if (!anxreloader) {
               return(ASKNO);
          }
          for (i=0 ; i < nterms ; i++) {
               if (usroff(i)->usrcls >= SUPLON && editing[i]) {
                    return(ASKNO);
               }
          }
          return(ASKOK);
     case ASKSTOP:
          blocked=TRUE;
          return(ASKOK);
     case ASKGO:
          blocked=FALSE;
          return(ASKOK);
     case ASKNOP:
          return(ASKOK);
     case ASKVERS:
          i=anxversion__me(answer);
          return(i ? ASKOK : ASKFAIL);
     default:
          return(ASKWHAT);
     }
}

/* Release the options allocated from the module's message catalog. */
VOID
free_options(VOID)
{
     galfree(look_command);
     galfree(add_command);
}

/* Read the options, at any time. */
VOID EXPORT
reload__anxunote(VOID)
{
     static GBOOL loaded=FALSE;

     setmbk(notes_mb);
     if (loaded) {
          free_options();
     }
     else {
          loaded=TRUE;
     }
     look_command=stgopt(COMMAND);
     if (isspace(*look_command)) {
          *look_command='\0';
     }
     add_command=stgopt(CMDADD);
     if (isspace(*add_command)) {
          *add_command='\0';
     }
     rstmbk();
}

/* Start, also when loaded again. */
SHORT EXPORT
anxreload__me(
SHORT again)
{
     if (!anxLoaderInit() && again) {
          return(0);
     }
     if (!(*anxDclvda)(sizeof(struct work))) {
          shocst("ANXUNOTE RELOAD ERROR","(existing VDA is too small)");
          return(0);
     }
     stzcpy(notes_module.descrp,gmdnam("ANXUNOTE.MDF"),MNMSIZ);
     notes_state=(*anxRegisterModule)(&notes_module);
     notes_mb=opnmsg("ANXUNOTE.MCV");
     notes_dat=dfaOpen("ANXUNOTE.DAT",sizeof(struct notes),NULL);
     reload__anxunote();
     checkact(anxstgopt(SERIAL),anxproduct);
     showact("Annex User Notes","(you get to see our pretty ads when you use it)");
     if (*look_command != '\0') {
          (*anxRegisterGlobal)(notes_command);
     }
     (*anxRegisterTextvar)(anxstgopt(TVARCMD),tv_command);
     (*anxRegisterTextvar)("OTHUNOTE",tv_other);
     editing=alczer(nterms);
     shocst("Annex User Notes 1.00","(global command %s)",*look_command != '\0' ? look_command : "disabled");
     return(1);
}

/* Run the module reload entry point for its initial load. */
VOID EXPORT
init__anxunote(VOID)
{
     usrnum=-1;
     anxreload__me(0);
}

/* Finish. */
SHORT EXPORT
anxunload__me(
SHORT forgood)
{
     galfree(editing);
     free_options();
     clsmsg(notes_mb);
     dfaClose(notes_dat);
     (*anxUnregisterTextvar)(tv_other);
     (*anxUnregisterTextvar)(tv_command);
     (*anxUnregisterGlobal)(notes_command);
     (*anxUnregisterModule)(&notes_module);
     return(1);
}

/* Release the user-notes resources at host shutdown. */
VOID
notes_finish(VOID)
{
     anxunload__me(0);
}

/* Clear the caller's note session on disconnect. */
VOID
notes_hangup(VOID)
{
     editing[usrnum]=0;
}

/* Go on with something long. */
VOID
notes_status(VOID)
{
     SHORT more;

     if (status == CYCLE) {
          if (btuoba(usrnum) < 500) {
               btuinj(usrnum,CYCLE);
               return;
          }
          setmbk(notes_mb);
          switch (usrptr->substt) {
          case LISTING:
               more=directory_step();
               break;
          case SEARCHING:
               more=search_step();
               break;
          case EXPORTING:
               more=export_step();
               break;
          case IMPORTING:
               more=import_step();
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
     else {
          dfsthn();
     }
}

/* The text variables. */
VOID EXPORT
text_vars(VOID)
{
}

/* Return the configured notes command for text substitution. */
CHAR *
tv_command(VOID)
{
     return(look_command);
}

/* Are there notes on the other user? */
CHAR *
tv_other(VOID)
{
     SHORT any;

     if (othusn < 0 || othusn >= nterms) {
          return("-");
     }
     dfaSetBlk(notes_dat);
     any=dfaQueryEQ(othuap->userid,0);
     dfaRstBlk();
     return(any ? "UNOTE" : "");
}

/* Mark the start of the user-notes database routines. */
VOID EXPORT
database_funcs(VOID)
{
}

/* Read a record. */
SHORT
get_notes(
CHAR *name,
INT which)                         /*   EXACT, ABOVE or below the name     */
{
     SHORT rc;

     dfaSetBlk(notes_dat);
     if (which == 0) {
          rc=dfaAcqEQ(vdatmp,name,0);
     }
     else if (which > 0) {
          rc=dfaAcqGT(vdatmp,name,0);
     }
     else {
          rc=dfaAcqLT(vdatmp,name,0);
     }
     dfaRstBlk();
     return(rc);
}

/* Read the notes on a user whose name. */
SHORT
look_up(
CHAR *name)                        /*   may be only the beginning          */
{
     SHORT rc=0;

     dfaSetBlk(notes_dat);
     if (dfaAcqEQ(vdatmp,name,0)) {
          rc=1;
     }
     else if (!dfaAcqGT(vdatmp,name,0) || !sameto(name,notes_dat->key)) {
          prfmsg(LOOKNONE,name);
          outprf(usrnum);
          clrprf();
     }
     else if (dfaQueryNX() && sameto(name,notes_dat->key)) {
          prfmsg(LOOKMANY,name,vdatmp,notes_dat->key);
          outprf(usrnum);
          clrprf();
     }
     else {
          rc=1;
     }
     dfaRstBlk();
     return(rc);
}

/* Write a record, new or changed. */
VOID
save_notes(
struct notes *notes,
CHAR *author)
{
     notes->date=today();
     unpad(notes->text);
     stzcpy(notes->author,author,UIDSIZ);
     dfaSetBlk(notes_dat);
     if (dfaAcqEQ(NULL,notes,0)) {
          dfaUpdateV(notes,strlen(notes->text)+HDRSIZ);
     }
     else {
          dfaInsertV(notes,strlen(notes->text)+HDRSIZ);
     }
     dfaRstBlk();
}

/* Mark the start of the database lookup routines. */
VOID EXPORT
lookup_funcs(VOID)
{
}

/* Start to list the users with notes. */
SHORT
directory_from(
CHAR *name)
{
     if (usrptr->flags&INJOIP) {
          prfmsg(DIRSTLTR);
          outprf(usrnum);
          return;
     }
     if (sameas(name,"X")) {
          main_menu();
          return;
     }
     stzcpy(wrk->userid,name,UIDSIZ);
     if (get_notes(wrk->userid,EXACT)) {
          wrk->userid[strlen(wrk->userid)-1]--;
     }
     prfmsg(DIRHEAD);
     outprf(usrnum);
     usrptr->substt=LISTING;
     btuinj(usrnum,CYCLE);
}

/* List one: 0=there are no more. */
SHORT
directory_step(VOID)
{
     if (!get_notes(wrk->userid,ABOVE)) {
          prfmsg(DIRTAIL);
          outprf(usrnum);
          usrptr->substt=MENU;
          return(0);
     }
     stzcpy(wrk->userid,found->userid,UIDSIZ);
     prfmsg(DIRENTRY,found->userid,ncdate(found->date),found->author);
     outprf(usrnum);
     return(1);
}

/* Ask what to search for, then begin. */
SHORT
search_question(VOID)
{
     INT prompts[3]={SRCHDAYS,SRCHWORD,SRCHFULL};
     INT i;
     CHAR *cp;

     if (usrptr->substt < SRCHQDAYS || usrptr->substt >= SEARCHING) {
          usrptr->substt=SRCHQDAYS;
          if (!morcnc()) {
               usrptr->flags|=INJOIP;
          }
     }
     if (usrptr->flags&INJOIP) {
          prfmsg(prompts[usrptr->substt-SRCHQDAYS]);
          outprf(usrnum);
          return(1);
     }
     endcnc();
     if (margc == 1 && sameas(margv[0],"X")) {
          main_menu();
          return(1);
     }
     bgncnc();
     switch (usrptr->substt) {
     case SRCHQDAYS:
          i=cncint();
          wrk->since=(i ? cofdat(today())-i+1 : 0);
          break;
     case SRCHQWORD:
          stzcpy(wrk->words,cncall(),WORDSIZ);
          for (i=0,cp=strtok(wrk->words," \t\r\n") ; i < NWORDS && cp != NULL ; i++,cp=strtok(NULL," \t\r\n")) {
               wrk->word[i]=cp;
          }
          wrk->nwords=i;
          break;
     case SRCHQFULL:
          wrk->full=(cncyesno() == 'Y' ? TRUE : FALSE);
          break;
     }
     if (++usrptr->substt == SEARCHING) {
          wrk->userid[0]='\0';
          prfmsg(SRCHHEAD);
          outprf(usrnum);
          btuinj(usrnum,CYCLE);
          return(1);
     }
     if (!morcnc()) {
          usrptr->flags|=INJOIP;
     }
     return(search_question());
}

/* Look at one: 0=there are no more. */
SHORT
search_step(VOID)
{
     INT i;

     if (wrk->full && btuoba(usrnum) < 3000) {
          return(1);
     }
     if (!get_notes(wrk->userid,ABOVE)) {
          prfmsg(SRCHTAIL);
          outprf(usrnum);
          usrptr->substt=MENU;
          return(0);
     }
     stzcpy(wrk->userid,found->userid,UIDSIZ);
     if (wrk->since) {
          if (!found->date) {
               return(1);
          }
          if (cofdat(found->date) < wrk->since) {
               return(1);
          }
     }
     for (i=0 ; i < wrk->nwords ; i++) {
          if (!samein(wrk->word[i],found->text)) {
               return(1);
          }
     }
     if (wrk->full) {
          prfmsg(SRCHFSEP);
          look_at(found->userid);
     }
     else {
          prfmsg(SRCHITEM,found->userid,ncdate(found->date),found->author);
          outprf(usrnum);
     }
     return(1);
}

/* Show the notes on a user. */
SHORT
look_at(
CHAR *name)
{
     if (look_up(name)) {
          prfmsg(LOOKDATA,found->userid,found->text,ncdate(found->date),found->author);
          outprf(usrnum);
          return(1);
     }
     return(0);
}

/* Whose notes to look at. */
SHORT
look_question(
CHAR *name)
{
     usrptr->substt=LOOKNAME;
     if ((usrptr->flags&INJOIP) || *name == '\0') {
          prfmsg(LOOKPRMT);
          outprf(usrnum);
          return(1);
     }
     if (sameas(name,"X")) {
          return(main_menu());
     }
     look_at(name);
     prfmsg(LOOKPRMT);
     outprf(usrnum);
     return(1);
}

/* Whose notes to delete. */
SHORT
nuke_question(
CHAR *name)
{
     usrptr->substt=NUKENAME;
     if ((usrptr->flags&INJOIP) || *name == '\0') {
          prfmsg(NUKEPRMT);
          outprf(usrnum);
          return(1);
     }
     if (sameas(name,"X")) {
          return(main_menu());
     }
     dfaSetBlk(notes_dat);
     if (dfaAcqEQ(vdatmp,name,0)) {
          dfaDelete();
          prfmsg(NUKEDUSR,found->userid);
          usrptr->substt=MENU;
     }
     else {
          prfmsg(NUKEBADU,name);
     }
     dfaRstBlk();
     outprf(usrnum);
     return(1);
}

/* Mark the start of the global command routines. */
VOID EXPORT
global_funcs(VOID)
{
}

/* The global command to read notes. */
INT
look_global(VOID)
{
     CHAR *name;

     if (!hasmkey(KEYREAD)) {
          return(0);
     }
     if (margc < 2 || sameas(margv[1],"?") || sameas(margv[1],"HELP")) {
          prfmsg(HELPGLOB,add_command);
          outprf(usrnum);
          return(1);
     }
     name=margv[1];
     rstrin();
     look_at(name);
     return(1);
}

/* The global command to add a note. */
INT
add_global(VOID)
{
     CHAR *name;
     CHAR *text;
     INT rc;

     if (!hasmkey(KEYADD)) {
          return(0);
     }
     if (margc < 2 || sameas(margv[1],"?") || sameas(margv[1],"HELP")) {
          prfmsg(HELPGLOB,add_command);
          outprf(usrnum);
          return(1);
     }
     name=margv[1];
     rstrin();
     name=strtok(name,":\r\n");
     text=strtok(NULL,"\r\n");
     if (text == NULL) {
          prfmsg(HELPGLOB,add_command);
          outprf(usrnum);
          return(1);
     }
     unpad(name);
     while (isspace(*name)) {
          name++;
     }
     unpad(text);
     while (isspace(*text)) {
          text++;
     }
     if (text == NULL) {
          prfmsg(HELPGLOB,add_command);
          outprf(usrnum);
          return(1);
     }
     if (!get_notes(name,EXACT)) {
          dfaSetBlk(accbb);
          rc=dfaAcqEQ(vdatmp,name,0);
          dfaRstBlk();
          if (rc) {
               strcpy(name,vdatmp);
          }
          else {
               prfmsg(EDITNOTU,name);
               outprf(usrnum);
               return(1);
          }
          memset(vdatmp,0,sizeof(struct notes));
          stzcpy(found->userid,name,UIDSIZ);
     }
     name=found->text+strlen(found->text);
     sprintf(name,"\r(%s %s) %s",usaptr->userid,ncdate(today()),text);
     found->text[TEXTSIZ-1]='\0';
     save_notes(found,usaptr->userid);
     prfmsg(ADDSUCC);
     outprf(usrnum);
     return(1);
}

/* Global command handler. */
INT
notes_command(VOID)
{
     INT rc;

     if (!activated && !(usrptr->flags&MASTER)) {
          return(0);
     }
     if (margc == 0) {
          return(0);
     }
     if (sameas(margv[0],look_command)) {
          setmbk(notes_mb);
          rc=look_global();
          rstmbk();
     }
     else if (sameas(margv[0],add_command)) {
          setmbk(notes_mb);
          rc=add_global();
          rstmbk();
     }
     else {
          return(0);
     }
     return(rc);
}

/* Mark the start of the terminal input routines. */
VOID EXPORT
input_funcs(VOID)
{
}

/* Display the user-notes menu and its available choices. */
SHORT
main_menu(VOID)
{
     usrptr->substt=MENU;
     prfmsg(MENUTOP);
     if (hasmkey(KEYWRITE)) {
          prfmsg(MENUEDIT);
     }
     if (hasmkey(KEYREAD)) {
          prfmsg(MENULOOK);
     }
     if (hasmkey(KEYEXIM)) {
          prfmsg(MENUEXIM);
     }
     prfmsg(MENUBOT);
     prfmsg(MENUPMT);
     outprf(usrnum);
     clrprf();
     return(1);
}

/* Dispatch a Registry Gold terminal menu choice. */
SHORT
menu_choice(
INT letter)
{
     switch (letter) {
     case '\0':
          if (usrptr->flags&INJOIP) {
               prfmsg(MENUPMT);
               outprf(usrnum);
          }
          else {
               main_menu();
          }
          return(1);
     case 'E':
          if (hasmkey(KEYWRITE)) {
               edit_question(cncall());
               return(1);
          }
          break;
     case 'L':
          if (hasmkey(KEYREAD)) {
               look_question(cncall());
               return(1);
          }
          break;
     case 'D':
          if (hasmkey(KEYREAD)) {
               usrptr->substt=DIRNAME;
               if (!morcnc()) {
                    prfmsg(DIRSTLTR);
                    outprf(usrnum);
               }
               return(1);
          }
          break;
     case 'S':
          if (hasmkey(KEYREAD)) {
               search_question();
               return(1);
          }
          break;
     case 'N':
          if (hasmkey(KEYEXIM)) {
               nuke_question(cncall());
               return(1);
          }
          break;
     case 'I':
          if (hasmkey(KEYEXIM)) {
               import_from(cncall());
               return(1);
          }
          break;
     case 'P':
          if (hasmkey(KEYEXIM)) {
               export_to(cncall());
               return(1);
          }
          break;
     case '?':
          prfmsg(HELPMAIN);
          if (hasmkey(KEYWRITE)) {
               prfmsg(HELPWRIT);
          }
          if (hasmkey(KEYEXIM)) {
               prfmsg(HELPEXIM);
          }
          prfmsg(HELPTAIL);
          outprf(usrnum);
          return(1);
     case 'X':
          return(0);
     }
     cncall();
     prfmsg(REPROMPT);
     outprf(usrnum);
     return(1);
}

/* Input of a user in the module. */
SHORT
notes_input(VOID)
{
     static CHAR advert[]=
          "\x1b[0m\r\x1b[1;33mThank you for using \x1b[31mAnnex User Notes\x1b[33m!\r\r"
          "   \x1b[32mThis is a nifty little utility to let you keep notes on your users.\r\r"
          "\x1b[5;31mAnnex User Notes is FREE!!!\r\r"
          "   \x1b[0;1;36mAll you have to do is call us at \x1b[37m1-800-GO-ANNEX \x1b[36mto get an activation\r"
          "   code!  You can also get on our mailing list to find out about other\r"
          "   great stuff from \x1b[37mAnnex.com, Inc.\x1b[36m!\r\r\x1b[37m\r\x14";
     SHORT nag=0;

     setmbk(notes_mb);
     if (!hasmkey(KEYREAD) && !hasmkey(KEYWRITE)) {
          prfmsg(NOENTRY);
          outprf(usrnum);
          return(0);
     }
     if (!activated) {
          if (usrptr->flags&MASTER) {
               nag=1;
          }
          else {
               prfmsg(NOENTRY);
               outprf(usrnum);
               return(0);
          }
     }
     bgncnc();
     switch (usrptr->substt) {
     case 0:
          if (blocked) {
               prfmsg(BLOCKED);
               outprf(usrnum);
               return(0);
          }
          usrptr->substt=MENU;
          cncchr();
          if (nag) {
               prf("%s",advert);
               outprf(usrnum);
          }
          if (!morcnc()) {
               return(main_menu());
          }
          break;
     case MENU:
          if (!menu_choice(cncchr())) {
               return(0);
          }
          break;
     case EDITNAME:
          return(edit_question(cncall()));
     case EDITNEW:
          return(new_question(cncall()));
     case NUKENAME:
          return(nuke_question(cncall()));
     case LOOKNAME:
          return(look_question(cncall()));
     case SRCHQDAYS:
     case SRCHQWORD:
     case SRCHQFULL:
          return(search_question());
     case SEARCHING:
          if ((usrptr->flags&ABOIP) || sameas(cncall(),"X")) {
               btuclo(usrnum);
               prfmsg(SRCHABRT);
               outprf(usrnum);
               usrptr->substt=MENU;
          }
          else if (!(usrptr->flags&INJOIP)) {
               prfmsg(SRCHSTIL,wrk->userid);
               outprf(usrnum);
          }
          return(1);
     case DIRNAME:
          directory_from(cncall());
          break;
     case LISTING:
          if ((usrptr->flags&ABOIP) || !(usrptr->flags&INJOIP)) {
               btuclo(usrnum);
               prfmsg(DIRABORT);
               outprf(usrnum);
               usrptr->substt=MENU;
          }
          return(1);
     case EXPORTING:
     case IMPORTING:
          return(file_input(cncall()));
     default:
          return(0);
     }
     endcnc();
     if (margc) {
          return(notes_input());
     }
     return(1);
}

/* Mark the start of the editor routines. */
VOID EXPORT
edit_funcs(VOID)
{
}

/* Start the editor. */
SHORT
edit_notes(
CHAR *name)
{
     CHAR userid[UIDSIZ];

     stzcpy(userid,name,UIDSIZ);
     if (get_notes(userid,EXACT)) {
          memcpy(&wrk->notes,vdatmp,strlen(found->text)+HDRSIZ);
     }
     else {
          memset(&wrk->notes,0,sizeof(struct notes));
          stzcpy(wrk->notes.userid,userid,UIDSIZ);
     }
     (*bgnedt)(TEXTSIZ,wrk->notes.text,TOPSIZ,wrk->notes.userid,edit_done,64);
     editing[usrnum]=1;
     return(1);
}

/* Whose notes to edit. */
SHORT
edit_question(
CHAR *name)
{
     INT rc;

     usrptr->substt=EDITNAME;
     if ((usrptr->flags&INJOIP) || *name == '\0') {
          prfmsg(EDITOTHP);
          outprf(usrnum);
          return(1);
     }
     if (sameas(name,"X")) {
          return(main_menu());
     }
     if (!look_up(name)) {
          dfaSetBlk(accbb);
          rc=dfaAcqEQ(vdatmp,name,0);
          dfaRstBlk();
          if (rc) {
               stzcpy(wrk->notes.userid,vdatmp,UIDSIZ);
          }
          else {
               prfmsg(EDITNOTU,name);
               prfmsg(EDITOTHP);
               outprf(usrnum);
               return(1);
          }
          usrptr->substt=EDITNEW;
          prfmsg(EDITANEW,wrk->notes.userid);
          outprf(usrnum);
          return(1);
     }
     return(edit_notes(found->userid));
}

/* Create notes on this user? */
SHORT
new_question(
CHAR *answer)
{
     usrptr->substt=EDITNEW;
     if ((usrptr->flags&INJOIP) || *answer == '\0') {
          prfmsg(EDITANEW,wrk->notes.userid);
          outprf(usrnum);
          return(1);
     }
     if (toupper(*answer) != 'Y') {
          return(main_menu());
     }
     return(edit_notes(wrk->notes.userid));
}

/* The user leaves the editor. */
SHORT
edit_done(
SHORT aborted)
{
     editing[usrnum]=0;
     usrptr->state=notes_state;
     usrptr->substt=MENU;
     setmbk(notes_mb);
     if (!aborted) {
          save_notes(&wrk->notes,usaptr->userid);
     }
     prfmsg(aborted ? FSEABORT : FSESAVE);
     outprf(usrnum);
     return(1);
}

/* Mark the start of the import and export routines. */
VOID EXPORT
export_funcs(VOID)
{
}

/* Input while exporting or importing. */
SHORT
file_input(
CHAR *text)
{
     if (usrptr->flags&INJOIP) {
          return(1);
     }
     if (sameas(text,"X")) {
          prfmsg(EXIMABRT);
          outprf(usrnum);
          usrptr->substt=MENU;
          return(1);
     }
     prfmsg(EXIMWARN);
     outprf(usrnum);
     return(1);
}

/* Start to write all notes to a file. */
SHORT
export_to(
CHAR *file)
{
     rmvwht(file);
     if (*file == '\0') {
          prfmsg(EXPTWHAT);
          outprf(usrnum);
          return(1);
     }
     stzcpy(wrk->file,file,FILSIZ);
     unlink(file);
     stzcpy(wrk->userid," ",UIDSIZ);
     prfmsg(EXPTHEAD,file);
     outprf(usrnum);
     usrptr->substt=EXPORTING;
     btuinj(usrnum,CYCLE);
     return(1);
}

/* Write one: 0=there are no more. */
SHORT
export_step(VOID)
{
     FILE *fp;

     if (!get_notes(wrk->userid,ABOVE)) {
          prfmsg(EXPTTAIL);
          outprf(usrnum);
          usrptr->substt=MENU;
          return(0);
     }
     stzcpy(wrk->userid,found->userid,UIDSIZ);
     fp=fopen(wrk->file,"at");
     if (fp == NULL) {
          prfmsg(EXPTERR,wrk->file);
          outprf(usrnum);
          usrptr->substt=MENU;
          return(0);
     }
     fprintf(fp,"\n[[[USER-ID]]] %s\n",found->userid);
     fprintf(fp,"%s\n",found->text);
     fprintf(fp,"[[[END]]]\n");
     prfmsg(EXPTITEM,found->userid);
     outprf(usrnum);
     fclose(fp);
     return(1);
}

/* Start to read notes from a file. */
SHORT
import_from(
CHAR *file)
{
     rmvwht(file);
     if (*file == '\0') {
          prfmsg(IMPTWHAT);
          outprf(usrnum);
          return(1);
     }
     stzcpy(wrk->file,file,FILSIZ);
     memset(&wrk->notes,0,sizeof(struct notes));
     wrk->position=0;
     prfmsg(IMPTHEAD,wrk->file);
     outprf(usrnum);
     usrptr->substt=IMPORTING;
     btuinj(usrnum,CYCLE);
     return(1);
}

/* Read a line: 0=there are no more. */
SHORT
import_step(VOID)
{
     FILE *fp;
     CHAR *cp;

     fp=fopen(wrk->file,"rt");
     if (fp == NULL) {
          prfmsg(IMPTERR,wrk->file);
          outprf(usrnum);
          usrptr->substt=MENU;
          return(0);
     }
     fseek(fp,wrk->position,SEEK_SET);
     cp=fgets(vdatmp,LINSIZ,fp);
     wrk->position=ftell(fp);
     fclose(fp);
     if (cp == NULL) {
          prfmsg(IMPTTAIL);
          outprf(usrnum);
          usrptr->substt=MENU;
          return(0);
     }
     if (sameto("[[[USER-ID]]]",vdatmp)) {
          memset(&wrk->notes,0,sizeof(struct notes));
          strtok(vdatmp," \r\n");
          cp=strtok(NULL,"\r\n");
          if (cp != NULL) {
               stzcpy(wrk->notes.userid,cp,UIDSIZ);
          }
          return(1);
     }
     if (sameto("[[[END]]]",vdatmp)) {
          if (wrk->notes.userid[0] == '\0') {
               return(1);
          }
          save_notes(&wrk->notes,"(file import)");
          prfmsg(IMPTITEM,wrk->notes.userid);
          wrk->notes.userid[0]='\0';
          outprf(usrnum);
          return(1);
     }
     if (wrk->notes.userid[0] == '\0') {
          return(1);
     }
     cp=strtok(vdatmp,"\r\n");
     strcat(wrk->notes.text,"\r");
     strcat(wrk->notes.text,cp);
     return(1);
}

/* Mark the end of the module routines. */
VOID EXPORT
end_funcs(VOID)
{
}
