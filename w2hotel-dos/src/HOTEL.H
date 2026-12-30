/***************************************************************************
 *                                                                         *
 *   HOTEL.H                                                               *
 *                                                                         *
 *   What the three parts of HOTELeconference share: ANXHOTEL.C (the       *
 *   hotel), ANXHEDIT.C (editors) and ANXHAPI.C (functions for add-ons).   *
 *                                                                         *
 ***************************************************************************/

#ifndef __HOTEL_H
#define __HOTEL_H

#define NAMSIZ    60               /* rooms and regions                    */
#define USERSIZ   30               /* user-ids in our files                */
#define TYPESIZ   128              /* types of a room                      */
#define DESCSIZ   80
#define TEXTSIZ   2002             /* long descriptions, news, environment */
#define NEWSSIZ   1900             /* news                                 */
#define NMACRO    8                /* macros of a user                     */
#define NEXIT     10               /* 8 directions, up, down               */
#define NHOLDER   16               /* users with a key of a room           */
#define NAGAIN    3                /* users that "whisper again" knows     */
#define USRMASKSIZ 32              /* users: one bit each                  */
#define NMASK     (USRMASKSIZ/4)
#define MAXHOOKS  32
#define ENVSEP    2                /* between the variables of a page      */

#define THEREFORE 1                /* exits when it isn't a direction      */
#define TELEPORT  11
#define OUTSIDE   12

struct room {                      /* a room                               */
     int number;                   /*   0=empty, 1=lobby                   */
     char name[NAMSIZ];
     char owner[USERSIZ];
     long flags;
     char desc[DESCSIZ];
     char deskey[KEYSIZ];          /*   keys: to describe it, enter,       */
     char entkey[KEYSIZ];          /*   invite others, give keys, make it  */
     char invkey[KEYSIZ];          /*   private, knock, connect it         */
     char givkey[KEYSIZ];
     char prvkey[KEYSIZ];
     char knokey[KEYSIZ];
     char conkey[KEYSIZ];
     int exits[NEXIT];             /*   0=wall                             */
     char holders[NHOLDER][USERSIZ];
     char types[TYPESIZ];
};
#define NOMEN     (1<<2)           /*   flags: men scream women out        */
#define NOWOMEN   (1<<3)           /*     women scream men out             */
#define DARK      (1<<6)           /*     users are numbers                */
#define MASQ      (1<<10)          /*     users wear costumes              */
#define KNOCKABLE (1<<11)
#define CANGOTO   (1<<12)
#define NONAME    (1<<13)          /*     the name is hidden               */
#define DEADBOLT  (1<<14)          /*     keys don't work                  */
#define LONGDESC  (1<<15)          /*     Original: an int, so the higher  */
                                   /*     bits are set with it             */

struct roomrec {                   /* record of ANXHROOM.DAT               */
     char key[6];
     struct room room;
     char spare[86];
};

struct info {                      /* more about a room in memory          */
     long spare[8];
     long hooks;                   /*   add-ons for its types              */
     char exits[NEXIT];            /*   HotelRegisterExit()                */
     int region;
     int index;
};
#define HOOKEXIT  1                /*   exits: an add-on handles it        */
#define HIDEEXIT  2                /*     not shown                        */

struct region {                    /* rooms with something in common       */
     int number;
     char name[NAMSIZ];
     int first;                    /*   its rooms                          */
     int last;
     int flags;
     char types[TYPESIZ];          /*   of all of its rooms                */
     char yellkey[KEYSIZ];
};
#define SEEOUT    1                /*   flags: seen from outside           */
#define SEEIN     2                /*     and from inside                  */

struct options {                   /* of a user                            */
     long flags;
     int firstroom;
     int color;                    /*   of their own words                 */
     char entmsg[DESCSIZ];         /*   others see this                    */
     char exitmsg[DESCSIZ];
     char masque[USERSIZ];         /*   name in masquerade rooms           */
     char macros[NMACRO][DESCSIZ]; /*   /M1 to /M8                         */
     char desc[DESCSIZ];
     long banned;                  /*   until this time                    */
     int bandate;                  /*     since                            */
     int bantime;
     char version;                 /*   of this record                     */
     int starroom;                 /*   private room                       */
};
#define BEENHERE  0x0001L
#define FULLDESC  0x0002L          /*   always long descriptions           */
#define SEEOWN    0x0004L          /*   sees their own words               */
#define NOPAGE    0x0008L
#define HASVERSION 0x2000L         /*   version is set                     */
#define LOGGEDON  0x4000L

struct guest {                     /* for every user                       */
     int flags;                    /*   what the user may do in this room  */
     int colors;                   /*   color codes everywhere?            */
     int room;
     struct room *rm;
     struct info *inf;
     int number;                   /*   name in dark rooms                 */
     long knocked;                 /*   when the user did that             */
     long inout;
     long screamed;                /*   can't come back before this time   */
     long active;
     int captured;                 /*   can't leave this room              */
     long knows[NMASK];            /*   these users want to hear them      */
     long invited[NMASK];
     long dirkey;                  /*   directory: order, where it is      */
     char dirname[DESCSIZ];
     char spinner;
     int (*input)(void);           /*   HotelCaptureRoomInput()            */
     int (*cycle)(int stop);       /*   HotelCaptureCycles()               */
     int whisper[NAGAIN];          /*   to whom: user+1, 0=nobody          */
     int whispall;                 /*     EVERYONE or ALLBUT               */
     int direct[NAGAIN];
     int dirall;
};
#define MAYENTER  0x0001           /*   flags                              */
#define MAYCONN   0x0002
#define MAYGIVE   0x0004
#define MAYINVITE 0x0008
#define MAYLOCK   0x0010
#define MANAGER   0x0020
#define MAYDESC   0x0040
#define MAYKNOCK  0x0080
#define INHOTEL   0x0100
#define DIRKEYS   0x0200           /*   directory: rooms with keys         */
#define HASKEY    0x0400
#define KICKED    0x0800
#define EDITING   0x1000
#define DIRALL    0x2000           /*   directory: all rooms               */

#define USRRECSIZ 2040             /* records of ANXHUSER.DAT              */

struct descrec {                   /*   long description of a room         */
     char key[USERSIZ];
     char text[TEXTSIZ];           /*     begins with an empty line        */
     char flags;
     char spare[6];
};
#define TEXTVARS  1                /*     flags: may have variables        */
#define TEXTFILES 2                /*       and files                      */

struct newsrec {                   /*   newsflash                          */
     char key[USERSIZ];
     int date;
     int time;
     char subject[70];
     char text[NEWSSIZ];
     char spare[36];
};

struct regrec {                    /* region                               */
     char key[USERSIZ];
     struct region region;
};

struct userrec {                   /* user                                 */
     char key[USERSIZ];
     struct options options;
};

struct envrec {                    /* record of ANXHENV.DAT: the page of a */
     char key[USERSIZ];            /*   user or add-on in the environment  */
     char text[972];
};

struct hook {                      /* an add-on                            */
     char desc[NAMSIZ];
     char type[KEYSIZ];            /*   works in rooms of this type        */
     long mask;                    /*   its bit                            */
     int (*rou)(long event,int arg,char *text);
     long events;                  /*   it wants to know                   */
};
                                   /* events (HOTINPUT and others are in   */
#define HOTFIRST  1L               /*   HOTLINK.H, but not all of them)    */
#define HOTINPUT  2L
#define HOTLEAVE  4L               /*   wants to leave a room              */
#define HOTCOME   8L               /*     to enter one                     */
#define HOTLEFT   16L              /*   has left, is there                 */
#define HOTTHERE  32L
#define HOTENTER  64L              /*   wants to enter the hotel           */
#define HOTLOAD   256L             /*   a room was read from the file      */
#define HOTWAY    0x1000L          /*   uses an exit of the add-on         */
#define HOTDESCR  0x8000L
#define HOTHELP   0x10000L
#define HOTTOPIC  0x10001L         /*   a help topic                       */
#define HOTTYPES  0x10002L         /*   tell your types                    */
#define HOTEXPORT 0x10003L
#define HOTIMPORT 0x10004L
#define HOTGAMES  0x10005L
#define EVERYROOM -1L

#define ROOM(n) ((struct room *)ptrblok(rooms,(unsigned)(n)))
#define OPTIONS(n) ((struct options *)ptrblok(options,(unsigned)(n)))

                                   /* is a user in the hotel, in a room?   */
#define ISIN(n) (user[n].class == ACTUSR && user[n].state == hotel_state && user[n].substt > 0)
#define INROOM(n) (user[n].class == ACTUSR && user[n].state == hotel_state && user[n].substt == 1)
#define CANSEE ((!(othusp->flags&INVISB)) || haskey(key_seeinv))
#define OTHER(n) othusn=(n); othusp=&user[n]; othuap=uacoff(n); othexp=extoff(n)

                                   /* masks of users                       */
#define ISUSER(mask,n) ((mask)[(n)/32]&(1L<<((n)%32)) ? 1 : 0)
#define ADDUSER(mask,n) ((mask)[(n)/32]|=(1L<<((n)%32)))
#define DELUSER(mask,n) ((mask)[(n)/32]&=~(1L<<((n)%32)))
#define EVERYONE  1                /*   find_all: "all", "except joe"      */
#define ALLBUT    2

                                   /* what find_users() should do          */
#define FINDFORG  1                /*   also those that forgot us          */
#define FINDBLNK  2                /*   skip spaces                        */
#define FINDMASQ  4                /*   by the name in this room           */
#define FINDONE   32               /*   only one user                      */
#define FINDQUIET 64               /*   no error message                   */
#define FINDSAME  128              /*   the whole name                     */

#define ISMANAGER (guest->flags&MANAGER)
#define REGREC ((struct regrec *)vdatmp)
#define DESCREC ((struct descrec *)vdaptr)
#define NEWSREC ((struct newsrec *)vdaptr)
#define ROOMREC ((struct roomrec *)vdatmp)
#define LASTFOUND HotelNextMask(found,-1)

extern struct module hotel_module;
extern struct info *infos;
extern char region_key[];
extern long *findmask;
extern char off_on[2][4];
extern char dirnames[NEXIT][10];
extern char dirshort[NEXIT][3];
extern int prompt;
extern FILE *export_file;
extern int hotel_state;
extern FILE *hotel_mb;
extern BTVFILE *room_db;
extern BTVFILE *user_db;
extern BTVFILE *env_db;
extern int input_length;
extern int screen_pause;
extern char *key_textvar;
extern char *key_textfile;
extern char *key_seeinv;
extern int reflow_column;
extern void *rooms;
extern void *options;
extern struct guest *guests;
extern struct region *regions;
extern struct room *room;
extern struct info *info;
extern struct guest *guest;
extern struct options *opts;
extern struct room *known;
extern long all_users[NMASK];
extern long findusers[NMASK];
extern int find_all;
extern long found[NMASK];
extern long outmask[NMASK];
extern int nmask;
extern long ascii_ok[8];
extern int masque_check;
extern char *global_types;
extern int max_rooms;
extern int max_regions;

extern int nhooks;
extern long hook_events;
extern struct hook hooks[MAXHOOKS];

                                   /* ANXHOTEL.C                           */
char *color_code(int color);
char *room_name(int number,int tell);
int room_number(char *name,int tell);
int load_room(char *name,int number);
void save_room(struct room *rm,int check);
void init_room(int index);
int leave_hotel(void);
int hotel_input(void);
void save_options(int chan);
char *guest_name(int chan,int how);
char *find_users(char *names,int how);
void left_room(int chan,struct room *rm,int how);
void goes_away(int chan,struct room *rm);
void comes_back(int chan,struct room *rm);
int move_user(int chan,int to,int from);
void switch_user(int chan);
int page_user(int client);

                                   /* ANXHEDIT.C                           */
void edit_region(int number);
void edit_room(void);
void edit_options(void);
int desc_done(int aborted);
int news_done(int aborted);

                                   /* ANXHAPI.C                            */
int EXPORT HotelAddHook(char *type,long events,int (*rou)(long,int,char *),char *desc);
int EXPORT HotelRemoveHook(int number);
void EXPORT HotelReplyType(int number,char *type,char *text);
void EXPORT HotelReplyExport(char *text);
void *EXPORT HotelCaptureRoomInput(int (*rou)(void));
void EXPORT HotelCaptureCycles(int (*rou)(int));
char *EXPORT HotelGetEnv(char *page,char *name,char *deflt);
int EXPORT HotelPutEnv(char *page,char *name,char *value);
char *EXPORT HotelUserPronoun(int chan,int person,int what,int how);
char *EXPORT HotelFindUsers(char *names,int how);
int EXPORT HotelCountFound(void);
char *EXPORT HotelAnsiColor(int color);
char *EXPORT HotelColorizeANSI(int fore,int back,int blink,int *length);
int EXPORT HotelColorizeString(char *text,int size);
int EXPORT HotelUnColorizeString(char *text);
int EXPORT HotelTransTextVars(char *text,int size);
void EXPORT HotelReflowText(char *text,int column);
int EXPORT HotelInsertTextFiles(char *text,int size);
int EXPORT HotelRoomHasType(int number,char *type);
int EXPORT HotelTypeInList(char *type,char *list);
void EXPORT HotelSetFindMask(long *mask,int number,int who);
long *EXPORT HotelGetFindMask(void);
long *EXPORT HotelGetOutputMask(void);
int EXPORT HotelOutput(unsigned how);
void EXPORT HotelPrintPrompt(void);
void EXPORT HotelDontPrintPrompt(void);
int EXPORT HotelRoomOutput(int number,int chan);
int EXPORT HotelRoomOutputAll(int number);
int EXPORT HotelNextMask(long *mask,int chan);
void EXPORT HotelANDMask(long *mask,long *mask2);
void EXPORT HotelXORMask(long *mask,long *mask2);
int EXPORT HotelCountMask(long *mask);
void EXPORT HotelMoveUser(int number);
void EXPORT HotelRegisterExit(int number,int exit,unsigned flags);
int EXPORT HotelParseDirection(char *text);
int EXPORT HotelCopyAnsi(char *to,char *from,int size);
int EXPORT HotelAnsiLen(char *text);
int call_hooks(int chan,long event,long mask,int number,char *arg);
void show_types(void);
long type_hooks(char *types);

#endif
