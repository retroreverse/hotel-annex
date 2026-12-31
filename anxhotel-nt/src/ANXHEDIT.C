/***************************************************************************
 *                                                                         *
 *   ANXHEDIT.C                                                            *
 *                                                                         *
 *   HOTELeconference 2.00: the editors, for the options of a user and for *
 *   regions (with FEdit II), and what happens when the editor of the BBS  *
 *   has finished a description or a newsflash.                            *
 *                                                                         *
 ***************************************************************************/

#include "gcomm.h"
#include "majorbbs.h"
#include "anxhotel.h"
#include "anxfe2.h"
#include "hotel.h"

VOID EXPORT edit_funcs(VOID);
VOID EXPORT edit_endfuncs(VOID);
INT options_event(INT event,INT field,CHAR *data);
INT region_event(INT event,INT field,CHAR *data);

#define NOPTFLD   12               /* fields: options of a user            */
#define NRGNFLD   9                /*   region                             */

struct opteditor {                 /* what is edited, in vdaptr            */
     struct fe2session session;
     struct fe2field fields[NOPTFLD];
     SHORT fulldesc;
     SHORT echo;
     CHAR roomname[NAMSIZ];
};

struct rgneditor {
     struct fe2session session;
     struct fe2field fields[NRGNFLD];
     SHORT seeout;
     SHORT seein;
     INT number;
};

INT option_help[NOPTFLD]={         /* messages for the fields              */
     USEDHSHL,USEDHMSQ,USEDHSOW,USEDHTCO,-1,USEDHDRO,USEDHDRO,USEDHENX,
     USEDHENX,USEDHDSC,-1,-1
};

struct fe2field option_fields[NOPTFLD]={
     {24,2,3,1,3,FE2YESNO,0,NULL,
      "Do you want to see the entire description of a room every time you enter it?"},
     {48,2,29,1,3,FE2TEXT,FE2ASK,NULL,
      "You can use a costume name in a masquerade room.  What's your costume?"},
     {24,3,3,1,3,FE2YESNO,0,NULL,
      "Do you want to see yourself talking and doing actions?"},
     {45,3,2,1,3,FE2SHORT,FE2MUST|FE2TELL,NULL,
      "The color your text will appear as when you talk (1-15).",1,15},
     {48,3,29,1,3,FE2LABEL,0,"Which looks like this!"},
     {7,6,5,1,3,FE2SHORT,FE2MUST|FE2ASK,NULL,
      "The room number to go to when you first enter the hotel (1 is the Lobby).",1,32767},
     {13,6,59,1,3,FE2TEXT,FE2ASK,NULL,
      "The room name to go to when you first enter the hotel."},
     {2,8,78,1,3,FE2TEXT,0,NULL,
      "Everyone else will see this when you enter a room (leave blank for default)."},
     {2,10,78,1,3,FE2TEXT,0,NULL,
      "Everyone else will see this when you leave a room (leave blank for default)."},
     {2,12,78,1,3,FE2TEXT,0,NULL,
      "What do you want people to see when they look at you?"},
     {1,24,78,1,140,FE2ERROR},
     {2,22,78,1,63,FE2TIPS}
};

struct fe2session option_session={
     option_fields,NOPTFLD,15,&hotel_mb,USEDFEDT,0,options_event
};

INT colors[16]={0,8,12,10,14,9,13,11,15,4,2,6,1,5,3,7};    /* attributes  */

INT region_help[NRGNFLD]={
     RGNEDHNM,RGNEDHRM,RGNEDHRM,RGNEDHSU,RGNEDHSU,RGNEDHTY,RGNEDHYK,-1,-1
};

struct fe2field region_fields[NRGNFLD]={
     {15,2,59,1,3,FE2TEXT,FE2MUST,NULL,
      "What is the name of this region?"},
     {31,4,5,1,3,FE2SHORT,FE2MUST,NULL,
      "What is the first room number which is part of this region?",1,32767},
     {31,5,5,1,3,FE2SHORT,FE2MUST,NULL,
      "What is the last room number which is part of this region?",1,32767},
     {75,7,3,1,3,FE2YESNO,0,NULL,
      "NO means users outside can't see which rooms users inside the region are in."},
     {75,8,3,1,3,FE2YESNO,0,NULL,
      "NO means users inside can't see which rooms others inside the region are in."},
     {2,11,78,1,3,FE2TEXT,FE2UPPER,NULL,
      "What room types should all rooms in this region automatically get?"},
     {50,13,15,1,3,FE2TEXT,FE2UPPER|FE2NOSPC,NULL,
      "What key is required to use the YELL command in this region?"},
     {1,17,78,1,140,FE2ERROR},
     {2,15,78,1,63,FE2TIPS}
};

struct fe2session region_session={
     region_fields,NRGNFLD,15,&hotel_mb,RGNEDTBG,0,region_event
};

/* Mark the start of the editor routines. */
VOID EXPORT
edit_funcs(VOID)
{
}

/* Open the editor for the current region. */
VOID
edit_region(
INT number)
{
     struct rgneditor *editor;
     struct fe2field *fields;
     struct fe2session *session;
     struct region *region;
     INT rc;

     editor=(struct rgneditor *)vdaptr;
     fields=editor->fields;
     session=&editor->session;
     region=&regions[number];
     if (!fe2linked) {
          prfmsg(RGNEDDIS);
          outprf(usrnum);
          return;
     }
     setmem(vdaptr,vdasiz,0);
     memcpy(fields,region_fields,sizeof(region_fields));
     memcpy(session,&region_session,sizeof(struct fe2session));
     session->fields=fields;
     fields[0].data=region->name;
     fields[1].data=&region->first;
     fields[2].data=&region->last;
     fields[3].data=&editor->seeout;
     fields[4].data=&editor->seein;
     fields[5].data=region->types;
     fields[6].data=region->yellkey;
     editor->seeout=(region->flags&SEEOUT ? 1 : 0);
     editor->seein=(region->flags&SEEIN ? 1 : 0);
     editor->number=number;
     goes_away(usrnum,NULL);
     rc=(*sessionshow)(session,0,-1);
     switch (rc) {
     case 0:
          break;
     case 3:
          prfmsg(RGNEDNOA);
          outprf(usrnum);
          break;
     default:
          prf("Can't start Region Editor! (reason=%d)\r",rc);
          outprf(usrnum);
     }
}

/* The editor has finished. */
VOID
region_done(
SHORT save)
{
     struct rgneditor *editor;
     struct region *region;

     editor=(struct rgneditor *)vdaptr;
     region=&regions[editor->number];
     setmbk(hotel_mb);
     usrptr->state=hotel_state;
     usrptr->substt=1;
     switch_user(usrnum);
     if (save) {
          if (editor->seeout) {
               region->flags|=SEEOUT;
          }
          else {
               region->flags&=~SEEOUT;
          }
          if (editor->seein) {
               region->flags|=SEEIN;
          }
          else {
               region->flags&=~SEEIN;
          }
          setmem(vdatmp,sizeof(struct regrec),0);
          sprintf(vdatmp,region_key,region->number);
          memcpy(&REGREC->region,region,sizeof(struct region));
          dfaSetBlk(user_db);
          if (dfaAcqEQ(NULL,vdatmp,0)) {
               dfaUpdateV(vdatmp,sizeof(struct regrec));
          }
          else {
               dfaInsertV(vdatmp,sizeof(struct regrec));
          }
          dfaRstBlk();
          init_room(-1);
     }
     prfmsg(save ? RGNEDXIT : RGNEDXNS);
     comes_back(usrnum,NULL);
     if (!screen_pause) {
          btuxnf(usrnum,0,19);
     }
     btumil(usrnum,input_length);
     btuinj(usrnum,CRSTG);
     rstmbk();
}

/* Callback of FEdit II. */
INT
region_event(
INT event,
INT field,
CHAR *data)
{
     switch (event) {
     case FE2INFO:
          setmbk(hotel_mb);
          prfmsg(RGNEDHLP);
          outprf(usrnum);
          rstmbk();
          return(0);
     case FE2FINFO:
          setmbk(hotel_mb);
          if (region_help[field] > 0) {
               prfmsg(region_help[field]);
          }
          prf("\r");
          outprf(usrnum);
          rstmbk();
          return(0);
     case FE2SAVE:
          region_done(1);
          return(0);
     case FE2QUIT:
          region_done(0);
          return(0);
     }
     return(1);
}

/* Open the Hotel options editor. */
VOID
edit_options(VOID)
{
     struct opteditor *editor;
     struct fe2field *fields;
     struct fe2session *session;
     CHAR *name;
     INT rc;

     editor=(struct opteditor *)vdaptr;
     fields=editor->fields;
     session=&editor->session;
     if (!fe2linked) {
          prfmsg(USEDDIS);
          outprf(usrnum);
          return;
     }
     setmem(vdaptr,vdasiz,0);
     memcpy(fields,option_fields,sizeof(option_fields));
     memcpy(session,&option_session,sizeof(struct fe2session));
     session->fields=fields;
     fields[0].data=&editor->fulldesc;
     fields[1].data=opts->masque;
     fields[2].data=&editor->echo;
     fields[3].data=&opts->color;
     fields[4].color=colors[opts->color];
     fields[5].data=&opts->firstroom;
     fields[6].data=editor->roomname;
     fields[7].data=opts->entmsg;
     fields[8].data=opts->exitmsg;
     fields[9].data=opts->desc;
     editor->fulldesc=(opts->flags&FULLDESC ? 1 : 0);
     editor->echo=(opts->flags&SEEOWN ? 1 : 0);
     if (opts->firstroom == 0) {
          opts->firstroom=1;
     }
     name=room_name(opts->firstroom,0);
     if (name == NULL) {
          opts->firstroom=1;
          name=room_name(opts->firstroom,0);
     }
     stzcpy(editor->roomname,name,NAMSIZ);
     rc=(*sessionshow)(session,0,-1);
     switch (rc) {
     case 0:
          break;
     case 3:
          prfmsg(USEDNANS);
          outprf(usrnum);
          break;
     default:
          prf("Can't start User Editor! (reason=%d)\r",rc);
          outprf(usrnum);
     }
}

/* Finish the options edit and apply the changes if accepted. */
VOID
options_done(
SHORT save)
{
     struct opteditor *editor;

     editor=(struct opteditor *)vdaptr;
     setmbk(hotel_mb);
     usrptr->state=hotel_state;
     usrptr->substt=1;
     switch_user(usrnum);
     if (save) {
          if (editor->fulldesc) {
               opts->flags|=FULLDESC;
          }
          else {
               opts->flags&=~FULLDESC;
          }
          if (editor->echo) {
               opts->flags|=SEEOWN;
          }
          else {
               opts->flags&=~SEEOWN;
          }
          save_options(usrnum);
     }
     prfmsg(save ? USEDEXIT : USEDEXNS);
     comes_back(usrnum,NULL);
     if (!screen_pause) {
          btuxnf(usrnum,0,19);
     }
     btumil(usrnum,input_length);
     btuinj(usrnum,CRSTG);
     rstmbk();
}

/* Is this input ok? */
INT
options_check(
INT field,
CHAR *data)
{
     struct opteditor *editor;
     CHAR text[80];
     CHAR *cp;
     INT n;

     editor=(struct opteditor *)vdaptr;
     switch (field) {
     case 1:                       /* name in masquerade rooms             */
          if (*data == '\0') {
               return(0);
          }
          if (!isalpha(*data)) {
               (*sessiondrawerror)("Your masquerade name must begin with a letter");
               return(FE2WRONG);
          }
          for (cp=data,n=0 ; *cp != '\0' ; cp++) {
               if (isalnum(*cp)) {
                    n++;
               }
               else if (*cp == '.' || *cp == ',' || *cp == '\'' || *cp == '-') {
                    n++;
               }
               else if (*cp != ' ') {
                    sprintf(text,"Your masquerade name can't contain the character '%c'",*cp);
                    (*sessiondrawerror)(text);
                    return(FE2WRONG);
               }
          }
          if (n < 3) {
               (*sessiondrawerror)("Your masquerade name must contain at least 3 non-spaces");
               return(FE2WRONG);
          }
          if (sameto("Sysop",data)) {
               (*sessiondrawerror)("Sorry, the Sysop wouldn't like that - change it");
               return(FE2WRONG);
          }
          if (masque_check) {
               dfaSetBlk(accbb);
               n=dfaQueryEQ(vdatmp,0);  /* Original: not the name          */
               dfaRstBlk();
               if (n) {
                    (*sessiondrawerror)("Sorry, you can't masquerade as another user");
                    return(FE2WRONG);
               }
          }
          break;
     case 5:                       /* first room: number                   */
          n=*(SHORT *)data;
          cp=room_name(n,0);
          if (cp == NULL) {
               (*sessiondrawerror)("No room with that number exists!");
               return(FE2WRONG);
          }
          if (HotelRoomHasType(n,"NOGOTO") && !(guests[usrnum].flags&MANAGER)) {
               (*sessiondrawerror)("You can't GOTO that room number by default!");
               return(FE2WRONG);
          }
          strcpy(editor->roomname,cp);
          (*sessiondrawfield)(6);
          break;
     case 6:                       /*   name                               */
          n=room_number(data,0);
          if (n == 0) {
               (*sessiondrawerror)("No room with that name exists!  Check your spelling?");
               return(FE2WRONG);
          }
          if (HotelRoomHasType(n,"NOGOTO") && !(guests[usrnum].flags&MANAGER)) {
               (*sessiondrawerror)("You can't GOTO that room name by default!");
               return(FE2WRONG);
          }
          OPTIONS(usrnum)->firstroom=n;
          (*sessiondrawfield)(5);
          strcpy(editor->roomname,known->name);
          (*sessiondrawfield)(6);
          break;
     }
     return(0);
}

/* Callback of FEdit II. */
INT
options_event(
INT event,
INT field,
CHAR *data)
{
     struct opteditor *editor;
     INT color;

     editor=(struct opteditor *)vdaptr;
     switch (event) {
     case FE2INFO:
          setmbk(hotel_mb);
          prfmsg(USEDHELP);
          outprf(usrnum);
          rstmbk();
          return(0);
     case FE2FINFO:
          setmbk(hotel_mb);
          if (option_help[field] > 0) {
               prfmsg(option_help[field]);
          }
          prf("\r");
          outprf(usrnum);
          rstmbk();
          return(0);
     case FE2SAVE:
          options_done(1);
          return(0);
     case FE2QUIT:
          options_done(0);
          return(0);
     case FE2CHECK:
          return(options_check(field,data));
     case FE2CHANGE:
          if (field == 3) {        /* show the new color                   */
               color=*(SHORT *)data;
               editor->fields[4].color=colors[color];
               (*sessiondrawfield)(4);
               return(0);
          }
     }
     return(1);
}

/* End of the editor: description. */
SHORT
desc_done(
SHORT aborted)
{
     prompt=TRUE;
     setmbk(hotel_mb);
     usrptr->state=hotel_state;
     usrptr->substt=1;
     switch_user(usrnum);
     if (!aborted) {
          dfaSetBlk(user_db);
          sprintf(vdaptr," %05d=description ",room->number);
          if (strlen(DESCREC->text) != 0) {
               HotelUnColorizeString(DESCREC->text);
               if (haskey(key_textvar)) {
                    DESCREC->flags|=TEXTVARS;
               }
               else {
                    DESCREC->flags&=~TEXTVARS;
               }
               if (haskey(key_textfile)) {
                    DESCREC->flags|=TEXTFILES;
               }
               else {
                    DESCREC->flags&=~TEXTFILES;
               }
               DESCREC->start=OFFSET(descrec,text);
               if (dfaAcqEQ(NULL,vdaptr,0)) {
                    dfaUpdateV(vdaptr,strlen(DESCREC->text)+DESCREC->start+1);
               }
               else {
                    sprintf(vdaptr," %05d=description ",room->number);
                    dfaInsertV(vdaptr,strlen(DESCREC->text)+DESCREC->start+1);
               }
               room->flags|=LONGDESC;
               prfmsg(DESCCHGD);
          }
          else {
               if (dfaAcqEQ(NULL,vdaptr,0)) {
                    dfaDelete();
               }
               room->flags&=~LONGDESC;
          }
          dfaRstBlk();
          save_room(room,0);
     }
     guest->flags&=~EDITING;
     comes_back(usrnum,NULL);
     if (prompt) {
          HotelPrintPrompt();
     }
     return(1);
}

/* Newsflash. */
SHORT
news_done(
SHORT aborted)
{
     INT number;

     prompt=TRUE;
     setmbk(hotel_mb);
     usrptr->state=hotel_state;
     usrptr->substt=1;
     switch_user(usrnum);
     number=atoi(NEWSREC->key+11);
     if (number == 0) {
          number=atoi(HotelGetEnv("~~~MASTER~~~","NEWSL:","0"));
          number++;
     }
     NEWSREC->date=today();
     NEWSREC->time=now();
     if (!aborted && strlen(NEWSREC->text) != 0) {
          setmem(vdaptr,USERSIZ,0);
          sprintf(vdaptr," newsflash=%05d ",number);
          HotelUnColorizeString(NEWSREC->text);
          dfaSetBlk(user_db);
          NEWSREC->start=OFFSET(newsrec,text);
          if (dfaAcqEQ(NULL,vdaptr,0)) {
               dfaUpdateV(vdaptr,strlen(NEWSREC->text)+NEWSREC->start+1);
               prfmsg(NEWSEDTD);
               outprf(usrnum);
          }
          else {
               sprintf(vdaptr," newsflash=%05d ",number);
               dfaInsertV(vdaptr,strlen(NEWSREC->text)+NEWSREC->start+1);
               HotelPutEnv("~~~MASTER~~~","NEWSL:",l2as(number));
               prfmsg(NEWSSENT);
               outprf(usrnum);
               prfmlt(NEWSNEW);
               HotelSetFindMask(NULL,0,17);
               HotelOutput(4);
               clrprf();
          }
          dfaRstBlk();
     }
     guest->flags&=~EDITING;
     comes_back(usrnum,NULL);
     if (prompt) {
          HotelPrintPrompt();
     }
     return(1);
}

/* Mark the end of the editor routines. */
VOID EXPORT
edit_endfuncs(VOID)
{
}
