/***************************************************************************
 *                                                                         *
 *   ANXHOTEL.C                                                            *
 *                                                                         *
 *   HOTELeconference 2.00 for Worldgroup NT, 12 June 1998, by             *
 *   annex.com, Inc. (Randall R. Spangler).                                *
 *                                                                         *
 *   A teleconference of rooms that are connected with each other.  Users  *
 *   own private rooms, may lock them and give others keys.  Rooms belong  *
 *   to regions; types ("MASQ", "SCREAMM") and add-on modules make some of *
 *   them special.                                                         *
 *                                                                         *
 *   This part is the hotel itself, ANXHEDIT.C has the editors and         *
 *   ANXHAPI.C the functions for the add-ons.                              *
 *                                                                         *
 *   Rebuilt from ANXHOTEL.DLL: the names of the exported functions are    *
 *   the original ones, those of the messages come from ANXHOTEL.MSG, the  *
 *   others and the comments are ours.                                     *
 *                                                                         *
 ***************************************************************************/

#include "gcomm.h"
#include "majorbbs.h"
#include "paging.h"
#include "anxhotel.h"
#include "anxloalk.h"
#include "anxvers.h"
#include "anxact.h"
#include "anxfe2.h"
#include "hotel.h"
#include "lichotel.h"

VOID EXPORT room_funcs(VOID);
VOID EXPORT hotel_newroom_funcs(VOID);
VOID EXPORT region_funcs(VOID);
VOID EXPORT cmd1_funcs(VOID);
VOID EXPORT cmd2_funcs(VOID);
SHORT EXPORT anxversion__me(struct anxversion *answer);
INT EXPORT anxrequest__me(INT what,VOID *answer);
VOID EXPORT reload__anxhotel(VOID);
VOID EXPORT init__anxhotel(VOID);
VOID EXPORT global_funcs(VOID);
VOID EXPORT text_vars(VOID);
VOID EXPORT user_funcs(VOID);
VOID EXPORT usrmov_functions(VOID);
VOID EXPORT news_funcs(VOID);
VOID EXPORT input_funcs(VOID);
VOID EXPORT end_funcs(VOID);
GBOOL default_options(VOID);
INT global_command(VOID);
USHORT new_private(CHAR *userid);
CHAR *var_ucolor(VOID);
CHAR *var_ocolor(VOID);
CHAR *var_umasque(VOID);
CHAR *var_omasque(VOID);
CHAR *var_unumber(VOID);
CHAR *var_onumber(VOID);
CHAR *var_udesc(VOID);
CHAR *var_odesc(VOID);
CHAR *var_uregion(VOID);
CHAR *var_oregion(VOID);
CHAR *var_uroomno(VOID);
CHAR *var_oroomno(VOID);
CHAR *var_uroom(VOID);
CHAR *var_oroom(VOID);
CHAR *var_hotel(VOID);
CHAR *var_hotel2(VOID);
CHAR *var_toname(VOID);
CHAR *var_tohe(VOID);
CHAR *var_tohim(VOID);
CHAR *var_tohis(VOID);
CHAR *var_fromhe(VOID);
CHAR *var_fromhim(VOID);
CHAR *var_fromhis(VOID);
CHAR *var_rooms(VOID);
CHAR *var_visitors(VOID);
GBOOL is_there(INT user,USHORT number);
VOID appears(INT user,struct room *rm,INT how);
VOID poof(INT user,struct room *rm);
USHORT rights(INT user,struct room *rm);
VOID check_rights(INT user,struct room *rm,SHORT kick);
VOID news_to_file(struct newsrec *news,CHAR *what);
GBOOL show_news(USHORT number,SHORT subject);
GBOOL new_news(SHORT quiet);
GBOOL cmd_page(CHAR *text);
GBOOL cmd_repage(CHAR *text);
GBOOL cmd_scan(VOID);
GBOOL cmd_roomkeys(VOID);
GBOOL hotel_logon(VOID);
VOID hotel_hangup(VOID);
VOID hotel_delete(CHAR *userid);
VOID hotel_finish(VOID);
VOID hotel_status(VOID);
GBOOL hotel_input(VOID);

CHAR dllversion[]="[[[DLLVERSION=2.00]]]"; /* Embedded DLL version marker. */
ULONG anxproductid=ACTPRODID;      /* what the activation is for           */
CHAR anxproduct[]=ACTPRODUCT; /* Product name exposed to the module loader. */

struct module hotel_module={       /* module interface block               */
     "",                           /*   name used to refer to this module  */
     hotel_logon,                  /*   user logon supplemental routine      */
     hotel_input,                  /*   input routine if selected            */
     hotel_status,                 /*   status-input routine if selected     */
     NULL,                         /*   "injoth" routine for this module     */
     NULL,                         /*   user logoff supplemental routine     */
     hotel_hangup,                 /*   hangup (lost carrier) routine        */
     NULL,                         /*   midnight cleanup routine             */
     NULL,                         /*   delete-account routine (Original:    */
                                   /*     hotel_delete() is never called)    */
     hotel_finish                  /*   finish-up (sys shutdown) routine     */
};

struct info *infos=NULL;           /* every room in memory                 */
LONG *findmask=NULL;               /* users that HotelFindUsers() may find */
CHAR region_key[]="  region=%05d"; /* key of a region in ANXHUSR2.DAT      */
CHAR *off_on[2]={"OFF","ON"};
CHAR *dirnames[NEXIT]={ /* Full names indexed by exit direction. */
     "north","northeast","east","southeast","south",
     "southwest","west","northwest","up","down"
};
CHAR *dirshort[NEXIT]={"n","ne","e","se","s","sw","w","nw","u","d"}; /* Abbreviations indexed by exit direction. */
CHAR nowhere[]=""; /* Fallback name for a location outside the Hotel. */
INT random_number=100;             /* for the names in dark rooms          */
CHAR *spinner[4]={                 /* shown while the directory works      */
     "\x1b[0;31m\xDD\x1b[1D","\x1b[0;33m\xDF\x1b[1D",
     "\x1b[0;32m\xDE\x1b[1D","\x1b[0;34m\xDC\x1b[1D"
};
                                   /* what rights() finds out              */
USHORT all_rights=MAYENTER|MAYCONN|MAYGIVE|MAYINVITE|MAYLOCK|MAYDESC|MAYKNOCK|HASKEY;
GBOOL prompt=FALSE;                /* show the prompt after the command    */
GBOOL hooks_told=FALSE;            /* was HOTLOAD with no room sent?       */
CHAR export_name[]="anxhtlrm.txt"; /* Path buffer shared by room import and export. */
FILE *export_file=NULL;            /* for EXPORT and IMPORT                */
GBOOL import_over=FALSE;           /* IMPORT /OVER                         */

INT hotel_state;                   /* number of the module                 */
HMCVFILE hotel_mb;                 /* messages                             */
DFAFILE *room_db;                  /* data bases: rooms                    */
DFAFILE *user_db;                  /*   users, descriptions, news, regions */
DFAFILE *env_db;                   /*   "environment": notes by key        */
INT input_length; /* Configured maximum length of Hotel input. */
GBOOL screen_pause; /* Screen pause option used for Hotel output. */
CHAR *key_textvar;                 /* text variables, files in long        */
CHAR *key_textfile;                /*   descriptions                       */
CHAR *key_seeinv;                  /* see invisible users                  */
INT reflow_column;                 /* width of descriptions, 0=as they are */
VOID *rooms;                       /* the rooms in memory                  */
VOID *options;                     /* every user                           */
struct guest *guests; /* Per-channel Hotel guest state. */
struct region *regions; /* Region definitions loaded from the Hotel database. */
struct room *room;                 /* current user: room                   */
struct info *info; /* In-memory metadata for the current room. */
struct guest *guest; /* Hotel state of the channel currently selected. */
struct options *opts; /* Saved options for the channel currently selected. */
struct room *known;                /* what room_name() found               */
LONG all_users[NMASK]; /* Mask covering the channels available to the Hotel. */
LONG findusers[NMASK];             /* findmask is usually this             */
LONG find_all;                     /* found: EVERYONE, ALLBUT              */
LONG found[NMASK];                 /* users found                          */
LONG outmask[NMASK];               /* users that get the output            */
INT nmask;                         /* numbers in a mask that are needed    */
LONG ascii_ok[8];                  /* codes that "[nnn]" may make          */
GBOOL masque_check;                /* may no masquerade name be a user-id? */
CHAR *global_types;                /* types of all rooms                   */
INT max_rooms; /* Configured capacity of the Hotel room table. */
INT max_regions; /* Configured capacity of the Hotel region table. */
INT knock_wait;                    /* seconds between knocks               */
INT inout_wait;                    /*   leaving the hotel                  */
INT credit_rate;
INT talk_color; /* Default color for room conversation. */
GBOOL talk_own;                    /* Original: isn't used                 */
INT scream_wait;                   /* before one can come back             */
INT news_days;                     /* how long news are kept               */
GBOOL color_messages;              /* color codes in enter/exit messages   */
CHAR *key_colormsg;
GBOOL global_cmds; /* Whether Hotel commands work outside the module. */
GBOOL global_colors; /* Whether Hotel color commands are available globally. */
CHAR *glo_scan;                    /* the global commands                  */
CHAR *glo_page;
CHAR *glo_repage;
CHAR *glo_help;
CHAR *glo_color;
GBOOL lock_private;                /* Original: never set                  */
CHAR *key_access; /* Key required to enter the Hotel. */
CHAR *key_manager; /* Key required for Hotel manager access. */
CHAR *key_look;                    /* look into locked rooms               */
CHAR *key_staff; /* Key identifying Hotel staff accounts. */
CHAR *key_banish; /* Key required to use the banish command. */
CHAR *key_capture; /* Key required to use the capture command. */
CHAR *key_mscan; /* Key required to use the manager scan. */
CHAR *key_pasystem; /* Key required to use the public address system. */
CHAR *key_news; /* Access key for the newsflash command. */
CHAR *key_glocolor;
CHAR *key_colorown;
CHAR *key_gloscan;
CHAR *key_glopage;
CHAR *key_glohelp;
CHAR *key_yell; /* Key required to yell across rooms. */
CHAR *private_name;                /* "%s's room"                          */
CHAR talk_prefix; /* Text prepended to room conversation. */
CHAR direct_prefix; /* Prefix for speech addressed to selected guests. */
CHAR whisper_prefix; /* Prefix used for private whispers. */
CHAR *hotel_name; /* Primary display name of the Hotel. */
CHAR *hotel_name2; /* Alternate display name of the Hotel. */
CHAR *news_file; /* File used by the newsflash editor. */
INT sleep_secs;                    /* "scan" shows who does nothing        */
CHAR *unknown_room; /* Fallback text for a room the user cannot identify. */
CHAR *main_room; /* Configured main room for entering the Hotel. */
INT mask_size; /* Storage size of a Hotel channel mask. */
INT last_seen;                     /* what count_in_room() found last      */
USHORT start_time;                 /* when the BBS was started             */
USHORT start_date;
struct room *import_room;          /* room that is imported                */

/* The activation number goes in here. */
VOID
scramble(
ULONG *number)
{
     *number=*number*ACTSTEP+ACTPLUS;
}

/* Mark the start of the Hotel room routines. */
VOID EXPORT
room_funcs(VOID)
{
}

/* ANSI sequence of a color 1-15. */
CHAR *
color_code(
INT color)
{
     static CHAR bright[]="\x1b[0;1;37m";
     static CHAR dark[]="\x1b[0;37m";
     static CHAR none[]="";

     if (color < 1 || color > 15) {
          return(none);
     }
     if (color < 9) {
          bright[7]=color-1+'0';
          return(bright);
     }
     dark[5]=color-8+'0';
     return(dark);
}

/* How many others are there? */
INT
count_in_room(
INT user,
struct room *rm)
{
     INT n;
     INT i;

     n=0;
     for (i=0 ; i < nterms ; i++) {
          if (i == user) {
               continue;
          }
          if (usroff(i)->flags&INVISB && !haskey(key_seeinv)) {
               continue;
          }
          if (INROOM(i) && guests[i].room == rm->number) {
               n++;
               last_seen=i;
               OTHER(i);
          }
     }
     return(n);
}

/* What the user sees. */
GBOOL
show_room(
INT index,                         /*   -1=the current one                 */
INT how)                           /*   0=has come in, 1=looks, -1=short   */
{
     INT seen;
     INT first;
     INT last;
     SHORT here; /* Whether the viewer is standing in the displayed room. */
     SHORT flags;
     struct room *rm; /* Room whose details will be displayed. */
     struct info *inf; /* In-memory metadata for the displayed room. */
     INT i;
     INT n;

     rm=(index < 0 ? room : ROOM(index));
     inf=(index < 0 ? info : &infos[index]);
     seen=-1;
     first=-1;
     here=(guests[usrnum].room == rm->number);
     if (HotelRoomHasType(rm->number,"NONAME")) {
          if (guests[usrnum].flags&MANAGER) {
               prfmsg(RMNUMMGR,rm->number,rm->name);
          }
          else {
               prfmsg(RMNUMHID);
          }
     }
     else {
          prfmsg(RMNUMNAM,rm->number,rm->name);
     }
     if (how == 0 && OPTIONS(usrnum)->flags&FULLDESC) {
          how=1;
     }
     if (rm->flags&LONGDESC && how > 0) {
          dfaSetBlk(user_db);
          setmem(vdaptr,USERSIZ,0);
          sprintf(vdaptr," %05d=description ",rm->number);
          if (dfaAcqEQ(vdaptr,vdaptr,0)) {
               flags=((struct descrec *)vdaptr)->flags;
               HotelColorizeString(((struct descrec *)vdaptr)->text+1,-1);
               if (flags&TEXTVARS) {
                    stzcpy(vdaptr,vdatmp,vdasiz);
                    HotelTransTextVars(vdaptr,-1);
               }
               HotelReflowText(vdatmp,0);
               if (flags&TEXTFILES) {
                    stzcpy(vdaptr,vdatmp,vdasiz);
                    HotelInsertTextFiles(vdaptr,-1);
               }
               prfmsg(RMDESCL,vdatmp);
          }
          else {
               prf(" FAILED TO GET DESCRIPTION '%s'",vdaptr);
          }
     }
     else if (rm->desc[0] != '\0') {
          HotelColorizeString(rm->desc,-1);
          HotelReflowText(vdatmp,0);
          prfmsg(RMDESC,vdatmp);
     }
     else {
          prfmsg(RMDESCNO);
     }
     if (guests[usrnum].flags&MAYDESC) {
          if (!(rm->flags&LONGDESC) && how > 0) {
               prfmsg(RMLDSCHW);
          }
          if (rm->desc[0] == '\0') {
               prfmsg(RMDESCHW);
          }
     }
     call_hooks(-1,HOTDESCR,(index < 0 ? info : &infos[index])->hooks,rm->number,how > 0 ? 1 : 0);
     if (!HotelRoomHasType(rm->number,"NOEXITS")) {
          n=0;
          for (i=0 ; i < NEXIT ; i++) {
               if (!(inf->exits[i]&HIDEEXIT) && (rm->exits[i] || inf->exits[i]&HOOKEXIT)) {
                    n++;
                    if (first < 0) {
                         first=i;
                    }
                    last=i;
               }
          }
          switch (n) {
          case 0:
               prfmsg(RMNOEXIT);
               break;
          case 1:
               prfmsg(RMEXIT,dirnames[last]);
               break;
          default:
               prfmsg(RMEXITS1,dirnames[first]);
               for (i=first+1 ; i < NEXIT ; i++) {
                    if (!(inf->exits[i]&HIDEEXIT) && (rm->exits[i] || inf->exits[i]&HOOKEXIT)) {
                         prfmsg(i == last ? RMEXITSL : RMEXITS2,dirnames[i]);
                    }
               }
               break;
          }
     }
     switch (count_in_room(usrnum,rm)) {
     case 0:
          prfmsg(here ? YOUALONE : ROOMISMT);
          break;
     case 1:
          OTHER(last_seen);
          prfmsg(here ? ONEUSER : CONEUSER,guest_name(last_seen,-1));
          break;
     default:
          for (othusn=0 ; othusn < nterms ; othusn++) {
               OTHER(othusn);
               if (othusn == usrnum || !CANSEE) {
                    continue;
               }
               if (INROOM(othusn) && guests[othusn].room == rm->number) {
                    if (seen < 0) {
                         seen=othusn;
                         prfmsg(MLTUSER1,guest_name(othusn,-1));
                    }
                    else if (othusn == last_seen) {
                         prfmsg(here ? MLTUSERL : MLTUSERC,guest_name(othusn,-1));
                    }
                    else {
                         prfmsg(MLTUSER2,guest_name(othusn,-1));
                    }
               }
          }
          break;
     }
     if (here && HotelRoomHasType(rm->number,"ANON")) {
          prfmsg(YOURNUMB,guest_name(usrnum,1));
     }
     if (here && HotelRoomHasType(rm->number,"MASQ")) {
          prfmsg(YOURCSTM,guest_name(usrnum,1));
     }
     HotelPrintPrompt();
     return(1);
}

/* Name of a room; "known" is the room. */
CHAR *
room_name(
USHORT number,                     /*   NULL=there is none                 */
SHORT tell)
{
     INT i;

     if (number <= 0) {
          if (tell) {
               prfmsg(NOSUCHRM);
               outprf(usrnum);
          }
          return(NULL);
     }
     for (i=0 ; i < max_rooms ; i++) {
          known=ROOM(i);
          if (known->number == number) {
               return(known->name);
          }
     }
     dfaSetBlk(room_db);
     if (dfaAcqEQ(vdatmp,&number,0)) {
          known=(struct room *)vdatmp;
          return(known->name);
     }
     if (tell) {
          prfmsg(NOSUCHRM);
          outprf(usrnum);
     }
     return(NULL);
}

/* Only digits? */
GBOOL
is_number(
CHAR *text)
{
     if (text == NULL) {
          return(0);
     }
     for ( ; *text != '\0' ; text++) {
          if (!isdigit(*text)) {
               return(0);
          }
     }
     return(1);
}

/* Number of a room by name or number. */
USHORT
room_number(
CHAR *name,                        /*   "*"=private room of the user       */
SHORT tell)                        /*   0=there is none                    */
{
     INT i;

     if (is_number(name)) {
          i=atoi(name);
          if (room_name(i,tell) != NULL) {
               return(i);
          }
          return(0);
     }
     if (name != NULL && sameas(name,"*")) {
          i=opts->starroom;
          if (room_name(i,tell) != NULL) {
               return(i);
          }
          return(0);
     }
     for (i=0 ; i < max_rooms ; i++) {
          known=ROOM(i);
          if (sameas(name,known->name)) {
               return(known->number);
          }
     }
     dfaSetBlk(room_db);
     setmem(vdatmp,sizeof(struct room),0);
     known=(struct room *)vdatmp;
     if (dfaAcqEQ(vdatmp,name,1)) {
          return(known->number);
     }
     if (dfaAcqGE(vdatmp,name,1) && sameto(name,known->name)) {
          if (dfaAcqGT(NULL,known->name,1) && sameto(name,room_db->key)) {
               setmbk(hotel_mb);
               prfmsg(RMNOTUNQ,name);
               rstmbk();
               outprf(usrnum);
               return(0);
          }
          return(known->number);
     }
     if (tell) {
          setmbk(hotel_mb);
          prfmsg(NOSUCHRM);
          rstmbk();
          outprf(usrnum);
     }
     return(0);
}

/* Find place in memory for a room. */
INT
free_room(VOID)
{
     INT i;
     INT number;
     INT user;

     for (i=1 ; i < max_rooms ; i++) {
          if (ROOM(i)->number == 0) {
               return(i);
          }
     }
     for (i=1 ; i < max_rooms ; i++) {
          number=ROOM(i)->number;
          for (user=0 ; user < nterms ; user++) {
               if (usroff(user)->state != hotel_state && !(guests[user].flags&INHOTEL)) {
                    continue;
               }
               if (guests[user].room == number) {
                    break;
               }
          }
          if (user == nterms) {
               return(i);
          }
     }
     shocst("HOTEL ROOM ARRAY FULL","Increase MAXROOMS option");
     prfmsg(RMARFULL);
     outprf(usrnum);
     return(-1);
}

/* Read a room, returns its index. */
INT
load_room(
CHAR *name,                        /*   -1=no place, -2=there is none      */
USHORT number)                     /*   if there is no name                */
{
     INT changed;
     INT n;
     INT i;
     struct room *rm;
     struct info *inf;

     if (is_number(name)) {
          number=atoi(name);
          name=NULL;
     }
     if (name != NULL && sameas(name,"*")) {
          number=opts->starroom;
          name=NULL;
     }
     if (name != NULL) {
          number=room_number(name,1);
          if (number == 0) {
               return(-2);
          }
     }
     for (i=0 ; i < max_rooms ; i++) {
          if (ROOM(i)->number == number) {
               return(i);
          }
     }
     if (number == 1) {
          n=0;
     }
     else {
          n=free_room();
          if (n < 0) {
               return(-1);
          }
     }
     if (name == NULL && room_name(number,1) == NULL) {
          return(-2);
     }
     rm=ROOM(n);
     movmem(known,rm,sizeof(struct room));
     for (i=0,changed=0 ; i < NEXIT ; i++) {
          if (rm->exits[i] != 0 && !dfaAcqEQ(NULL,&rm->exits[i],0)) {
               rm->exits[i]=0;
               changed++;
          }
     }
     if (changed) {
          save_room(rm,0);
     }
     inf=&infos[n];
     setmem(inf,sizeof(struct info),0);
     inf->index=n;
     init_room(n);
     call_hooks(-1,HOTLOAD,inf->hooks,rm->number,n);
     return(n);
}

/* Mark the start of the Hotel room creation routines. */
VOID EXPORT
hotel_newroom_funcs(VOID)
{
}

/* Remove a room and update its connections when deletion is permitted. */
GBOOL
delete_room(
struct room *rm)
{
     static CHAR key[60];
     INT changed;
     INT i;
     INT j;
     struct room *other;

     shocst("DESTROYROOM START","Entering");
     if (rm == NULL) {
          shocst("DESTROYROOM ERROR","Room is NULL");
          return(0);
     }
     if (rm->number == 1) {
          prfmsg(DSTLOBBY);
          return(0);
     }
     shocst("DESTROYROOM","Room is not lobby");
     for (i=0 ; i < nterms ; i++) {
          if (guests[i].flags&INHOTEL && guests[i].room == rm->number) {
               prfmsg(DSTRNOEM,uacoff(i)->userid);
               return(0);
          }
     }
     shocst("DESTROYROOM","Room is now empty");
     for (j=0 ; j < max_rooms ; j++) {
          other=ROOM(j);
          if (other->number > 0) {
               for (i=0,changed=0 ; i < NEXIT ; i++) {
                    if (other->exits[i] == rm->number) {
                         other->exits[i]=0;
                         changed++;
                    }
               }
               if (changed) {
                    save_room(other,0);
               }
          }
     }
     shocst("DESTROYROOM","Checked memory for duplicates");
     dfaSetBlk(user_db);
     sprintf(key," %05d=description ",rm->number);
     if (dfaAcqEQ(NULL,key,0)) {
          dfaDelete();
     }
     dfaRstBlk();
     shocst("DESTROYROOM","Deleted description");
     dfaSetBlk(room_db);
     if (dfaAcqEQ(NULL,rm,0)) {
          dfaDelete();
     }
     dfaRstBlk();
     shocst("DESTROYROOM","Deleted room itself");
     shocst("Hotel: destroyed room","(%d. %s)",rm->number,rm->name);
     changed=rm->number;
     for (j=0 ; j < max_rooms ; j++) {
          if (ROOM(j)->number == changed) {
               ROOM(j)->number=0;
          }
     }
     rm->number=0;
     shocst("DESTROYROOM","Erased room from memory");
     shocst("DESTROYROOM EXITING","Done here");
     return(1);
}

/* Flags of version 1.x are types now. */
VOID
convert_flags(
struct room *rm)
{
     if (rm != NULL) {
          if (rm->flags&OLDANON) {
               rm->flags&=~OLDANON;
               strcat(rm->types," ANON");
          }
          if (rm->flags&OLDMASQ) {
               rm->flags&=~OLDMASQ;
               strcat(rm->types," MASQ");
          }
          if (rm->flags&OLDNONAME) {
               rm->flags&=~OLDNONAME;
               strcat(rm->types," NONAME");
          }
          if (!(rm->flags&CANGOTO)) {
               strcat(rm->types," NOGOTO");
          }
          if (rm->flags&OLDMEN) {
               rm->flags&=~OLDMEN;
               strcat(rm->types," SCREAMM");
          }
          if (rm->flags&OLDWOMEN) {
               rm->flags&=~OLDWOMEN;
               strcat(rm->types," SCREAMF");
          }
     }
}

/* Persist a Hotel room and optionally recheck whether its occupants may
 * remain. */
VOID
save_room(
struct room *rm,
SHORT check)                       /*   may the users there still be there?*/
{
     INT i;

     dfaSetBlk(room_db);
     if (rm != (struct room *)vdatmp) {
          movmem(rm,vdatmp,sizeof(struct room));
     }
     if (dfaAcqEQ(NULL,vdatmp,0)) {
          dfaUpdateV(vdatmp,sizeof(struct room));
     }
     else if (dfaAcqEQ(NULL,((struct room *)vdatmp)->name,1)) {
          dfaUpdateV(vdatmp,sizeof(struct room));
     }
     else {
          dfaInsertV(vdatmp,sizeof(struct room));
          shocst("Hotel: update created room","(%d. %s)",rm->number,rm->name);
     }
     dfaRstBlk();
     if (check) {
          for (i=0 ; i < nterms ; i++) {
               if (is_there(i,rm->number)) {
                    check_rights(i,rm,1);
               }
          }
     }
}

/* What a new room is like. */
VOID
default_room(
struct room *rm,
SHORT private)
{
     setmbk(hotel_mb);
     setmem(rm,sizeof(struct room),0);
     stzcpy(rm->owner,"Sysop",USERSIZ);
     rm->flags=CANGOTO;
     if (private) {
          rm->flags|=KNOCKABLE;
     }
     strcpy(rm->deskey,anxstgopt(KEYDESC));
     if (private && !lock_private) {
          strcpy(rm->entkey,anxstgopt(KEYENTPV));
     }
     else {
          strcpy(rm->entkey,anxstgopt(KEYENTER));
     }
     strcpy(rm->invkey,anxstgopt(private ? KEYINVPV : KEYINVIT));
     strcpy(rm->givkey,anxstgopt(KEYGIVEK));
     strcpy(rm->prvkey,anxstgopt(KEYPRVCY));
     strcpy(rm->knokey,anxstgopt(KEYKNOCK));
     strcpy(rm->conkey,anxstgopt(KEYCONN));
     strcpy(rm->types,anxstgopt(DEFTYPES));
     rstmbk();
}

/* The first room. */
USHORT
new_lobby(VOID)
{
     struct room *rm;

     rm=(struct room *)vdaptr;
     setmbk(hotel_mb);
     setmem(vdaptr,sizeof(struct room),0);
     default_room(rm,0);
     rm->number=1;
     stzcpy(rm->owner,"Sysop",USERSIZ);
     stzcpy(rm->name,"Lobby",NAMSIZ);
     strcpy(rm->desc,"This is the lobby for the Hotel Annexia.");
     rm->entkey[0]='\0';
     dfaSetBlk(room_db);
     dfaInsertV(vdaptr,sizeof(struct room));
     dfaRstBlk();
     shocst("Hotel: created lobby","(%d. %s)",rm->number,rm->name);
     return(rm->number);
}

/* A private room for a user, 0=no. */
USHORT
new_private(
CHAR *userid)
{
     INT tries;
     INT first;
     CHAR name[NAMSIZ];
     struct room *rm;
     UINT n;
     INT number;
     INT i;

     rm=(struct room *)vdaptr;
     tries=0;
     first=numopt(PRVROOMF,2,32667);
     n=numopt(PRVROOML,first+1,32767);
     n-=first;
     sprintf(name,private_name,userid);
     i=room_number(name,0);
     if (i != 0) {
          return(i);
     }
     number=abs(now())%n;
     while (1) {
          rm->number=number+first;
          if (!dfaAcqEQ(NULL,rm,0)) {
               break;
          }
          if (tries < 100) {
               number=(number*37+1)%n;
          }
          else {
               number=(number+1)%n;
          }
          if (++tries >= n-1) {
               shocst("HOTEL OUT OF PRIVATE ROOMS","%s didn't get one.",userid);
               return(0);
          }
     }
     setmem(vdaptr,sizeof(struct room),0);
     default_room(rm,1);
     rm->number=number+first;
     stzcpy(rm->owner,userid,USERSIZ);
     sprintf(rm->name,private_name,userid);
     for (i=0 ; i < NEXIT ; i++) {
          rm->exits[i]=numopt(PRVRMC0+i,0,32767);
     }
     dfaSetBlk(room_db);
     dfaInsertV(vdaptr,sizeof(struct room));
     dfaRstBlk();
     shocst("Hotel: created private room","(%d. %s)",rm->number,rm->name);
     return(rm->number);
}

/* Mark the start of the Hotel region routines. */
VOID EXPORT
region_funcs(VOID)
{
}

/* Load the Hotel's region table from its database. */
VOID
load_regions(VOID)
{
     INT i;

     i=-1;
     dfaSetBlk(user_db);
     sprintf(vdatmp,region_key,0);
     if (!dfaAcqEQ(vdatmp,vdatmp,0)) {
          setmem(vdatmp,sizeof(struct regrec),0);
          sprintf(vdatmp,region_key,0);
          strcpy(REGREC->region.name,"Hotel");
          REGREC->region.first=1;
          REGREC->region.last=32767;
          REGREC->region.flags=SEEOUT|SEEIN;
          strcpy(REGREC->region.yellkey,key_yell);
          dfaInsertV(vdatmp,sizeof(struct regrec));
     }
     do {
          if (!sameto("  region=",vdatmp)) {
               break;
          }
          i++;
          if (i == max_regions) {
               catastro("TOO MANY REGIONS - INCREASE MAXRGNS OPTION IN ANXHOTEL.MSG");
          }
          memcpy(&regions[i],&REGREC->region,sizeof(struct region));
     } while (dfaAcqGT(vdatmp,vdatmp,0));
}

/* Find its region and add-ons. */
VOID
init_room(
INT index)                         /*   -1=all rooms                       */
{
     struct room *rm;
     struct info *inf;
     INT i;

     if (index < 0) {
          for (i=0 ; i < max_rooms ; i++) {
               if (ROOM(i)->number != 0) {
                    init_room(i);
               }
          }
          return;
     }
     rm=ROOM(index);
     inf=&infos[index];
     for (i=max_regions-1 ; i > 0 ; i--) {
          if (regions[i].first <= rm->number && regions[i].last >= rm->number) {
               break;
          }
     }
     inf->region=i;
     inf->hooks=type_hooks(rm->types);
     inf->hooks|=type_hooks(regions[i].types);
     inf->hooks|=type_hooks(global_types);
}

/***************************************************************************
 *   Commands                                                              *
 ***************************************************************************/

VOID EXPORT
cmd1_funcs(VOID)
{
}

/* Check whether the guest can leave and process the departure. */
GBOOL
leave_hotel(VOID)
{
     if (guest->captured) {
          prfmsg(CAPTNOES);
          return(0);
     }
     if (inout_wait != 0 && (LONG)(lngtck-guest->inout) < inout_wait) {
          prfmsg(NOINOUTS);
          return(0);
     }
     guest->inout=lngtck;
     left_room(usrnum,NULL,OUTSIDE);
     usrptr->substt=0;
     guest->flags&=~INHOTEL;
     rstrxf();
     guest->flags&=~INHOTEL;
     return(1);
}

/* Move the caller through a directional exit from the current room. */
GBOOL
go_direction(
INT direction)
{
     if (info->exits[direction]&HOOKEXIT) {
          if (call_hooks(usrnum,HOTWAY,info->hooks,room->number,direction) == 1) {
               return(1);
          }
     }
     if (room->exits[direction] != 0) {
          move_user(usrnum,room->exits[direction],guest->room);
     }
     else {
          prfmsg(NOCONN);
     }
     return(1);
}

/* Go to the room of another user. */
GBOOL
cmd_join(
CHAR *name)
{
     HotelSetFindMask(NULL,0,0);
     if (find_users(name,FINDMASQ|FINDONE) == NULL) {
          return(1);
     }
     OTHER(LASTFOUND);
     if (othusn == usrnum) {
          prfmsg(JOINSELF);
          return(1);
     }
     if (!ISUSER(guests[othusn].invited,usrnum) && !ISMANAGER) {
          prfmsg(NOINVITE,guest_name(othusn,1));
          return(1);
     }
     if (!INROOM(othusn)) {
          prfmsg(JOINUNOR,guest_name(othusn,1));
          return(1);
     }
     if (!(guests[othusn].flags&MAYINVITE) && !ISMANAGER) {
          prfmsg(JOINUNOI,guest_name(othusn,1));
          return(1);
     }
     if (guests[othusn].room == guest->room) {
          prfmsg(JOINHERE);
          return(1);
     }
     prfmsg(JOINING,guest_name(othusn,1));
     move_user(usrnum,guests[othusn].room,guest->room);
     return(1);
}

/* Who is where? */
GBOOL
cmd_scan(VOID)
{
     INT number;
     INT how;
     struct region *region;
     SHORT told;
     INT i;
     INT j;
     struct room *rm;
     INT secs;

     prfmsg(SCANHEAD);
     for (i=0 ; i < max_regions ; i++) {
          region=&regions[i];
          if (region->last == 0) {
               continue;
          }
          told=FALSE;
          for (j=0 ; j < max_rooms ; j++) {
               rm=ROOM(j);
               if (rm->number == 0 || infos[j].region != i) {
                    continue;
               }
               if (HotelRoomHasType(rm->number,"ANON")) {
                    continue;
               }
               if (count_in_room(usrnum,rm) == 0 && !(INROOM(usrnum) && guest->room == rm->number && !(usrptr->flags&INVISB))) {
                    continue;
               }
               if (!told) {
                    prfmsg(SCANRGN,region->name);
                    told=TRUE;
               }
               if (!INROOM(usrnum)) {
                    how=SEEOUT|SEEIN;
               }
               else if (infos[j].region == info->region) {
                    how=SEEIN;
               }
               else {
                    how=SEEOUT;
               }
               if ((region->flags&how) == how) {
                    if (HotelRoomHasType(rm->number,"NONAME")) {
                         prfmsg(SCANNONM);
                    }
                    else {
                         prfmsg(SCANRNAM,rm->number,rm->name);
                    }
                    if (rm->desc[0] != '\0') {
                         HotelColorizeString(rm->desc,-1);
                         HotelReflowText(vdatmp,0);
                         prfmsg(SCANRDES,vdatmp);
                    }
               }
               if (HotelRoomHasType(rm->number,"MASQ")) {
                    prfmsg(SCANRMSQ);
                    continue;
               }
               for (othusn=0 ; othusn < nterms ; othusn++) {
                    OTHER(othusn);
                    if (!CANSEE) {
                         continue;
                    }
                    if (INROOM(othusn) && guests[othusn].room == rm->number) {
                         number=(!ISUSER(guests[othusn].knows,usrnum) ? SCANUFRG : SCANUSER);
                         prfmsg(number,uacoff(othusn)->userid);
                         secs=lngtck-guests[othusn].active;
                         if (sleep_secs > 0 && secs > sleep_secs) {
                              prfmsg(SCANASLP,secs/60,secs%60);
                         }
                         if (ISUSER(guest->invited,othusn)) {
                              if (ISUSER(guests[othusn].invited,usrnum)) {
                                   prfmsg(SCANBINV);
                              }
                              else {
                                   prfmsg(SCANUINV);
                              }
                         }
                         else if (ISUSER(guests[othusn].invited,usrnum)) {
                              prfmsg(SCANTINV);
                         }
                         prfmsg(SCANUTRL);
                    }
               }
          }
     }
     prfmsg(SCANTAIL);
     return(1);
}

/* Everything, for staff. */
GBOOL
cmd_mscan(VOID)
{
     struct region *region;
     SHORT told;
     INT i;
     INT j;
     struct room *rm;
     INT user;

     prfmsg(MSCNHEAD);
     for (i=0 ; i < max_regions ; i++) {
          region=&regions[i];
          if (region->last == 0) {
               continue;
          }
          told=FALSE;
          for (j=0 ; j < max_rooms ; j++) {
               rm=ROOM(j);
               if (rm->number == 0 || infos[j].region != i) {
                    continue;
               }
               for (user=0 ; user < nterms ; user++) {
                    OTHER(user);
                    if (!CANSEE) {
                         continue;
                    }
                    if (INROOM(othusn) && guests[othusn].room == rm->number) {
                         break;
                    }
               }
               if (user == nterms) {
                    continue;
               }
               if (!told) {
                    prfmsg(MSCNRGN,region->name);
                    told=TRUE;
               }
               if (HotelRoomHasType(rm->number,"NONAME")) {
                    prfmsg(MSCNHNAM,rm->number,rm->name);
               }
               else {
                    prfmsg(MSCNRNAM,rm->number,rm->name);
               }
               if (rm->desc[0] != '\0') {
                    HotelColorizeString(rm->desc,-1);
                    HotelReflowText(vdatmp,0);
                    prfmsg(SCANRDES,vdatmp);
               }
               for (user=0 ; user < nterms ; user++) {
                    OTHER(user);
                    if (!CANSEE) {
                         continue;
                    }
                    if (INROOM(othusn) && guests[othusn].room == rm->number) {
                         prfmsg(MSCNUSER,guest_name(othusn,-1),othuap->userid);
                    }
               }
          }
     }
     prfmsg(MSCNTAIL);
     return(1);
}

/* List the room keys available to the caller. */
GBOOL
cmd_showkeys(VOID)
{
     INT i;

     if (!(guest->flags&MAYGIVE)) {
          prfmsg(CMDDENY);
          return(1);
     }
     for (i=0 ; i < NHOLDER ; i++) {
          if (room->holders[i][0] != '\0') {
               break;
          }
     }
     if (i == NHOLDER) {
          prfmsg(SHWKNONE);
          return(1);
     }
     prfmsg(SHWKHEAD);
     for (i=0 ; i < NHOLDER ; i++) {
          if (room->holders[i][0] != '\0') {
               prfmsg(SHWKHLDR,room->holders[i]);
          }
     }
     prfmsg(SHWKTAIL);
     return(1);
}

/* What only some users in the room hear. */
VOID
cmd_whisper(
CHAR *text)
{
     CHAR *whole;
     INT n;
     INT i;

     whole=text;
     if (usrptr->flags&INVISB && !hasmkey(KEYINVIS)) {
          prfmsg(YOUINVIS);
          return;
     }
     if (*text == whisper_prefix) { /* to the same users again             */
          vdatmp[0]='\0';
          if (guest->whispall&EVERYONE) {
               strcat(vdatmp,"all");
          }
          else {
               if (guest->whispall&ALLBUT) {
                    strcat(vdatmp,"except ");
               }
               n=0;
               for (i=0 ; i < NAGAIN ; i++) {
                    if (guest->whisper[i] != 0) {
                         if (n != 0) {
                              strcat(vdatmp,"+");
                         }
                         strcat(vdatmp,guest_name(guest->whisper[i]-1,1));
                         n++;
                    }
               }
               if (n == 0) {
                    prfmsg(NOREWHIS);
                    return;
               }
          }
          strcat(vdatmp,":");
          text++;
          strcat(vdatmp,text);
          HotelCopyAnsi(input,vdatmp,INPSIZ);
          text=input;
     }
     HotelSetFindMask(NULL,0,2);
     text=find_users(text,FINDMASQ|FINDQUIET);
     if (find_all&EVERYONE) {
          prfmsg(WHISNOAL);
          outprf(usrnum);
          return;
     }
     if (text == NULL) {
          if (!hasmkey(KEYPAGE)) {
               prfmsg(UIDNOMAT);
               outprf(usrnum);
               return;
          }
          prfmsg(WHISPAGE);
          outprf(usrnum);
          cmd_page(whole);
     }
     for (n=0,i=LASTFOUND ; i >= 0 && n < NAGAIN ; i=HotelNextMask(found,i)) {
          guest->whisper[n]=i+1;
          n++;
     }
     for ( ; n < NAGAIN ; n++) {
          guest->whisper[n]=0;
     }
     guest->whispall=find_all;
     if (text != NULL) {
          prfmlt(USERWHIS,guest_name(usrnum,1),text);
          HotelOutput(0);
          prfmsg(USENTWHS,guest_name(-1,1));
          prompt=TRUE;
     }
}

/* Say something to some users. */
VOID
cmd_direct(
CHAR *text)
{
     CHAR *whole;
     INT n;
     INT i;

     whole=text;
     if (usrptr->flags&INVISB && !hasmkey(KEYINVIS)) {
          prfmsg(YOUINVIS);
          return;
     }
     if (text != input && *text == direct_prefix) {
          vdatmp[0]='\0';
          if (guest->dirall&EVERYONE) {
               strcat(vdatmp,"all ");
          }
          else {
               if (guest->dirall&ALLBUT) {
                    strcat(vdatmp,"except ");
               }
               n=0;
               for (i=0 ; i < NAGAIN ; i++) {
                    if (guest->direct[i] != 0) {
                         if (n != 0) {
                              strcat(vdatmp,"+");
                         }
                         strcat(vdatmp,guest_name(guest->direct[i]-1,1));
                         n++;
                    }
               }
               if (n == 0) {
                    prfmsg(NOREDIRT);
                    return;
               }
          }
          strcat(vdatmp,":");
          text++;
          strcat(vdatmp,text);
          HotelCopyAnsi(input,vdatmp,INPSIZ);
          text=input;
     }
     HotelSetFindMask(NULL,0,2);
     text=find_users(text,FINDMASQ|FINDQUIET);
     if (text == NULL) {
          if (!hasmkey(KEYPAGE)) {
               prfmsg(UIDNOMAT);
               outprf(usrnum);
               return;
          }
          prfmsg(DIRTPAGE);
          outprf(usrnum);
          cmd_page(whole);
     }
     for (n=0,i=LASTFOUND ; i >= 0 && n < NAGAIN ; i=HotelNextMask(found,i)) {
          guest->direct[n]=i+1;
          n++;
     }
     for ( ; n < NAGAIN ; n++) {
          guest->direct[n]=0;
     }
     guest->dirall=find_all;
     if (text != NULL) {
          prfmlt(USERDIRT,guest_name(usrnum,1),color_code(opts->color),text);
          HotelOutput(48);
          prfmlt(USERDIRO,guest_name(usrnum,1),guest_name(-1,1),color_code(opts->color),text);
          HotelOutput(49);
          if (!(opts->flags&SEEOWN)) {
               prfmsg(USENTDIR,guest_name(-1,1));
               prompt=TRUE;
          }
     }
}

/* Don't hear a user, or again. */
GBOOL
cmd_forget(
CHAR *name,
SHORT forget)
{
     HotelSetFindMask(NULL,0,0);
     if (find_users(name,FINDFORG|FINDMASQ|FINDONE) == NULL) {
          return(1);
     }
     OTHER(LASTFOUND);
     if (othusn == usrnum) {
          prfmsg(forget ? FORGSELF : RMBRSELF);
          return(1);
     }
     if (forget) {
          DELUSER(guests[othusn].knows,usrnum);
          prfmsg(FORGUSER,guest_name(othusn,1));
     }
     else {
          ADDUSER(guests[othusn].knows,usrnum);
          prfmsg(RMBRUSER,guest_name(othusn,1));
     }
     return(1);
}

/* Grant or withdraw a user's invitation to the current room. */
VOID
cmd_invite(
CHAR *name,
SHORT invite)                      /*   0=no longer                        */
{
     INT how;
     INT seen;

     how=FINDONE;
     if (!(guest->flags&MAYINVITE)) {
          prfmsg(INVNOTHR);
          return;
     }
     if (!invite) {
          how|=FINDFORG;
     }
     HotelSetFindMask(NULL,0,0);
     if (find_users(name,how) == NULL) {
          return;
     }
     OTHER(LASTFOUND);
     if (othusn == usrnum) {
          prfmsg(invite ? INVITSLF : UNINVSLF);
          return;
     }
     if (invite) {
          ADDUSER(guest->invited,othusn);
          prfmlt(INVITANN,usaptr->userid);
          seen=injoth();
          clrmlt();
          prfmsg(INVITUSR,uacoff(othusn)->userid);
          if (!seen) {
               prfmsg(RCPNOSEE);
          }
     }
     else {
          DELUSER(guest->invited,othusn);
          prfmlt(UNINVANN,usaptr->userid);
          seen=injoth();
          clrmlt();
          prfmsg(UNINVUSR,guest_name(othusn,1));
          if (!seen) {
               prfmsg(RCPNOSEE);
          }
          outprf(usrnum);
          if (is_there(othusn,guest->room)) {
               check_rights(othusn,room,1);
          }
     }
}

/* Short description of the room. */
GBOOL
cmd_describe(
CHAR *text)
{
     if (!(guest->flags&MAYDESC)) {
          prfmsg(CMDDENY);
          return(1);
     }
     HotelUnColorizeString(text);
     stzcpy(room->desc,text,DESCSIZ);
     save_room(room,0);
     if (strlen(text) >= DESCSIZ) {
          prfmsg(DESCTRUN);
     }
     else {
          prfmsg(*text != '\0' ? DESCCHGD : DESCERAS);
     }
     return(1);
}

/* Edit the long one. */
GBOOL
cmd_longdesc(VOID)
{
     if (!(guest->flags&MAYDESC)) {
          prfmsg(CMDDENY);
          return(1);
     }
     setmem(vdaptr,sizeof(struct descrec),0);
     if (room->flags&LONGDESC) {
          dfaSetBlk(user_db);
          sprintf(vdaptr," %05d=description ",room->number);
          dfaGetEQ(vdaptr,vdaptr,0);
          dfaRstBlk();
     }
     goes_away(usrnum,NULL);
     usrptr->substt=2;
     sprintf(vdaptr+2040,"LONGDESC for %d. %s",room->number,room->name);
     vdaptr[2118]='\0';
     guest->flags|=EDITING;
     bgncnc();
     cncall();
     (*bgnedt)(TEXTSIZ,((struct descrec *)vdaptr)->text,78,vdaptr+2040,desc_done,64);
     return(1);
}

/* Remove the room's stored long description. */
GBOOL
clear_longdesc(VOID)
{
     if (!(guest->flags&MAYDESC)) {
          prfmsg(CMDDENY);
          return(1);
     }
     dfaSetBlk(user_db);
     sprintf(vdaptr," %05d=description ",room->number);
     if (dfaAcqEQ(NULL,vdaptr,0)) {
          dfaDelete();
     }
     dfaRstBlk();
     room->flags&=~LONGDESC;
     save_room(room,0);
     prfmsg(DESCERAS);
     return(1);
}

/* Handle a request to move directly to a named or numbered room. */
VOID
cmd_goto(
CHAR *name)
{
     INT i;

     if (HotelRoomHasType(room->number,"NOGOFROM")) {
          prfmsg(NOGOFROM);
          return;
     }
     i=load_room(name,0);
     if (i >= 0) {
          if (HotelRoomHasType(ROOM(i)->number,"NOGOTO") && !ISMANAGER) {
               prfmsg(NOTELPRT);
               return;
          }
          move_user(usrnum,ROOM(i)->number,guest->room);
     }
}

/* Give or take a user's key to the current room. */
GBOOL
cmd_givekey(
CHAR *name,
SHORT give)                        /*   0=take it                          */
{
     INT seen;
     INT i;

     if (!(guest->flags&MAYGIVE)) {
          prfmsg(CMDDENY);
          return(1);
     }
     if (give) {
          for (i=0 ; i < NHOLDER ; i++) {
               if (sameto(name,room->holders[i])) {
                    prfmsg(HASKEYNW,room->holders[i]);
                    return(1);
               }
          }
          for (i=0 ; i < NHOLDER ; i++) {
               if (room->holders[i][0] == '\0') {
                    break;
               }
          }
          if (i == NHOLDER) {
               prfmsg(NOKEYLFT);
               return(1);
          }
          HotelSetFindMask(NULL,0,0);
          if (find_users(name,FINDONE) == NULL) {
               return(1);
          }
          OTHER(LASTFOUND);
          if (usrnum == othusn) {
               prfmsg(GIVEKSLF);
               return(1);
          }
          stzcpy(room->holders[i],uacoff(othusn)->userid,USERSIZ);
          save_room(room,0);
          prfmlt(KEYGIVEN,usaptr->userid,room->name);
          seen=injoth();
          clrmlt();
          prfmsg(GAVEKEY,room->holders[i]);
          if (!seen) {
               prfmsg(RCPNOSEE);
          }
          return(1);
     }
     for (i=0 ; i < NHOLDER ; i++) {
          if (sameto(name,room->holders[i])) {
               break;
          }
     }
     if (i == NHOLDER) {
          prfmsg(NOHASKEY,name);
          return(1);
     }
     HotelSetFindMask(NULL,0,0);
     if (find_users(name,FINDFORG|FINDONE|FINDQUIET) != NULL) {
          OTHER(LASTFOUND);
          prfmlt(KEYGONE,usaptr->userid,room->name);
          seen=injoth();
          clrmlt();
     }
     prfmsg(TOOKKEY,room->holders[i]);
     if (!seen) {                  /* Original: not set if not found       */
          prfmsg(RCPNOSEE);
     }
     room->holders[i][0]='\0';
     save_room(room,1);
     return(1);
}

/* Create a new shared Hotel room. */
VOID
cmd_newroom(VOID)
{
     USHORT number;
     CHAR *name;
     struct room *rm;

     rm=(struct room *)vdaptr;
     number=atoi(margv[1]);
     if (number == 0 || margc < 3) {
          prfmsg(HELPNWRM);
          return;
     }
     name=margv[2];
     rstrin();
     if (strlen(name) > NAMSIZ) {
          name[NAMSIZ-1]='\0';
          prfmsg(RNAMLONG,name);
          return;
     }
     if (is_number(name)) {
          prfmsg(RNAMNUMB);
          return;
     }
     dfaSetBlk(room_db);
     if (dfaQueryEQ(&number,0)) {
          prfmsg(RNOINUSE);
          dfaRstBlk();
          return;
     }
     stzcpy(rm->name,name,NAMSIZ);
     if (dfaQueryEQ(rm->name,1)) {
          prfmsg(RNMINUSE);
          dfaRstBlk();
          return;
     }
     setmem(vdaptr,sizeof(struct room),0);
     default_room(rm,0);
     rm->number=number;
     stzcpy(rm->owner,usaptr->userid,USERSIZ);
     stzcpy(rm->name,name,NAMSIZ);
     dfaInsertV(vdaptr,sizeof(struct room));
     dfaRstBlk();
     shocst("Hotel: created room","(%d. %s)",rm->number,rm->name);
     prfmsg(RMCREATD);
}

/* New private room for a user. */
GBOOL
cmd_newproom(
CHAR *userid)
{
     INT i;

     dfaSetBlk(user_db);
     i=dfaAcqEQ(vdatmp,userid,0);
     dfaRstBlk();
     if (!i) {
          prfmsg(NEWPRNOU,userid);
          return(1);
     }
     stzcpy(userid,vdatmp,USERSIZ);
     HotelSetFindMask(NULL,0,0);
     if (find_users(userid,FINDFORG|FINDONE) != NULL) {
          OTHER(LASTFOUND);
     }
     else {
          othusn=-1;
     }
     i=new_private(userid);
     if (othusn >= 0) {
          OPTIONS(othusn)->starroom=i;
          save_options(othusn);
          prfmlt(NEWPROTH,usaptr->userid);
          injoth();
          clrprf();
     }
     else {
          dfaSetBlk(user_db);
          dfaGetEQ(vdatmp,userid,0);
          ((struct userrec *)vdatmp)->options.starroom=i;
          dfaUpdateV(vdatmp,sizeof(struct userrec));
          dfaRstBlk();
     }
     prfmsg(NEWPROOM,i,userid);
     return(1);
}

/* Connect an exit from the current room to the requested destination. */
GBOOL
cmd_connect(
SHORT connect)                     /*   0=disconnect                       */
{
     INT exit; /* Direction whose connection will change. */
     INT i;
     struct room *rm; /* Room resolved as the target of the connection. */
     CHAR *name;

     if (!(guest->flags&MAYCONN)) {
          prfmsg(CMDDENY);
          return(1);
     }
     exit=HotelParseDirection(margv[1]);
     if (exit < 0) {
          prfmsg(INVALDIR);
          return(1);
     }
     if (!connect) {
          room->exits[exit]=0;
          save_room(room,0);
          prfmsg(RMDISCON,dirnames[exit]);
          return(1);
     }
     if (margc < 3) {
          prfmsg(HELPCONN);
          return(1);
     }
     name=margv[2];
     rstrin();
     i=load_room(name,0);
     if (i < 0) {
          return(1);
     }
     rm=ROOM(i);
     if (room->number == rm->number) {
          prfmsg(CONNSAME);
          return(1);
     }
     if (HotelRoomHasType(rm->number,"NONAME") && !ISMANAGER) {
          prfmsg(CONNNONM);
          return(1);
     }
     if (HotelRoomHasType(rm->number,"NOGOTO") && !ISMANAGER) {
          prfmsg(CONNNOTP);
          return(1);
     }
     room->exits[exit]=rm->number;
     save_room(room,0);
     prfmsg(RMCONN,room_name(rm->number,0),dirnames[exit]);
     return(1);
}

/* Next room of the directory. */
SHORT
dir_cycle(
SHORT stop)
{
     struct room *rm;
     USHORT flags;

     rm=(struct room *)vdaptr;
     setmbk(hotel_mb);
     switch_user(usrnum);
     if (stop) {
          prfmsg(DIRTAIL);
          prfmsg(DIRABORT);
          rstmbk();
          outprf(usrnum);
          HotelCaptureCycles(NULL);
          HotelPrintPrompt();
          return(1);
     }
     guest->spinner=(guest->spinner+1)%4;
     prf(spinner[guest->spinner]);
     outprf(usrnum);
     dfaSetBlk(room_db);
     if (dfaAcqGE(vdaptr,guest->dirname,guest->dirkey)) {
          memcpy(guest->dirname,room_db->key,NAMSIZ);
          if (HotelRoomHasType(rm->number,"NONAME")) {
               if (ISMANAGER) {
                    sprintf(vdatmp,"%s (hidden)",rm->name);
                    prfmsg(DIRHIDDN,rm->number,vdatmp);
                    outprf(usrnum);
               }
          }
          else {
               flags=rights(usrnum,rm);
               if (guest->flags&DIRKEYS) {
                    if (flags&HASKEY) {
                         prfmsg(flags&MAYENTER ? DIRROOMK : DIRROOMN,rm->number,rm->name);
                         outprf(usrnum);
                    }
               }
               else if (flags&MAYENTER) {
                    prfmsg(DIRROOMY,rm->number,rm->name);
                    outprf(usrnum);
               }
               else if (guest->flags&DIRALL) {
                    prfmsg(DIRROOMN,rm->number,rm->name);
                    outprf(usrnum);
               }
          }
          if (dfaQueryGT(guest->dirname,guest->dirkey)) {
               memcpy(guest->dirname,room_db->key,NAMSIZ);
               dfaRstBlk();
               rstmbk();
               return(1);
          }
     }
     dfaRstBlk();
     prfmsg(DIRTAIL);
     rstmbk();
     outprf(usrnum);
     HotelPrintPrompt();
     return(0);
}

/* List the rooms: "dir 100", "dir s",. */
GBOOL
cmd_dir(
SHORT all)                         /*   "dir keys"; also closed ones       */
{
     CHAR *cp;

     guest->dirkey=0;
     *(USHORT *)guest->dirname=1;
     guest->flags&=~(DIRKEYS|DIRALL);
     if (all) {
          guest->flags|=DIRALL;
     }
     if (margc != 1) {
          if (sameas(margv[1],"keys")) {
               guest->flags|=DIRKEYS|DIRALL;
          }
          else {
               for (cp=margv[1] ; *cp != '\0' ; cp++) {
                    if (!isdigit(*cp)) {
                         break;
                    }
               }
               if (*cp != '\0') {
                    guest->dirkey=1;
                    stzcpy(guest->dirname,margv[1],NAMSIZ);
               }
               else {
                    guest->dirkey=0;
                    *(USHORT *)guest->dirname=atoi(margv[1]);
               }
          }
     }
     if (guest->flags&DIRKEYS) {
          prfmsg(DIRHEADK);
     }
     else if (guest->dirkey == 0) {
          prfmsg(DIRHEADN,*(USHORT *)guest->dirname);
     }
     else {
          prfmsg(DIRHEADA,guest->dirname);
     }
     HotelCaptureCycles(dir_cycle);
     HotelDontPrintPrompt();
     return(1);
}

/* Dispatch the Hotel editing command. */
GBOOL
cmd_edit(VOID)
{
     goes_away(usrnum,NULL);
     edit_options();
     return(1);
}

/* Restrict a named user's access to the current room for a specified
 * time. */
GBOOL
cmd_banish(VOID)
{
     LONG until; /* Expiry time for the room ban. */
     CHAR *name;
     INT seen;
     INT secs; /* Requested duration of the ban in seconds. */

     secs=atoi(margv[1]);
     if (secs <= 0 || margc < 3) {
          prfmsg(HELPBANI);
          return(1);
     }
     name=margv[2];
     rstrin();
     HotelSetFindMask(NULL,0,0);
     if (find_users(name,FINDFORG|FINDMASQ|FINDONE) == NULL) {
          return(1);
     }
     OTHER(LASTFOUND);
     until=time(NULL)+secs;
     OPTIONS(othusn)->banned=until;
     OPTIONS(othusn)->bandate=start_date;
     OPTIONS(othusn)->bantime=start_time;
     save_options(othusn);
     if (ISIN(othusn)) {
          othusp->substt=4;
     }
     prfmlt(BANSHYOU,usaptr->userid,l2as(secs));
     seen=injoth();
     clrmlt();
     prfmlt(BANSHUSR,guest_name(usrnum,1),guest_name(othusn,1));
     HotelRoomOutput(guest->room,usrnum);
     prfmsg(BANSHYES,guest_name(othusn,1));
     if (!seen) {
          prfmsg(RCPNOSEE);
     }
     shocst("HOTEL USER BANISHED","%s banished %s for %s secs",usaptr->userid,uacoff(othusn)->userid,l2as(secs));
     return(1);
}

/* Restore a user's access to the current room. */
GBOOL
cmd_unbanish(VOID)
{
     CHAR *name;
     INT seen;

     name=margv[1];
     rstrin();
     HotelSetFindMask(NULL,0,0);
     if (find_users(name,FINDFORG|FINDMASQ|FINDONE) == NULL) {
          return(1);
     }
     OTHER(LASTFOUND);
     OPTIONS(othusn)->banned=0;
     OPTIONS(othusn)->bandate=0;
     OPTIONS(othusn)->bantime=0;
     save_options(othusn);
     prfmlt(UNBANSHU,usaptr->userid);
     seen=injoth();
     clrmlt();
     prfmsg(UNBANSHY,guest_name(othusn,1));
     if (!seen) {
          prfmsg(RCPNOSEE);
     }
     shocst("HOTEL USER UNBANISHED","%s unbanished %s",usaptr->userid,uacoff(othusn)->userid);
     return(1);
}

/* Handle the command to remove a Hotel room. */
VOID
cmd_destroy(
CHAR *name)
{
     INT i;

     i=load_room(name,0);
     if (i >= 0) {
          if (delete_room(ROOM(i))) {
               prfmsg(DSTRSUCC);
          }
     }
}

/* Write the next room to the file. */
SHORT
export_cycle(
SHORT stop)
{
     USHORT number;
     struct room *rm;
     CHAR *cp;
     INT i;

     rm=(struct room *)vdaptr;
     setmbk(hotel_mb);
     switch_user(usrnum);
     if (stop) {
          prfmsg(EXPTABRT);
          rstmbk();
          outprf(usrnum);
          fclose(export_file);
          export_file=NULL;
          HotelCaptureCycles(NULL);
          HotelPrintPrompt();
          return(1);
     }
     dfaSetBlk(room_db);
     number=guest->dirkey;
     if (dfaAcqGE(vdaptr,&number,0)) {
          guest->dirkey=number=rm->number;
          prfmsg(EXPTPROG,rm->number,rm->name);
          outprf(usrnum);
          fprintf(export_file,"Room %d\n",rm->number);
          fprintf(export_file,"    name   %s\n",rm->name);
          fprintf(export_file,"    owner  %s\n",rm->owner);
          fprintf(export_file,"    flagsB %s\n",l2as(rm->flags));
          fprintf(export_file,"    desc   %s\n",rm->desc);
          fprintf(export_file,"    types  %s\n",rm->types);
          fprintf(export_file,"    Kdesc  %s\n",rm->deskey);
          fprintf(export_file,"    Kenter %s\n",rm->entkey);
          fprintf(export_file,"    Kinvit %s\n",rm->invkey);
          fprintf(export_file,"    Kgivek %s\n",rm->givkey);
          fprintf(export_file,"    Kpriva %s\n",rm->prvkey);
          fprintf(export_file,"    Kknock %s\n",rm->knokey);
          fprintf(export_file,"    Kconn  %s\n",rm->conkey);
          fprintf(export_file,"    Connections");
          for (i=0 ; i < NEXIT ; i++) {
               fprintf(export_file," %d",rm->exits[i]);
          }
          fprintf(export_file,"\n");
          fprintf(export_file,"    Keyholders\n");
          for (i=0 ; i < NHOLDER ; i++) {
               if (rm->holders[i][0] != '\0') {
                    fprintf(export_file,"    KH     %s\n",rm->holders[i]);
               }
          }
          if (rm->flags&LONGDESC) {
               dfaSetBlk(user_db);
               sprintf(vdaptr," %05d=description ",rm->number);
               if (dfaAcqEQ(vdaptr,vdaptr,0)) {
                    for (cp=((struct descrec *)vdaptr)->text ; *cp != '\0' ; cp++) {
                         if (*cp == '\r') {
                              *cp='\n';
                         }
                    }
                    fprintf(export_file,"    BEGIN LONG DESCRIPTION\n");
                    fprintf(export_file,"%s\n",((struct descrec *)vdaptr)->text+1);
                    fprintf(export_file,"    END LONG DESCRIPTION\n");
               }
               dfaRstBlk();
          }
          call_hooks(-1,HOTEXPORT,EVERYROOM,number,0);
          fprintf(export_file,"    END ROOM\n");
          if (dfaQueryGT(&number,0)) {
               guest->dirkey=*(USHORT *)room_db->key;
               dfaRstBlk();
               rstmbk();
               return(1);
          }
     }
     fclose(export_file);
     export_file=NULL;
     dfaRstBlk();
     prfmsg(EXPTDONE);
     rstmbk();
     outprf(usrnum);
     HotelPrintPrompt();
     return(0);
}

/* Write all rooms to a text file. */
GBOOL
cmd_export(VOID)
{
     CHAR *name;

     name=export_name;
     if (export_file != NULL) {
          prfmsg(EXPTUSED);
          return(1);
     }
     if (margc > 1) {
          name=margv[1];
     }
     export_file=fopen(name,"wt");
     if (export_file == NULL) {
          prfmsg(EXPTNOPN,name);
          return(1);
     }
     guest->dirkey=1;
     prfmsg(EXPTBEGN,name);
     fprintf(export_file,"; HOTELeconference room export file\n");
     HotelCaptureCycles(export_cycle);
     HotelDontPrintPrompt();
     return(1);
}

/* Read the next room from the file. */
SHORT
import_cycle(
SHORT stop)
{
     INT nholder;
     struct room *rm=NULL;
     SHORT longdesc=FALSE;
     SHORT skip=FALSE;
     SHORT old=FALSE;
     INT number;
     CHAR *cp;
     INT i;

     setmbk(hotel_mb);
     switch_user(usrnum);
     if (stop) {
          prfmsg(IMPTABRT);
          rstmbk();
          outprf(usrnum);
          fclose(export_file);
          export_file=NULL;
          free(import_room);
          HotelCaptureCycles(NULL);
          HotelPrintPrompt();
          return(1);
     }
     while (fgets(vdatmp,512,export_file) != NULL) {
          if (sameto("    END ROOM",vdatmp)) {
               if (skip) {
                    prfmsg(IMPTIGNO,rm->number,rm->name);
               }
               else {
                    if (old) {
                         convert_flags(rm);
                    }
                    save_room(rm,1);
                    prfmsg(IMPTPROG,rm->number,rm->name);
               }
               outprf(usrnum);
               rstmbk();
               return(1);
          }
          if (longdesc) {
               if (sameto("    END LONG DESCRIPTION",vdatmp)) {
                    longdesc=FALSE;
                    for (cp=DESCREC->text ; *cp != '\0' ; cp++) {
                         if (*cp == '\n') {
                              *cp='\r';
                         }
                    }
                    cp--;
                    *cp='\0';
                    if (skip) {
                         continue;
                    }
                    DESCREC->flags|=TEXTVARS;
                    DESCREC->flags|=TEXTFILES;
                    dfaSetBlk(user_db);
                    sprintf(vdaptr," %05d=description ",rm->number);
                    if (strlen(DESCREC->text) != 0) {
                         DESCREC->start=OFFSET(descrec,text);
                         if (dfaAcqEQ(NULL,vdaptr,0)) {
                              dfaUpdateV(vdaptr,strlen(DESCREC->text)+DESCREC->start+1);
                         }
                         else {
                              setmem(vdaptr,USERSIZ,0);
                              sprintf(vdaptr," %05d=description ",rm->number);
                              dfaInsertV(vdaptr,strlen(DESCREC->text)+DESCREC->start+1);
                         }
                         rm->flags|=LONGDESC;
                    }
                    else {
                         if (dfaAcqEQ(NULL,vdaptr,0)) {
                              dfaDelete();
                         }
                         rm->flags&=~LONGDESC;
                    }
                    dfaRstBlk();
               }
               else {
                    strcat(DESCREC->text,vdatmp);
               }
               continue;
          }
          i=strlen(vdatmp)-1;
          setmem(vdatmp+i,512-i,0);
          if (vdatmp[0] == ';') {
               continue;
          }
          if (sameto("Room",vdatmp)) {
               setmem(import_room,sizeof(struct room),0);
               nholder=0;
               number=atoi(vdatmp+5);
               if (!import_over && room_name(number,0) != NULL) {
                    skip=TRUE;
                    rm=import_room;
                    rm->number=number;
                    continue;
               }
               for (i=0 ; i < max_rooms ; i++) {
                    if (number == ROOM(i)->number) {
                         break;
                    }
               }
               if (i == max_rooms) {
                    rm=import_room;
               }
               else {
                    rm=ROOM(i);
               }
               rm->number=number;
          }
          else if (sameto("    name",vdatmp)) {
               stzcpy(rm->name,vdatmp+11,NAMSIZ);
          }
          else if (sameto("    owner",vdatmp)) {
               stzcpy(rm->owner,vdatmp+11,USERSIZ);
          }
          else if (sameto("    flagsB",vdatmp)) {
               rm->flags=atol(vdatmp+11)&~LONGDESC;
               old=FALSE;
          }
          else if (sameto("    flags",vdatmp)) {
               rm->flags=atol(vdatmp+11)&~LONGDESC;
               old=TRUE;
          }
          else if (sameto("    desc",vdatmp)) {
               stzcpy(rm->desc,vdatmp+11,DESCSIZ);
          }
          else if (sameto("    types",vdatmp)) {
               stzcpy(rm->types,vdatmp+11,TYPESIZ);
          }
          else if (sameto("    Kdesc",vdatmp)) {
               stzcpy(rm->deskey,vdatmp+11,KEYSIZ);
          }
          else if (sameto("    Kenter",vdatmp)) {
               stzcpy(rm->entkey,vdatmp+11,KEYSIZ);
          }
          else if (sameto("    Kinvit",vdatmp)) {
               stzcpy(rm->invkey,vdatmp+11,KEYSIZ);
          }
          else if (sameto("    Kgivek",vdatmp)) {
               stzcpy(rm->givkey,vdatmp+11,KEYSIZ);
          }
          else if (sameto("    Kpriva",vdatmp)) {
               stzcpy(rm->prvkey,vdatmp+11,KEYSIZ);
          }
          else if (sameto("    Kknock",vdatmp)) {
               stzcpy(rm->knokey,vdatmp+11,KEYSIZ);
          }
          else if (sameto("    Kconn",vdatmp)) {
               stzcpy(rm->conkey,vdatmp+11,KEYSIZ);
          }
          else {
               if (sameto("    Connections",vdatmp)) {
                    strtok(vdatmp," \t\r\n");
                    for (i=0 ; i < NEXIT ; i++) {
                         cp=strtok(NULL," \t\r\n");
                         rm->exits[i]=atoi(cp);
                    }
               }
               if (sameto("    KH",vdatmp)) {
                    stzcpy(rm->holders[nholder++],vdatmp+11,USERSIZ);
               }
               else if (sameto("    BEGIN LONG DESCRIPTION",vdatmp)) {
                    longdesc=TRUE;
                    setmem(vdaptr,sizeof(struct descrec),0);
                    DESCREC->text[0]='\n';
               }
               else if (sameto("    Add-On",vdatmp)) {
                    call_hooks(-1,HOTIMPORT,EVERYROOM,rm->number,(INT)(vdatmp+11));
               }
          }
     }
     fclose(export_file);
     export_file=NULL;
     free(import_room);
     prfmsg(IMPTDONE);
     rstmbk();
     outprf(usrnum);
     HotelPrintPrompt();
     return(0);
}

/* Start importing room definitions from a file. */
GBOOL
cmd_import(VOID)
{
     CHAR *name;

     name=export_name;
     if (export_file != NULL) {
          prfmsg(IMPTUSED);
          return(1);
     }
     import_over=FALSE;
     if (margc > 1) {
          if (sameto("/OVER",margv[1])) {
               import_over=TRUE;
               if (margc > 2) {
                    name=margv[2];
               }
          }
          else {
               name=margv[1];
          }
     }
     export_file=fopen(name,"rt");
     if (export_file == NULL) {
          prfmsg(IMPTNOPN,name);
          return(1);
     }
     import_room=(struct room *)alczer(sizeof(struct room));
     prfmsg(IMPTBEGN,name);
     HotelCaptureCycles(import_cycle);
     HotelDontPrintPrompt();
     return(1);
}

/* Find a visible guest and show their description. */
GBOOL
look_user(
CHAR *name)
{
     CHAR *cp;

     HotelSetFindMask(NULL,0,2);
     if (find_users(name,FINDMASQ|FINDONE|FINDQUIET) == NULL) {
          return(0);
     }
     OTHER(LASTFOUND);
     if (HotelRoomHasType(room->number,"ANON")) {
          prfmsg(LOOKDARK);
     }
     else if (HotelRoomHasType(room->number,"MASQ")) {
          cp=guest_name(othusn,1);
          prfmsg(LOOKMASQ,cp,cp);
     }
     else if (OPTIONS(othusn)->desc[0] != '\0') {
          HotelColorizeString(OPTIONS(othusn)->desc,-1);
          prfmsg(LOOKUSER,guest_name(othusn,1),vdatmp);
     }
     else {
          prfmsg(LOOKUSND,guest_name(othusn,1));
     }
     return(1);
}

/* At a user, into a room or direction. */
GBOOL
cmd_look(VOID)
{
     CHAR *name;
     INT i;
     INT access;
     USHORT number;
     struct room *rm;

     name=margv[1];
     if (is_number(name)) {
          i=9999;
          number=atoi(name);
     }
     else {
          i=HotelParseDirection(name);
          number=room->exits[i];
     }
     rstrin();
     if (i < 0 && look_user(name)) {
          return(1);
     }
     if (i < 0) {
          i=9999;
          number=room_number(name,0);
          if (number == 0) {
               prfmsg(LOOKWHER);
               return(1);
          }
     }
     if (i < 9999) {
          if (info->exits[i]&HOOKEXIT) {
               i|=0x10000;
               if (call_hooks(usrnum,HOTWAY,info->hooks,room->number,i) == 1) {
                    return(1);
               }
          }
          if (number == 0) {
               prfmsg(LOOKWALL);
               return(1);
          }
     }
     i=load_room(NULL,number);
     if (i < 0) {
          return(1);
     }
     rm=ROOM(i);
     access=rights(usrnum,rm);
     if (access&MAYENTER) {
          show_room(i,1);
     }
     else if (haskey(key_look)) {
          show_room(i,1);
     }
     else if (HotelRoomHasType(rm->number,"NONAME")) {
          prfmsg(LOOKDENY,"that room");
     }
     else {
          prfmsg(LOOKDENY,rm->name);
     }
     return(1);
}

/* Set or report the caller's Hotel manager mode. */
GBOOL
cmd_manager(VOID)
{
     if (margc != 1) {
          if (sameas(margv[1],"on")) {
               guest->flags|=MANAGER;
               shocst("HOTEL MANAGER MODE ON","User-ID: %s",usaptr->userid);
          }
          else if (sameas(margv[1],"off")) {
               guest->flags&=~MANAGER;
               shocst("HOTEL MANAGER MODE OFF","User-ID: %s",usaptr->userid);
          }
          else {
               prfmsg(HELPMNGR);
               return(1);
          }
     }
     prfmsg(ISMANAGER ? MNGRISON : MNGRISOF);
     check_rights(usrnum,room,1);
     return(1);
}

/* Drives the other sex out of the room. */
GBOOL
cmd_scream(VOID)
{
     CHAR sex;

     if (HotelRoomHasType(room->number,"SCREAMM")) {
          sex='M';
     }
     else if (HotelRoomHasType(room->number,"SCREAMF")) {
          sex='F';
     }
     else {
          prfmsg(SCRMNOSS);
          return(1);
     }
     if (usaptr->sex != sex) {
          prfmsg(SCRMWRSX);
          return(1);
     }
     prfmlt(SCRMTEXT,guest_name(usrnum,1),sex == 'M' ? "WOMEN" : "MEN");
     HotelRoomOutput(room->number,usrnum);
     for (othusn=0 ; othusn < nterms ; othusn++) {
          OTHER(othusn);
          if (!INROOM(othusn)) {
               continue;
          }
          if (guests[othusn].room != room->number) {
               continue;
          }
          if (uacoff(othusn)->sex == sex) {
               continue;
          }
          if (guests[othusn].flags&MANAGER) {
               continue;
          }
          prfmlt(SCRMUOUT);
          outmlt(othusn);
          guests[othusn].screamed=lngtck+scream_wait;
          move_user(othusn,1,room->number);
     }
     prfmsg(SCRMSUCC,sex == 'M' ? "women" : "men");
     return(1);
}

/* Types of the room. */
GBOOL
cmd_types(
SHORT add)                         /*   0=remove                           */
{
     INT i;

     for (i=1 ; i < margc ; i++) {
          strupr(margv[i]);
     }
     if (add) {
          for (i=1 ; i < margc ; i++) {
               if (HotelTypeInList(margv[i],room->types)) {
                    prfmsg(ADDTDUPL,margv[i]);
               }
               else {
                    if (room->types[0] != '\0') {
                         strcat(room->types," ");
                    }
                    strcat(room->types,margv[i]);
                    prfmsg(ADDTSUCC,margv[i]);
               }
          }
     }
     if (!add) {
          for (i=1 ; i < margc ; i++) {
               findkey(margv[i],room->types,1);
          }
     }
     save_room(room,0);
     init_room(info->index);
     return(1);
}

/* List the room types registered with the Hotel. */
GBOOL
cmd_showtypes(VOID)
{
     show_types();
     prfmsg(SHOWTYPE,global_types,regions[info->region].types,room->types);
     return(1);
}

/* List the games available through Hotel add-ons. */
GBOOL
cmd_games(VOID)
{
     struct hook *hook;
     INT i;

     prfmsg(GAMEHEAD);
     for (i=0,hook=hooks ; i < nhooks ; i++,hook++) {
          (*hook->rou)(HOTGAMES,0,NULL);
     }
     setmbk(hotel_mb);
     prfmsg(GAMETAIL);
     return(1);
}

/* Toggle the current room's deadbolt and announce the change. */
GBOOL
cmd_deadbolt(VOID)
{
     if (!(guest->flags&MAYGIVE)) {
          prfmsg(CMDDENY);
          return(1);
     }
     if (sameas(margv[1],"ON")) {
          room->flags|=DEADBOLT;
          prfmsg(DBLTON);
          outprf(usrnum);
          prfmlt(DBLTNTFY,guest_name(usrnum,1));
          HotelRoomOutput(guest->room,usrnum);
     }
     else if (sameas(margv[1],"OFF")) {
          room->flags&=~DEADBOLT;
          prfmsg(DBLTOFF);
     }
     else {
          prfmsg(HELPDBLT);
          return(1);
     }
     save_room(room,1);
     return(1);
}

/* Mark the start of the second group of Hotel command handlers
 * routines. */
VOID EXPORT
cmd2_funcs(VOID)
{
}

/* Set the current room's knock policy or knock at another room. */
GBOOL
cmd_knock(
CHAR *where)
{
     INT i;
     struct room *rm;

     if (sameas(where,"ON")) {
          if (guest->flags&MAYLOCK) {
               room->flags|=KNOCKABLE;
               prfmsg(KNOKON);
               return(1);
          }
          prfmsg(KNOKNOST);
          return(1);
     }
     if (sameas(where,"OFF")) {
          if (guest->flags&MAYLOCK) {
               room->flags&=~KNOCKABLE;
               prfmsg(KNOKOFF);
               return(1);
          }
          prfmsg(KNOKNOST);
          return(1);
     }
     if (guest->knocked+knock_wait > lngtck) {
          prfmsg(KNOKSOON);
          return(1);
     }
     i=HotelParseDirection(where);
     if (i >= 0) {
          if (room->exits[i] == 0) {
               prfmsg(KNOKWALL);
               return(1);
          }
          i=load_room(NULL,room->exits[i]);
     }
     else {
          i=load_room(where,0);
     }
     if (i < 0) {
          return(1);
     }
     rm=ROOM(i);
     if (!(rights(usrnum,rm)&MAYKNOCK)) {
          prfmsg(KNOKNOPR);
          return(1);
     }
     prfmlt(KNOKHEAR,usaptr->userid);
     HotelRoomOutput(rm->number,usrnum);
     guest->knocked=lngtck;
     prfmsg(KNOKSUCC,HotelRoomHasType(rm->number,"NONAME") ? "that room" : rm->name);
     return(1);
}

/* Bring a user here and keep them. */
GBOOL
cmd_capture(
SHORT capture)                     /*   0=let them go                      */
{
     CHAR *name;
     INT seen;

     name=margv[1];
     rstrin();
     HotelSetFindMask(NULL,0,1);
     if (find_users(name,FINDFORG|FINDONE) == NULL) {
          return(1);
     }
     OTHER(LASTFOUND);
     if (capture) {
          guests[othusn].captured=guest->room;
          prfmlt(CAPTURED,usaptr->userid);
          seen=injoth();
          clrmlt();
          if (guests[othusn].room != guest->room) {
               move_user(othusn,guest->room,guests[othusn].room);
          }
          othusp->flags|=NOGLOB;
     }
     else {
          guests[othusn].captured=0;
          prfmlt(RELEASED,usaptr->userid);
          seen=injoth();
          clrmlt();
          check_rights(othusn,guests[othusn].rm,1);
          othusp->flags&=~NOGLOB;
     }
     if (capture) {
          shocst("HOTEL USER CAPTURED","%s captured %s",usaptr->userid,uacoff(othusn)->userid);
          prfmsg(CAPTUSER,uacoff(othusn)->userid);
     }
     else {
          shocst("HOTEL USER RELEASED","%s released %s",usaptr->userid,uacoff(othusn)->userid);
          prfmsg(RELEUSER,uacoff(othusn)->userid);
     }
     if (!seen) {
          prfmsg(RCPNOSEE);
     }
     return(1);
}

/* And "public". */
GBOOL
cmd_private(VOID)
{
     if (!sameas(usaptr->userid,room->owner)) {
          prfmsg(PUBLNOWN);
          return(1);
     }
     if (sameas(margv[0],"private")) {
          strcpy(room->entkey,anxstgopt(KEYENTPV));
          prfmsg(PUBLNO);
     }
     else {
          strcpy(room->entkey,anxstgopt(KEYENTER));
          prfmsg(PUBLYES);
     }
     save_room(room,1);
     return(1);
}

/* For everybody in the hotel. */
GBOOL
cmd_pasystem(VOID)
{
     CHAR *text;

     text=margv[1];
     rstrin();
     prfmlt(PASYSTEM,guest_name(usrnum,0),text);
     HotelSetFindMask(NULL,0,17);
     HotelOutput(4);
     return(1);
}

/* For everybody in the region. */
GBOOL
cmd_yell(VOID)
{
     CHAR *text;

     text=margv[1];
     if (!haskey(regions[info->region].yellkey)) {
          prfmsg(YELLNOHR);
          return(1);
     }
     rstrin();
     prfmlt(YELL,guest_name(usrnum,0),text);
     HotelSetFindMask(NULL,0,24);
     HotelOutput(4);
     return(1);
}

/* New owner; also gets the answers of. */
GBOOL
cmd_chown(VOID)
{                                  /*   hdluid()'s questions               */
     CHAR *name;
     CHAR *userid;

     userid=NULL;
     if (guest->input != NULL) {
          name=margv[0];
          if (sameas(name,"x")) {
               prfmsg(CHOWNABT);
               HotelCaptureRoomInput(NULL);
               return(1);
          }
     }
     else {
          name=margv[1];
          clrxrf();
     }
     rstrin();
     switch (hdluid(name)) {
     case UIDFND:
          HotelCaptureRoomInput(NULL);
          userid=uidxrf.userid;
          break;
     case UIDPMT:
          prfmsg(CHOWNPMT);
          HotelCaptureRoomInput(cmd_chown);
          prompt=FALSE;
          return(1);
     case UIDCAL:
          HotelCaptureRoomInput(cmd_chown);
          prompt=FALSE;
          return(1);
     }
     prfmsg(CHOWNSUC,userid);
     stzcpy(room->owner,userid,USERSIZ);
     save_room(room,1);
     return(1);
}

/* What isn't a command. */
GBOOL
talk(VOID)
{
     CHAR *text;

     text=input;
     if (usrptr->flags&INVISB && !hasmkey(KEYINVIS)) {
          prfmsg(YOUINVIS);
          return(1);
     }
     rstrin();
     if (*text == talk_prefix) {
          text++;
     }
     prfmlt(USERSAYS,guest_name(usrnum,1),color_code(opts->color),text);
     HotelRoomOutput(room->number,usrnum);
     if (!(opts->flags&SEEOWN)) {
          prfmsg(USENTMSG);
     }
     return(1);
}

/* Set the caller's paging preference or send a page to another user. */
GBOOL
cmd_page(
CHAR *text)
{
     INT n;
     INT i;
     SHORT busy;
     SHORT off;

     busy=TRUE;
     off=FALSE;
     if (sameas(text,"ON")) {
          opts->flags&=~NOPAGE;
          save_options(usrnum);
          prfmsg(PAGETON,glo_page);
          return(1);
     }
     if (sameas(text,"OFF")) {
          opts->flags|=NOPAGE;
          save_options(usrnum);
          prfmsg(PAGETOFF,glo_page);
          return(1);
     }
     if (!hasmkey(KEYPAGE)) {
          prfmsg(PAGENOAC);
          return(1);
     }
     HotelSetFindMask(NULL,0,0);
     text=find_users(text,0);
     if (text == NULL) {
          return(1);
     }
     if (find_all&EVERYONE) {
          prfmsg(NOPAGALL);
          return(1);
     }
     if (find_all&ALLBUT) {
          prfmsg(NOPAGEXC);
          return(1);
     }
     for (n=0,i=LASTFOUND ; i >= 0 && n < NAGAIN ; i=HotelNextMask(found,i)) {
          guest->page[n]=i+1;
          n++;
     }
     for ( ; n < NAGAIN ; n++) {
          guest->page[n]=0;
     }
     for (othusn=LASTFOUND ; othusn >= 0 ; othusn=HotelNextMask(found,othusn)) {
          OTHER(othusn);
          clrmlt();
          prfmlt(USERPAGE,guest_name(usrnum,0),text);
          if (OPTIONS(othusn)->flags&NOPAGE) {
               off=TRUE;
               busy=FALSE;
          }
          else {
               busy&=page_user(1);
          }
     }
     clrmlt();
     if (busy) {
          prfmsg(USENTPAG,guest_name(-1,0));
          if (usrptr->flags&NOINJO) {
               prfmsg(UPAGBUSY);
          }
     }
     else if (off) {
          prfmsg(PAGERCTO,guest_name(-1,0));
     }
     else {
          prfmsg(PAGEBUSY,guest_name(-1,0));
     }
     return(1);
}

/* To the same users again. */
GBOOL
cmd_repage(
CHAR *text)
{
     CHAR names[348]="";
     INT n;
     INT i;

     n=0;
     for (i=0 ; i < NAGAIN ; i++) {
          if (guest->page[i] != 0) {
               if (n != 0) {
                    strcat(names,"+");
               }
               strcat(names,guest_name(guest->page[i]-1,1));
               n++;
          }
     }
     if (n == 0) {
          prfmsg(NOREPAGE);
          return(1);
     }
     strcat(names,":");
     strcat(names,text);
     return(cmd_page(names));
}

/* Dispatch the newsflash command to its browsing or editing operation. */
GBOOL
cmd_newsflash(VOID)
{
     INT i;
     INT last;

     if (margc == 1) {
          prfmsg(NEWSLNEW);
          new_news(0);
          return(1);
     }
     i=atoi(margv[1]);
     if (i > 0) {
          prfmsg(NEWSLNUM,i);
          if (!show_news(i,0)) {
               prfmsg(NEWSLDEL);
          }
          return(1);
     }
     if (sameas(margv[1],"LIST")) {
          i=atoi(HotelGetEnv("~~~MASTER~~~","NEWSF:","1"));
          last=atoi(HotelGetEnv("~~~MASTER~~~","NEWSL:","0"));
          prfmsg(NEWSLSTH);
          for ( ; i <= last ; i++) {
               show_news(i,1);
          }
          prfmsg(NEWSLSTT);
          return(1);
     }
     if (!ISMANAGER && !haskey(key_news)) {
          prfmsg(HELPNEWS);
          return(1);
     }
     if (sameas(margv[1],"new")) {
          goes_away(usrnum,NULL);
          usrptr->substt=3;
          guest->flags|=EDITING;
          bgncnc();
          cncall();
          setmem(vdaptr,sizeof(struct newsrec),0);
          (*bgnedt)(TEXTSIZ,((struct newsrec *)vdaptr)->text,70,((struct newsrec *)vdaptr)->subject,news_done,12);
          return(1);
     }
     if (sameas(margv[1],"edit")) {
          if (margc < 3) {
               prfmsg(HELPNWSM);
               return(1);
          }
          i=atoi(margv[2]);
          if (i <= 0) {
               prfmsg(HELPNWSM);
               return(1);
          }
          setmem(vdaptr,USERSIZ,0);
          sprintf(vdaptr," newsflash=%05d ",i);
          dfaSetBlk(user_db);
          if (!dfaAcqEQ(vdaptr,vdaptr,0)) {
               prfmsg(NEWSNEDT,i);
               dfaRstBlk();
               return(1);
          }
          dfaRstBlk();
          goes_away(usrnum,NULL);
          usrptr->substt=3;
          guest->flags|=EDITING;
          bgncnc();
          cncall();
          (*bgnedt)(TEXTSIZ,((struct newsrec *)vdaptr)->text,70,((struct newsrec *)vdaptr)->subject,news_done,0);
          return(1);
     }
     if (sameas(margv[1],"del")) {
          if (margc < 3) {
               prfmsg(HELPNWSM);
               return(1);
          }
          i=atoi(margv[2]);
          if (i <= 0) {
               prfmsg(HELPNWSM);
               return(1);
          }
          setmem(vdaptr,USERSIZ,0);
          sprintf(vdaptr," newsflash=%05d ",i);
          dfaSetBlk(user_db);
          if (dfaAcqEQ(NULL,vdaptr,0)) {
               prfmsg(NEWSDEL,i);
               news_to_file((struct newsrec *)user_db->data,"deleted");
               dfaDelete();
          }
          else {
               prfmsg(NEWSNDEL,i);
          }
          dfaRstBlk();
          return(1);
     }
     prfmsg(HELPNEWS);
     prfmsg(HELPNWSM);
     return(1);
}

/* The exits of this room. */
GBOOL
cmd_map(VOID)
{
     CHAR *cp;
     INT n;
     INT i;
     struct room *rm;
     SHORT may;

     if (!ISMANAGER && HotelRoomHasType(room->number,"NONAME")) {
          prfmsg(MAPHIDEN);
          return(1);
     }
     n=0;
     for (i=0 ; i < NEXIT ; i++) {
          if (info->exits[i]&HIDEEXIT) {
               continue;
          }
          if (room->exits[i] != 0 || info->exits[i]&HOOKEXIT) {
               n++;
          }
     }
     if (n == 0) {
          prfmsg(MAPNOEX);
          return(1);
     }
     prfmsg(MAPHEAD);
     for (i=0 ; i < NEXIT ; i++) {
          if (info->exits[i]&HIDEEXIT) {
               continue;
          }
          if (info->exits[i]&HOOKEXIT) {
               may=(call_hooks(usrnum,HOTWAY,info->hooks,room->number,i|0x30000) == 1 ? 1 : 0);
               vdatmp[0]='\0';
               call_hooks(usrnum,HOTWAY,info->hooks,room->number,i|0x20000);
               cp=(vdatmp[0] != '\0' ? vdatmp : "(?)");
               prfmsg(may ? MAPLINKY : MAPLINKN,dirnames[i],cp);
          }
          else if (room->exits[i] != 0) {
               n=load_room(NULL,room->exits[i]);
               if (n < 0) {
                    continue;
               }
               rm=ROOM(n);
               may=(rights(usrnum,rm)&MAYENTER ? 1 : 0);
               if (HotelRoomHasType(rm->number,"NONAME")) {
                    if (ISMANAGER) {
                         prfmsg(MAPEXITH,dirnames[i],rm->name);
                    }
                    else {
                         prfmsg(may ? MAPEXITY : MAPEXITN,dirnames[i],"(?)");
                    }
               }
               else {
                    prfmsg(may ? MAPEXITY : MAPEXITN,dirnames[i],rm->name);
               }
          }
     }
     prfmsg(MAPTAIL);
     return(1);
}

/* List, delete, new, edit. */
GBOOL
cmd_region(VOID)
{
     INT i;
     INT empty;
     INT number;
     struct region *region;

     if (sameas(margv[1],"list")) {
          prfmsg(RGNLISTH);
          for (i=0 ; i < max_regions ; i++) {
               if (regions[i].last != 0) {
                    prfmsg(RGNLISTI,regions[i].name,regions[i].first,regions[i].last);
               }
          }
          prfmsg(RGNLISTT);
          return(1);
     }
     if (sameas(margv[1],"delete")) {
          if (info->region == 0) {
               prfmsg(RGNDELNO);
               return(1);
          }
          region=&regions[info->region];
          sprintf(vdatmp,region_key,region->number);
          dfaSetBlk(user_db);
          if (dfaAcqEQ(NULL,vdatmp,0)) {
               dfaDelete();
          }
          dfaRstBlk();
          setmem(region,sizeof(struct region),0);
          init_room(-1);
          prfmsg(RGNDELSC);
          return(1);
     }
     if (sameas(margv[1],"new")) {
          for (i=0,empty=0,number=0 ; i < max_regions ; i++) {
               if (regions[i].number == number) {
                    number=regions[i].number+1;
               }
               if (regions[i].last == 0 && empty == 0) {
                    empty=i;
               }
          }
          if (empty == 0) {
               prfmsg(RGNNEWNS);
               return(1);
          }
          regions[empty].number=number;
          edit_region(empty);
          return(1);
     }
     if (sameas(margv[1],"edit")) {
          edit_region(info->region);
          return(1);
     }
     prfmsg(HELPRGN);
     return(1);
}

/* Validate and save a new name for the current room. */
GBOOL
cmd_rename(VOID)
{
     CHAR *name;

     name=margv[1];
     rstrin();
     if (strlen(name) > NAMSIZ) {
          name[NAMSIZ-1]='\0';
          prfmsg(RNAMLONG,name);
          return(1);
     }
     if (is_number(name)) {
          prfmsg(RNAMNUMB);
          return(1);
     }
     dfaSetBlk(room_db);
     if (dfaQueryEQ(name,1)) {     /* Original: no dfaRstBlk()             */
          prfmsg(RNMINUSE);
          return(1);
     }
     prfmsg(RENAMESC,name);
     stzcpy(room->name,name,NAMSIZ);
     save_room(room,1);
     return(1);
}

/* This is the user's private room. */
GBOOL
cmd_setstar(VOID)
{
     opts->starroom=guest->room;
     save_options(usrnum);
     prfmsg(SETSTARR);
     return(1);
}

/* Display or change the current room's command-access keys. */
GBOOL
cmd_roomkeys(VOID)
{
     if (margc == 1) {
          prfmsg(RKEYSARE,room->deskey,room->entkey,room->invkey,room->givkey,room->prvkey,room->knokey,room->conkey);
          return(1);
     }
     if (margc != 3) {
          prfmsg(HELPRKYS);
          return(1);
     }
     if (sameas(margv[1],"describe")) {
          stzcpy(room->deskey,margv[2],KEYSIZ);
     }
     else if (sameas(margv[1],"enter")) {
          stzcpy(room->entkey,margv[2],KEYSIZ);
     }
     else if (sameas(margv[1],"invite")) {
          stzcpy(room->invkey,margv[2],KEYSIZ);
     }
     else if (sameas(margv[1],"givekey")) {
          stzcpy(room->givkey,margv[2],KEYSIZ);
     }
     else if (sameas(margv[1],"privacy")) {
          stzcpy(room->prvkey,margv[2],KEYSIZ);
     }
     else if (sameas(margv[1],"knock")) {
          stzcpy(room->knokey,margv[2],KEYSIZ);
     }
     else if (sameas(margv[1],"connect")) {
          stzcpy(room->conkey,margv[2],KEYSIZ);
     }
     else {
          prfmsg(RKEYSNOT);
          margc=1;
          cmd_roomkeys();
          return(1);
     }
     save_room(room,1);
     prfmsg(RKEYSCHA);
     return(1);
}

#define HELPON(word,message)            \
     if (sameto(topic,word)) {          \
          prfmsg(message);              \
          return(1);                    \
     }

/* Print help for the requested Hotel topic if it is recognized. */
GBOOL
help_topic(
CHAR *topic)
{
     HELPON("?",HELPHELP);
     HELPON("help",HELPHELP);
     HELPON("movement",HELPDIRS);
     if (sameto(topic,"commands")) {
          prfmsg(HELPCMDS);
          prfmsg(HELPCMD2);
          return(1);
     }
     HELPON("talking",HELPTALK);
     HELPON("rooms",HELPRMNM);
     HELPON("users",HELPUSNM);
     HELPON("shortcuts",HELPSHRT);
     HELPON("topten",HELPTTEN);
     HELPON("whatsnew",HELPWNEW);
     if (sameto(topic,"color")) {
          prfmsg(HELPCOLR);
          prfmsg(HELPASCI);
          return(1);
     }
     HELPON("color",HELPCOLR);
     if (global_cmds && sameto(topic,"globals")) {
          prfmsg(HELPGLOB,glo_help,glo_scan,glo_page,glo_repage);
          if (global_colors) {
               prfmsg(HELPGLOC,glo_color);
          }
          return(1);
     }
     if (sameto(topic,"games")) {
          return(cmd_games());
     }
     HELPON("connect",HELPCONN);
     HELPON("deadbolt",HELPDBLT);
     HELPON("describe",HELPDESC);
     HELPON("dir",HELPDIR);
     HELPON("directory",HELPDIR);
     HELPON("disconnect",HELPCONN);
     HELPON("edit",USEDHELP);
     HELPON("exit",HELPEXIT);
     HELPON("forget",HELPFRGT);
     HELPON("givekey",HELPGTKY);
     HELPON("goto",HELPGO);
     HELPON("invite",HELPINVI);
     HELPON("join",HELPJOIN);
     HELPON("knock",HELPKNOK);
     HELPON("longdesc",HELPDESC);
     HELPON("look",HELPLOOK);
     HELPON("l",HELPLOOK);
     HELPON("main",HELPGO);
     HELPON("map",HELPMAP);
     HELPON("page",HELPPAGE);
     HELPON("private",HELPPUBL);
     HELPON("public",HELPPUBL);
     HELPON("remember",HELPFRGT);
     HELPON("repage",HELPPAGE);
     HELPON("scan",HELPSCAN);
     HELPON("scream",HELPSCRM);
     HELPON("setstarroom",HELPSSTR);
     HELPON("showkeys",HELPGTKY);
     HELPON("takekey",HELPGTKY);
     HELPON("uninvite",HELPINVI);
     HELPON("whisper",HELPWHIS);
     HELPON("x",HELPEXIT);
     HELPON("yell",HELPYELL);
     if (sameto(topic,"newsflash")) {
          prfmsg(HELPNEWS);
          if (ISMANAGER || haskey(key_news)) {
               prfmsg(HELPNWSM);
          }
          return(1);
     }
     HELPON("/d",HELPDESC);
     HELPON("/e",USEDHELP);
     HELPON("/g",HELPGO);
     HELPON("/i",HELPINVI);
     HELPON("/j",HELPJOIN);
     HELPON("/k",HELPKNOK);
     HELPON("/l",HELPLOOK);
     HELPON("/p",HELPPAGE);
     HELPON("/pp",HELPPAGE);
     HELPON(glo_page,HELPPAGE);
     HELPON("/s",HELPSCAN);
     HELPON(glo_help,HELPSCAN);
     HELPON("/u",HELPINVI);
     HELPON("/x",HELPEXIT);
     HELPON("/y",HELPYELL);
     if (topic[1] == '\0') {
          if (topic[0] == whisper_prefix) {
               prfmsg(HELPWHIS);
               return(1);
          }
          if (topic[0] == direct_prefix) {
               prfmsg(HELPDIRT);
               return(1);
          }
          if (topic[0] == talk_prefix) {
               prfmsg(HELPGENL);
               return(1);
          }
     }
     if ((ISMANAGER || haskey(key_staff)) && sameto(topic,"staff")) {
          prfmsg(HELPSTAF);
          if (ISMANAGER || haskey(key_banish)) {
               prfmsg(HELPSBAN);
          }
          if (ISMANAGER || haskey(key_capture)) {
               prfmsg(HELPSCAP);
          }
          if (ISMANAGER || haskey(key_mscan)) {
               prfmsg(HELPSMSC);
          }
          if (ISMANAGER || haskey(key_pasystem)) {
               prfmsg(HELPSPAS);
          }
          if (ISMANAGER || haskey(key_news)) {
               prfmsg(HELPSNWS);
          }
          if (ISMANAGER || haskey(key_manager)) {
               prfmsg(HELPSMGR);
               if (ISMANAGER) {
                    prfmsg(HELPMGYS);
               }
               else {
                    prfmsg(HELPMGNO);
               }
               prfmsg(HELPMGRC);
          }
          prfmsg(HELPSTRL);
          return(1);
     }
     if (ISMANAGER || haskey(key_manager)) {
          HELPON("manager",HELPMNGR);
     }
     if (ISMANAGER || haskey(key_banish)) {
          HELPON("banish",HELPBANI);
          HELPON("unbanish",HELPBANI);
     }
     if (ISMANAGER || haskey(key_capture)) {
          HELPON("capture",HELPCAPT);
          HELPON("release",HELPCAPT);
     }
     if (ISMANAGER || haskey(key_mscan)) {
          HELPON("mscan",HELPMSCN);
     }
     if (ISMANAGER || haskey(key_pasystem)) {
          HELPON("pasystem",HELPPASY);
     }
     if (ISMANAGER) {
          HELPON("addtype",HELPTYPE);
          HELPON("deltype",HELPTYPE);
          HELPON("destroy",HELPDSTR);
          HELPON("export",HELPIMPT);
          HELPON("import",HELPIMPT);
          HELPON("newproom",HELPNPRM);
          HELPON("newroom",HELPNWRM);
          HELPON("region",HELPRGN);
          HELPON("rename",HELPRENM);
          HELPON("showtypes",HELPTYPE);
          HELPON("roomkeys",HELPRKYS);
          if (sameto(topic,"chown")) {
               prfmsg(HELPCHOW,room->owner);
               return(1);
          }
     }
     if (call_hooks(usrnum,HOTTOPIC,info->hooks,room->number,(INT)topic)) {
          return(1);
     }
     return(0);
}

#define COMMAND(word) sameas(margv[0],word)
#define ONLY(word,message)              \
     if (COMMAND(word)) {               \
          prfmsg(message);              \
          return(1);                    \
     }

/* What a user in a room typed. */
GBOOL
command(VOID)
{                                  /*   0=leaves the hotel                 */
     CHAR *cp;
     INT direction;

     if (usrptr->flags&MASTER || !haskey(key_colorown)) {
          rstrin();
          if (!HotelColorizeString(input,INPSIZ)) {
               prfmsg(TOOMANYC,input);
               return(1);
          }
          parsin();
     }
     if (guest->cycle != NULL && (*guest->cycle)(1)) {
          return(1);
     }
     if (guest->input != NULL && (*guest->input)()) {
          return(1);
     }
     if (!goodptr(room)) {
          prf("\rWARNING: 'corrupt room pointer (rmptr) in rt_inp_inroom()!'\r"
              "Please report what you were doing when you saw this!\r");
          outprf(usrnum);
          guest->captured=0;
          guest->flags&=~INHOTEL;
          return(0);
     }
     if (!goodptr(info)) {
          prf("\rWARNING: 'corrupt room pointer (rdptr) in rt_inp_inroom()!'\r"
              "Please report what you were doing when you saw this!\r");
          outprf(usrnum);
          guest->captured=0;
          guest->flags&=~INHOTEL;
          return(0);
     }
     if (call_hooks(usrnum,HOTFIRST,info->hooks,room->number,0)) {
          return(1);
     }
     if (margc == 0) {
          show_room(-1,-1);
          return(1);
     }
     if (margc == 1) {
          if (COMMAND("?") || COMMAND("help")) {
               if (HotelRoomHasType(room->number,"ALTHELP")) {
                    prfmsg(HELPALT);
                    return(1);
               }
               prfmsg(HELPGENL);
               call_hooks(usrnum,HOTTOPIC,info->hooks,room->number,0);
               if (global_cmds) {
                    prf("  GLOBALS");
               }
               if (ISMANAGER || haskey(key_staff)) {
                    prf("  STAFF");
               }
               prf("\r");
               return(1);
          }
          ONLY("goto",HELPGO);
          ONLY("/g",HELPGO);
          ONLY("invite",HELPINVI);
          ONLY("/i",HELPINVI);
          ONLY("uninvite",HELPINVI);
          ONLY("/u",HELPINVI);
          ONLY("givekey",HELPGTKY);
          ONLY("takekey",HELPGTKY);
          ONLY("connect",HELPCONN);
          ONLY("disconnect",HELPCONN);
          ONLY("forget",HELPFRGT);
          ONLY("/f",HELPFRGT);
          ONLY("remember",HELPFRGT);
          ONLY("/r",HELPFRGT);
          ONLY("whisper",HELPWHIS);
          ONLY("yell",HELPYELL);
          ONLY("/y",HELPYELL);
          ONLY("page",HELPPAGE);
          ONLY("/p",HELPPAGE);
          ONLY("repage",HELPPAGE);
          ONLY("/pp",HELPPAGE);
          ONLY("describe",HELPDESC);
          ONLY("/d",HELPDESC);
          if (ISMANAGER || haskey(key_banish)) {
               ONLY("banish",HELPBANI);
               ONLY("unbanish",HELPBANI);
          }
          if (ISMANAGER || haskey(key_capture)) {
               ONLY("capture",HELPCAPT);
               ONLY("release",HELPCAPT);
          }
          if (ISMANAGER || haskey(key_pasystem)) {
               ONLY("pasystem",HELPPASY);
          }
          if (ISMANAGER) {
               ONLY("destroy",HELPDSTR);
               ONLY("newroom",HELPNWRM);
               ONLY("addtype",HELPTYPE);
               ONLY("deltype",HELPTYPE);
               ONLY("region",HELPRGN);
               ONLY("rename",HELPRENM);
               ONLY("newproom",HELPNPRM);
               if (COMMAND("chown")) {
                    prfmsg(HELPCHOW,room->owner);
                    return(1);
               }
          }
          if (COMMAND("deadbolt")) {
               prfmsg(HELPDBLT);
               if (guest->flags&MAYGIVE) {
                    prfmsg(DBLTSTAT,room->flags&DEADBOLT ? off_on[1] : off_on[0]);
               }
               return(1);
          }
          if (COMMAND("knock") || COMMAND("/k")) {
               prfmsg(HELPKNOK);
               if (guest->flags&MAYLOCK) {
                    prfmsg(KNOTSTAT,room->flags&KNOCKABLE ? off_on[1] : off_on[0]);
               }
               return(1);
          }
     }
     if (margc == 2 && sameas(margv[1],"?") && help_topic(margv[0])) {
          return(1);
     }
     if (margc == 1) {
          if (COMMAND("exit") || COMMAND("x") || COMMAND("/x")) {
               if (leave_hotel()) {
                    return(0);
               }
               return(1);
          }
          if (COMMAND("main") || COMMAND("/m")) {
               cmd_goto(main_room);
               return(1);
          }
          if (COMMAND("look") || COMMAND("/l") || COMMAND("l")) {
               show_room(-1,1);
               return(1);
          }
          if (COMMAND("scan") || COMMAND("/s")) {
               return(cmd_scan());
          }
          if (COMMAND("showkeys")) {
               return(cmd_showkeys());
          }
          if (COMMAND("map")) {
               return(cmd_map());
          }
          if (COMMAND("edit") || COMMAND("/e")) {
               return(cmd_edit());
          }
          if (COMMAND("longdesc")) {
               return(cmd_longdesc());
          }
          if (COMMAND("scream")) {
               return(cmd_scream());
          }
          direction=HotelParseDirection(margv[0]);
          if (direction >= 0) {
               return(go_direction(direction));
          }
          if (COMMAND("join") || COMMAND("/j")) {
               cmd_goto("*");
               return(1);
          }
          if (COMMAND("public") || COMMAND("private")) {
               return(cmd_private());
          }
          if (COMMAND("setstarroom")) {
               return(cmd_setstar());
          }
          if (COMMAND("games")) {
               return(cmd_games());
          }
          if (COMMAND("mscan") && (ISMANAGER || haskey(key_mscan))) {
               return(cmd_mscan());
          }
          if (ISMANAGER) {
               if (COMMAND("showtypes")) {
                    return(cmd_showtypes());
               }
          }
     }
     if (margc <= 2 && COMMAND("manager") && haskey(key_manager)) {
          return(cmd_manager());
     }
     if (margc == 2) {
          if (COMMAND("deadbolt")) {
               return(cmd_deadbolt());
          }
          if (COMMAND("longdesc") && sameas(margv[1],"clear")) {
               return(clear_longdesc());
          }
     }
     if (margc >= 2) {
          if ((COMMAND("help") || COMMAND("?")) && help_topic(margv[1])) {
               return(1);
          }
          if (COMMAND("forget") || COMMAND("/f")) {
               cp=margv[1];
               rstrin();
               return(cmd_forget(cp,1));
          }
          if (COMMAND("remember") || COMMAND("/r")) {
               cp=margv[1];
               rstrin();
               return(cmd_forget(cp,0));
          }
          if (COMMAND("describe") || COMMAND("/d")) {
               cp=margv[1];
               if (sameas(cp,"clear")) {
                    return(cmd_describe(""));
               }
               rstrin();
               return(cmd_describe(cp));
          }
          if (COMMAND("goto") || COMMAND("/g")) {
               cp=margv[1];
               rstrin();
               cmd_goto(cp);
               return(1);
          }
          if (COMMAND("knock") || COMMAND("/k")) {
               cp=margv[1];
               rstrin();
               return(cmd_knock(cp));
          }
          if (COMMAND("givekey")) {
               cp=margv[1];
               rstrin();
               return(cmd_givekey(cp,1));
          }
          if (COMMAND("takekey")) {
               cp=margv[1];
               rstrin();
               return(cmd_givekey(cp,0));
          }
          if (COMMAND("invite") || COMMAND("/i")) {
               cp=margv[1];
               rstrin();
               cmd_invite(cp,1);
               return(1);
          }
          if (COMMAND("uninvite") || COMMAND("/u")) {
               cp=margv[1];
               rstrin();
               cmd_invite(cp,0);
               return(1);
          }
          if (COMMAND("look") || COMMAND("/l") || COMMAND("l")) {
               return(cmd_look());
          }
          if (COMMAND("join") || COMMAND("/j")) {
               cp=margv[1];
               rstrin();
               return(cmd_join(cp));
          }
          if (COMMAND("page") || COMMAND("/p")) {
               cp=margv[1];
               rstrin();
               return(cmd_page(cp));
          }
          if (COMMAND("repage") || COMMAND("/pp")) {
               cp=margv[1];
               rstrin();
               return(cmd_repage(cp));
          }
          if (COMMAND("yell") || COMMAND("/y")) {
               return(cmd_yell());
          }
          if (COMMAND("banish") && (ISMANAGER || haskey(key_banish))) {
               return(cmd_banish());
          }
          if (COMMAND("unbanish") && (ISMANAGER || haskey(key_banish))) {
               return(cmd_unbanish());
          }
          if (COMMAND("capture") && (ISMANAGER || haskey(key_capture))) {
               return(cmd_capture(1));
          }
          if (COMMAND("release") && (ISMANAGER || haskey(key_capture))) {
               return(cmd_capture(0));
          }
          if (COMMAND("pasystem") && (ISMANAGER || haskey(key_pasystem))) {
               return(cmd_pasystem());
          }
          if (ISMANAGER) {
               if (COMMAND("chown")) {
                    return(cmd_chown());
               }
               if (COMMAND("rename")) {
                    return(cmd_rename());
               }
               if (COMMAND("newroom")) {
                    cmd_newroom();
                    return(1);
               }
               if (COMMAND("destroy")) {
                    cp=margv[1];
                    rstrin();
                    cmd_destroy(cp);
                    return(1);
               }
               if (COMMAND("addtype")) {
                    return(cmd_types(1));
               }
               if (COMMAND("deltype")) {
                    return(cmd_types(0));
               }
               if (COMMAND("region")) {
                    return(cmd_region());
               }
               if (COMMAND("newproom")) {
                    cp=margv[1];
                    rstrin();
                    return(cmd_newproom(cp));
               }
          }
          if (COMMAND("connect")) {
               return(cmd_connect(1));
          }
          if (COMMAND("disconnect")) {
               return(cmd_connect(0));
          }
          if (COMMAND("whisper")) {
               cp=margv[1];
               rstrin();
               cmd_whisper(cp);
               return(1);
          }
     }
     if (margc > 0) {
          if (COMMAND("dir")) {
               return(cmd_dir(0));
          }
          if (COMMAND("directory")) {
               return(cmd_dir(1));
          }
          if (COMMAND("newsflash")) {
               return(cmd_newsflash());
          }
          if (ISMANAGER) {
               if (COMMAND("export")) {
                    return(cmd_export());
               }
               if (COMMAND("import")) {
                    return(cmd_import());
               }
               if (COMMAND("roomkeys")) {
                    return(cmd_roomkeys());
               }
          }
     }
     if (call_hooks(usrnum,HOTINPUT,info->hooks,room->number,0)) {
          return(1);
     }
     if (*margv[0] == whisper_prefix) {
          cp=margv[0]+1;
          rstrin();
          cmd_whisper(cp);
          return(1);
     }
     if (*margv[0] == direct_prefix) {
          cp=margv[0]+1;
          rstrin();
          cmd_direct(cp);
          return(1);
     }
     talk();
     return(1);
}

/* What module is this? */
SHORT EXPORT
anxversion__me(
struct anxversion *answer)
{
     if (answer == NULL) {
          return(0);
     }
     stzcpy(answer->name,"HOTELeconference",sizeof(answer->name));
     stzcpy(answer->version,"2.00",sizeof(answer->version));
     if (actchecked) {
          answer->registered=(activated ? 'Y' : 'N');
     }
     else {
          answer->registered=0;
     }
     stzcpy(answer->date,__DATE__,sizeof(answer->date));
     stzcpy(answer->time,__TIME__,sizeof(answer->time));
     answer->bbs=WGVERSION;
     answer->compiler=__BORLANDC__;
     return(1);
}

/* Another module wants something. */
INT EXPORT
anxrequest__me(
INT what,
VOID *answer)
{
     INT i;

     switch (what) {
     case ASKUSERS:
          memset(answer,0,nterms*sizeof(SHORT));
          for (i=0 ; i < nterms ; i++) {
               if (ISIN(i)) {
                    ((SHORT *)answer)[i]=1;
               }
          }
          return(ASKWHAT);         /* Original: not ASKOK                  */
     case ASKBUSY:
     case ASKSTOP:
     case ASKGO:
     case ASKNOP:
          return(ASKFAIL);         /* can't be reloaded                    */
     case ASKVERS:
          i=anxversion__me(answer);
          return(i ? ASKOK : ASKFAIL);
     default:
          return(ASKWHAT);
     }
}

/* Read the options (again). */
VOID EXPORT
reload__anxhotel(VOID)
{
     static SHORT loaded=FALSE;
     CHAR *cp;

     setmbk(hotel_mb);
     if (loaded) {
          free(key_colormsg);
          free(global_types);
          free(glo_scan);
          free(glo_help);
          free(glo_page);
          free(glo_repage);
          free(glo_color);
          free(key_access);
          free(key_manager);
          free(key_look);
          free(key_staff);
          free(key_banish);
          free(key_capture);
          free(key_mscan);
          free(key_pasystem);
          free(key_news);
          free(key_textvar);
          free(key_textfile);
          free(key_seeinv);
          free(key_glocolor);
          free(key_colorown);
          free(key_gloscan);
          free(key_glopage);
          free(key_glohelp);
          free(key_yell);
          free(private_name);
          free(hotel_name);
          free(hotel_name2);
          free(news_file);
          free(unknown_room);
          free(main_room);
     }
     else {
          loaded=TRUE;
     }
     knock_wait=numopt(KNOCKFRQ,1,32767);
     inout_wait=numopt(INOUTFRQ,0,32767);
     credit_rate=numopt(CREDRATE,-32767,32767);
     input_length=numopt(INPUTLEN,1,255);
     screen_pause=ynopt(SCNPAUSE);
     talk_color=numopt(TALKCOLR,1,15);
     talk_own=ynopt(TALKCOWN);
     color_messages=ynopt(COLRENEX);
     key_colormsg=stgopt(KEYCOLEX);
     scream_wait=numopt(SCRMFRQ,1,32767);
     global_types=stgopt(GLOTYPES);
     news_days=numopt(NEWSDURA,0,32767);
     reflow_column=numopt(REFLWCOL,0,255);
     sleep_secs=numopt(SLEEPSEC,0,32767);
     masque_check=!ynopt(MASQREAL);
     whisper_prefix=chropt(PRFXWHIS);
     direct_prefix=chropt(PRFXDIRT);
     talk_prefix=chropt(PRFXTALK);
     global_cmds=ynopt(HOTELGLO);
     global_colors=ynopt(COLORGLB);
     glo_scan=stgopt(GLOSCAN);
     if (isspace(*glo_scan)) {
          *glo_scan='\0';
     }
     glo_help=stgopt(GLOHELP);
     if (isspace(*glo_help)) {
          *glo_help='\0';
     }
     glo_page=stgopt(GLOPAGE);
     if (isspace(*glo_page)) {
          *glo_page='\0';
     }
     glo_repage=stgopt(GLORPAGE);
     if (isspace(*glo_repage)) {
          *glo_repage='\0';
     }
     glo_color=stgopt(GLOCOLOR);
     if (isspace(*glo_color)) {
          *glo_color='\0';
     }
     key_access=stgopt(KEYACCES);
     key_manager=stgopt(KEYMANAG);
     key_look=stgopt(KEYLKNOE);
     key_staff=stgopt(KEYSTAFF);
     key_banish=stgopt(KEYBANSH);
     key_capture=stgopt(KEYCAPTU);
     key_mscan=stgopt(KEYMSCAN);
     key_pasystem=stgopt(KEYPASYS);
     key_news=stgopt(KEYNEWSM);
     key_textvar=stgopt(KEYDTVAR);
     key_textfile=stgopt(KEYDTFIL);
     key_seeinv=stgopt(KEYSEEIN);
     key_glocolor=stgopt(KEYGLCOL);
     key_colorown=stgopt(KEYGLCON);
     key_gloscan=stgopt(KEYGLSCN);
     key_glopage=stgopt(KEYGLPAG);
     key_glohelp=stgopt(KEYGLHLP);
     key_yell=stgopt(KEYYELL);
     private_name=stgopt(PRVNAME);
     cp=getasc(HOTELNAM);
     hotel_name=alcdup(cp);
     cp=getasc(HOTELNM2);
     hotel_name2=alcdup(cp);
     news_file=stgopt(NEWSAFIL);
     setmem(ascii_ok,sizeof(ascii_ok),0);
     for (cp=rawmsg(COLASCII) ; *cp != '\0' ; cp++) {
          switch (*cp) {
          case '\0':
          case '\1':
          case '\b':
          case '\n':
          case '\r':
          case '\x1b':
          case '\x7f':
               break;
          default:
               ascii_ok[(ULONG)*cp/32]|=(1L<<((ULONG)*cp%32));
          }
     }
     unknown_room=stgopt(UNKROOM);
     main_room=stgopt(MAINROOM);
     rstmbk();
}

/* Initialize this module. */
VOID EXPORT
init__anxhotel(VOID)
{
     INT i;

     usrnum=-1;
     anxLoaderInit();
     stzcpy(hotel_module.descrp,gmdnam("anxhotel.mdf"),MNMSIZ);
     hotel_state=register_module(&hotel_module);
     hotel_mb=opnmsg("anxhotel.mcv");
     room_db=dfaOpen("anxhrms2.dat",sizeof(struct room),NULL);
     user_db=dfaOpen("anxhusr2.dat",4096,NULL);
     env_db=dfaOpen("anxhenv2.dat",sizeof(struct envrec),NULL);
     dclvda(sizeof(struct room));
     dclvda(sizeof(struct userrec));
     dclvda(1024);
     dclvda(536);
     dclvda(372);
     reload__anxhotel();
     max_rooms=numopt(MAXROOMS,1,32767);
     max_regions=numopt(MAXRGNS,1,255);
     checkact(anxstgopt(SERIAL),anxproduct);
     showact("HOTELeconference","(only users with MASTER key can enter)");
     guests=(struct guest *)alczer(nterms*sizeof(struct guest));
     infos=(struct info *)alczer(max_rooms*sizeof(struct info));
     regions=(struct region *)alczer(max_regions*sizeof(struct region));
     options=alcblok((USHORT)nterms,sizeof(struct options));
     rooms=alcblok((USHORT)max_rooms,sizeof(struct room));
     nmask=(nterms+63)/32;
     mask_size=nmask*sizeof(LONG);
     setmem(all_users,USRMASKSIZ,0);
     for (i=0 ; i < nterms ; i++) {
          ADDUSER(all_users,i);
     }
     rtkick(1,load_regions);
     start_date=today();
     start_time=now();
     if (global_cmds) {
          (*anxRegisterGlobalFix)(global_command,numopt(GLOBPRIO,1,1000));
     }
     (*anxRegisterTextvar)("HOTELNAME",var_hotel);
     (*anxRegisterTextvar)("HOTELNAME2",var_hotel2);
     (*anxRegisterTextvar)(anxstgopt(TVARUCOL),var_ucolor);
     (*anxRegisterTextvar)(anxstgopt(TVAROCOL),var_ocolor);
     (*anxRegisterTextvar)(anxstgopt(TVARUMSQ),var_umasque);
     (*anxRegisterTextvar)(anxstgopt(TVAROMSQ),var_omasque);
     (*anxRegisterTextvar)(anxstgopt(TVARUANN),var_unumber);
     (*anxRegisterTextvar)(anxstgopt(TVAROANN),var_onumber);
     (*anxRegisterTextvar)(anxstgopt(TVARUDSC),var_udesc);
     (*anxRegisterTextvar)(anxstgopt(TVARODSC),var_odesc);
     (*anxRegisterTextvar)(anxstgopt(TVARURGN),var_uregion);
     (*anxRegisterTextvar)(anxstgopt(TVARORGN),var_oregion);
     (*anxRegisterTextvar)(anxstgopt(TVARURNO),var_uroomno);
     (*anxRegisterTextvar)(anxstgopt(TVARORNO),var_oroomno);
     (*anxRegisterTextvar)(anxstgopt(TVARURNM),var_uroom);
     (*anxRegisterTextvar)(anxstgopt(TVARORNM),var_oroom);
     (*anxRegisterTextvar)(anxstgopt(TVARTONM),var_toname);
     (*anxRegisterTextvar)(anxstgopt(TVARTOHE),var_tohe);
     (*anxRegisterTextvar)(anxstgopt(TVARTOHM),var_tohim);
     (*anxRegisterTextvar)(anxstgopt(TVARTOHS),var_tohis);
     (*anxRegisterTextvar)(anxstgopt(TVARFRHE),var_fromhe);
     (*anxRegisterTextvar)(anxstgopt(TVARFRHM),var_fromhim);
     (*anxRegisterTextvar)(anxstgopt(TVARFRHS),var_fromhis);
     (*anxRegisterTextvar)(anxstgopt(TVARNRMS),var_rooms);
     (*anxRegisterTextvar)(anxstgopt(TVARNCST),var_visitors);
     if (fe2link()) {
          shocst("WARNING: Hotel editors","ANXFED2 missing or wrong version");
     }
     shocst("HOTELeconference 2.00","(global cmds+colors %s+%s, compiled with 3.00b & BC5.0)",
            global_cmds ? "ON" : "OFF",global_cmds && global_colors ? "ON" : "OFF");
}

/* User logon supplemental routine. */
GBOOL
hotel_logon(VOID)
{
     static SHORT lobby=FALSE;     /*   was it looked for?                 */
     SHORT colors;
     INT i;

     colors=FALSE;
     if (!hooks_told) {
          call_hooks(usrnum,HOTLOAD,EVERYROOM,-1,max_rooms);
          hooks_told=TRUE;
     }
     setmbk(hotel_mb);
     switch_user(usrnum);
     if (!lobby && load_room(NULL,1) < 0) {
          new_lobby();
          load_room(NULL,1);
          lobby=TRUE;
     }
     dfaSetBlk(user_db);
     if (dfaAcqEQ(vdatmp,usaptr->userid,0)) {
          movmem(&((struct userrec *)vdatmp)->options,opts,sizeof(struct options));
     }
     else {
          default_options();
     }
     if (*ncdate(usaptr->usedat) != '\0' && !(opts->flags&BEENHERE) && hasmkey(KEYACCES)
      && (activated || usrptr->flags&MASTER)) {
          prfmsg(PLSVISIT);
          outprf(usrnum);
     }
     if (global_colors && haskey(key_glocolor)) {
          colors=TRUE;
     }
     if (!(usrptr->flags&MASTER) && haskey(key_colorown)) {
          colors=FALSE;
     }
     guests[usrnum].colors=colors;
     do {
          random_number=(random_number*131-13099)%895+100;
          for (i=0 ; i < nterms ; i++) {
               if (guests[i].number == random_number) {
                    break;
               }
          }
     } while (i < nterms);
     guests[usrnum].number=random_number;
     memcpy(guests[usrnum].knows,all_users,USRMASKSIZ);
     opts->flags|=LOGGEDON;
     return(0);
}

/* Hangup (lost carrier) routine. */
VOID
hotel_hangup(VOID)
{
     INT i;
     INT j;
     struct guest *other;

     setmbk(hotel_mb);
     switch_user(usrnum);
     save_options(usrnum);
     if (INROOM(usrnum)) {
          poof(usrnum,NULL);
     }
     for (i=0 ; i < nterms ; i++) {
          if (ISUSER(guest->invited,i) && INROOM(i)) {
               check_rights(i,guests[i].rm,1);
          }
     }
     setmem(guest,sizeof(struct guest),0);
     setmem(opts,sizeof(struct options),0);
     for (i=0 ; i < nterms ; i++) {
          other=&guests[i];
          ADDUSER(other->knows,usrnum);
          DELUSER(other->invited,usrnum);
          for (j=0 ; j < NAGAIN ; j++) {
               if (other->whisper[j] == usrnum+1) {
                    other->whisper[j]=0;
               }
               if (other->direct[j] == usrnum+1) {
                    other->direct[j]=0;
               }
               if (other->page[j] == usrnum+1) {
                    other->page[j]=0;
               }
          }
     }
}

/* Finish-up (sys shutdown) routine. */
VOID
hotel_finish(VOID)
{
     clsmsg(hotel_mb);
     dfaClose(room_db);
     dfaClose(user_db);
     dfaClose(env_db);
}

/* Delete-account routine. */
VOID
hotel_delete(
CHAR *userid)
{
     dfaSetBlk(user_db);
     if (dfaAcqEQ(NULL,userid,0)) {
          dfaDelete();
     }
     dfaRstBlk();
     dfaSetBlk(room_db);
     while (dfaAcqEQ(vdatmp,userid,2)) {
          delete_room((struct room *)vdatmp);
     }
     dfaRstBlk();
     dfaSetBlk(env_db);
     if (dfaAcqEQ(NULL,userid,0)) {
          dfaDelete();
     }
     dfaRstBlk();
}

/* Status-input routine: runs the. */
VOID
hotel_status(VOID)
{                                  /*   function of HotelCaptureCycles()   */
     if (status == CYCLE) {
          if (guests[usrnum].cycle != NULL) {
               if (btuoba(usrnum) < 500) {
                    btuinj(usrnum,CYCLE);
               }
               else if ((*guests[usrnum].cycle)(0)) {
                    btuinj(usrnum,CYCLE);
               }
               else {
                    guests[usrnum].cycle=NULL;
               }
               return;
          }
     }
}

/* Our variables for this user. */
VOID
switch_user(
INT user)
{
     if (user < 0 || user > nterms) {
          catastro("HOTEL TRIED TO SWITCH TO BAD USRNUM = %d",usrnum);
     }
     if (user != usrnum) {
          curusr(user);
     }
     guest=&guests[usrnum];
     opts=OPTIONS(usrnum);
     if (usrptr->usrcls == ACTUSR && usrptr->state == hotel_state && usrptr->substt != 0) {
          room=guest->rm;
          info=guest->inf;
          if (!goodptr(room)) {
               prf("\rWARNING: 'corrupt room pointer (rmptr) in rt_inp()!'\r"
                   "Please report what you were doing when you saw this!\r");
               outprf(usrnum);
          }
          if (!goodptr(info)) {
               prf("\rWARNING: 'corrupt room pointer (rdptr) in rt_inp()!'\r"
                   "Please report what you were doing when you saw this!\r");
               outprf(usrnum);
          }
     }
     else {
          room=NULL;
          info=NULL;
     }
}

/* Page othusn: 0=can't. */
GBOOL
page_user(
SHORT client)                      /*   may a Worldgroup client show it?   */
{
     CHAR *text;
     INT rc;

     OTHER(othusn);
     if (!client || !(othusp->flags&ISGCSU) || cspagerou == NULL) {
          return(injoth());
     }
     stp4cs(prfbuf);
     text=alcdup(prfbuf);
     rc=(*cspagerou)(usaptr->userid,text);
     clrprf();
     prf("%s",text);
     free(text);
     return(rc);
}

/* Mark the start of the global command routines. */
VOID EXPORT
global_funcs(VOID)
{
}

/* Outside of the hotel, too. */
INT
global_command(VOID)
{
     CHAR *cp;
     SHORT again;

     switch_user(usrnum);
     if (margc == 0) {
          return(0);
     }
     guest->active=lngtck;
     if (!global_cmds) {
          return(0);
     }
     if (!activated && !(usrptr->flags&MASTER)) {
          return(0);
     }
     if (guest->colors && !(guest->flags&EDITING)) {
          rstrin();
          if (!HotelColorizeString(input,INPSIZ)) {
               setmbk(hotel_mb);
               prfmsg(TOOMANYC,input);
               rstmbk();
               outprf(usrnum);
               return(1);
          }
          parsin();
     }
     if (margc == 1) {
          if (*glo_scan != '\0' && sameas(margv[0],glo_scan) && haskey(key_gloscan)) {
               setmbk(hotel_mb);
               if (opts->flags&LOGGEDON) {
                    cmd_scan();
               }
               else {
                    prfmsg(NOLOGYET);
               }
               rstmbk();
               outprf(usrnum);
               return(1);
          }
          if (*glo_help != '\0' && sameas(margv[0],glo_help) && haskey(key_glohelp)) {
               setmbk(hotel_mb);
               prfmsg(HELPGLOB,glo_help,glo_scan,glo_page,glo_repage);
               if (global_colors) {
                    prfmsg(HELPGLOC,glo_color);
               }
               rstmbk();
               outprf(usrnum);
               return(1);
          }
          if (*glo_color != '\0' && sameas(margv[0],glo_color) && guest->colors) {
               setmbk(hotel_mb);
               prfmsg(HELPCOLR);
               prfmsg(HELPASCI);
               rstmbk();
               outprf(usrnum);
               return(1);
          }
          if (*glo_page != '\0' && haskey(key_glopage)
           && (sameas(margv[0],glo_page) || sameas(margv[0],glo_repage))) {
               setmbk(hotel_mb);
               prfmsg(HELPPAGE);
               rstmbk();
               outprf(usrnum);
               return(1);
          }
     }
     if (margc > 1 && *glo_page != '\0' && haskey(key_glopage)
      && (sameas(margv[0],glo_page) || sameas(margv[0],glo_repage))) {
          again=sameas(margv[0],glo_repage);
          setmbk(hotel_mb);
          if (margc == 2 && sameas(margv[1],"?")) {
               prfmsg(HELPPAGE);
          }
          else {
               cp=margv[1];
               rstrin();
               if (!(opts->flags&LOGGEDON)) {
                    prfmsg(NOLOGYET);
               }
               else if (again) {
                    cmd_repage(cp);
               }
               else {
                    cmd_page(cp);
               }
          }
          rstmbk();
          outprf(usrnum);
          return(1);
     }
     return(0);
}

/***************************************************************************
 *   Text variables, in pairs: of the user and of the other user           *
 ***************************************************************************/

VOID EXPORT
text_vars(VOID)
{
}

/* Color of what they say. */
CHAR *
var_ucolor(VOID)
{
     INT color;

     color=OPTIONS(usrnum)->color;
     if (color == 0) {
          color=talk_color;
     }
     return(color_code(color));
}

/* Return the other user's ANSI talk color using the default as needed. */
CHAR *
var_ocolor(VOID)
{
     INT color;

     color=OPTIONS(othusn)->color;
     if (color == 0) {
          color=talk_color;
     }
     return(color_code(color));
}

/* Name in masquerade rooms. */
CHAR *
var_umasque(VOID)
{
     CHAR *name;

     name=OPTIONS(usrnum)->masque;
     return(*name != '\0' ? name : usaptr->userid);
}

/* Return the other user's masquerade name, falling back to their user
 * ID. */
CHAR *
var_omasque(VOID)
{
     CHAR *name;

     name=OPTIONS(othusn)->masque;
     return(*name != '\0' ? name : uacoff(othusn)->userid);
}

/* In dark rooms. */
CHAR *
var_unumber(VOID)
{
     return(l2as(guests[usrnum].number));
}

/* Format the anonymous number assigned to the other guest. */
CHAR *
var_onumber(VOID)
{
     return(l2as(guests[othusn].number));
}

/* What they look like. */
CHAR *
var_udesc(VOID)
{
     return(OPTIONS(usrnum)->desc);
}

/* Return the other user's configured description. */
CHAR *
var_odesc(VOID)
{
     return(OPTIONS(othusn)->desc);
}

/* Return the current guest's region name. */
CHAR *
var_uregion(VOID)
{
     INT index;

     if (!ISIN(usrnum)) {
          return(nowhere);
     }
     index=guests[usrnum].inf->region;
     return(regions[index].name);
}

/* Return the name of the other guest's region. */
CHAR *
var_oregion(VOID)
{
     INT index;

     if (!ISIN(othusn)) {
          return(nowhere);
     }
     index=guests[othusn].inf->region;
     return(regions[index].name);
}

/* Format the current guest's room number subject to region visibility. */
CHAR *
var_uroomno(VOID)
{
     USHORT number;
     struct region *region;

     number=guests[usrnum].room;
     if (!ISIN(usrnum)) {
          return(nowhere);
     }
     region=&regions[guests[usrnum].inf->region];
     if (!(region->flags&SEEOUT) || !(region->flags&SEEIN)) {
          return(unknown_room);
     }
     if (HotelRoomHasType(number,"NONAME") || HotelRoomHasType(number,"MASQ")
      || HotelRoomHasType(number,"ANON")) {
          return(unknown_room);
     }
     return(l2as(guests[usrnum].room));
}

/* Format the other guest's room number subject to region visibility. */
CHAR *
var_oroomno(VOID)
{
     USHORT number;
     struct region *region;

     number=guests[othusn].room;
     if (ISIN(othusn)) {           /* Original: "!" is missing             */
          return(nowhere);
     }
     region=&regions[guests[othusn].inf->region];
     if (!(region->flags&SEEOUT) || !(region->flags&SEEIN)) {
          return(unknown_room);
     }
     if (HotelRoomHasType(number,"NONAME") || HotelRoomHasType(number,"MASQ")
      || HotelRoomHasType(number,"ANON")) {
          return(unknown_room);
     }
     return(l2as(guests[othusn].room));
}

/* Return the current guest's room name subject to region visibility. */
CHAR *
var_uroom(VOID)
{
     USHORT number;
     struct region *region;

     number=guests[usrnum].room;
     if (!ISIN(usrnum)) {
          return(nowhere);
     }
     region=&regions[guests[usrnum].inf->region];
     if (!(region->flags&SEEOUT) || !(region->flags&SEEIN)) {
          return(unknown_room);
     }
     if (HotelRoomHasType(number,"NONAME") || HotelRoomHasType(number,"MASQ")
      || HotelRoomHasType(number,"ANON")) {
          return(unknown_room);
     }
     return(guests[usrnum].rm->name);
}

/* Return the other guest's room name subject to region visibility. */
CHAR *
var_oroom(VOID)
{
     USHORT number;
     struct region *region;

     number=guests[othusn].room;
     if (!ISIN(othusn)) {
          return(nowhere);
     }
     region=&regions[guests[othusn].inf->region];
     if (!(region->flags&SEEOUT) || !(region->flags&SEEIN)) {
          return(unknown_room);
     }
     if (HotelRoomHasType(number,"NONAME") || HotelRoomHasType(number,"MASQ")
      || HotelRoomHasType(number,"ANON")) {
          return(unknown_room);
     }
     return(guests[othusn].rm->name);
}

/* Return the primary name configured for the Hotel. */
CHAR *
var_hotel(VOID)
{
     return(hotel_name);
}

/* Return the alternate name configured for the Hotel. */
CHAR *
var_hotel2(VOID)
{
     return(hotel_name2);
}

/* The last users found. */
CHAR *
var_toname(VOID)
{
     return(HotelUserPronoun(-1,0,0,-1));
}

/* Return a subject pronoun for the last recipients found. */
CHAR *
var_tohe(VOID)
{
     return(HotelUserPronoun(-1,0,0,0));
}

/* Return an object pronoun for the last recipients found. */
CHAR *
var_tohim(VOID)
{
     return(HotelUserPronoun(-1,0,1,0));
}

/* Return a possessive pronoun for the last recipients found. */
CHAR *
var_tohis(VOID)
{
     return(HotelUserPronoun(-1,0,2,0));
}

/* Return the sender's subject pronoun. */
CHAR *
var_fromhe(VOID)
{
     return(HotelUserPronoun(usrnum,2,0,0));
}

/* Return the sender's object pronoun. */
CHAR *
var_fromhim(VOID)
{
     return(HotelUserPronoun(usrnum,2,1,0));
}

/* Return the sender's possessive pronoun. */
CHAR *
var_fromhis(VOID)
{
     return(HotelUserPronoun(usrnum,2,2,0));
}

/* How many there are. */
CHAR *
var_rooms(VOID)
{
     static CHAR number[16];

     dfaSetBlk(room_db);
     sprintf(number,"%ld",dfaCountRec());
     dfaRstBlk();
     return(number);
}

/* Since the hotel was opened. */
CHAR *
var_visitors(VOID)
{
     static CHAR number[16];

     stzcpy(number,HotelGetEnv("~~~MASTER~~~","NCUST:","0"),sizeof(number));
     return(number);
}

/***************************************************************************
 *   Users                                                                 *
 ***************************************************************************/

VOID EXPORT
user_funcs(VOID)
{
}

/* Insert or update persistent Hotel settings for a user. */
VOID
save_options(
INT user)
{
     SHORT there;

     setmbk(hotel_mb);
     dfaSetBlk(user_db);
     there=dfaAcqEQ(vdatmp,uacoff(user)->userid,0);
     stzcpy(vdatmp,uacoff(user)->userid,USERSIZ);
     movmem(OPTIONS(user),&((struct userrec *)vdatmp)->options,sizeof(struct options));
     if (there) {
          dfaUpdateV(vdatmp,sizeof(struct userrec));
     }
     else {
          dfaInsertV(vdatmp,sizeof(struct userrec));
     }
     rstmbk();
     dfaRstBlk();
}

/* For a new user. */
GBOOL
default_options(VOID)
{
     setmem(opts,sizeof(struct options),0);
     opts->flags=FULLDESC;
     opts->firstroom=1;
     opts->color=talk_color;
     save_options(usrnum);
     return(1);
}

/* What a user is called. */
CHAR *
name_of(
INT user,
SHORT how)                         /*   1=if in this room, -1=in that room, */
{                                  /*   0=always the user-id               */
     static CHAR number[6];

     if (!INROOM(user)) {
          return(uacoff(user)->userid);
     }
     if ((how != 0 && guests[user].room == guests[usrnum].room) || how < 0) {
          if (HotelRoomHasType(guests[user].room,"ANON")) {
               sprintf(number,"%d",guests[user].number);
               return(number);
          }
          if (HotelRoomHasType(guests[user].room,"MASQ")) {
               if (OPTIONS(user)->masque[0] != '\0') {
                    return(OPTIONS(user)->masque);
               }
          }
     }
     return(uacoff(user)->userid);
}

/* Same, or a list of the users found. */
CHAR *
guest_name(
INT user,                          /*   -1=list                            */
SHORT how)
{
     static CHAR names[4][134];
     static CHAR *name=names[0];
     static INT which=0;
     LONG *mask;
     INT n;

     mask=found;
     n=0;
     which=(which+1)%4;
     name=names[which];
     *name='\0';
     if (user >= 0) {
          strcpy(name,name_of(user,how));
          return(name);
     }
     if (find_all&EVERYONE) {
          strcpy(name,"everyone");
          return(name);
     }
     if (find_all&ALLBUT) {
          strcpy(name,"everyone but ");
          memcpy(outmask,findmask,USRMASKSIZ);
          HotelXORMask(outmask,found);
          mask=outmask;
     }
     for (user=HotelNextMask(mask,-1) ; user >= 0 ; user=HotelNextMask(mask,user)) {
          if (n >= 4) {
               strcat(name,"...");
               break;
          }
          if (n != 0) {
               strcat(name,"+");
          }
          strcat(name,name_of(user,how));
          n++;
     }
     if (n == 0) {
          strcat(name,"nobody");
     }
     return(name);
}

/* Is a user in this room? */
GBOOL
is_there(
INT user,
USHORT number)
{
     if (INROOM(user)) {
          return(guests[user].room == number);
     }
     return(0);
}

#define NOTFOUND  -999             /* find_user()                          */
#define NOTUNIQUE -1
#define FORGOTUS  -2

/* User number, or what's wrong. */
INT
find_user(
CHAR *name,
INT how)
{
     INT which;
     SHORT (*same)();
     SHORT forgot;

     which=NOTFOUND;
     forgot=FALSE;
     same=(how&FINDSAME ? sameas : sameto);
     for (othusn=0 ; othusn < nterms ; othusn++) {
          othusp=usroff(othusn);
          if (!ISUSER(findmask,othusn)) {
               continue;
          }
          if (how&FINDMASQ) {
               if (!(*same)(name,guest_name(othusn,1))) {
                    continue;
               }
          }
          else if (!(*same)(name,uacoff(othusn)->userid)) {
               continue;
          }
          if (!(how&FINDFORG) && !ISMANAGER && !ISUSER(guests[usrnum].knows,othusn)) {
               forgot=TRUE;
          }
          if (which >= 0) {
               return(NOTUNIQUE);
          }
          which=othusn;
     }
     if (forgot) {
          return(FORGOTUS);
     }
     return(which);
}

/* Parse a recipient list and select matching Hotel guests. */
CHAR *
find_users(
CHAR *names,                       /*   of the users in found[];           */
INT how)                           /*   returns "hi", NULL=not found       */
{
     INT n;
     CHAR *start; /* Start of the recipient fragment being parsed. */
     CHAR sep; /* Delimiter following the current recipient. */
     SHORT some; /* Whether any recipient has matched so far. */
     CHAR *cp;
     CHAR *end;
     INT i;
     CHAR *name;

     n=0;
     some=FALSE;
     setmem(found,USRMASKSIZ,0);
     if (names == NULL) {
          return(NULL);
     }
     if (*names == '\0') {
          return(NULL);
     }
     cp=vdatmp;
     setmem(vdatmp,vdasiz,0);
     strcpy(cp,names);
     if (how&FINDBLNK) {
          while (*cp == ' ') {
               cp++;
          }
     }
     if (*cp == '\0') {
          return(NULL);
     }
     if (sameto("except ",cp)) {
          find_all|=ALLBUT;
          cp+=strlen("except ");
     }
     while (*cp != '\0') {
          sep='\0';
          for (end=cp ; *end != '\0' ; end++) {
               if (*end == ':' || *end == '+') {
                    sep=*end;
                    *end='\0';
                    break;
               }
          }
          if (sep != '\0') {
               i=find_user(cp,how|FINDSAME);
               if (i < 0) {
                    i=find_user(cp,how);
               }
               if (i >= 0) {
                    if (n == NAGAIN) {
                         if (!(how&FINDQUIET)) {
                              prfmsg(TOOMANYU);
                              outprf(usrnum);
                              clrprf();
                         }
                         return(NULL);
                    }
                    ADDUSER(found,i);
                    n++;
                    cp=end+1;
                    if (sep == '+') {
                         continue;
                    }
                    break;
               }
               if (i == NOTUNIQUE) {
                    if (!(how&FINDQUIET)) {
                         prfmsg(UIDNOUNQ);
                         outprf(usrnum);
                         clrprf();
                    }
                    return(NULL);
               }
               if (i == FORGOTUS) {
                    if (!(how&FINDQUIET)) {
                         prfmsg(UIDFORGU);
                         outprf(usrnum);
                         clrprf();
                    }
                    return(NULL);
               }
               *end=sep;
               sep='\0';
          }
          if (sameas("everyone",cp) || sameas("all",cp)) {
               find_all|=EVERYONE;
               cp+=strlen(cp);
               break;
          }
          if (sameto("everyone ",cp)) {
               find_all|=EVERYONE;
               cp+=strlen("everyone ");
               break;
          }
          if (sameto("all ",cp)) {
               find_all|=EVERYONE;
               cp+=strlen("all ");
               break;
          }
          start=cp;                /* a name may have spaces: try with     */
          while (*cp != '\0') {    /*   more and more words                */
               for (end=cp ; *end != '\0' ; end++) {
                    if (*end == ' ') {
                         sep=*end;
                         *end='\0';
                         break;
                    }
               }
               i=find_user(start,how);
               if (i >= 0) {
                    if (n == NAGAIN) {
                         if (!(how&FINDQUIET)) {
                              prfmsg(TOOMANYU);
                         }
                         outprf(usrnum);
                         clrprf();
                         return(NULL);
                    }
                    ADDUSER(found,i);
                    n++;
                    cp=end+1;
                    break;
               }
               if (i == NOTFOUND) {
                    if (!(how&FINDQUIET)) {
                         if (some) {
                              prfmsg(UIDNOUNQ);
                         }
                         else {
                              prfmsg(UIDNOMAT);
                         }
                         outprf(usrnum);
                         clrprf();
                    }
                    return(NULL);
               }
               if (i == FORGOTUS) {
                    if (!(how&FINDQUIET)) {
                         prfmsg(UIDFORGU);
                         outprf(usrnum);
                         clrprf();
                    }
                    return(NULL);
               }
               some=TRUE;
               *end=sep;
               sep='\0';
               cp=end+1;
               while (*cp == ' ') {
                    cp++;
               }
          }
          if (n == 0) {
               if (!(how&FINDQUIET)) {
                    prfmsg(some ? UIDNOUNQ : UIDNOMAT);
                    outprf(usrnum);
                    clrprf();
               }
               return(NULL);
          }
          if (i >= 0) {            /* skip as much as belongs to the name  */
               *end=sep;
               name=(how&FINDMASQ ? guest_name(i,1) : uacoff(i)->userid);
               for (end=start ; *end != '\0' && *name != '\0' ; end++,name++) {
                    if (toupper(*end) != toupper(*name)) {
                         break;
                    }
               }
               while (*end != '\0' && end != cp) {
                    if (isspace(*end)) {
                         end++;
                         break;
                    }
                    end--;
               }
               cp=end;
          }
          break;
     }
     if (find_all&ALLBUT && find_all&EVERYONE) {
          if (!(how&FINDQUIET)) {
               prfmsg(NOEXCALL);
               outprf(usrnum);
               clrprf();
          }
          return(NULL);
     }
     if (find_all&ALLBUT) {
          memcpy(outmask,found,USRMASKSIZ);
          memcpy(found,findmask,USRMASKSIZ);
          HotelXORMask(found,outmask);
     }
     if (find_all&EVERYONE) {
          memcpy(found,findmask,USRMASKSIZ);
     }
     if (how&FINDONE) {
          if (n != 1 || find_all&(EVERYONE|ALLBUT)) {
               if (!(how&FINDQUIET)) {
                    prfmsg(WANTONEU);
                    outprf(usrnum);
                    clrprf();
               }
               return(NULL);
          }
     }
     for (end=vdatmp ; end != cp ; end++) {
          names++;
          if (*names == '\0') {
               break;
          }
     }
     return(names);
}

/***************************************************************************
 *   Moving around                                                         *
 ***************************************************************************/

VOID EXPORT
usrmov_functions(VOID)
{
}

/* Tell the others where a user went. */
VOID
left_room(
INT user,
struct room *rm,                   /*   NULL=where the user is now         */
INT how)                           /*   direction, TELEPORT or OUTSIDE     */
{
     OTHER(user);
     if (rm == NULL) {
          if (guests[user].room == 0) {
               return;
          }
          rm=guests[user].rm;
     }
     if (usroff(user)->flags&INVISB) {
          return;
     }
     prf("");
     outprf(usrnum);
     switch (how) {
     case TELEPORT:
          prfmlt(EXITTPRT,guest_name(user,1));
          break;
     case OUTSIDE:
          prfmlt(EXITOUTS,guest_name(user,1));
          break;
     default:
          prfmlt(EXITDIRC,guest_name(user,1),dirnames[how]);
     }
     if (HotelRoomHasType(rm->number,"MASQ") || HotelRoomHasType(rm->number,"ANON")) {
          prfmlt(EXITWHO);
     }
     else if (OPTIONS(user)->exitmsg[0] != '\0') {
          if (color_messages && gen_haskey(key_colormsg,user,usroff(user))) {
               HotelColorizeString(OPTIONS(user)->exitmsg,-1);
          }
          else {
               strcpy(vdatmp,OPTIONS(user)->exitmsg);
          }
          prfmlt(EXITSHEL,vdatmp);
     }
     else {
          prfmlt(EXITNMSG);
     }
     HotelRoomOutput(rm->number,user);
}

/* Or where they came from. */
VOID
appears(
INT user,
struct room *rm,                   /*   NULL=where the user is now         */
INT how)                           /*   direction, TELEPORT or OUTSIDE     */
{
     OTHER(user);
     if (rm == NULL) {
          if (guests[user].room == 0) {
               return;
          }
          rm=guests[user].rm;
     }
     if (usroff(user)->flags&INVISB) {
          return;
     }
     prf("");
     outprf(usrnum);
     switch (how) {
     case TELEPORT:
          prfmlt(ENTRTPRT,guest_name(user,1));
          break;
     case OUTSIDE:
          prfmlt(ENTROUTS,guest_name(user,1));
          break;
     default:
          prfmlt(ENTRDIRC,guest_name(user,1),dirnames[how]);
     }
     if (HotelRoomHasType(rm->number,"MASQ") || HotelRoomHasType(rm->number,"ANON")) {
          prfmlt(ENTRWHO);
     }
     else if (OPTIONS(user)->entmsg[0] != '\0') {
          if (color_messages && gen_haskey(key_colormsg,user,usroff(user))) {
               HotelColorizeString(OPTIONS(user)->entmsg,-1);
          }
          else {
               strcpy(vdatmp,OPTIONS(user)->entmsg);
          }
          prfmlt(ENTRSHEL,vdatmp);
     }
     else {
          prfmlt(ENTRNMSG);
     }
     HotelRoomOutput(rm->number,user);
}

/* User hung up. */
VOID
poof(
INT user,
struct room *rm)
{
     OTHER(user);
     if (rm == NULL) {
          if (guests[user].room == 0) {
               return;
          }
          rm=guests[user].rm;
     }
     if (usroff(user)->flags&INVISB) {
          return;
     }
     prf("");
     outprf(usrnum);
     if (HotelRoomHasType(rm->number,"ANON")) {
          prfmlt(MOOFDARK,guests[user].number);
     }
     if (HotelRoomHasType(rm->number,"MASQ")) {
          prfmlt(MOOFMASQ,OPTIONS(user)->masque[0] != '\0' ? OPTIONS(user)->masque : uacoff(user)->userid);
     }
     else {
          prfmlt(MOOFDFLT,uacoff(user)->userid);
     }
     HotelRoomOutput(rm->number,user);
}

/* Is busy with an editor. */
VOID
goes_away(
INT user,
struct room *rm)
{
     OTHER(user);
     if (rm == NULL) {
          if (guests[user].room == 0) {
               return;
          }
          rm=guests[user].rm;
     }
     if (usroff(user)->flags&INVISB) {
          return;
     }
     prf("");
     outprf(usrnum);
     prfmlt(EXITTEMP,guest_name(user,1));
     HotelRoomOutput(rm->number,user);
}

/* Announce a guest's return to the room when the guest is visible. */
VOID
comes_back(
INT user,
struct room *rm)
{
     OTHER(user);
     if (rm == NULL) {
          if (guests[user].room == 0) {
               return;
          }
          rm=guests[user].rm;
     }
     if (usroff(user)->flags&INVISB) {
          return;
     }
     prf("");
     outprf(usrnum);
     prfmlt(ENTRTEMP,guest_name(user,1));
     HotelRoomOutput(rm->number,user);
}

/* What may a user do in a room? */
USHORT
rights(
INT user,
struct room *rm)
{
     SHORT manager;
     INT old;
     USHORT may;
     SHORT owner;
     INT i;

     manager=guests[user].flags&MANAGER;
     may=0;
     old=othusn;
     if (rm->number == 1) {
          may|=MAYENTER;
     }
     OTHER(user);
     owner=sameas(othuap->userid,rm->owner);
     if (manager) {
          may|=all_rights;
     }
     if (owner) {
          may|=MAYENTER|MAYINVITE|MAYLOCK|MAYDESC;
          if (othkey(rm->givkey)) {
               may|=MAYGIVE;
          }
          if (othkey(rm->conkey)) {
               may|=MAYCONN;
          }
     }
     if (othkey(rm->deskey)) {
          may|=MAYDESC;
     }
     if (othkey(rm->entkey)) {
          may|=MAYENTER;
     }
     if (othkey(rm->invkey)) {
          may|=MAYINVITE;
     }
     if (othkey(rm->prvkey)) {
          may|=MAYLOCK;
     }
     if (othkey(rm->knokey) && rm->flags&KNOCKABLE) {
          may|=MAYKNOCK;
     }
     for (i=0 ; i < NHOLDER ; i++) {
          if (sameas(othuap->userid,rm->holders[i])) {
               may|=HASKEY;
               if (!(rm->flags&DEADBOLT)) {
                    may|=MAYENTER;
               }
               break;
          }
     }
     if (!(may&MAYENTER)) {        /* was invited by somebody there?       */
          for (i=0 ; i < nterms ; i++) {
               if (is_there(i,rm->number) && ISUSER(guests[i].invited,user)) {
                    may|=MAYENTER;
                    break;
               }
          }
     }
     if (!manager) {
          if (othuap->sex == 'M' && HotelRoomHasType(rm->number,"NOMEN")) {
               may&=~MAYENTER;
          }
          if (othuap->sex == 'F' && HotelRoomHasType(rm->number,"NOWOMEN")) {
               may&=~MAYENTER;
          }
          if (othuap->age < 18 && HotelRoomHasType(rm->number,"OVER18")) {
               may&=~MAYENTER;
          }
          if (othuap->age < 21 && HotelRoomHasType(rm->number,"OVER21")) {
               may&=~MAYENTER;
          }
          if (othuap->age >= 18 && HotelRoomHasType(rm->number,"UNDER18")) {
               may&=~MAYENTER;
          }
     }
     if (guests[user].captured == rm->number) {
          may|=MAYENTER;
     }
     OTHER(old);
     return(may);
}

/* They have changed. */
VOID
check_rights(
INT user,
struct room *rm,
SHORT kick)                        /*   out of the room, if necessary?     */
{
     INT old;
     USHORT may;

     old=othusn;
     OTHER(usrnum);
     may=rights(user,rm);
     if (kick && !(may&MAYENTER)) {
          prf("");
          outprf(usrnum);
          prfmlt(RCHGBOOT);
          outmlt(user);
          clrmlt();
          move_user(user,1,rm->number);
     }
     may|=guests[user].flags&~all_rights;
     guests[user].flags=may;
     OTHER(old);
}

/* Move a guest between rooms after checking access and add-on hooks. */
GBOOL
move_user(
INT user,
USHORT to,
USHORT from)                       /*   0=comes from outside, teleports    */
{
     INT oldindex; /* Index of the room being left. */
     INT index; /* Index of the destination room. */
     struct room *rm; /* Room record for the destination. */
     struct guest *who; /* Per-channel state of the guest being moved. */
     USHORT may; /* Room access flags for the move. */
     INT old; /* Channel context saved before switching users. */
     INT i;

     who=&guests[user];
     old=usrnum;
     OTHER(usrnum);
     if (who->captured != 0 && who->captured != to) {
          prfmsg(CAPTNOES);
          outprf(usrnum);
          return(0);
     }
     if (to == from) {
          prfmsg(INRMNOW);
          outprf(usrnum);
          return(0);
     }
     if (from != 0) {
          oldindex=load_room(NULL,to);
          if (call_hooks(user,HOTLEAVE,infos[oldindex].hooks,from,0)) {
               return(0);
          }
     }
     index=load_room(NULL,to);
     if (index < 0) {
          index=0;
     }
     rm=ROOM(index);
     if (who->screamed > lngtck) {
          if (HotelRoomHasType(rm->number,"SCREAMM") && uacoff(user)->sex != 'M') {
               prfmsg(STLWRSEX);
               outprf(usrnum);
               return(0);
          }
          if (HotelRoomHasType(rm->number,"SCREAMF") && uacoff(user)->sex != 'F') {
               prfmsg(STLWRSEX);
               outprf(usrnum);
               return(0);
          }
     }
     if (from == 0 && !ISMANAGER && HotelRoomHasType(rm->number,"NOGOTO")) {
          prfmsg(NOTELPRT);
          outprf(usrnum);
          return(0);
     }
     may=rights(user,rm);
     if (!(may&MAYENTER)) {
          prfmsg(may&HASKEY ? NOKEYDB : NOENTRY,HotelRoomHasType(rm->number,"NONAME") ? "that room" : rm->name);
          outprf(usrnum);
          return(0);
     }
     if (call_hooks(user,HOTCOME,infos[index].hooks,to,0)) {
          return(0);
     }
     if (from != 0) {
          for (i=0 ; i < NEXIT ; i++) {
               if (guests[user].rm->exits[i] == to) {
                    break;
               }
          }
          if (i >= NEXIT) {
               i=TELEPORT;
          }
          left_room(user,NULL,i);
     }
     usroff(user)->substt=1;
     who->room=to;
     who->rm=ROOM(index);
     who->inf=&infos[index];
     who->flags=(who->flags&~all_rights)|may;
     switch_user(user);
     show_room(index,0);
     switch_user(old);
     if (from != 0) {
          call_hooks(user,HOTLEFT,infos[oldindex].hooks,from,0);
     }
     if (from == 0) {
          appears(user,NULL,OUTSIDE);
     }
     else {
          for (i=0 ; i < NEXIT ; i++) {
               if (rm->exits[i] == from) {
                    break;
               }
          }
          if (i >= NEXIT) {
               i=TELEPORT;
          }
          appears(user,NULL,i);
     }
     call_hooks(user,HOTTHERE,infos[index].hooks,to,0);
     return(1);
}

/***************************************************************************
 *   News                                                                  *
 ***************************************************************************/

VOID EXPORT
news_funcs(VOID)
{
}

/* Keep what is deleted. */
VOID
news_to_file(
struct newsrec *news,
CHAR *what)
{
     FILE *fp;
     CHAR *text;

     text=news->text;              /* Original: isn't used                 */
     if (*news_file == '\0' || isspace(*news_file)) {
          return;
     }
     fp=fopen(news_file,"at");
     if (fp == NULL) {
          return;
     }
     fprintf(fp,"********************%s %s********************\n",what != NULL ? what : "",ncdate(today()));
     fprintf(fp,"NEWSFLASH %s, written %8s %8s\n",news->key+11,ncdate(news->date),nctime(news->time));
     fprintf(fp,"SUBJECT: %s\nTEXT:\n%s\n",news->subject,news->text);
     fclose(fp);
}

/* Look up a newsflash by number and display it if present. */
GBOOL
show_news(
USHORT number,
SHORT subject)                     /*   nothing else?                      */
{
     dfaSetBlk(user_db);
     sprintf(vdaptr," newsflash=%05d ",number);
     if (!dfaAcqEQ(vdaptr,vdaptr,0)) {
          dfaRstBlk();
          return(0);
     }
     if (news_days != 0) {
          if (cofdat(NEWSREC->date) < cofdat(today())-news_days) {
               news_to_file((struct newsrec *)user_db->data,"expired");
               dfaDelete();
               HotelPutEnv("~~~MASTER~~~","NEWSF:",l2as(number+1));
               dfaRstBlk();
               return(0);
          }
     }
     if (subject) {
          HotelColorizeString(NEWSREC->subject,-1);
          prfmsg(NEWSLSTI,number,vdatmp);
          outprf(usrnum);
     }
     else {
          prfmsg(NEWSFHDR,number,prntim(2,NEWSREC->time),prndat(22,NEWSREC->date,' '));
          HotelColorizeString(NEWSREC->subject,-1);
          prfmsg(NEWSFSUB,vdatmp);
          HotelColorizeString(NEWSREC->text,-1);
          HotelReflowText(vdatmp,0);
          prfmsg(NEWSFBDY,vdatmp);
          prfmsg(NEWSFTRL,number);
          outprf(usrnum);
     }
     dfaRstBlk();
     return(1);
}

/* What the user hasn't seen. */
GBOOL
new_news(
SHORT quiet)
{
     USHORT number;
     USHORT last;
     SHORT any;

     any=FALSE;
     number=max(atoi(HotelGetEnv("~~~MASTER~~~","NEWSF:","1")),atoi(HotelGetEnv(usaptr->userid,"NEWS:","1")));
     last=atoi(HotelGetEnv("~~~MASTER~~~","NEWSL:","0"));
     if (number > last) {
          if (!quiet) {
               prfmsg(NEWSNONE);
          }
          return(0);
     }
     prfmsg(HAVENEWS);
     outprf(usrnum);
     for ( ; number <= last ; number++) {
          any|=show_news(number,0);
     }
     HotelPutEnv(usaptr->userid,"NEWS:",l2as(number));
     prfmsg(any ? NEWSDONE : NEWSNONE);
     outprf(usrnum);
     return(any);
}

/***************************************************************************
 *   Input                                                                 *
 ***************************************************************************/

VOID EXPORT
input_funcs(VOID)
{
}

/* Check entry requirements and bring the caller into the Hotel. */
GBOOL
enter_hotel(
SHORT quiet)                       /*   no greeting?                       */
{
     static CHAR notice[]="This copy of HOTELeconference is unregistered, so only users with the\r"
                          "MASTER key can get in.  You can contact Annex to get a demo serial number\r"
                          "so all your users can try out the hotel.\r";
     USHORT number;
     SHORT alternate;
     INT n;
     CHAR *word;

     number=0;
     alternate=FALSE;
     outprf(usrnum);
     usrptr->flags&=~CONCEX;
     if (!hasmkey(KEYACCES)) {
          prfmsg(NOACCESS);
          howbuy();
          return(0);
     }
     if (opts->banned > 0) {
          if (time(NULL) < opts->banned) {
               prfmsg(STLBANSH,l2as(opts->banned-time(NULL)));
               outprf(usrnum);
               return(0);
          }
          opts->banned=0;
          save_options(usrnum);
     }
     n=atoi(HotelGetEnv("~~~MASTER~~~","NCUST:","0"));
     n++;
     HotelPutEnv("~~~MASTER~~~","NCUST:",l2as(n));
     if (!screen_pause) {
          btuxnf(usrnum,0,19);
     }
     btumil(usrnum,input_length);
     if (!(opts->flags&BEENHERE)) {
          opts->flags|=BEENHERE;
     }
     if (opts->starroom == 0 && hasmkey(KEYPROOM)) {
          prfmsg(HINEWUSR);
          outprf(usrnum);
          opts->starroom=new_private(usaptr->userid);
          save_options(usrnum);
     }
     bgncnc();
     cncchr();
     while (morcnc() == '$') {
          word=cncwrd();
          if (sameas(word,"$QUIET")) {
               quiet=TRUE;
          }
          if (sameas(word,"$ALTERNATE")) {
               alternate=TRUE;
          }
     }
     if (!(guest->flags&KICKED)) {
          number=room_number(cncall(),0);
     }
     if (!quiet && !(guest->flags&KICKED)) {
          prfmsg(alternate ? WELCOME2 : WELCOME,"2.00");
          if (!activated) {
               prf(notice);
          }
          outprf(usrnum);
     }
     new_news(1);
     usrptr->crdrat=credit_rate;
     if (call_hooks(usrnum,HOTENTER,EVERYROOM,0,0)) {
          return(0);
     }
     if ((number == 0 || !move_user(usrnum,number,0))
      && (guest->room == 0 || !move_user(usrnum,guest->room,0))
      && (opts->firstroom == 0 || !move_user(usrnum,opts->firstroom,0))) {
          move_user(usrnum,1,0);
     }
     guest->flags&=~KICKED;
     guest->flags|=INHOTEL;
     return(1);
}

/* Apply the host profanity checks to the current input. */
GBOOL
check_words(VOID)
{
     if (usrptr->pfnacc > 12) {
          byenow(PROFAN3);
          return(0);
     }
     if (pfnlvl >= 2 && usrptr->pfnacc > 7) {
          prfmsg(PROFAN2);
          return(0);
     }
     if (pfnlvl >= 2) {
          prfmsg(PROFAN1);
          return(0);
     }
     return(1);
}

/* Input routine if selected. */
GBOOL
hotel_input(VOID)
{
     static CHAR notice[]="Your Sysop hasn't registered HOTELeconference, so only Sysops are allowed\r"
                          "inside.  If you'd like to try it out, ask them to call Annex to get a\r"
                          "demo serial number.\r";

     findmask=NULL;
     prompt=TRUE;
     setmbk(hotel_mb);
     switch_user(usrnum);
     if (usrptr->flags&ABOIP && guests[usrnum].cycle != NULL) {
          (*guests[usrnum].cycle)(2);
          return(1);
     }
     if (usrptr->flags&INJOIP) {
          if (usrptr->substt == 1) {
               HotelPrintPrompt();
          }
          usrptr->flags&=~INJOIP;
          btuoes(usrnum,0);
          return(1);
     }
     if (!activated && !(usrptr->flags&MASTER)) {
          prf(notice);
          outprf(usrnum);
          return(0);
     }
     if (usrptr->substt == 4) {    /* was banished                         */
          guest->flags&=~INHOTEL;
          return(0);
     }
     guest->active=lngtck;
     switch (usrptr->substt) {
     case 0:
          if (!enter_hotel(0)) {
               guest->flags&=~INHOTEL;
               return(0);
          }
          break;
     case 1:
          if (check_words() && !command()) {
               guest->flags&=~INHOTEL;
               return(0);
          }
          break;
     case 2:                       /* in an editor                         */
     case 3:
          usrptr->substt=1;
          break;
     }
     if (usrptr->substt == 1 && prompt) {
          HotelPrintPrompt();
     }
     outprf(usrnum);
     return(1);
}

/* Mark the end of the module routines. */
VOID EXPORT
end_funcs(VOID)
{
}
