/***************************************************************************
 *                                                                         *
 *   ANXHOTEL.C                                                            *
 *                                                                         *
 *   HOTELeconference 1.09 for Worldgroup DOS, 7 February 1997, by         *
 *   annex.com, Inc. (Randall R. Spangler).                                *
 *                                                                         *
 *   A teleconference of rooms that are connected with each other.  Users  *
 *   own private rooms, may lock them and give others keys.  Rooms belong  *
 *   to regions; flags (dark, masquerade) and add-on modules make some of  *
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
#include "datutils.h"
#include "anxhotel.h"
#include "anxloalk.h"
#include "anxvers.h"
#include "anxact.h"
#include "felink.h"
#include "hotel.h"
#include "lichotel.h"

void EXPORT hotel_room_funcs(void);
void EXPORT hotel_newroom_funcs(void);
void EXPORT hotel_region_funcs(void);
void EXPORT hotel_cmd1_funcs(void);
void EXPORT hotel_cmd2_funcs(void);
int EXPORT anxversion__me(struct anxversion *answer);
int EXPORT anxrequest__me(int what,void *answer);
void EXPORT reload__anxhotel(void);
void EXPORT init__anxhotel(void);
void EXPORT hotel_global_funcs(void);
void EXPORT hotel_text_vars(void);
void EXPORT hotel_user_funcs(void);
void EXPORT hotel_usrmov_functions(void);
void EXPORT hotel_news_funcs(void);
void EXPORT hotel_input_funcs(void);
void EXPORT hotel_end_funcs(void);
int default_options(void);
int convert_options(void);
int global_command(void);
int new_private(char *userid);
char *var_ucolor(void);
char *var_ocolor(void);
char *var_umasque(void);
char *var_omasque(void);
char *var_unumber(void);
char *var_onumber(void);
char *var_udesc(void);
char *var_odesc(void);
char *var_uregion(void);
char *var_oregion(void);
char *var_uroomno(void);
char *var_oroomno(void);
char *var_uroom(void);
char *var_oroom(void);
char *var_hotel(void);
char *var_hotel2(void);
char *var_toname(void);
char *var_tohe(void);
char *var_tohim(void);
char *var_tohis(void);
char *var_fromhe(void);
char *var_fromhim(void);
char *var_fromhis(void);
char *var_rooms(void);
char *var_visitors(void);
int is_there(int chan,int number);
void appears(int chan,struct room *rm,int how);
void poof(int chan,struct room *rm);
unsigned rights(int chan,struct room *rm);
void check_rights(int chan,struct room *rm,int kick);
void news_to_file(char *record,char *what);
int show_news(int number,int subject);
int new_news(int quiet);
int cmd_page(char *text);

int cmd_scan(void);
int command(void);

int hotel_logon(void);
int hotel_logoff(void);
void hotel_hangup(void);
void hotel_delete(char *userid);
void hotel_finish(void);
void hotel_status(void);
int hotel_input(void);

char dllversion[]="[[[DLLVERSION=1.09]]]"; /* Embedded DLL version marker. */
unsigned long anxproductid=ACTPRODID;      /* what the activation is for           */
char anxproduct[]=ACTPRODUCT; /* Product name exposed to the module loader. */

struct module hotel_module={       /* module interface block               */
     "",                           /*   name used to refer to this module  */
     hotel_logon,                  /*   user logon supplemental routine    */
     hotel_input,                  /*   input routine if selected          */
     hotel_status,                 /*   status-input routine if selected   */
     NULL,                         /*   "injoth" routine for this module     */
     hotel_logoff,                 /*   user logoff supplemental routine   */
     hotel_hangup,                 /*   hangup (lost carrier) routine      */
     NULL,                         /*   midnight cleanup routine           */
     hotel_delete,                 /*   delete-account routine             */
     hotel_finish                  /*   finish-up (sys shutdown) routine   */
};

struct info *infos=NULL;           /* every room in memory                 */
long *findmask=NULL;               /* users that HotelFindUsers() may find */
char region_key[]="  region=%05d"; /* key of a region in ANXHUSER.DAT      */
char off_on[2][4]={"OFF","ON"};
char dirnames[NEXIT][10]={ /* Full names indexed by exit direction. */
     "north","northeast","east","southeast","south",
     "southwest","west","northwest","up","down"
};
char dirshort[NEXIT][3]={"n","ne","e","se","s","sw","w","nw","u","d"}; /* Abbreviations indexed by exit direction. */
char nowhere[]=""; /* Fallback name for a location outside the Hotel. */
int random_number=100;             /* for the names in dark rooms          */
char spinner[4][16]={              /* shown while the directory works      */
     "\x1b[0;31m\xDD\x1b[1D","\x1b[0;33m\xDF\x1b[1D",
     "\x1b[0;32m\xDE\x1b[1D","\x1b[0;34m\xDC\x1b[1D"
};
                                   /* what rights() finds out              */
int all_rights=MAYENTER|MAYCONN|MAYGIVE|MAYINVITE|MAYLOCK|MAYDESC|MAYKNOCK|HASKEY;
int prompt=FALSE;                  /* show the prompt after the command    */
int hooks_told=FALSE;              /* was HOTLOAD with no room sent?       */
char export_name[]="anxhtlrm.txt"; /* Path buffer shared by room import and export. */
FILE *export_file=NULL;            /* for EXPORT and IMPORT                */
int import_over=FALSE;             /* IMPORT /OVER                         */

int hotel_state;                   /* number of the module                 */
FILE *hotel_mb;                    /* messages                             */
BTVFILE *room_db;                  /* data bases: rooms                    */
BTVFILE *user_db;                  /*   users, descriptions, news, regions */
BTVFILE *env_db;                   /*   "environment": notes by key        */
int input_length; /* Configured maximum length of Hotel input. */
int screen_pause; /* Screen pause option used for Hotel output. */
char *key_textvar;                 /* text variables, files in long        */
char *key_textfile;                /*   descriptions                       */
char *key_seeinv;                  /* see invisible users                  */
int reflow_column;                 /* width of descriptions, 0=as they are */
void *rooms;                       /* the rooms in memory                  */
void *options;                     /* every user                           */
struct guest *guests; /* Per-channel Hotel guest state. */
struct region *regions; /* Region definitions loaded from the Hotel database. */
struct room *room;                 /* current user: room                   */
struct info *info; /* In-memory metadata for the current room. */
struct guest *guest; /* Hotel state of the channel currently selected. */
struct options *opts; /* Saved options for the channel currently selected. */
struct room *known;                /* what room_name() found               */
long all_users[NMASK]; /* Mask covering the channels available to the Hotel. */
long findusers[NMASK];             /* findmask is usually this             */
int find_all;                      /* found: EVERYONE, ALLBUT              */
long found[NMASK];                 /* users found                          */
long outmask[NMASK];               /* users that get the output            */
int nmask;                         /* numbers in a mask that are needed    */
long ascii_ok[8];                  /* codes that "[nnn]" may make          */
int masque_check;                  /* may no masquerade name be a user-id? */
char *global_types;                /* types of all rooms                   */
int max_rooms; /* Configured capacity of the Hotel room table. */
int max_regions; /* Configured capacity of the Hotel region table. */
int knock_wait;                    /* seconds between knocks               */
int inout_wait;                    /*   leaving the hotel                  */
int credit_rate;
int talk_color; /* Default color for room conversation. */
int talk_own;                      /* Original: isn't used                 */
int scream_wait;                   /* before one can come back             */
int news_days;                     /* how long news are kept               */
int color_messages;                /* color codes in enter/exit messages   */
char *key_colormsg;
int global_cmds; /* Whether Hotel commands work outside the module. */
int global_colors; /* Whether Hotel color commands are available globally. */
char *glo_scan;                    /* the global commands                  */
char *glo_page;
char *glo_help;
char *glo_color;
int lock_private;                  /* Original: never set                  */
char *key_access; /* Key required to enter the Hotel. */
char *key_manager; /* Key required for Hotel manager access. */
char *key_look;                    /* look into locked rooms               */
char *key_staff; /* Key identifying Hotel staff accounts. */
char *key_banish; /* Key required to use the banish command. */
char *key_capture; /* Key required to use the capture command. */
char *key_mscan; /* Key required to use the manager scan. */
char *key_pasystem; /* Key required to use the public address system. */
char *key_news; /* Access key for the newsflash command. */
char *key_glocolor;
char *key_colorown;
char *key_gloscan;
char *key_glopage;
char *key_glohelp;
char *key_yell; /* Key required to yell across rooms. */
char *private_name;                /* "%s's room"                          */
char talk_prefix; /* Text prepended to room conversation. */
char direct_prefix; /* Prefix for speech addressed to selected guests. */
char whisper_prefix; /* Prefix used for private whispers. */
char *hotel_name; /* Primary display name of the Hotel. */
char *hotel_name2; /* Alternate display name of the Hotel. */
char *news_file; /* File used by the newsflash editor. */
int sleep_secs;                    /* "scan" shows who does nothing        */
char *unknown_room; /* Fallback text for a room the user cannot identify. */
char *main_room; /* Configured main room for entering the Hotel. */
int mask_size; /* Storage size of a Hotel channel mask. */
int last_seen;                     /* what count_in_room() found last      */
unsigned start_time;               /* when the BBS was started             */
unsigned start_date;
struct room *import_room;          /* room that is imported                */

/* The activation number goes in here. */
void
scramble(
unsigned long *number)
{
     *number=*number+ACTPLUS;
}

/* Mark the start of the Hotel room routines. */
void EXPORT
hotel_room_funcs(void)
{
}

/* ANSI sequence of a color 1-15. */
char *
color_code(
int color)
{
     static char bright[]="\x1b[0;1;37m";
     static char dark[]="\x1b[0;37m";
     static char none[]="";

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
int
count_in_room(
int chan,
struct room *rm)
{
     int n;
     int i;

     n=0;
     for (i=0 ; i < nterms ; i++) {
          if (i == chan) {
               continue;
          }
          if (user[i].flags&INVISB && !haskey(key_seeinv)) {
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
void
show_room(
int index,                         /*   -1=the current one                 */
int how)                           /*   0=has come in, 1=looks, -1=short   */
{
     struct room *rm=(index < 0 ? room : ROOM(index)); /* Room whose details will be displayed. */
     struct info *inf=(index < 0 ? info : &infos[index]); /* In-memory metadata for the displayed room. */
     int seen=-1;
     int first=-1;
     int last;
     int here=(guests[usrnum].room == rm->number); /* Whether the viewer is standing in the displayed room. */
     int flags;
     int i;
     int n;

     if (rm->flags&NONAME) {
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
          setbtv(user_db);
          setmem(vdaptr,USERSIZ,0);
          sprintf(vdaptr," %05d=description ",rm->number);
          if (acqbtv(vdaptr,vdaptr,0)) {
               flags=DESCREC->flags;
               HotelColorizeString(DESCREC->text+1,-1);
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
     call_hooks(-1,HOTDESCR,(index < 0 ? info : &infos[index])->hooks,rm->number,(char *)(long)(how > 0 ? 1 : 0));
     if (!HotelRoomHasType(rm->number,"NOEXITS")) {
          n=0;
          for (i=0 ; i < NEXIT ; i++) {
               if (inf->exits[i]&HIDEEXIT) {
                    continue;
               }
               if (rm->exits[i] || inf->exits[i]&HOOKEXIT) {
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
                    if (inf->exits[i]&HIDEEXIT) {
                         continue;
                    }
                    if (rm->exits[i] || inf->exits[i]&HOOKEXIT) {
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
     if (here && rm->flags&DARK) {
          prfmsg(YOURNUMB,guest_name(usrnum,1));
     }
     if (here && rm->flags&MASQ) {
          prfmsg(YOURCSTM,guest_name(usrnum,1));
     }
     HotelPrintPrompt();
     return(1);
}

/* Name of a room; "known" is the room. */
char *
room_name(
int number,                        /*   NULL=there is none                 */
int tell)
{
     static char key[7];
     int i;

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
     sprintf(key,"%05d",number);
     setbtv(room_db);
     if (acqbtv(vdatmp,key,0)) {
          known=&ROOMREC->room;
          return(known->name);
     }
     if (tell) {
          prfmsg(NOSUCHRM);
          outprf(usrnum);
     }
     return(NULL);
}

/* Only digits? */
int
is_number(
char *text)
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
int
room_number(
char *name,                        /*   "*"=private room of the user       */
int tell)                          /*   0=there is none                    */
{
     int i;

     if (is_number(name)) {
          i=atol(name);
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
     setbtv(room_db);
     setmem(vdatmp,sizeof(struct roomrec),0);
     known=&ROOMREC->room;
     if (acqbtv(vdatmp,name,1)) {
          return(known->number);
     }
     if (agebtv(vdatmp,name,1) && sameto(name,known->name)) {
          if (agtbtv(NULL,known->name,1) && sameto(name,room_db->key)) {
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
int
free_room(void)
{
     int i;
     struct user *up;
     int number;
     int chan;

     for (i=1 ; i < max_rooms ; i++) {
          if (ROOM(i)->number == 0) {
               return(i);
          }
     }
     for (i=1 ; i < max_rooms ; i++) {
          number=ROOM(i)->number;
          for (chan=0,up=user ; chan < nterms ; chan++,up++) {
               if (up->state != hotel_state && !(guests[chan].flags&INHOTEL)) {
                    continue;
               }
               if (guests[chan].room == number) {
                    break;
               }
          }
          if (chan == nterms) {
               return(i);
          }
     }
     shocst("HOTEL ROOM ARRAY FULL","Increase MAXROOMS option");
     prfmsg(RMARFULL);
     outprf(usrnum);
     return(-1);
}

/* Read a room, returns its index. */
int
load_room(
char *name,                        /*   -1=no place, -2=there is none      */
int number)                        /*   if there is no name                */
{
     static char key[60];
     int n;
     struct room *rm;
     struct info *inf;
     int changed;
     int i;

     if (is_number(name)) {
          number=atol(name);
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
          if (rm->exits[i] != 0) {
               sprintf(key,"%05d",rm->exits[i]);
               if (!acqbtv(NULL,key,0)) {
                    rm->exits[i]=0;
                    changed++;
               }
          }
     }
     if (changed) {
          save_room(rm,0);
     }
     inf=&infos[n];
     setmem(inf,sizeof(struct info),0);
     inf->index=n;
     init_room(n);
     call_hooks(-1,HOTLOAD,inf->hooks,rm->number,(char *)n);
     return(n);
}

/* Mark the start of the Hotel room creation routines. */
void EXPORT
hotel_newroom_funcs(void)
{
}

/* Remove a room and update its connections when deletion is permitted. */
int
delete_room(
struct room *rm)
{
     static char key[60];
     struct room *other;
     int i;
     int j;
     int changed;

     if (rm->number == 1) {
          prfmsg(DSTLOBBY);
          return(0);
     }
     for (i=0 ; i < nterms ; i++) {
          if (guests[i].flags&INHOTEL && guests[i].room == rm->number) {
               prfmsg(DSTRNOEM,uacoff(i)->userid);
               return(0);
          }
     }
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
     setbtv(user_db);
     sprintf(key," %05d=description ",rm->number);
     if (acqbtv(NULL,key,0)) {
          delbtv();
     }
     rstbtv();
     sprintf(key,"%05d",rm->number);
     setbtv(room_db);
     if (acqbtv(NULL,key,0)) {
          delbtv();
     }
     rstbtv();
     shocst("Hotel: destroyed room","(%d. %s)",rm->number,rm->name);
     changed=rm->number;
     for (j=0 ; j < max_rooms ; j++) {
          if (ROOM(i)->number == changed) {    /* Original: not j          */
               ROOM(i)->number=0;
          }
     }
     rm->number=0;
     return(1);
}

/* Persist a Hotel room and optionally recheck whether its occupants may
 * remain. */
void
save_room(
struct room *rm,
int check)                         /*   may the users there still be there? */
{
     int i;

     setbtv(room_db);
     sprintf(vdatmp,"%05d",rm->number);
     movmem(rm,&ROOMREC->room,sizeof(struct room));
     if (acqbtv(NULL,vdatmp,0)) {
          updbtv(vdatmp);
     }
     else {
          i=dinsbtv(vdatmp);
          if (!i) {
               prf("WARNING: couldn't create room %d!\n",rm->number);
               outprf(usrnum);
          }
          shocst("Hotel: update created room","(%d. %s)",rm->number,rm->name);
     }
     rstbtv();
     if (check) {
          for (i=0 ; i < nterms ; i++) {
               if (is_there(i,rm->number)) {
                    check_rights(i,rm,1);
               }
          }
     }
}

/* What a new room is like. */
void
default_room(
struct room *rm,
int private)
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
int
new_lobby(void)
{
     struct room *rm;

     rm=&((struct roomrec *)vdaptr)->room;
     setmbk(hotel_mb);
     setmem(vdaptr,sizeof(struct roomrec),0);
     default_room(rm,0);
     rm->number=1;
     sprintf(vdaptr,"%05d",rm->number);
     stzcpy(rm->owner,"Sysop",USERSIZ);
     stzcpy(rm->name,"Lobby",NAMSIZ);
     strcpy(rm->desc,"This is the lobby for the Hotel Annexia.");
     rm->entkey[0]='\0';
     setbtv(room_db);
     insbtv(vdaptr);
     rstbtv();
     shocst("Hotel: created lobby","(%d. %s)",rm->number,rm->name);
     return(rm->number);
}

/* A private room for a user, 0=no. */
int
new_private(
char *userid)
{
     struct room *rm=&((struct roomrec *)vdaptr)->room;
     int tries=0;
     long first;
     long n;
     long number;
     int i;

     first=numopt(PRVROOMF,2,32667);
     n=numopt(PRVROOML,first+1,32767)-first;
     sprintf(vdatmp,private_name,userid);
     i=room_number(vdatmp,0);
     if (i != 0) {
          return(i);
     }
     number=abs(now())%n;
     while (1) {
          rm->number=number+first;
          sprintf(vdaptr,"%05d",rm->number);
          if (!acqbtv(NULL,vdaptr,0)) {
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
     setmem(vdaptr,sizeof(struct roomrec),0);
     default_room(rm,1);
     rm->number=number+first;
     sprintf(vdaptr,"%05d",rm->number);
     stzcpy(rm->owner,userid,USERSIZ);
     sprintf(rm->name,private_name,userid);
     for (i=0 ; i < NEXIT ; i++) {
          rm->exits[i]=numopt(PRVRMC0+i,0,32767);
     }
     setbtv(room_db);
     dinsbtv(vdaptr);
     rstbtv();
     shocst("Hotel: created private room","(%d. %s)",rm->number,rm->name);
     return(rm->number);
}

/* Mark the start of the Hotel region routines. */
void EXPORT
hotel_region_funcs(void)
{
}

/* Load the Hotel's region table from its database. */
void
load_regions(void)
{
     int i;

     i=-1;
     setbtv(user_db);
     sprintf(vdatmp,region_key,0);
     if (!acqbtv(vdatmp,vdatmp,0)) {
          setmem(vdatmp,USRRECSIZ,0);
          sprintf(vdatmp,region_key,0);
          strcpy(REGREC->region.name,"Hotel");
          REGREC->region.first=1;
          REGREC->region.last=32767;
          REGREC->region.flags=SEEOUT|SEEIN;
          strcpy(REGREC->region.yellkey,key_yell);
          insbtv(vdatmp);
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
     } while (agtbtv(vdatmp,vdatmp,0));
}

/* Find its region and add-ons. */
void
init_room(
int index)                         /*   -1=all rooms                       */
{
     struct room *rm;
     struct info *inf;
     int i;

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

void EXPORT
hotel_cmd1_funcs(void)
{
}

/* Check whether the guest can leave and process the departure. */
int
leave_hotel(void)
{
     if (guest->captured) {
          prfmsg(CAPTNOES);
          return(0);
     }
     if (inout_wait != 0 && (int)(lngtck-guest->inout) < inout_wait) {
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
int
go_direction(
int direction)
{
     if (info->exits[direction]&HOOKEXIT) {
          if (call_hooks(usrnum,HOTWAY,info->hooks,room->number,(char *)(long)direction) == 1) {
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
int
cmd_join(
char *name)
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
int
cmd_scan(void)
{
     struct room *rm;
     int number;
     int how;
     struct region *region;
     int told;
     int i;
     int j;
     int secs;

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
               if (rm->flags&DARK) {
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
                    if (rm->flags&NONAME) {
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
               if (rm->flags&MASQ) {
                    prfmsg(SCANRMSQ);
                    continue;
               }
               for (othusn=0 ; othusn < nterms ; othusn++) {
                    OTHER(othusn);
                    if (user[othusn].flags&INVISB && !haskey(key_seeinv)) {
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
int
cmd_mscan(void)
{
     struct room *rm;
     struct region *region;
     int told;
     int i;
     int j;
     int chan;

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
               for (chan=0 ; chan < nterms ; chan++) {
                    OTHER(chan);
                    if (!CANSEE) {
                         continue;
                    }
                    if (INROOM(othusn) && guests[othusn].room == rm->number) {
                         break;
                    }
               }
               if (chan == nterms) {
                    continue;
               }
               if (!told) {
                    prfmsg(MSCNRGN,region->name);
                    told=TRUE;
               }
               if (rm->flags&NONAME) {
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
               for (chan=0 ; chan < nterms ; chan++) {
                    OTHER(chan);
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
int
cmd_showkeys(void)
{
     int i;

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
void
cmd_whisper(
char *text)
{
     char *whole;
     int n;
     int i;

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
          strcat(vdatmp," ");
          strcat(vdatmp,text+1);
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

     guest->whispall=find_all;
     if (text != NULL) {
          prfmlt(USERWHIS,guest_name(usrnum,1),text);
          HotelOutput(0);
          prfmsg(USENTWHS,guest_name(-1,1));
          prompt=TRUE;
     }
}

/* Say something to some users. */
void
cmd_direct(
char *text)
{
     char *whole;
     int n;
     int i;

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
          strcat(vdatmp," ");
          strcat(vdatmp,text+1);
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
int
cmd_forget(
char *name,
int forget)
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
void
cmd_invite(
char *name,
int invite)                        /*   0=no longer                        */
{
     int how;
     int seen;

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
int
cmd_describe(
char *text)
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
int
cmd_longdesc(void)
{
     if (!(guest->flags&MAYDESC)) {
          prfmsg(CMDDENY);
          return(1);
     }
     setmem(vdaptr,sizeof(struct descrec),0);
     if (room->flags&LONGDESC) {
          setbtv(user_db);
          sprintf(vdaptr," %05d=description ",room->number);
          geqbtv(vdaptr,vdaptr,0);
          rstbtv();
     }
     goes_away(usrnum,NULL);
     usrptr->substt=2;
     sprintf(vdaptr+USRRECSIZ,"LONGDESC for %d. %s",room->number,room->name);
     vdaptr[USRRECSIZ+78]='\0';
     guest->flags|=EDITING;
     bgncnc();
     cncall();
     (*bgnedt)(TEXTSIZ,DESCREC->text,78,vdaptr+USRRECSIZ,desc_done,64);
     return(1);
}

/* Remove the room's stored long description. */
int
clear_longdesc(void)
{
     if (!(guest->flags&MAYDESC)) {
          prfmsg(CMDDENY);
          return(1);
     }
     setbtv(user_db);
     sprintf(vdaptr," %05d=description ",room->number);
     if (acqbtv(NULL,vdaptr,0)) {
          delbtv();
     }
     rstbtv();
     room->flags&=~LONGDESC;
     save_room(room,0);
     prfmsg(DESCERAS);
     return(1);
}

/* Handle a request to move directly to a named or numbered room. */
void
cmd_goto(
char *name)
{
     int i;

     if (HotelRoomHasType(room->number,"NOGOFROM")) {
          prfmsg(NOGOFROM);
          return;
     }
     i=load_room(name,0);
     if (i >= 0) {
          if (!(ROOM(i)->flags&CANGOTO) && !ISMANAGER) {
               prfmsg(NOTELPRT);
               return;
          }
          move_user(usrnum,ROOM(i)->number,guest->room);
     }
}

/* Give or take a user's key to the current room. */
int
cmd_givekey(
char *name,
int give)                          /*   0=take it                          */
{
     int i;
     int seen;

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
void
cmd_newroom(void)
{
     struct room *rm;
     char *name;
     int number;

     rm=&((struct roomrec *)vdaptr)->room;
     number=atol(margv[1]);
     if (number <= 0 || margc < 3) {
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
     setbtv(room_db);
     sprintf(vdaptr,"%05d",number);
     if (qeqbtv(vdaptr,0)) {
          prfmsg(RNOINUSE);
          return;
     }
     stzcpy(rm->name,name,NAMSIZ);
     if (qeqbtv(rm->name,1)) {
          prfmsg(RNMINUSE);
          return;
     }
     setmem(vdaptr,sizeof(struct roomrec),0);
     default_room(rm,0);
     rm->number=number;
     sprintf(vdaptr,"%05d",number);
     stzcpy(rm->owner,usaptr->userid,USERSIZ);
     stzcpy(rm->name,name,NAMSIZ);
     if (!dinsbtv(vdaptr)) {
          prfmsg(RNMINUSE);
          return;
     }
     shocst("Hotel: created room","(%d. %s)",rm->number,rm->name);
     prfmsg(RMCREATD);
}

/* New private room for a user. */
int
cmd_newproom(
char *userid)
{
     int i;

     setbtv(user_db);
     i=acqbtv(vdatmp,userid,0);
     rstbtv();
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
          setbtv(user_db);
          geqbtv(vdatmp,userid,0);
          ((struct userrec *)vdatmp)->options.starroom=i;
          updbtv(vdatmp);
          rstbtv();
     }
     prfmsg(NEWPROOM,i,userid);
     return(1);
}

/* Connect an exit from the current room to the requested destination. */
int
cmd_connect(
int connect)                       /*   0=disconnect                       */
{
     struct room *rm; /* Room resolved as the target of the connection. */
     char *name;
     int exit; /* Direction whose connection will change. */
     int i;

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
     if (rm->number == room->number) {
          prfmsg(CONNSAME);
          return(1);
     }
     if (rm->flags&NONAME && !ISMANAGER) {
          prfmsg(CONNNONM);
          return(1);
     }
     if (!(rm->flags&CANGOTO) && !ISMANAGER) {
          prfmsg(CONNNOTP);
          return(1);
     }
     room->exits[exit]=rm->number;
     save_room(room,0);
     prfmsg(RMCONN,room_name(rm->number,0),dirnames[exit]);
     return(1);
}

/* Next room of the directory. */
int
dir_cycle(
int stop)
{
     struct room *rm;
     unsigned flags;

     rm=&((struct roomrec *)vdaptr)->room;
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
     setbtv(room_db);
     if (agebtv(vdaptr,guest->dirname,(int)guest->dirkey)) {
          stzcpy(guest->dirname,room_db->key,DESCSIZ);
          if (rm->flags&NONAME) {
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
          if (qgtbtv(guest->dirname,(int)guest->dirkey)) {
               stzcpy(guest->dirname,room_db->key,DESCSIZ);
               rstbtv();
               rstmbk();
               return(1);
          }
     }
     rstbtv();
     prfmsg(DIRTAIL);
     rstmbk();
     outprf(usrnum);
     HotelPrintPrompt();
     return(0);
}

/* List the rooms: "dir 100", "dir s",. */
int
cmd_dir(
int all)                           /*   "dir keys"; also closed ones       */
{
     char *cp;

     guest->dirkey=0;
     strcpy(guest->dirname,"00001");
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
                    stzcpy(guest->dirname,margv[1],DESCSIZ);
               }
               else {
                    guest->dirkey=0;
                    sprintf(guest->dirname,"%05d",(int)atol(margv[1]));
               }
          }
     }
     if (guest->flags&DIRKEYS) {
          prfmsg(DIRHEADK);
     }
     else if (guest->dirkey == 0) {
          prfmsg(DIRHEADN,(int)atol(guest->dirname));
     }
     else {
          prfmsg(DIRHEADA,guest->dirname);
     }
     HotelCaptureCycles(dir_cycle);
     HotelDontPrintPrompt();
     return(1);
}

/* Open the editor for the current Hotel room. */
int
cmd_roomedit(void)
{
     goes_away(usrnum,NULL);
     edit_room();
     return(1);
}

/* Dispatch the Hotel editing command. */
int
cmd_edit(void)
{
     goes_away(usrnum,NULL);
     edit_options();
     return(1);
}

/* Restrict a named user's access to the current room for a specified
 * time. */
int
cmd_banish(void)
{
     char *name;
     long secs; /* Requested duration of the ban in seconds. */
     int seen;

     secs=atol(margv[1]);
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
     OPTIONS(othusn)->banned=time(NULL)+secs;
     OPTIONS(othusn)->bandate=start_date;
     OPTIONS(othusn)->bantime=start_time;
     save_options(othusn);
     if (ISIN(othusn)) {
          user[othusn].substt=4;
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
int
cmd_unbanish(void)
{
     char *name;
     int seen;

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
void
cmd_destroy(
char *name)
{
     int i;

     i=load_room(name,0);
     if (i >= 0) {
          if (delete_room(ROOM(i))) {
               prfmsg(DSTRSUCC);
          }
     }
}

/* Write the next room to the file. */
int
export_cycle(
int stop)
{
     struct room *rm;
     char *cp;
     int number;
     int i;

     rm=&((struct roomrec *)vdaptr)->room;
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
     setbtv(room_db);
     if (agebtv(vdaptr,guest->dirname,0)) {
          stzcpy(guest->dirname,room_db->key,DESCSIZ);
          number=rm->number;
          prfmsg(EXPTPROG,rm->number,rm->name);
          outprf(usrnum);
          fprintf(export_file,"Room %d\n",rm->number);
          fprintf(export_file,"    name   %s\n",rm->name);
          fprintf(export_file,"    owner  %s\n",rm->owner);
          fprintf(export_file,"    flags  %s\n",l2as(rm->flags));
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
               setbtv(user_db);
               sprintf(vdaptr," %05d=description ",rm->number);
               if (acqbtv(vdaptr,vdaptr,0)) {
                    for (cp=DESCREC->text ; *cp != '\0' ; cp++) {
                         if (*cp == '\r') {
                              *cp='\n';
                         }
                    }
                    fprintf(export_file,"    BEGIN LONG DESCRIPTION\n");
                    fprintf(export_file,"%s\n",DESCREC->text+1);
                    fprintf(export_file,"    END LONG DESCRIPTION\n");
               }
               rstbtv();
          }
          call_hooks(-1,HOTEXPORT,EVERYROOM,number,NULL);
          fprintf(export_file,"    END ROOM\n");
          if (qgtbtv(guest->dirname,0)) {
               stzcpy(guest->dirname,room_db->key,DESCSIZ);
               rstbtv();
               rstmbk();
               return(1);
          }
     }
     fclose(export_file);
     export_file=NULL;
     rstbtv();
     prfmsg(EXPTDONE);
     rstmbk();
     outprf(usrnum);
     HotelPrintPrompt();
     return(0);
}

/* Write all rooms to a text file. */
int
cmd_export(void)
{
     char *name;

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
     strcpy(guest->dirname,"00001");
     setbtv(room_db);
     qlobtv(0);
     prfmsg(EXPTBEGN,name);
     fprintf(export_file,"; HOTELeconference room export file\n");
     gabbtvl(NULL,absbtv(),0,0);
     HotelCaptureCycles(export_cycle);
     HotelDontPrintPrompt();
     return(1);
}

/* Read the next room from the file. */
int
import_cycle(
int stop)
{
     struct room *rm=NULL;
     char *cp;
     int number;
     int i;
     int nholder;
     int longdesc=FALSE;
     int skip=FALSE;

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
                    setbtv(user_db);
                    sprintf(vdaptr," %05d=description ",rm->number);
                    if (strlen(DESCREC->text) != 0) {
                         if (acqbtv(NULL,vdaptr,0)) {
                              updbtv(vdaptr);
                         }
                         else {
                              setmem(vdaptr,USERSIZ,0);
                              sprintf(vdaptr," %05d=description ",rm->number);
                              insbtv(vdaptr);
                         }
                         rm->flags|=LONGDESC;
                    }
                    else {
                         if (acqbtv(NULL,vdaptr,0)) {
                              delbtv();
                         }
                         rm->flags&=~LONGDESC;
                    }
                    rstbtv();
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
               number=atol(vdatmp+5);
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
          else if (sameto("    flags",vdatmp)) {
               rm->flags=atol(vdatmp+11)&~LONGDESC;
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
                    cp=strtok(vdatmp," \t\r\n");
                    for (i=0 ; i < NEXIT ; i++) {
                         cp=strtok(NULL," \t\r\n");
                         rm->exits[i]=atol(cp);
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
                    call_hooks(-1,HOTIMPORT,EVERYROOM,rm->number,vdatmp+11);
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
int
cmd_import(void)
{
     char *name;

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
int
look_user(
char *name)
{
     char *cp;

     HotelSetFindMask(NULL,0,2);
     if (find_users(name,FINDMASQ|FINDONE|FINDQUIET) == NULL) {
          return(0);
     }
     OTHER(LASTFOUND);
     if (room->flags&DARK) {
          prfmsg(LOOKDARK);
     }
     else if (room->flags&MASQ) {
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
int
cmd_look(void)
{
     struct room *rm;
     char *name;
     int i;
     int number;
     int access;
     int index;

     name=margv[1];
     if (is_number(name)) {
          i=9999;
          number=atol(name);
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
               if (call_hooks(usrnum,HOTWAY,info->hooks,room->number,(char *)(i|0x10000L)) == 1) {
                    return(1);
               }
          }
          if (number == 0) {
               prfmsg(LOOKWALL);
               return(1);
          }
     }
     index=load_room(NULL,number);
     if (index < 0) {
          return(1);
     }
     rm=ROOM(index);
     access=rights(usrnum,rm);
     if (access&MAYENTER) {
          show_room(index,1);
     }
     else if (haskey(key_look)) {
          show_room(index,1);
     }
     else if (rm->flags&NONAME) {
          prfmsg(LOOKDENY,"that room");
     }
     else {
          prfmsg(LOOKDENY,rm->name);
     }
     return(1);
}

/* Set or report the caller's Hotel manager mode. */
int
cmd_manager(void)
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
int
cmd_scream(void)
{
     char sex;

     if (room->flags&NOMEN) {
          sex='M';
     }
     else if (room->flags&NOWOMEN) {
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
int
cmd_types(
int add)                           /*   0=remove                           */
{
     int i;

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
               fndkey(margv[i],room->types,1);
          }
     }
     save_room(room,0);
     init_room(info->index);
     return(1);
}

/* List the room types registered with the Hotel. */
int
cmd_showtypes(void)
{
     show_types();
     prfmsg(SHOWTYPE,global_types,regions[info->region].types,room->types);
     return(1);
}

/* List the games available through Hotel add-ons. */
int
cmd_games(void)
{
     struct hook *hook;
     int i;

     prfmsg(GAMEHEAD);
     for (i=0,hook=hooks ; i < nhooks ; i++,hook++) {
          (*hook->rou)(HOTGAMES,0,NULL);
     }
     setmbk(hotel_mb);
     prfmsg(GAMETAIL);
     return(1);
}

/* Toggle the current room's deadbolt and announce the change. */
int
cmd_deadbolt(void)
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
void EXPORT
hotel_cmd2_funcs(void)
{
}

/* Set the current room's knock policy or knock at another room. */
int
cmd_knock(
char *where)
{
     int i;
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
     i=rights(usrnum,rm);
     if (i&MAYENTER) {
          prfmsg(KNOKWHY);
          return(1);
     }
     if (!(i&MAYKNOCK)) {
          prfmsg(KNOKNOPR);
          return(1);
     }
     prfmlt(KNOKHEAR,usaptr->userid);
     HotelRoomOutput(rm->number,usrnum);
     guest->knocked=lngtck;
     prfmsg(KNOKSUCC,rm->flags&NONAME ? "that room" : rm->name);
     return(1);
}

/* Expand and run a caller's saved Hotel command macro. */
int
do_macro(void)
{                                  /*   there, "/1" is replaced            */
     static int in_macro=FALSE;
     int number=margv[0][2]-'1';
     char *arg;
     int length=0;
     char *from;
     char *to=vdatmp;
     int n=0;
     int rc;

     if (in_macro) {
          prfmsg(MACRLOOP);
          return(1);
     }
     if (number < 0 || number >= NMACRO) {
          prfmsg(MACRBADN);
          return(1);
     }
     if (margc > 1) {
          arg=margv[1];
          rstrin();
          length=strlen(arg);
     }
     else {
          arg=nowhere;
     }
     for (from=opts->macros[number] ; *from != '\0' ; from++) {
          if (n >= INPSIZ) {
               break;
          }
          if (from[0] == '/' && from[1] == '1') {
               from++;
               strcpy(to,arg);
               n+=length;
               to+=length;
          }
          else {
               *to++=*from;
               n++;
          }
     }
     if (n >= INPSIZ) {
          prfmsg(MACROVER);
          return(1);
     }
     if (n == 0) {
          prfmsg(MACREMPT);
          return(1);
     }
     *to='\0';
     stzcpy(input,vdatmp,INPSIZ);
     parsin();
     in_macro=TRUE;
     rc=command();
     in_macro=FALSE;
     return(rc);
}

/* Bring a user here and keep them. */
int
cmd_capture(
int capture)                       /*   0=let them go                      */
{
     char *name;
     int seen;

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
          if (guest->room != guests[othusn].room) {
               move_user(othusn,guest->room,guests[othusn].room);
          }
          user[othusn].flags|=NOGLOB;
     }
     else {
          guests[othusn].captured=0;
          prfmlt(RELEASED,usaptr->userid);
          seen=injoth();
          clrmlt();
          check_rights(othusn,guests[othusn].rm,1);
          user[othusn].flags&=~NOGLOB;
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
int
cmd_private(void)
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
int
cmd_pasystem(void)
{
     char *text;

     text=margv[1];
     rstrin();
     prfmlt(PASYSTEM,guest_name(usrnum,0),text);
     HotelSetFindMask(NULL,0,17);
     HotelOutput(4);
     return(1);
}

/* For everybody in the region. */
int
cmd_yell(void)
{
     char *text;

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
int
cmd_chown(void)
{                                  /*   hdluid()'s questions               */
     char *name;
     char *userid;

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
int
talk(void)
{
     char *text;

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
int
cmd_page(
char *text)
{
     int busy=TRUE;
     int off=FALSE;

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

/* Dispatch the newsflash command to its browsing or editing operation. */
int
cmd_newsflash(void)
{
     int i;
     int last;

     if (margc == 1) {
          prfmsg(NEWSLNEW);
          new_news(0);
          return(1);
     }
     i=atol(margv[1]);
     if (i > 0) {
          prfmsg(NEWSLNUM,i);
          if (!show_news(i,0)) {
               prfmsg(NEWSLDEL);
          }
          return(1);
     }
     if (sameas(margv[1],"LIST")) {
          i=atol(HotelGetEnv("~~~MASTER~~~","NEWSF:","1"));
          last=atol(HotelGetEnv("~~~MASTER~~~","NEWSL:","0"));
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
          (*bgnedt)(NEWSSIZ,NEWSREC->text,70,NEWSREC->subject,news_done,12);
          return(1);
     }
     if (sameas(margv[1],"edit")) {
          if (margc < 3) {
               prfmsg(HELPNWSM);
               return(1);
          }
          i=atol(margv[2]);
          if (i <= 0) {
               prfmsg(HELPNWSM);
               return(1);
          }
          setmem(vdaptr,USERSIZ,0);
          sprintf(vdaptr," newsflash=%05d ",i);
          setbtv(user_db);
          if (!acqbtv(vdaptr,vdaptr,0)) {
               prfmsg(NEWSNEDT,i);
               rstbtv();
               return(1);
          }
          rstbtv();
          goes_away(usrnum,NULL);
          usrptr->substt=3;
          guest->flags|=EDITING;
          bgncnc();
          cncall();
          (*bgnedt)(NEWSSIZ,NEWSREC->text,70,NEWSREC->subject,news_done,0);
          return(1);
     }
     if (sameas(margv[1],"del")) {
          if (margc < 3) {
               prfmsg(HELPNWSM);
               return(1);
          }
          i=atol(margv[2]);
          if (i <= 0) {
               prfmsg(HELPNWSM);
               return(1);
          }
          setmem(vdaptr,USERSIZ,0);
          sprintf(vdaptr," newsflash=%05d ",i);
          setbtv(user_db);
          if (acqbtv(NULL,vdaptr,0)) {
               prfmsg(NEWSDEL,i);
               news_to_file(user_db->data,"deleted");
               delbtv();
          }
          else {
               prfmsg(NEWSNDEL,i);
          }
          rstbtv();
          return(1);
     }
     prfmsg(HELPNEWS);
     prfmsg(HELPNWSM);
     return(1);
}

/* The exits of this room. */
int
cmd_map(void)
{
     int may;
     struct room *rm;
     int i;
     int n;

     if (!ISMANAGER && room->flags&NONAME) {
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
               may=(call_hooks(usrnum,HOTWAY,info->hooks,room->number,(char *)(i|0x30000L)) == 1 ? 1 : 0);
               vdatmp[0]='\0';
               call_hooks(usrnum,HOTWAY,info->hooks,room->number,(char *)(i|0x20000L));
               prfmsg(may ? MAPLINKY : MAPLINKN,dirnames[i],vdatmp[0] != '\0' ? vdatmp : "(?)");
          }
          else if (room->exits[i] != 0) {
               n=load_room(NULL,room->exits[i]);
               if (n < 0) {
                    continue;
               }
               rm=ROOM(n);
               may=(rights(usrnum,rm)&MAYENTER ? 1 : 0);
               if (rm->flags&NONAME) {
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
int
cmd_region(void)
{
     struct region *region;
     int number;
     int i;
     int empty;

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
          setbtv(user_db);
          if (acqbtv(NULL,vdatmp,0)) {
               delbtv();
          }
          rstbtv();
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
int
cmd_rename(void)
{
     char *name;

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
     setbtv(room_db);
     if (qeqbtv(name,1)) {         /* Original: no rstbtv()                */
          prfmsg(RNMINUSE);
          return(1);
     }
     prfmsg(RENAMESC,name);
     stzcpy(room->name,name,NAMSIZ);
     save_room(room,1);
     return(1);
}

/* This is the user's private room. */
int
cmd_setstar(void)
{
     opts->starroom=guest->room;
     save_options(usrnum);
     prfmsg(SETSTARR);
     return(1);
}

#define HELPON(word,message)            \
     if (sameto(topic,word)) {          \
          prfmsg(message);              \
          return(1);                    \
     }

/* Print help for the requested Hotel topic if it is recognized. */
int
help_topic(
char *topic)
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
     HELPON("macros",HELPMACR);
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
          prfmsg(HELPGLOB,glo_help,glo_scan,glo_page);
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
          HELPON("roomedit",RMEDHELP);
          HELPON("showtypes",HELPTYPE);
          if (sameto(topic,"chown")) {
               prfmsg(HELPCHOW,room->owner);
               return(1);
          }
     }
     if (call_hooks(usrnum,HOTTOPIC,info->hooks,room->number,topic)) {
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
int
command(void)
{                                  /*   0=leaves the hotel                 */
     char *cp;
     int direction;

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
     if (call_hooks(usrnum,HOTFIRST,info->hooks,room->number,NULL)) {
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
               call_hooks(usrnum,HOTTOPIC,info->hooks,room->number,NULL);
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
               return(leave_hotel() ? 0 : 1);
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
               if (COMMAND("roomedit")) {
                    return(cmd_roomedit());
               }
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

          }
     }
     if (sameto("/m",margv[0]) && margv[0][2] >= '1' && margv[0][2] <= '8' && margv[0][3] == '\0') {
          return(do_macro());
     }
     if (call_hooks(usrnum,HOTINPUT,info->hooks,room->number,NULL)) {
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
int EXPORT
anxversion__me(
struct anxversion *answer)
{
     if (answer == NULL) {
          return(0);
     }
     stzcpy(answer->name,"HOTELeconference",sizeof(answer->name));
     stzcpy(answer->version,"1.09",sizeof(answer->version));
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
               if (ISIN(i)) {
                    ((int *)answer)[i]=1;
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
void EXPORT
reload__anxhotel(void)
{
     static int loaded=FALSE;
     char *cp;
     int c;

     setmbk(hotel_mb);
     if (loaded) {
          free(key_colormsg);
          free(global_types);
          free(glo_scan);
          free(glo_help);
          free(glo_page);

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
               ascii_ok[(unsigned)*cp>>5]|=(1L<<(*cp&31));
          }
     }
     unknown_room=stgopt(UNKROOM);
     main_room=stgopt(MAINROOM);
     rstmbk();
}

/* Initialize this module. */
void EXPORT
init__anxhotel(void)
{
     static char demo[]="(only users with MASTER key can enter)";
     int i;

     usrnum=-1;
     anxLoaderInit();
     checkbbs("ANXHOTEL.DLL");
     stzcpy(hotel_module.descrp,gmdnam("anxhotel.MDF"),MNMSIZ);
     hotel_state=register_module(&hotel_module);
     hotel_mb=opnmsg("anxhotel.mcv");
     room_db=opnbtv("anxhroom.dat",sizeof(struct roomrec));
     user_db=opnbtv("anxhuser.dat",USRRECSIZ);
     env_db=opnbtv("anxhenv.dat",sizeof(struct envrec));
     dclvda(sizeof(struct roomrec));
     dclvda(USRRECSIZ);
     dclvda(1024);
     dclvda(2678);                 /*   sizes of the editors' work areas   */
     dclvda(1172);
     dclvda(512);
     reload__anxhotel();
     max_rooms=numopt(MAXROOMS,1,32767);
     max_regions=numopt(MAXRGNS,1,255);
     checkact(anxstgopt(SERIAL),anxproduct);
     showact("HOTELeconference",demo);
     guests=(struct guest *)alczer(nterms*sizeof(struct guest));
     infos=(struct info *)alczer(max_rooms*sizeof(struct info));
     regions=(struct region *)alczer(max_regions*sizeof(struct region));
     options=alcblok((unsigned)nterms,sizeof(struct options));
     rooms=alcblok((unsigned)max_rooms,sizeof(struct room));
     nmask=(nterms+63)/32;
     mask_size=nmask*sizeof(long);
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
     if (!fedit_link()) {
          shocst("WARNING: Hotel editors","FEdit missing or wrong version - see release notes");
     }
     shocst("HOTELeconference 1.09","(global cmds+colors %s+%s, compiled with WG & BC4.5)",
            global_cmds ? "ON" : "OFF",global_cmds && global_colors ? "ON" : "OFF");
}

/* User logon supplemental routine. */
int
hotel_logon(void)
{
     static int lobby=FALSE;       /*   was it looked for?                 */
     int colors;
     int i;

     colors=FALSE;
     if (!hooks_told) {
          call_hooks(usrnum,HOTLOAD,EVERYROOM,-1,(char *)(long)max_rooms);
          hooks_told=TRUE;
     }
     setmbk(hotel_mb);
     switch_user(usrnum);
     if (!lobby && load_room(NULL,1) < 0) {
          new_lobby();
          load_room(NULL,1);
          lobby=TRUE;
     }
     setbtv(user_db);
     if (acqbtv(vdatmp,usaptr->userid,0)) {
          movmem(&((struct userrec *)vdatmp)->options,opts,sizeof(struct options));
     }
     else {
          default_options();
     }
     convert_options();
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
          random_number=((random_number-100)*131L+1)%895+100;
          for (i=0 ; i < nterms ; i++) {
               if (guests[i].number == random_number) {
                    break;
               }
          }
     } while (i < nterms);
     guests[usrnum].number=random_number;
     memcpy(guests[usrnum].knows,all_users,USRMASKSIZ);
     return(0);
}

/* User logoff supplemental routine. */
int
hotel_logoff(void)
{
     return(0);
}

/* Hangup (lost carrier) routine. */
void
hotel_hangup(void)
{
     struct guest *other;
     int i;
     int j;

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

          }
     }
}

/* Finish-up (sys shutdown) routine. */
void
hotel_finish(void)
{
     clsmsg(hotel_mb);
     clsbtv(room_db);
     clsbtv(user_db);
     clsbtv(env_db);
}

/* Delete-account routine. */
void
hotel_delete(
char *userid)
{
     setbtv(user_db);
     if (acqbtv(NULL,userid,0)) {
          delbtv();
     }
     rstbtv();
     setbtv(room_db);
     while (acqbtv(vdatmp,userid,2)) {
          delete_room(&ROOMREC->room);
     }
     rstbtv();
     setbtv(env_db);
     if (acqbtv(NULL,userid,0)) {
          delbtv();
     }
     rstbtv();
}

/* Status-input routine: runs the. */
void
hotel_status(void)
{                                  /*   function of HotelCaptureCycles()   */
     if (status == CYCLE && guests[usrnum].cycle != NULL) {
          if (btuoba(usrnum) < 500 || (*guests[usrnum].cycle)(0)) {
               btuinj(usrnum,CYCLE);
          }
          else {
               guests[usrnum].cycle=NULL;
          }
     }
     else {
          dfsthn();
     }
}

/* Our variables for this user. */
void
switch_user(
int chan)
{
     if (chan < 0 || chan > nterms) {
          catastro("HOTEL TRIED TO SWITCH TO BAD USRNUM = %d",usrnum);
     }
     if (chan != usrnum) {
          curusr(chan);
     }
     guest=&guests[usrnum];
     opts=OPTIONS(usrnum);
     if (usrptr->class == ACTUSR && usrptr->state == hotel_state && usrptr->substt != 0) {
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
int
page_user(
int client)                        /*   may a Worldgroup client show it?   */
{
     char *text;
     int rc;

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
void EXPORT
hotel_global_funcs(void)
{
}

/* Outside of the hotel, too. */
int
global_command(void)
{
     char *cp;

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
               prfmsg(HELPGLOB,glo_help,glo_scan,glo_page);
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
          if (*glo_page != '\0' && sameas(margv[0],glo_page) && haskey(key_glopage)) {
               setmbk(hotel_mb);
               prfmsg(HELPPAGE);
               rstmbk();
               outprf(usrnum);
               return(1);
          }
     }
     if (margc > 1) {
          if (*glo_page != '\0' && sameas(margv[0],glo_page) && haskey(key_glopage)) {
               setmbk(hotel_mb);
               if (margc == 2 && sameas(margv[1],"?")) {
                    prfmsg(HELPPAGE);
               }
               else {
                    cp=margv[1];
                    rstrin();
                    if (opts->flags&LOGGEDON) {
                         cmd_page(cp);
                    }
                    else {
                         prfmsg(NOLOGYET);
                    }
               }
               rstmbk();
               outprf(usrnum);
               return(1);
          }
     }
     return(0);
}

/***************************************************************************
 *   Text variables, in pairs: of the user and of the other user           *
 ***************************************************************************/

void EXPORT
hotel_text_vars(void)
{
}

/* Color of what they say. */
char *
var_ucolor(void)
{
     int color;

     color=OPTIONS(usrnum)->color;
     return(color_code(color != 0 ? color : talk_color));
}

/* Return the other user's ANSI talk color using the default as needed. */
char *
var_ocolor(void)
{
     int color;

     color=OPTIONS(othusn)->color;
     return(color_code(color != 0 ? color : talk_color));
}

/* Name in masquerade rooms. */
char *
var_umasque(void)
{
     char *name;

     name=OPTIONS(usrnum)->masque;
     return(*name != '\0' ? name : usaptr->userid);
}

/* Return the other user's masquerade name, falling back to their user
 * ID. */
char *
var_omasque(void)
{
     char *name;

     name=OPTIONS(othusn)->masque;
     return(*name != '\0' ? name : uacoff(othusn)->userid);
}

/* In dark rooms. */
char *
var_unumber(void)
{
     return(l2as(guests[usrnum].number));
}

/* Format the anonymous number assigned to the other guest. */
char *
var_onumber(void)
{
     return(l2as(guests[othusn].number));
}

/* What they look like. */
char *
var_udesc(void)
{
     return(OPTIONS(usrnum)->desc);
}

/* Return the other user's configured description. */
char *
var_odesc(void)
{
     return(OPTIONS(othusn)->desc);
}

/* Return the current guest's region name. */
char *
var_uregion(void)
{
     int index;

     if (!ISIN(usrnum)) {
          return(nowhere);
     }
     index=guests[usrnum].inf->region;
     return(regions[index].name);
}

/* Return the name of the other guest's region. */
char *
var_oregion(void)
{
     int index;

     if (!ISIN(othusn)) {
          return(nowhere);
     }
     index=guests[othusn].inf->region;
     return(regions[index].name);
}

/* Format the current guest's room number subject to region visibility. */
char *
var_uroomno(void)
{
     struct region *region;

     if (!ISIN(usrnum)) {
          return(nowhere);
     }
     region=&regions[guests[usrnum].inf->region];
     if (!(region->flags&SEEOUT) || !(region->flags&SEEIN)) {
          return(unknown_room);
     }
     if (guests[usrnum].rm->flags&(NONAME|MASQ|DARK)) {
          return(unknown_room);
     }
     return(l2as(guests[usrnum].room));
}

/* Format the other guest's room number subject to region visibility. */
char *
var_oroomno(void)
{
     struct region *region;

     if (ISIN(othusn)) {           /* Original: "!" is missing             */
          return(nowhere);
     }
     region=&regions[guests[othusn].inf->region];
     if (!(region->flags&SEEOUT) || !(region->flags&SEEIN)) {
          return(unknown_room);
     }
     if (guests[othusn].rm->flags&(NONAME|MASQ|DARK)) {
          return(unknown_room);
     }
     return(l2as(guests[othusn].room));
}

/* Return the current guest's room name subject to region visibility. */
char *
var_uroom(void)
{
     struct region *region;

     if (!ISIN(usrnum)) {
          return(nowhere);
     }
     region=&regions[guests[usrnum].inf->region];
     if (!(region->flags&SEEOUT) || !(region->flags&SEEIN)) {
          return(unknown_room);
     }
     if (guests[usrnum].rm->flags&(NONAME|MASQ|DARK)) {
          return(unknown_room);
     }
     return(guests[usrnum].rm->name);
}

/* Return the other guest's room name subject to region visibility. */
char *
var_oroom(void)
{
     struct region *region;

     if (!ISIN(othusn)) {
          return(nowhere);
     }
     region=&regions[guests[othusn].inf->region];
     if (!(region->flags&SEEOUT) || !(region->flags&SEEIN)) {
          return(unknown_room);
     }
     if (guests[othusn].rm->flags&(NONAME|MASQ|DARK)) {
          return(unknown_room);
     }
     return(guests[othusn].rm->name);
}

/* Return the primary name configured for the Hotel. */
char *
var_hotel(void)
{
     return(hotel_name);
}

/* Return the alternate name configured for the Hotel. */
char *
var_hotel2(void)
{
     return(hotel_name2);
}

/* The last users found. */
char *
var_toname(void)
{
     return(HotelUserPronoun(-1,0,0,-1));
}

/* Return a subject pronoun for the last recipients found. */
char *
var_tohe(void)
{
     return(HotelUserPronoun(-1,0,0,0));
}

/* Return an object pronoun for the last recipients found. */
char *
var_tohim(void)
{
     return(HotelUserPronoun(-1,0,1,0));
}

/* Return a possessive pronoun for the last recipients found. */
char *
var_tohis(void)
{
     return(HotelUserPronoun(-1,0,2,0));
}

/* Return the sender's subject pronoun. */
char *
var_fromhe(void)
{
     return(HotelUserPronoun(usrnum,2,0,0));
}

/* Return the sender's object pronoun. */
char *
var_fromhim(void)
{
     return(HotelUserPronoun(usrnum,2,1,0));
}

/* Return the sender's possessive pronoun. */
char *
var_fromhis(void)
{
     return(HotelUserPronoun(usrnum,2,2,0));
}

/* How many there are. */
char *
var_rooms(void)
{
     static char number[16];

     setbtv(room_db);
     sprintf(number,"%ld",cntrbtv());
     rstbtv();
     return(number);
}

/* Since the hotel was opened. */
char *
var_visitors(void)
{
     static char number[16];

     stzcpy(number,HotelGetEnv("~~~MASTER~~~","NCUST:","0"),sizeof(number));
     return(number);
}

/***************************************************************************
 *   Users                                                                 *
 ***************************************************************************/

void EXPORT
hotel_user_funcs(void)
{
}

/* Insert or update persistent Hotel settings for a user. */
void
save_options(
int chan)
{
     int there;

     setmbk(hotel_mb);
     setbtv(user_db);
     there=acqbtv(vdatmp,uacoff(chan)->userid,0);
     stzcpy(vdatmp,uacoff(chan)->userid,USERSIZ);
     movmem(OPTIONS(chan),&((struct userrec *)vdatmp)->options,sizeof(struct options));
     if (there) {
          updbtv(vdatmp);
     }
     else {
          insbtv(vdatmp);
     }
     rstmbk();
     rstbtv();
}

/* For a new user. */
int
default_options(void)
{
     setmem(opts,sizeof(struct options),0);
     opts->flags=FULLDESC;
     opts->firstroom=1;
     opts->color=talk_color;
     save_options(usrnum);
     return(1);
}

/* Record of an older version. */
int
convert_options(void)
{
     char name[60];

     if (!(opts->flags&HASVERSION)) {
          opts->version=0;
          opts->flags|=HASVERSION;
     }
     if (opts->version != 1) {
          if (opts->version < 1) {
               opts->flags|=LOGGEDON;
               sprintf(name,"%s's Room",usaptr->userid);
               opts->starroom=room_number(name,0);
          }
          opts->version=1;
          save_options(usrnum);
     }
     return(1);
}

/* What a user is called. */
char *
name_of(
int chan,
int how)                           /*   1=if in this room, -1=in that room, */
{                                  /*   0=always the user-id               */
     static char number[6];
     struct room *rm;

     rm=guests[chan].rm;
     if (INROOM(chan)) {
          if ((how != 0 && guests[chan].room == guests[usrnum].room) || how < 0) {
               if (rm->flags&DARK) {
                    sprintf(number,"%d",guests[chan].number);
                    return(number);
               }
               if (rm->flags&MASQ) {
                    if (OPTIONS(chan)->masque[0] != '\0') {
                         return(OPTIONS(chan)->masque);
                    }
               }
          }
     }
     return(uacoff(chan)->userid);
}

/* Same, or a list of the users found. */
char *
guest_name(
int chan,                          /*   -1=list                            */
int how)
{
     static char names[4][126];
     static char *name=names[0];
     static int which=0;
     long *mask;
     int n;
     int i;

     mask=found;
     n=0;
     which=(which+1)%4;
     name=names[which];
     *name='\0';
     if (chan >= 0) {
          strcpy(name,name_of(chan,how));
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
     for (i=HotelNextMask(mask,-1) ; i >= 0 ; i=HotelNextMask(mask,i)) {
          if (n >= 4) {
               strcat(name,"...");
               break;
          }
          if (n != 0) {
               strcat(name,"+");
          }
          strcat(name,name_of(i,how));
          n++;
     }
     if (n == 0) {
          strcat(name,"nobody");
     }
     return(name);
}

/* Is a user in this room? */
int
is_there(
int chan,
int number)
{
     if (INROOM(chan)) {
          return(guests[chan].room == number);
     }
     return(0);
}

#define NOTFOUND  -999             /* find_user()                          */
#define NOTUNIQUE -1
#define FORGOTUS  -2

/* User number, or what's wrong. */
int
find_user(
char *name,
int how)
{
     int which;
     int (*same)();
     int forgot;

     which=NOTFOUND;
     forgot=0;
     same=(how&FINDSAME ? sameas : sameto);
     for (othusn=0,othusp=user ; othusn < nterms ; othusn++,othusp++) {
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
               forgot++;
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
char *
find_users(
char *names,                       /*   of the users in found[];           */
int how)                           /*   returns "hi", NULL=not found       */
{
     int n;
     char *cp;
     char *start; /* Start of the recipient fragment being parsed. */
     char sep; /* Delimiter following the current recipient. */
     int some; /* Whether any recipient has matched so far. */
     char *end;
     char *name;
     int i;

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

void EXPORT
hotel_usrmov_functions(void)
{
}

/* Tell the others where a user went. */
void
left_room(
int chan,
struct room *rm,                   /*   NULL=where the user is now         */
int how)                           /*   direction, TELEPORT or OUTSIDE     */
{
     OTHER(chan);
     if (rm == NULL) {
          if (guests[chan].room == 0) {
               return;
          }
          rm=guests[chan].rm;
     }
     if (user[chan].flags&INVISB) {
          return;
     }
     prf("");
     outprf(usrnum);
     switch (how) {
     case TELEPORT:
          prfmlt(EXITTPRT,guest_name(chan,1));
          break;
     case OUTSIDE:
          prfmlt(EXITOUTS,guest_name(chan,1));
          break;
     default:
          prfmlt(EXITDIRC,guest_name(chan,1),dirnames[how]);
     }
     if (rm->flags&(MASQ|DARK)) {
          prfmlt(EXITWHO);
     }
     else if (OPTIONS(chan)->exitmsg[0] != '\0') {
          if (color_messages && gen_haskey(key_colormsg,chan,&user[chan])) {
               HotelColorizeString(OPTIONS(chan)->exitmsg,-1);
          }
          else {
               strcpy(vdatmp,OPTIONS(chan)->exitmsg);
          }
          prfmlt(EXITSHEL,vdatmp);
     }
     else {
          prfmlt(EXITNMSG);
     }
     HotelRoomOutput(rm->number,chan);
}

/* Or where they came from. */
void
appears(
int chan,
struct room *rm,                   /*   NULL=where the user is now         */
int how)                           /*   direction, TELEPORT or OUTSIDE     */
{
     OTHER(chan);
     if (rm == NULL) {
          if (guests[chan].room == 0) {
               return;
          }
          rm=guests[chan].rm;
     }
     if (user[chan].flags&INVISB) {
          return;
     }
     prf("");
     outprf(usrnum);
     switch (how) {
     case TELEPORT:
          prfmlt(ENTRTPRT,guest_name(chan,1));
          break;
     case OUTSIDE:
          prfmlt(ENTROUTS,guest_name(chan,1));
          break;
     default:
          prfmlt(ENTRDIRC,guest_name(chan,1),dirnames[how]);
     }
     if (rm->flags&(MASQ|DARK)) {
          prfmlt(ENTRWHO);
     }
     else if (OPTIONS(chan)->entmsg[0] != '\0') {
          if (color_messages && gen_haskey(key_colormsg,chan,&user[chan])) {
               HotelColorizeString(OPTIONS(chan)->entmsg,-1);
          }
          else {
               strcpy(vdatmp,OPTIONS(chan)->entmsg);
          }
          prfmlt(ENTRSHEL,vdatmp);
     }
     else {
          prfmlt(ENTRNMSG);
     }
     HotelRoomOutput(rm->number,chan);
}

/* User hung up. */
void
poof(
int chan,
struct room *rm)
{
     OTHER(chan);
     if (rm == NULL) {
          if (guests[chan].room == 0) {
               return;
          }
          rm=guests[chan].rm;
     }
     if (user[chan].flags&INVISB) {
          return;
     }
     prf("");
     outprf(usrnum);
     if (rm->flags&DARK) {
          prfmlt(MOOFDARK,guests[chan].number);
     }
     else if (rm->flags&MASQ) {
          prfmlt(MOOFMASQ,OPTIONS(chan)->masque[0] != '\0' ? OPTIONS(chan)->masque : uacoff(chan)->userid);
     }
     else {
          prfmlt(MOOFDFLT,uacoff(chan)->userid);
     }
     HotelRoomOutput(rm->number,chan);
}

/* Is busy with an editor. */
void
goes_away(
int chan,
struct room *rm)
{
     OTHER(chan);
     if (rm == NULL) {
          if (guests[chan].room == 0) {
               return;
          }
          rm=guests[chan].rm;
     }
     if (user[chan].flags&INVISB) {
          return;
     }
     prf("");
     outprf(usrnum);
     prfmlt(EXITTEMP,guest_name(chan,1));
     HotelRoomOutput(rm->number,chan);
}

/* Announce a guest's return to the room when the guest is visible. */
void
comes_back(
int chan,
struct room *rm)
{
     OTHER(chan);
     if (rm == NULL) {
          if (guests[chan].room == 0) {
               return;
          }
          rm=guests[chan].rm;
     }
     if (user[chan].flags&INVISB) {
          return;
     }
     prf("");
     outprf(usrnum);
     prfmlt(ENTRTEMP,guest_name(chan,1));
     HotelRoomOutput(rm->number,chan);
}

/* What may a user do in a room? */
unsigned
rights(
int chan,
struct room *rm)
{
     int manager;
     int owner;
     unsigned may;
     int old;
     int i;

     manager=guests[chan].flags&MANAGER;
     may=0;
     old=othusn;
     if (rm->number == 1) {
          may|=MAYENTER;
     }
     OTHER(chan);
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
               if (is_there(i,rm->number) && ISUSER(guests[i].invited,chan)) {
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

     }
     if (guests[chan].captured == rm->number) {
          may|=MAYENTER;
     }
     OTHER(old);
     return(may);
}

/* They have changed. */
void
check_rights(
int chan,
struct room *rm,
int kick)                          /*   out of the room, if necessary?     */
{
     unsigned may;
     int old;

     old=othusn;
     OTHER(usrnum);
     may=rights(chan,rm);
     if (kick && !(may&MAYENTER)) {
          prf("");
          outprf(usrnum);
          prfmlt(RCHGBOOT);
          outmlt(chan);
          clrmlt();
          move_user(chan,1,rm->number);
     }
     guests[chan].flags=(guests[chan].flags&~all_rights)|may;
     OTHER(old);
}

/* Move a guest between rooms after checking access and add-on hooks. */
int
move_user(
int chan,
int to,
int from)                          /*   0=comes from outside, teleports    */
{
     int oldindex; /* Index of the room being left. */
     int index; /* Index of the destination room. */
     struct room *rm; /* Room record for the destination. */
     struct guest *who; /* Per-channel state of the guest being moved. */
     unsigned may; /* Room access flags for the move. */
     int old; /* Channel context saved before switching users. */
     int i;

     who=&guests[chan];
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
          if (call_hooks(chan,HOTLEAVE,infos[oldindex].hooks,from,NULL)) {
               return(0);
          }
     }
     index=load_room(NULL,to);
     if (index < 0) {
          index=0;
     }
     rm=ROOM(index);
     if (who->screamed > lngtck) {
          if (rm->flags&NOMEN && uacoff(chan)->sex != 'M') {
               prfmsg(STLWRSEX);
               outprf(usrnum);
               return(0);
          }
          if (rm->flags&NOWOMEN && uacoff(chan)->sex != 'F') {
               prfmsg(STLWRSEX);
               outprf(usrnum);
               return(0);
          }
     }
     if (from == 0 && !(rm->flags&CANGOTO) && !ISMANAGER) {
          prfmsg(NOTELPRT);
          outprf(usrnum);
          return(0);
     }
     may=rights(chan,rm);
     if (!(may&MAYENTER)) {
          prfmsg(may&HASKEY ? NOKEYDB : NOENTRY,rm->flags&NONAME ? "that room" : rm->name);
          outprf(usrnum);
          return(0);
     }
     if (call_hooks(chan,HOTCOME,infos[index].hooks,to,NULL)) {
          return(0);
     }
     if (from != 0) {
          for (i=0 ; i < NEXIT ; i++) {
               if (guests[chan].rm->exits[i] == to) {
                    break;
               }
          }
          left_room(chan,NULL,i < NEXIT ? i : TELEPORT);
     }
     user[chan].substt=1;
     who->room=to;
     who->rm=ROOM(index);
     who->inf=&infos[index];
     who->flags=(who->flags&~all_rights)|may;
     switch_user(chan);
     show_room(index,0);
     switch_user(old);
     if (from != 0) {
          call_hooks(chan,HOTLEFT,infos[oldindex].hooks,from,NULL);
     }
     if (from == 0) {
          appears(chan,NULL,OUTSIDE);
     }
     else {
          for (i=0 ; i < NEXIT ; i++) {
               if (rm->exits[i] == from) {
                    break;
               }
          }
          appears(chan,NULL,i < NEXIT ? i : TELEPORT);
     }
     call_hooks(chan,HOTTHERE,infos[index].hooks,to,NULL);
     return(1);
}

/***************************************************************************
 *   News                                                                  *
 ***************************************************************************/

void EXPORT
hotel_news_funcs(void)
{
}

/* Keep what is deleted. */
void
news_to_file(
char *record,
char *what)
{
     struct newsrec *news;
     FILE *fp;

     news=(struct newsrec *)record;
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
int
show_news(
int number,
int subject)                       /*   nothing else?                      */
{
     setbtv(user_db);
     sprintf(vdaptr," newsflash=%05d ",number);
     if (!acqbtv(vdaptr,vdaptr,0)) {
          rstbtv();
          return(0);
     }
     if (news_days != 0) {
          if (cofdat(NEWSREC->date) < cofdat(today())-news_days) {
               news_to_file(user_db->data,"expired");
               delbtv();
               HotelPutEnv("~~~MASTER~~~","NEWSF:",l2as(number+1));
               rstbtv();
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
     rstbtv();
     return(1);
}

/* What the user hasn't seen. */
int
new_news(
int quiet)
{
     int number;
     int last;
     int any;

     any=FALSE;
     number=max((int)atol(HotelGetEnv("~~~MASTER~~~","NEWSF:","1")),(int)atol(HotelGetEnv(usaptr->userid,"NEWS:","1")));
     last=atol(HotelGetEnv("~~~MASTER~~~","NEWSL:","0"));
     if (number > last) {
          if (!quiet) {
               prfmsg(NEWSNONE);
          }
          return(0);
     }
     prfmsg(HAVENEWS);
     outprf(usrnum);
     for ( ; number <= last ; number++) {
          any+=show_news(number,0);
     }
     HotelPutEnv(usaptr->userid,"NEWS:",l2as(number));
     prfmsg(any ? NEWSDONE : NEWSNONE);
     outprf(usrnum);
     return(any);
}

/***************************************************************************
 *   Input                                                                 *
 ***************************************************************************/

void EXPORT
hotel_input_funcs(void)
{
}

/* Check entry requirements and bring the caller into the Hotel. */
int
enter_hotel(
int quiet)                         /*   no greeting?                       */
{
     static char notice[]="This copy of HOTELeconference is unregistered, so only users with the\r"
                          "MASTER key can get in.  You can contact Annex to get a demo serial number\r"
                          "so all your users can try out the hotel.\r";
     int number;
     int alternate;
     char *word;
     long n;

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
     n=atol(HotelGetEnv("~~~MASTER~~~","NCUST:","0"))+1;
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
          prfmsg(alternate ? WELCOME2 : WELCOME,"1.09");
          if (!activated) {
               prf(notice);
          }
          outprf(usrnum);
     }
     new_news(1);
     usrptr->crdrat=credit_rate;
     if (call_hooks(usrnum,HOTENTER,EVERYROOM,0,NULL)) {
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
int
check_words(void)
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
int
hotel_input(void)
{
     static char notice[]="Your Sysop hasn't registered HOTELeconference, so only Sysops are allowed\r"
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
void EXPORT
hotel_end_funcs(void)
{
}
