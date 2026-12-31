/***************************************************************************
 *                                                                         *
 *   ANXTELEG.C                                                            *
 *                                                                         *
 *   Annex Telegrams 1.01 for Worldgroup NT, 8 May 1998, by annex.com,     *
 *   Inc. (Randall R. Spangler).                                           *
 *                                                                         *
 *   Short notes from one user to another, written and read with global    *
 *   commands.  They are kept in ANXTELEG.DAT, a record for each.          *
 *                                                                         *
 *   Rebuilt from ANXTELEG.DLL: the names of the exported functions are    *
 *   the original ones, those of the messages come from ANXTELEG.MSG, the  *
 *   others and the comments are ours.                                     *
 *                                                                         *
 ***************************************************************************/

#include "gcomm.h"
#include "majorbbs.h"
#include "anxteleg.h"
#include "anxaddon.h"
#include "anxact.h"
#include "licteleg.h"
#include <stdarg.h>
#include <time.h>

#define VERSION   "1.01"
#define TEXTSIZ   1024             /* longest text of a telegram           */
#define LINSIZ    256              /* longest command line                 */

#define FINDNUM   0                /* find_telegram(): the one with number */
#define FINDABOVE 1                /*   the next one, of any user          */
#define FINDBELOW 2                /*   the previous one, of any user      */
#define NEXT      100              /*   the user's next one                */
#define PREVIOUS  101              /*   the user's previous one            */
#define NUMBER    102              /*   the user's one with that number    */
#define FIRST     103              /*   the user's first one               */
#define FIRSTNEW  104              /*   the user's first new one           */
#define LAST      105              /*   the user's last one                */

struct telegram {                  /* a record of ANXTELEG.DAT             */
     LONG number;                  /*   (key 0)                            */
     CHAR to[UIDSIZ];              /*   (key 1, with the number)           */
     LONG unread;                  /*   not read yet? (key 2, with "to")   */
     LONG spare1;
     LONG textpos;                 /*   where in the record the text is    */
     CHAR from[UIDSIZ]; /* Sender's account ID. */
     LONG time;                    /*   when it was written                */
     LONG spare2;
     LONG reply;                   /*   number of the one it answers       */
     CHAR text[TEXTSIZ]; /* Body of the stored telegram. */
};

struct tokey {                     /* key 1                                */
     CHAR to[UIDSIZ]; /* Recipient account ID in the recipient index. */
     LONG number; /* Message sequence number for the recipient. */
};

struct newkey {                    /* key 2                                */
     CHAR to[UIDSIZ]; /* Recipient account ID in the unread index. */
     LONG unread; /* Unread flag included in the lookup key. */
     LONG number; /* Message number included in the unread lookup key. */
};

struct reader {                    /* for every user                       */
     INT reading;                  /*   at the prompt of the reader?       */
     LONG current;                 /*   telegram that was shown last       */
     LONG spare;
     VOID (*polrou)();
};

VOID EXPORT init__anxteleg(VOID);
SHORT EXPORT anxversion__me(struct anxversion *answer);
INT EXPORT anxrequest__me(INT what,VOID *answer);
VOID EXPORT reload__anxteleg(VOID);
SHORT EXPORT anxreload__me(SHORT again);
SHORT EXPORT anxunload__me(SHORT forgood);
VOID EXPORT tvars_start(VOID);
VOID EXPORT tvars_end(VOID);
VOID EXPORT end_funcs(VOID);
INT teleg_logon(VOID);
VOID teleg_hangup(VOID);
VOID teleg_delete_account(CHAR *userid);
VOID teleg_finish(VOID);
INT find_online(CHAR *name,SHORT hidden);
INT teleg_command(VOID);
CHAR *tv_read_command(VOID);
CHAR *tv_write_command(VOID);
CHAR *tv_new(VOID);

CHAR dllversion[]="[[[DLLVERSION=1.01]]]"; /* Embedded DLL version marker. */
ULONG anxproductid=ACTPRODID;      /* what the activation is for           */
CHAR anxproduct[]=ACTPRODUCT; /* Product name exposed to the module loader. */

struct module teleg_module={       /* module interface block               */
     "",                           /*   name used to refer to this module  */
     teleg_logon,                  /*   user logon supplemental routine      */
     NULL,                         /*   input routine if selected            */
     dfsthn,                       /*   status-input routine if selected     */
     NULL,                         /*   "injoth" routine for this module     */
     NULL,                         /*   user logoff supplemental routine     */
     teleg_hangup,                 /*   hangup (lost carrier) routine        */
     NULL,                         /*   midnight cleanup routine             */
     teleg_delete_account,         /*   delete-account routine               */
     teleg_finish                  /*   finish-up (sys shutdown) routine     */
};

LONG next_number=1;                /* number for the next telegram         */
CHAR *nothing=""; /* Shared empty string. */

INT teleg_state;                   /* our module number                    */
CHAR *use_key;                     /* key to read telegrams                */
CHAR *write_key;                   /*   and to write them                  */
CHAR *read_command; /* Configured global command for reading telegrams. */
CHAR *write_command; /* Configured global command for writing telegrams. */
CHAR *new_text;                    /* text variable: new telegrams         */
CHAR *no_new_text;                 /*   or none                            */
HMCVFILE teleg_mb;                 /* messages                             */
DFAFILE *teleg_dat; /* Btrieve file holding saved telegrams. */
struct reader *readers;            /* every user                           */
CHAR *to_name;                     /* get_name(): name in the command      */
CHAR *to_text;                     /*   and the text after it              */
CHAR to_userid[UIDSIZ];            /*   the full name                      */

/* Used by ANXACT.C. */
VOID
scramble(
ULONG *number)
{
     *number=(*number^ACTMIX)*ACTSTEP;
}

/* A line in the log file. */
SHORT
write_log(
CHAR *format,
...)
{
     FILE *fp;
     va_list args;
     LONG now;
     struct tm *tm;

     fp=fopen("ANXTELEG.OUT","at");
     if (fp == NULL) {
          return(0);
     }
     now=time(NULL);
     tm=localtime(&now);
     fprintf(fp,"%2d/%02d/%02d %2d:%02d:%02d  ",tm->tm_mon+1,tm->tm_mday,tm->tm_year,
             tm->tm_hour,tm->tm_min,tm->tm_sec);
     va_start(args,format);
     vfprintf(fp,format,args);
     va_end(args);
     fclose(fp);
     return(1);
}

ANXPRODVERSION("Annex Telegrams",VERSION)

/* Another module wants something. */
INT EXPORT
anxrequest__me(
INT what,
VOID *answer)
{
     INT rc;

     switch (what) {
     case ASKUSERS:
          memset(answer,0,nterms*sizeof(SHORT));
          return(ASKOK);
     case ASKBUSY:
          if (!anxreloader) {
               return(ASKNO);
          }
          return(ASKOK);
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
VOID
free_options(VOID)
{
     galfree(use_key);
     galfree(write_key);
     galfree(read_command);
     galfree(write_command);
     galfree(new_text);
     galfree(no_new_text);
}

/* Read the options, at any time. */
VOID EXPORT
reload__anxteleg(VOID)
{
     static GBOOL loaded=FALSE;

     setmbk(teleg_mb);
     if (loaded) {
          free_options();
     }
     else {
          loaded=TRUE;
     }
     use_key=stgopt(KEYUSE);
     write_key=stgopt(KEYWRITE);
     read_command=stgopt(CMDREAD);
     write_command=stgopt(CMDWRITE);
     new_text=stgopt(HASTGYES);
     no_new_text=stgopt(HASTGNO);
     if (*new_text == '[') {
          *new_text='\x1b';
     }
     if (*no_new_text == '[') {
          *no_new_text='\x1b';
     }
     rstmbk();
}

/* When all modules are there. */
VOID
teleg_started(VOID)
{
}

/* Start, also when loaded again. */
SHORT EXPORT
anxreload__me(
SHORT again)
{
     if (!anxLoaderInit() && again) {
          return(0);
     }
     if (!(*anxDclvda)(sizeof(struct telegram))) {
          shocst("ANXTELEG RELOAD ERROR","(existing VDA is too small)");
          return(0);
     }
     stzcpy(teleg_module.descrp,gmdnam("ANXTELEG.MDF"),MNMSIZ);
     teleg_state=(*anxRegisterModule)(&teleg_module);
     teleg_mb=opnmsg("ANXTELEG.MCV");
     teleg_dat=dfaOpen("ANXTELEG.DAT",sizeof(struct telegram),NULL);
     reload__anxteleg();
     checkact(anxstgopt(SERIAL),anxproduct);
     showact("Annex Telegrams","(only works for MASTER keyholders)");
     readers=(struct reader *)alczer(nterms*sizeof(struct reader));
     (*anxRegisterTextvar)("ANXTG_RC",tv_read_command);
     (*anxRegisterTextvar)("ANXTG_WC",tv_write_command);
     (*anxRegisterTextvar)("ANXTG_NEW",tv_new);
     (*anxRegisterGlobalFix)(teleg_command,numopt(GLOBPRIO,1,1000));
     dfaSetBlk(teleg_dat);
     if (dfaQueryHI(0)) {
          next_number=*(LONG *)teleg_dat->key+1;
     }
     dfaRstBlk();
     if (again) {
          teleg_started();
     }
     else {
          rtkick(1,teleg_started);
     }
     shocst("Annex Telegrams 1.01","(init ok, cmds are %s, %s)",read_command,write_command);
     return(1);
}

/* Run the module reload entry point for its initial load. */
VOID EXPORT
init__anxteleg(VOID)
{
     usrnum=-1;
     anxreload__me(0);
}

/* Finish. */
SHORT EXPORT
anxunload__me(
SHORT forgood)
{
     INT i;

     for (i=0 ; i < nterms ; i++) {
          if (usroff(i)->polrou == readers[i].polrou) {
               stop_polling(i);
          }
     }
     free_options();
     galfree(readers);
     clsmsg(teleg_mb);
     dfaClose(teleg_dat);
     (*anxUnregisterTextvar)(tv_read_command);
     (*anxUnregisterTextvar)(tv_write_command);
     (*anxUnregisterTextvar)(tv_new);
     (*anxUnregisterGlobal)(teleg_command);
     (*anxUnregisterModule)(&teleg_module);
     return(1);
}

/* Release the telegram resources at host shutdown. */
VOID
teleg_finish(VOID)
{
     anxunload__me(0);
}

/* Get one: is there such a telegram? */
SHORT
find_telegram(
struct telegram *tg,               /*   where to put it, NULL=key only     */
CHAR *userid,                      /*   whose, NULL=the current user's     */
LONG number,
INT which)
{
     struct tokey key={"",0};
     struct newkey nkey={"",1,0};
     SHORT check=1;
     SHORT found=0;

     if (tg == NULL) {
          tg=(struct telegram *)teleg_dat->data;
     }
     if (userid == NULL) {
          userid=usaptr->userid;
     }
     key.number=number;
     stzcpy(key.to,userid,UIDSIZ);
     stzcpy(nkey.to,userid,UIDSIZ);
     dfaSetBlk(teleg_dat);
     switch (which) {
     case FINDNUM:
          found=dfaAcqEQ(tg,&number,0);
          check=0;
          break;
     case FINDABOVE:
          found=dfaAcqGT(tg,&number,0);
          check=0;
          break;
     case FINDBELOW:
          found=dfaAcqLT(tg,&number,0);
          check=0;
          break;
     case FIRST:
          key.number=0;
     case NEXT:
          found=dfaAcqGT(tg,&key,1);
          break;
     case LAST:
          key.number=2147483647L;
     case PREVIOUS:
          found=dfaAcqLT(tg,&key,1);
          break;
     case NUMBER:
          found=dfaAcqGE(tg,&key,1);
          break;
     case FIRSTNEW:
          found=dfaAcqGT(tg,&nkey,2);
          break;
     }
     dfaRstBlk();
     if (check && found && !sameas(tg->to,userid)) {
          found=0;
     }
     return(found);
}

/* Write one, new or changed. */
VOID
save_telegram(
struct telegram *tg)
{
     if (tg == NULL) {
          return;
     }
     if (tg->number == 0) {
          tg->number=next_number++;
     }
     dfaSetBlk(teleg_dat);
     if (dfaAcqEQ(NULL,tg,0)) {
          dfaUpdateV(tg,tg->textpos+strlen((CHAR *)tg+tg->textpos)+1);
     }
     else {
          dfaInsertV(tg,tg->textpos+strlen((CHAR *)tg+tg->textpos)+1);
     }
     dfaRstBlk();
}

/* Remove the selected telegram from the store. */
SHORT
delete_telegram(
LONG number)
{
     SHORT done=0;

     dfaSetBlk(teleg_dat);
     if (dfaAcqEQ(NULL,&number,0)) {
          dfaDelete();
          done=1;
     }
     dfaRstBlk();
     return(done);
}

/* An empty one from the current user. */
VOID
new_telegram(
struct telegram *tg)
{
     if (tg == NULL) {
          return;
     }
     memset(tg,0,sizeof(struct telegram));
     tg->textpos=fldoff(telegram,text);
     tg->number=next_number++;
     tg->unread=1;
     tg->time=time(NULL);
     stzcpy(tg->from,usaptr->userid,UIDSIZ);
}

/* Write one from the current user. */
SHORT
send_telegram(
CHAR *userid,
CHAR *text,
LONG reply)                        /*   number of the one this answers     */
{
     struct telegram *tg=(struct telegram *)vdatmp;

     if (!uidkey(userid,use_key)) {
          prfmsg(SENDNORC,userid);
          outprf(usrnum);
          clrprf();
          return(0);
     }
     new_telegram(tg);
     stzcpy(tg->to,userid,UIDSIZ);
     stzcpy((CHAR *)tg+tg->textpos,text,TEXTSIZ);
     tg->reply=reply;
     save_telegram(tg);
     othusn=find_online(userid,1);
     if (othusn >= 0) {
          prfmlt(SEND2YOU,l2as(tg->number));
          injoth();
          clrmlt();
     }
     prfmsg(SENDOK,l2as(tg->number),userid);
     outprf(usrnum);
     clrprf();
     return(1);
}

/* Mark the start of the module's text-variable routines. */
VOID EXPORT
tvars_start(VOID)
{
}

/* Return the configured command for reading telegrams. */
CHAR *
tv_read_command(VOID)
{
     return(read_command);
}

/* Return the configured command for writing telegrams. */
CHAR *
tv_write_command(VOID)
{
     return(write_command);
}

/* Does the user have new telegrams? */
CHAR *
tv_new(VOID)
{
     if (find_telegram(NULL,usaptr->userid,0,FIRSTNEW)) {
          return(new_text);
     }
     return(no_new_text);
}

/* Mark the end of the text-variable routines. */
VOID EXPORT
tvars_end(VOID)
{
}

/* The telegrams to a user go as well. */
VOID
teleg_delete_account(
CHAR *userid)
{
     struct telegram *tg=(struct telegram *)vdatmp;

     while (find_telegram(tg,userid,0,FIRST)) {
          delete_telegram(tg->number);
     }
}

/* Tell the user about telegrams. */
INT
teleg_logon(VOID)
{
     static CHAR nag[]="Annex Telegrams is unregistered.  Please register it so all of your users can\renjoy its features!\r";

     setmbk(teleg_mb);
     if (!activated) {
          if (usrptr->flags&MASTER) {
               prf(nag);
          }
          else {
               return(0);
          }
     }
     if (!haskey(use_key)) {
          return(0);
     }
     if (find_telegram(NULL,usaptr->userid,0,FIRSTNEW)) {
          prfmsg(LOGONNEW,VERSION);
     }
     else if (find_telegram(NULL,usaptr->userid,0,FIRST)) {
          prfmsg(LOGONHAS,VERSION);
     }
     else {
          prfmsg(LOGONNON,VERSION);
     }
     outprf(usrnum);
     return(0);
}

/* Clear the caller's telegram session on disconnect. */
VOID
teleg_hangup(VOID)
{
     memset(&readers[usrnum],0,sizeof(struct reader));
}

/* Date and time. */
CHAR *
date_text(
LONG when)
{
     static CHAR text[30];
     struct tm *tm;

     tm=localtime(&when);
     sprintf(text,"%2d/%02d/%02d  %2d:%02d:%02d",tm->tm_mon+1,tm->tm_mday,tm->tm_year,
             tm->tm_hour,tm->tm_min,tm->tm_sec);
     return(text);
}

/* Channel of a user, -1=no, -2=several. */
INT
find_online(
CHAR *name,
SHORT hidden)                      /*   invisible users too?               */
{
     INT found=-1;
     INT i;

     for (i=0 ; i < nterms ; i++) {
          if (usroff(i)->usrcls < SUPLON
           || ((usroff(i)->flags&INVISB) && !hidden && !(usrptr->flags&MASTER))) {
               continue;
          }
          if (sameas(name,uacoff(i))) {
               found=i;
               break;
          }
          if (sameto(name,uacoff(i))) {
               if (++found == 0) {
                    found=i;
               }
               else {
                    found=-2;
               }
          }
     }
     return(found);
}

/* Parse the recipient and optional message from the telegram command. */
INT
get_name(VOID)
{                                  /*   0=no, 1=only a name, 2=text too    */
     CHAR *cp;
     CHAR *text;
     INT parts=1;

     to_name=to_text=nothing;
     if (margc < 2) {
          prfmsg(NOUSER);
          outprf(usrnum);
          return(0);
     }
     cp=margv[1];
     rstrin();
     to_name=strtok(cp,":\t\r\n");
     if (to_name == NULL) {
          return(0);
     }
     depad(to_name);
     text=strtok(NULL,"\t\r\n");
     if (text != NULL) {
          to_text=unpad(skpwht(text));
          parts=2;
     }
     dfaSetBlk(accbb);
     if (dfaQueryEQ(to_name,0)) {
          stzcpy(to_userid,accbb->key,UIDSIZ);
          to_name=to_userid;
          dfaRstBlk();
          return(parts);
     }
     if (!dfaQueryGT(to_name,0) || !sameto(to_name,accbb->key)) {
          prfmsg(NOSUCHU,to_name);
          dfaRstBlk();
          return(0);
     }
     stzcpy(to_userid,accbb->key,UIDSIZ);
     if (dfaQueryNX() && sameto(to_name,accbb->key)) {
          prfmsg(NOUNIQU,to_name,to_userid,accbb->key);
          dfaRstBlk();
          return(0);
     }
     dfaRstBlk();
     to_name=to_userid;
     return(parts);
}

/* Show the available telegram commands. */
INT
show_help(VOID)
{
     prfmsg(HELPHDR,VERSION);
     return(1);
}

/* The command to write a telegram. */
INT
do_write(VOID)
{
     if (get_name() < 2) {
          prfmsg(SENDHELP);
          return(1);
     }
     send_telegram(to_name,to_text,0);
     return(1);
}

/* A command at the prompt of the. */
INT
do_read(VOID)
{                                  /*   reader: 1=done, -1=ask again       */
     struct reader *rd=&readers[usrnum];
     struct telegram *tg=(struct telegram *)vdatmp;
     CHAR letter;
     SHORT found;
     LONG number;
     CHAR *text;
     CHAR userid[UIDSIZ];

     letter=toupper(*margv[0]);
     found=0;
     switch (letter) {
     case '\0':
          if (!(usrptr->flags&INJOIP)) {
               found=find_telegram(tg,usaptr->userid,rd->current,NUMBER);
          }
          break;
     case 'X':
          rd->reading=0;
          rd->current=0;
          return(1);
     case '?':
          prfmsg(READHELP,VERSION);
          break;
     case 'F':
          found=find_telegram(tg,usaptr->userid,0,FIRST);
          if (!found) {
               prfmsg(RNOGRAMS);
          }
          break;
     case 'W':
          found=find_telegram(tg,usaptr->userid,0,FIRSTNEW);
          if (!found) {
               prfmsg(RNONEW);
          }
          break;
     case 'D':
          if (rd->current == 0) {
               prfmsg(DELNO);
               break;
          }
          if (delete_telegram(rd->current)) {
               prfmsg(DELETED,l2as(rd->current));
          }
     case 'N':
          found=find_telegram(tg,usaptr->userid,rd->current,NEXT);
          if (!found) {
               prfmsg(RNONEXT);
          }
          break;
     case 'P':
          found=find_telegram(tg,usaptr->userid,rd->current,PREVIOUS);
          if (!found) {
               prfmsg(RNOPREV);
          }
          break;
     case 'L':
          found=find_telegram(tg,usaptr->userid,0,LAST);
          if (!found) {
               prfmsg(RNOGRAMS);
          }
          break;
     case 'R':
          if (margc < 2) {
               prfmsg(RPLNOTXT);
               break;
          }
          to_text=margv[1];
          rstrin();
          if (!find_telegram(tg,usaptr->userid,rd->current,NUMBER)) {
               prfmsg(RNOGE,l2as(rd->current));
               break;
          }
          stlcpy(userid,tg->from,UIDSIZ);
          text=alczer(tg->textpos+strlen((CHAR *)tg+tg->textpos)+strlen(to_text)+161);
          sprintf(text,"%s\r\r\x1b[0;36m(in reply to telegram #%s from %s, which said:)\r\x1b[1m%s",
                  to_text,l2as(tg->number),tg->from,(CHAR *)tg+tg->textpos);
          send_telegram(userid,text,tg->number);
          galfree(text);
          break;
     case 'C':
          if (!get_name()) {
               prfmsg(FORWHELP);
               break;
          }
          if (!find_telegram(tg,usaptr->userid,rd->current,NUMBER)) {
               prfmsg(RNOGE,l2as(rd->current));
               break;
          }
          text=alczer(tg->textpos+strlen((CHAR *)tg+tg->textpos)+strlen(to_text)+161);
          if (*to_text != '\0') {
               sprintf(text,"%s\r\r",to_text);
          }
          sprintf(text+strlen(text),"\x1b[0;36m(copy of telegram #%s from %s, which said:)\r\x1b[1m%s",
                  l2as(tg->number),tg->from,(CHAR *)tg+tg->textpos);
          send_telegram(to_name,text,tg->number);
          galfree(text);
          break;
     default:
          if (isdigit(letter)) {
               number=atol(margv[0]);
               found=find_telegram(tg,usaptr->userid,number,NUMBER);
               if (!found) {
                    prfmsg(RNOGE,l2as(number));
               }
          }
          else {
               prfmsg(READHELP,VERSION);
          }
          break;
     }
     if (found) {
          if (tg->unread) {
               prfmsg(READGNEW,l2as(tg->number),date_text(tg->time),tg->from,(CHAR *)tg+tg->textpos);
               tg->unread=0;
               save_telegram(tg);
          }
          else {
               prfmsg(READGRAM,l2as(tg->number),date_text(tg->time),tg->from,(CHAR *)tg+tg->textpos);
          }
          rd->current=tg->number;
     }
     prfmsg(READPMT);
     return(-1);
}

/* Is this copy registered? */
VOID
tell_vendor(VOID)
{
     if (margc != 2 || !sameas(margv[0],"%s\\r")) {
          return;
     }
     prf("%s\r",bturno);
     outprf(usrnum);
     prf("%s ","ANXTELEG");
     prf("%s\r",l2as(activated));
     outprf(usrnum);
     prf("%s\r",anxevaltvar(margv[1]));
     outprf(usrnum);
}

/* Global command handler. */
INT
teleg_command(VOID)
{
     INT rc;

     tell_vendor();
     if (!activated && !(usrptr->flags&MASTER)) {
          return(0);
     }
     if (!haskey(use_key)) {
          return(0);
     }
     if (margc > 0 && sameas(margv[0],write_command) && haskey(write_key)) {
          setmbk(teleg_mb);
          do_write();
          prf("");
          outprf(usrnum);
          rstmbk();
          return(1);
     }
     if (margc > 0 && sameas(margv[0],read_command)) {
          if (margc == 2 && sameas(margv[1],"?")) {
               setmbk(teleg_mb);
               show_help();
               outprf(usrnum);
               rstmbk();
               return(1);
          }
          if (!find_telegram(NULL,usaptr->userid,0,FIRST)) {
               setmbk(teleg_mb);
               prfmsg(RNOGRAMS);
               outprf(usrnum);
               rstmbk();
               return(1);
          }
          rstrin();
          if (margc > 1) {
               stzcpy(vdatmp,margv[1],LINSIZ);
          }
          else if (find_telegram(NULL,usaptr->userid,0,FIRSTNEW)) {
               strcpy(vdatmp,"W");
          }
          else {
               strcpy(vdatmp,"F");
          }
          stzcpy(input,vdatmp,LINSIZ);
          parsin();
          readers[usrnum].reading=1;
     }
     if (!readers[usrnum].reading) {
          return(0);
     }
     setmbk(teleg_mb);
     rc=do_read();
     if (rc) {
          prf("");
          outprf(usrnum);
     }
     rstmbk();
     return(rc);
}

/* Mark the end of the module routines. */
VOID EXPORT
end_funcs(VOID)
{
}
