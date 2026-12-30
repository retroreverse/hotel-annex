/***************************************************************************
 *                                                                         *
 *   ANXHEDIT.C                                                            *
 *                                                                         *
 *   HOTELeconference 1.09: the editors, for the options of a user, for    *
 *   rooms and for regions (with Annex FEdit), and what happens when the   *
 *   editor of the BBS has finished a description or a newsflash.          *
 *                                                                         *
 ***************************************************************************/

#include "gcomm.h"
#include "majorbbs.h"
#include "anxhotel.h"
#include "fedit.h"
#include "felink.h"
#include "hotel.h"

#define NOPTFLD   20               /* fields: options of a user            */
#define NROOMFLD  39               /*   room                               */
#define NRGNFLD   9                /*   region                             */
#define ROOMEXIT  17               /*   room: numbers of the exits         */
#define ROOMNEXT  27               /*     and their names                  */
#define OPTERROR  18               /*   lines for error messages           */
#define ROOMERROR 37

void EXPORT hotel_edit_funcs(void);
void EXPORT hotel_edit_endfuncs(void);
int region_event(int field,int why);
void region_done(int save);
int room_event(int field,int why);
void room_done(int save);
int options_event(int field,int why);
void options_done(int save);

struct opteditor {                 /* what is edited, in vdaptr            */
     struct fesession session;
     struct fefield fields[NOPTFLD];
     int fulldesc;
     int echo;
     char roomname[NAMSIZ];
     char sample[USERSIZ];         /*   shows the color                    */
};

struct roomeditor {
     struct fesession session;
     struct fefield fields[NROOMFLD];
     int sex;                      /*   0=nobody, 1=men, 2=women           */
     int cangoto;
     int noname;
     int kind;                     /*   0=normal, 1=masquerade, 2=dark     */
     int knockable;
     int deadbolt;
     char names[NEXIT][NAMSIZ];    /*   where the exits lead to            */
};

struct rgneditor {
     struct fesession session;
     struct fefield fields[NRGNFLD];
     int seeout;
     int seein;
     int number;
};

int option_help[NOPTFLD]={         /* help for the fields below            */
     USEDHSHL,USEDHMSQ,USEDHSOW,USEDHTCO,-1,USEDHDRO,USEDHDRO,USEDHENX,
     USEDHENX,USEDHDSC,USEDHMAC,USEDHMAC,USEDHMAC,USEDHMAC,USEDHMAC,
     USEDHMAC,USEDHMAC,USEDHMAC,-1,-1
};

char option_tips[NOPTFLD][79]={
     "Do you want to see the entire description of a room every time you enter it?\0..",
     "You can use a costume name in a masquerade room.  What's your costume?\0........",
     "Do you want to see yourself talking and doing actions?\0........................",
     "The color your text will appear as when you talk (1-15).\0......................",
     "\0..............................................................................",
     "The room number to go to when you first enter the hotel (1 is the Lobby).\0.....",
     "The room name to go to when you first enter the hotel.\0........................",
     "Everyone else will see this when you enter a room (leave blank for default).\0..",
     "Everyone else will see this when you leave a room (leave blank for default).\0..",
     "What do you want people to see when they look at you?\0.........................",
     "'/M1 text' activates this macro - '/1's in the macro are replaced with 'text'\0.",
     "'/M2 text' activates this macro - '/1's in the macro are replaced with 'text'\0.",
     "'/M3 text' activates this macro - '/1's in the macro are replaced with 'text'\0.",
     "'/M4 text' activates this macro - '/1's in the macro are replaced with 'text'\0.",
     "'/M5 text' activates this macro - '/1's in the macro are replaced with 'text'\0.",
     "'/M6 text' activates this macro - '/1's in the macro are replaced with 'text'\0.",
     "'/M7 text' activates this macro - '/1's in the macro are replaced with 'text'\0.",
     "'/M8 text' activates this macro - '/1's in the macro are replaced with 'text'\0.",
     "\0..............................................................................",
     "\0.............................................................................."
};

struct fefield option_fields[NOPTFLD]={
     {24,2,3,3,FEYESNO},
     {48,2,29,3,FETEXT,NULL,NULL,NULL,FECALL,USERSIZ},
     {24,3,3,3,FEYESNO},
     {45,3,2,3,FEINT,NULL,NULL,NULL,FEMUST|FECALL,1,15},
     {48,3,29,3,FETEXT,NULL,NULL,NULL,FEFIXED,USERSIZ},
     {7,6,5,3,FEINT,NULL,NULL,NULL,FEMUST|FECALL,1,32767},
     {13,6,59,3,FETEXT,NULL,NULL,NULL,FECALL,NAMSIZ},
     {2,8,78,3,FETEXT,NULL,NULL,NULL,0,DESCSIZ-1},
     {2,10,78,3,FETEXT,NULL,NULL,NULL,0,DESCSIZ-1},
     {2,12,78,3,FETEXT,NULL,NULL,NULL,0,DESCSIZ-1},
     {2,14,78,3,FETEXT,NULL,NULL,NULL,0,DESCSIZ-1},
     {2,15,78,3,FETEXT,NULL,NULL,NULL,0,DESCSIZ-1},
     {2,16,78,3,FETEXT,NULL,NULL,NULL,0,DESCSIZ-1},
     {2,17,78,3,FETEXT,NULL,NULL,NULL,0,DESCSIZ-1},
     {2,18,78,3,FETEXT,NULL,NULL,NULL,0,DESCSIZ-1},
     {2,19,78,3,FETEXT,NULL,NULL,NULL,0,DESCSIZ-1},
     {2,20,78,3,FETEXT,NULL,NULL,NULL,0,DESCSIZ-1},
     {2,21,78,3,FETEXT,NULL,NULL,NULL,0,DESCSIZ-1},
     {1,24,78,0x8C,FEERROR},
     {2,22,78,0x3F,FETIPS,NULL,NULL,option_tips[0],0,DESCSIZ-1}
};

struct fesession option_session={
     0,option_fields,NOPTFLD,0,0L,15,&hotel_mb,USEDFEDT,
     options_event,options_done,NULL,-1,-1
};

int colors[16]={0,8,12,10,14,9,13,11,15,4,2,6,1,5,3,7};    /* attributes  */

char noname[]="";

int room_help[NROOMFLD]={          /* help for the fields below            */
     -1,-1,RMEDHOWN,RMEDHDSC,RMEDHSEX,RMEDHGOT,RMEDHHID,RMEDHANO,
     RMEDHKNO,RMEDHDED,RMEDHKDS,RMEDHKCN,RMEDHKPV,RMEDHKEN,RMEDHKIN,
     RMEDHKGK,RMEDHKKN,RMEDHCNO,RMEDHCNO,RMEDHCNO,RMEDHCNO,RMEDHCNO,
     RMEDHCNO,RMEDHCNO,RMEDHCNO,RMEDHCNO,RMEDHCNO,RMEDHCNA,RMEDHCNA,
     RMEDHCNA,RMEDHCNA,RMEDHCNA,RMEDHCNA,RMEDHCNA,RMEDHCNA,RMEDHCNA,
     RMEDHCNA,-1,-1
};

char room_tips[NROOMFLD][79]={
     "\0..............................................................................",
     "\0..............................................................................",
     "Which user owns this room?\0....................................................",
     "What is this room?  What does it look like? (you can use hotel color codes)\0...",
     "Which sex should be able to scream the other out?  (MALE, FEMALE, or NOBODY)\0..",
     "If NO, users will have to find a connection from another room to this one.\0....",
     "Hide the room name if you don't want users to know exactly where they are.\0....",
     "NORMAL / MASQUERADE (users can set their costumes) / DARK (users are numbers)\0.",
     "Can users KNOCK on this room?  Same as the KNOCK command.\0.....................",
     "If the room is deadbolted, keyholders can't get in.  Same as DEADBOLT command.",
     "Key a user who doesn't own this room needs to change its description.\0.........",
     "Key the owner needs to change the connections from this room.\0.................",
     "Key a user who doesn't own this room needs to turn KNOCKing on/off.\0...........",
     "Key a user who doesn't own this room needs to enter it without an invitation.\0.",
     "Key a user who doesn't own this room needs to INVITE others to it.\0............",
     "Key the owner of this room needs to use GIVEKEY, TAKEKEY, and DEADBOLT.\0.......",
     "Key required to KNOCK on this room from the outside.\0..........................",
     "The room number which is to the north, or 0 for no connection.\0................",
     "The room number which is to the northeast, or 0 for no connection.\0............",
     "The room number which is to the east, or 0 for no connection.\0.................",
     "The room number which is to the southeast, or 0 for no connection.\0............",
     "The room number which is to the south, or 0 for no connection.\0................",
     "The room number which is to the southwest, or 0 for no connection.\0............",
     "The room number which is to the west, or 0 for no connection.\0.................",
     "The room number which is to the northwest, or 0 for no connection.\0............",
     "The room number which is above this one, or 0 for no connection.\0..............",
     "The room number which is below this one, or 0 for no connection.\0..............",
     "The name of the room which is to the north, or blank for no connection.\0.......",
     "The name of the room which is to the northeast, or blank for no connection.\0...",
     "The name of the room which is to the east, or blank for no connection.\0........",
     "The name of the room which is to the southeast, or blank for no connection.\0...",
     "The name of the room which is to the south, or blank for no connection.\0.......",
     "The name of the room which is to the southwest, or blank for no connection.\0...",
     "The name of the room which is to the west, or blank for no connection.\0........",
     "The name of the room which is to the northwest, or blank for no connection.\0...",
     "The name of the room which is above this one, or blank for no connection.\0.....",
     "The name of the room which is below this one, or blank for no connection.\0.....",
     "\0..............................................................................",
     "\0.............................................................................."
};

char sexes[3][7]={"NOBODY","MALE\0..","FEMALE"};

char kinds[3][11]={"NORMAL\0....","MASQUERADE","DARK ROOM"};

struct fefield room_fields[NROOMFLD]={
     {8,1,5,0x4F,FEINT,NULL,NULL,NULL,FEFIXED,1,32767},
     {15,1,49,0x4E,FETEXT,NULL,NULL,NULL,FEFIXED,50},
     {9,2,29,3,FEUSER,NULL,NULL,NULL,FEMUST,USERSIZ},
     {2,4,78,3,FETEXT,NULL,NULL,NULL,0,DESCSIZ-1},
     {29,5,6,3,FECHOICE,NULL,NULL,sexes[0],0,7,3},
     {29,6,3,3,FEYESNO},
     {29,7,3,3,FEYESNO},
     {64,5,10,3,FECHOICE,NULL,NULL,kinds[0],0,11,3},
     {64,6,3,3,FEYESNO},
     {64,7,3,3,FEYESNO},
     {13,9,15,3,FETEXT,NULL,NULL,NULL,FEUPPER,KEYSIZ},
     {13,10,15,3,FETEXT,NULL,NULL,NULL,FEUPPER,KEYSIZ},
     {13,11,15,3,FETEXT,NULL,NULL,NULL,FEUPPER,KEYSIZ},
     {40,9,15,3,FETEXT,NULL,NULL,NULL,FEUPPER,KEYSIZ},
     {40,10,15,3,FETEXT,NULL,NULL,NULL,FEUPPER,KEYSIZ},
     {40,11,15,3,FETEXT,NULL,NULL,NULL,FEUPPER,KEYSIZ},
     {65,9,15,3,FETEXT,NULL,NULL,NULL,FEUPPER,KEYSIZ},
     {14,13,5,3,FEINT,NULL,NULL,NULL,FECALL,0,32767},
     {14,14,5,3,FEINT,NULL,NULL,NULL,FECALL,0,32767},
     {14,15,5,3,FEINT,NULL,NULL,NULL,FECALL,0,32767},
     {14,16,5,3,FEINT,NULL,NULL,NULL,FECALL,0,32767},
     {14,17,5,3,FEINT,NULL,NULL,NULL,FECALL,0,32767},
     {14,18,5,3,FEINT,NULL,NULL,NULL,FECALL,0,32767},
     {14,19,5,3,FEINT,NULL,NULL,NULL,FECALL,0,32767},
     {14,20,5,3,FEINT,NULL,NULL,NULL,FECALL,0,32767},
     {14,21,5,3,FEINT,NULL,NULL,NULL,FECALL,0,32767},
     {14,22,5,3,FEINT,NULL,NULL,NULL,FECALL,0,32767},
     {21,13,59,3,FETEXT,NULL,NULL,NULL,FECALL,NAMSIZ},
     {21,14,59,3,FETEXT,NULL,NULL,NULL,FECALL,NAMSIZ},
     {21,15,59,3,FETEXT,NULL,NULL,NULL,FECALL,NAMSIZ},
     {21,16,59,3,FETEXT,NULL,NULL,NULL,FECALL,NAMSIZ},
     {21,17,59,3,FETEXT,NULL,NULL,NULL,FECALL,NAMSIZ},
     {21,18,59,3,FETEXT,NULL,NULL,NULL,FECALL,NAMSIZ},
     {21,19,59,3,FETEXT,NULL,NULL,NULL,FECALL,NAMSIZ},
     {21,20,59,3,FETEXT,NULL,NULL,NULL,FECALL,NAMSIZ},
     {21,21,59,3,FETEXT,NULL,NULL,NULL,FECALL,NAMSIZ},
     {21,22,59,3,FETEXT,NULL,NULL,NULL,FECALL,NAMSIZ},
     {1,24,78,0x8C,FEERROR},
     {2,23,78,0x3F,FETIPS,NULL,NULL,room_tips[0],0,DESCSIZ-1}
};

struct fesession room_session={
     0,room_fields,NROOMFLD,2,0L,15,&hotel_mb,RMEDFEDT,
     room_event,room_done,NULL,-1,-1
};

int region_help[NRGNFLD]={         /* help for the fields below            */
     RGNEDHNM,RGNEDHRM,RGNEDHRM,RGNEDHSU,RGNEDHSU,RGNEDHTY,RGNEDHYK,-1,
     -1
};

char region_tips[NRGNFLD][79]={
     "What is the name of this region?\0..............................................",
     "What is the first room number which is part of this region?\0...................",
     "What is the last room number which is part of this region?\0....................",
     "NO means users outside can't see which rooms users inside the region are in.\0..",
     "NO means users inside can't see which rooms others inside the region are in.\0..",
     "What room types should all rooms in this region automatically get?\0............",
     "What key is required to use the YELL command in this region?\0..................",
     "\0..............................................................................",
     "\0.............................................................................."
};

struct fefield region_fields[NRGNFLD]={
     {15,2,59,3,FETEXT,NULL,NULL,NULL,FEMUST,NAMSIZ},
     {31,4,5,3,FEINT,NULL,NULL,NULL,FEMUST|FECALL,1,32767},
     {31,5,5,3,FEINT,NULL,NULL,NULL,FEMUST|FECALL,1,32767},
     {75,7,3,3,FEYESNO},
     {75,8,3,3,FEYESNO},
     {2,11,78,3,FETEXT,NULL,NULL,NULL,0,DESCSIZ-1},
     {50,13,15,3,FETEXT,NULL,NULL,NULL,FEUPPER,KEYSIZ},
     {1,17,78,0x8C,FEERROR},
     {2,15,78,0x3F,FETIPS,NULL,NULL,region_tips[0],0,DESCSIZ-1}
};

struct fesession region_session={
     0,region_fields,NRGNFLD,0,0L,15,&hotel_mb,RGNEDTBG,
     region_event,region_done,NULL,-1,-1
};

#define ISSET(var,flag) ((var)&(flag) ? 1 : 0)

void EXPORT
hotel_edit_funcs(void)
{
}

/***************************************************************************
 *   Regions                                                               *
 ***************************************************************************/

void
edit_region(
int number)
{
     struct rgneditor *editor;
     struct fefield *fields;
     struct fesession *session;
     struct region *region;
     int rc;

     editor=(struct rgneditor *)vdaptr;
     fields=editor->fields;
     session=&editor->session;
     region=&regions[number];
     if (nofedit) {
          prfmsg(RGNEDDIS);
          outprf(usrnum);
          return;
     }
     setmem(vdaptr,vdasiz,0);
     memcpy(fields,region_fields,sizeof(region_fields));
     memcpy(session,&region_session,sizeof(struct fesession));
     session->fields=fields;
     fields[0].dest=region->name;
     fields[1].dest=&region->first;
     fields[2].dest=&region->last;
     fields[3].dest=&editor->seeout;
     fields[4].dest=&editor->seein;
     fields[5].dest=region->types;
     fields[6].dest=region->yellkey;
     editor->seeout=ISSET(region->flags,SEEOUT);
     editor->seein=ISSET(region->flags,SEEIN);
     editor->number=number;
     goes_away(usrnum,NULL);
     rc=(*FeditStart)(session);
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
          break;
     }
}

void
region_done(                       /* the editor has finished              */
int save)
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
          setmem(vdatmp,USRRECSIZ,0);
          sprintf(vdatmp,region_key,region->number);
          memcpy(&REGREC->region,region,sizeof(struct region));
          setbtv(user_db);
          if (acqbtv(NULL,vdatmp,0)) {
               updbtv(vdatmp);
          }
          else {
               insbtv(vdatmp);
          }
          rstbtv();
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

int
region_event(                      /* called by FEdit                      */
int field,
int why)
{
     if (why == FEHELP) {
          setmbk(hotel_mb);
          prfmsg(RGNEDHLP);
          if (region_help[field] >= 0) {
               prfmsg(region_help[field]);
          }
          outprf(usrnum);
          rstmbk();
          return(FEPAUSE);
     }
     return(FEOK);
}

/***************************************************************************
 *   Rooms                                                                 *
 ***************************************************************************/

void
edit_room(void)                    /* the current one                      */
{
     struct roomeditor *editor;
     struct fefield *fields;
     struct fesession *session;
     char *name;
     int i;
     int exit;

     editor=(struct roomeditor *)vdaptr;
     fields=editor->fields;
     session=&editor->session;
     if (nofedit) {
          prfmsg(RMEDDIS);
          outprf(usrnum);
          return;
     }
     setmem(vdaptr,vdasiz,0);
     memcpy(fields,room_fields,sizeof(room_fields));
     memcpy(session,&room_session,sizeof(struct fesession));
     session->fields=fields;
     fields[0].dest=&room->number;
     fields[1].dest=room->name;
     fields[2].dest=room->owner;
     fields[3].dest=room->desc;
     fields[10].dest=room->deskey;
     fields[11].dest=room->entkey; /* Original: not conkey                 */
     fields[12].dest=room->prvkey;
     fields[13].dest=room->entkey;
     fields[14].dest=room->invkey;
     fields[15].dest=room->givkey;
     fields[16].dest=room->knokey;
     for (i=0 ; i < NEXIT ; i++) {
          fields[ROOMEXIT+i].dest=&room->exits[i];
          fields[ROOMNEXT+i].dest=editor->names[i];
          exit=room->exits[i];
          name=(exit != 0 ? room_name(exit,0) : noname);
          if (name == NULL) {
               room->exits[i]=0;
          }
          stzcpy(editor->names[i],name != NULL ? name : noname,NAMSIZ);
     }
     fields[4].dest=&editor->sex;
     fields[5].dest=&editor->cangoto;
     fields[6].dest=&editor->noname;
     fields[7].dest=&editor->kind;
     fields[8].dest=&editor->knockable;
     fields[9].dest=&editor->deadbolt;
     editor->sex=ISSET(room->flags,NOWOMEN)*2+ISSET(room->flags,NOMEN);
     editor->cangoto=ISSET(room->flags,CANGOTO);
     editor->noname=ISSET(room->flags,NONAME);
     editor->kind=ISSET(room->flags,DARK)*2+ISSET(room->flags,MASQ);
     editor->knockable=ISSET(room->flags,KNOCKABLE);
     editor->deadbolt=ISSET(room->flags,DEADBOLT);
     i=(*FeditStart)(session);
     switch (i) {
     case 0:
          break;
     case 3:
          prfmsg(RMEDNANS);
          outprf(usrnum);
          break;
     default:
          prf("Can't start Room Editor! (reason=%d)\r",i);
          outprf(usrnum);
          break;
     }
}

                                   /* flag of the room as in the editor    */
#define PUTFLAG(yes,flag) \
     if (yes) { \
          room->flags|=flag; \
     } \
     else { \
          room->flags&=~flag; \
     }

void
room_done(                         /* the editor has finished              */
int save)
{
     struct roomeditor *editor;

     editor=(struct roomeditor *)vdaptr;
     setmbk(hotel_mb);
     usrptr->state=hotel_state;
     usrptr->substt=1;
     switch_user(usrnum);
     if (save) {
          PUTFLAG(editor->sex&1,NOMEN)
          PUTFLAG(editor->sex&2,NOWOMEN)
          PUTFLAG(editor->cangoto,CANGOTO)
          PUTFLAG(editor->noname,NONAME)
          PUTFLAG(editor->kind&1,MASQ)
          PUTFLAG(editor->kind&2,DARK)
          PUTFLAG(editor->knockable,KNOCKABLE)
          PUTFLAG(editor->deadbolt,DEADBOLT)
          save_room(room,1);
     }
     prfmsg(save ? RMEDEXIT : RMEDEXNS);
     comes_back(usrnum,NULL);
     if (!screen_pause) {
          btuxnf(usrnum,0,19);
     }
     btumil(usrnum,input_length);
     btuinj(usrnum,CRSTG);
     rstmbk();
}

int
room_event(                        /* called by FEdit                      */
int field,
int why)
{
     struct roomeditor *editor;
     struct fefield *fields;
     char *name;
     int number;

     editor=(struct roomeditor *)vdaptr;
     fields=editor->fields;
     if (why == FEHELP) {
          setmbk(hotel_mb);
          prfmsg(RMEDHELP);
          if (room_help[field] >= 0) {
               prfmsg(room_help[field]);
          }
          outprf(usrnum);
          rstmbk();
          return(FEPAUSE);
     }
     if (why == FENEW) {
          if (field >= ROOMEXIT && field <= ROOMEXIT+NEXIT-1) {
               (*FeditGetField)(usrnum,field,&number);
               if (number != 0) {
                    name=room_name(number,0);
                    if (name == NULL) {
                         (*FeditSetField)(usrnum,ROOMERROR,"No room with that number exists!",0);
                         return(FEBAD);
                    }
               }
               else {
                    name=noname;
               }
               (*FeditSetField)(usrnum,field+NEXIT,name,0);
          }
          else if (field >= ROOMNEXT && field <= ROOMNEXT+NEXIT-1) {
               if (fields[field].text[0] != '\0') {
                    number=room_number(fields[field].text,0);
                    if (number == 0) {         /* Original: not ROOMERROR  */
                         (*FeditSetField)(usrnum,OPTERROR,"No room with that name exists!  Check your spelling?",0);
                         return(FEBAD);
                    }
               }
               else {
                    number=0;
               }
               (*FeditSetField)(usrnum,field-NEXIT,&number,0);
               (*FeditSetField)(usrnum,field,known->name,0);
          }
     }
     return(FEOK);
}

/***************************************************************************
 *   Options of a user                                                     *
 ***************************************************************************/

void
edit_options(void)
{
     struct opteditor *editor;
     struct fefield *fields;
     struct fesession *session;
     char *name;
     int i;

     editor=(struct opteditor *)vdaptr;
     fields=editor->fields;
     session=&editor->session;
     if (nofedit) {
          prfmsg(USEDDIS);
          outprf(usrnum);
          return;
     }
     setmem(vdaptr,vdasiz,0);
     memcpy(fields,option_fields,sizeof(option_fields));
     memcpy(session,&option_session,sizeof(struct fesession));
     session->fields=fields;
     fields[0].dest=&editor->fulldesc;
     fields[1].dest=opts->masque;
     fields[2].dest=&editor->echo;
     fields[3].dest=&opts->color;
     fields[4].dest=editor->sample;
     fields[4].color=colors[opts->color];
     fields[5].dest=&opts->firstroom;
     fields[6].dest=editor->roomname;
     fields[7].dest=opts->entmsg;
     fields[8].dest=opts->exitmsg;
     fields[9].dest=opts->desc;
     for (i=0 ; i < NMACRO ; i++) {
          fields[10+i].dest=opts->macros[i];
     }
     editor->fulldesc=ISSET(opts->flags,FULLDESC);
     editor->echo=ISSET(opts->flags,SEEOWN);
     stzcpy(editor->sample,"Which looks like this!",USERSIZ);
     if (opts->firstroom == 0) {
          opts->firstroom=1;
     }
     name=room_name(opts->firstroom,0);
     if (name == NULL) {
          opts->firstroom=1;
          name=room_name(opts->firstroom,0);
     }
     stzcpy(editor->roomname,name,NAMSIZ);
     i=(*FeditStart)(session);
     switch (i) {
     case 0:
          break;
     case 3:
          prfmsg(USEDNANS);
          outprf(usrnum);
          break;
     default:
          prf("Can't start User Editor! (reason=%d)\r",i);
          outprf(usrnum);
          break;
     }
}

void
options_done(
int save)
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

int
options_event(                     /* called by FEdit                      */
int field,
int why)
{
     struct opteditor *editor;
     struct fefield *fields;
     char *cp;
     int n;

     editor=(struct opteditor *)vdaptr;
     fields=editor->fields;
     if (why == FEHELP) {
          setmbk(hotel_mb);
          prfmsg(USEDHELP);
          if (option_help[field] >= 0) {
               prfmsg(option_help[field]);
          }
          outprf(usrnum);
          rstmbk();
          return(FEPAUSE);
     }
     if (why == FENEW) {
          switch (field) {
          case 1:                  /* name in masquerade rooms             */
               (*FeditGetField)(usrnum,1,vdatmp);
               if (*vdatmp == '\0') {
                    break;
               }
               if (!isalpha(*vdatmp)) {
                    (*FeditSetField)(usrnum,OPTERROR,"Your masquerade name must begin with a letter",0);
                    return(FEBAD);
               }
               for (cp=vdatmp,n=0 ; *cp != '\0' ; cp++) {
                    if (isalnum(*cp)) {
                         n++;
                    }
                    else if (*cp == '.' || *cp == ',' || *cp == '\'' || *cp == '-') {
                         n++;
                    }
                    else if (*cp != ' ') {
                         sprintf(vdatmp+USERSIZ,"Your masquerade name can't contain the character '%c'",*cp);
                         (*FeditSetField)(usrnum,OPTERROR,vdatmp+USERSIZ,0);
                         return(FEBAD);
                    }
               }
               if (n < 3) {
                    (*FeditSetField)(usrnum,OPTERROR,"Your masquerade name must contain at least 3 non-spaces",0);
                    return(FEBAD);
               }
               if (sameto("Sysop",vdatmp)) {
                    (*FeditSetField)(usrnum,OPTERROR,"Sorry, the Sysop wouldn't like that - change it",0);
                    return(FEBAD);
               }
               if (masque_check) {
                    setbtv(accbb);
                    n=qeqbtv(vdatmp,0);
                    rstbtv();
                    if (n) {
                         (*FeditSetField)(usrnum,OPTERROR,"Sorry, you can't masquerade as another user",0);
                         return(FEBAD);
                    }
               }
               break;
          case 3:                  /* show the new color                   */
               (*FeditGetField)(usrnum,3,&n);
               fields[4].color=colors[n];
               (*FeditUpdateField)(usrnum,4,0);
               break;
          case 5:                  /* first room: number                   */
               (*FeditGetField)(usrnum,5,&n);
               cp=room_name(n,0);
               if (cp == NULL) {
                    (*FeditSetField)(usrnum,OPTERROR,"No room with that number exists!",0);
                    return(FEBAD);
               }
               if (!(known->flags&CANGOTO) && !(guests[usrnum].flags&MANAGER)) {
                    (*FeditSetField)(usrnum,OPTERROR,"You can't GOTO that room number by default!",0);
                    return(FEBAD);
               }
               (*FeditSetField)(usrnum,6,cp,0);
               break;
          case 6:                  /*   name                               */
               n=room_number(fields[field].text,0);
               if (n == 0) {
                    (*FeditSetField)(usrnum,OPTERROR,"No room with that name exists!  Check your spelling?",0);
                    return(FEBAD);
               }
               if (!(known->flags&CANGOTO) && !(guests[usrnum].flags&MANAGER)) {
                    (*FeditSetField)(usrnum,OPTERROR,"You can't GOTO that room name by default!",0);
                    return(FEBAD);
               }
               (*FeditSetField)(usrnum,5,&n,0);
               (*FeditSetField)(usrnum,6,known->name,0);
               break;
          }
     }
     return(FEOK);
}

/***************************************************************************
 *   The editor of the BBS                                                 *
 ***************************************************************************/

int
desc_done(                         /* description                          */
int aborted)
{
     prompt=TRUE;
     setmbk(hotel_mb);
     usrptr->state=hotel_state;
     usrptr->substt=1;
     switch_user(usrnum);
     if (!aborted) {
          setbtv(user_db);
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
               if (acqbtv(NULL,vdaptr,0)) {
                    updbtv(vdaptr);
               }
               else {
                    sprintf(vdaptr," %05d=description ",room->number);
                    insbtv(vdaptr);
               }
               room->flags|=LONGDESC;
               prfmsg(DESCCHGD);
          }
          else {
               if (acqbtv(NULL,vdaptr,0)) {
                    delbtv();
               }
               room->flags&=~LONGDESC;
          }
          rstbtv();
          save_room(room,0);
     }
     guest->flags&=~EDITING;
     comes_back(usrnum,NULL);
     if (prompt) {
          HotelPrintPrompt();
     }
     return(1);
}

int
news_done(                         /* newsflash                            */
int aborted)
{
     int number;

     prompt=TRUE;
     setmbk(hotel_mb);
     usrptr->state=hotel_state;
     usrptr->substt=1;
     switch_user(usrnum);
     number=atol(NEWSREC->key+11);
     if (number == 0) {
          number=atol(HotelGetEnv("~~~MASTER~~~","NEWSL:","0"))+1;
     }
     NEWSREC->date=today();
     NEWSREC->time=now();
     if (!aborted && strlen(NEWSREC->text) != 0) {
          setmem(vdaptr,USERSIZ,0);
          sprintf(vdaptr," newsflash=%05d ",number);
          HotelUnColorizeString(NEWSREC->text);
          setbtv(user_db);
          if (acqbtv(NULL,vdaptr,0)) {
               updbtv(vdaptr);
               prfmsg(NEWSEDTD);
               outprf(usrnum);
          }
          else {
               sprintf(vdaptr," newsflash=%05d ",number);
               insbtv(vdaptr);
               HotelPutEnv("~~~MASTER~~~","NEWSL:",l2as(number));
               prfmsg(NEWSSENT);
               outprf(usrnum);
               prfmlt(NEWSNEW);
               HotelSetFindMask(NULL,0,17);
               HotelOutput(4);
               clrprf();
          }
          rstbtv();
     }
     guest->flags&=~EDITING;
     comes_back(usrnum,NULL);
     if (prompt) {
          HotelPrintPrompt();
     }
     return(1);
}

void EXPORT
hotel_edit_endfuncs(void)
{
}
