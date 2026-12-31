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
     char name[NAMSIZ]; /* Display name of the room. */
     char owner[USERSIZ]; /* Account ID of the owner. */
     long flags; /* Room access and display flags. */
     char desc[DESCSIZ]; /* Short description shown to visitors. */
     char deskey[KEYSIZ];          /*   keys: to describe it, enter,       */
     char entkey[KEYSIZ];          /*   invite others, give keys, make it  */
     char invkey[KEYSIZ];          /*   private, knock, connect it         */
     char givkey[KEYSIZ]; /* Key required to grant room keys. */
     char prvkey[KEYSIZ]; /* Key required to make the room private. */
     char knokey[KEYSIZ]; /* Key required to knock on the room's door. */
     char conkey[KEYSIZ]; /* Key required to connect the room to another. */
     int exits[NEXIT];             /*   0=wall                             */
     char holders[NHOLDER][USERSIZ]; /* Account IDs of room-key holders. */
     char types[TYPESIZ]; /* Room types used when matching add-on hooks. */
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
     char key[6]; /* +0x00 Btrieve lookup key for the room. */
     struct room room; /* +0x06 Stored room settings. */
     char spare[86]; /* Reserved record space. */
};

struct info {                      /* more about a room in memory          */
     long spare[8]; /* Reserved room information slots. */
     long hooks;                   /*   add-ons for its types              */
     char exits[NEXIT];            /*   HotelRegisterExit()                */
     int region; /* Index of the room's region. */
     int index; /* Index of the room in the in-memory table. */
};
#define HOOKEXIT  1                /*   exits: an add-on handles it        */
#define HIDEEXIT  2                /*     not shown                        */

struct region {                    /* rooms with something in common       */
     int number; /* Region identifier. */
     char name[NAMSIZ]; /* Display name of the region. */
     int first;                    /*   its rooms                          */
     int last; /* Last room number in the region. */
     int flags; /* Region visibility and access flags. */
     char types[TYPESIZ];          /*   of all of its rooms                */
     char yellkey[KEYSIZ]; /* Key required to yell to the region. */
};
#define SEEOUT    1                /*   flags: seen from outside           */
#define SEEIN     2                /*     and from inside                  */

struct options {                   /* of a user                            */
     long flags; /* Persistent display, paging, and logon preferences. */
     int firstroom; /* Room selected for the user's first entry. */
     int color;                    /*   of their own words                 */
     char entmsg[DESCSIZ];         /*   others see this                    */
     char exitmsg[DESCSIZ]; /* Message shown to other guests when the user leaves. */
     char masque[USERSIZ];         /*   name in masquerade rooms           */
     char macros[NMACRO][DESCSIZ]; /*   /M1 to /M8                         */
     char desc[DESCSIZ]; /* Description displayed when someone looks at the user. */
     long banned;                  /*   until this time                    */
     int bandate;                  /*     since                            */
     int bantime; /* Packed DOS time at which the ban began. */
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
     int room; /* Number of the current room. */
     struct room *rm; /* Record for the current room. */
     struct info *inf; /* In-memory metadata for the current room. */
     int number;                   /*   name in dark rooms                 */
     long knocked;                 /*   when the user did that             */
     long inout; /* Tick count of the most recent Hotel entry or exit. */
     long screamed;                /*   can't come back before this time   */
     long active; /* Tick count of the guest's most recent activity. */
     int captured;                 /*   can't leave this room              */
     long knows[NMASK];            /*   these users want to hear them      */
     long invited[NMASK]; /* Channels invited to the guest's room. */
     long dirkey;                  /*   directory: order, where it is      */
     char dirname[DESCSIZ]; /* Room name used for directory matching. */
     char spinner; /* Position in the directory progress indicator. */
     int (*input)(void);           /*   HotelCaptureRoomInput()            */
     int (*cycle)(int stop);       /*   HotelCaptureCycles()               */
     int whisper[NAGAIN];          /*   to whom: user+1, 0=nobody          */
     int whispall;                 /*     EVERYONE or ALLBUT               */
     int direct[NAGAIN]; /* Saved direct-speech recipients for repeat commands. */
     int dirall; /* Broadcast selection associated with the last direct message. */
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
     char key[USERSIZ]; /* +0x00 Lookup key for the room's long description. */
     char text[TEXTSIZ];           /*     begins with an empty line        */
     char flags; /* Enabled expansions in the room's long description. */
     char spare[6];
};
#define TEXTVARS  1                /*     flags: may have variables        */
#define TEXTFILES 2                /*       and files                      */

struct newsrec {                   /*   newsflash                          */
     char key[USERSIZ]; /* +0x00 Btrieve lookup key for the newsflash. */
     int date; /* Packed DOS date. */
     int time; /* Packed DOS time. */
     char subject[70]; /* Headline of the newsflash. */
     char text[NEWSSIZ]; /* Newsflash body. */
     char spare[36]; /* Reserved record space. */
};

struct regrec {                    /* region                               */
     char key[USERSIZ]; /* +0x00 Btrieve lookup key for the region. */
     struct region region; /* Stored region settings. */
};

struct userrec {                   /* user                                 */
     char key[USERSIZ]; /* +0x00 Account ID and Btrieve lookup key. */
     struct options options; /* Stored Hotel preferences for the account. */
};

struct envrec {                    /* record of ANXHENV.DAT: the page of a */
     char key[USERSIZ];            /* +0x00 Btrieve lookup key for the user or add-on. */
     char text[972]; /* Text containing the stored environment entries. */
};

struct hook {                      /* an add-on                            */
     char desc[NAMSIZ]; /* Description supplied by the add-on. */
     char type[KEYSIZ];            /*   works in rooms of this type        */
     long mask;                    /*   its bit                            */
     int (*rou)(long event,int arg,char *text); /* Callback that receives matching Hotel events. */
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

extern struct module hotel_module; /* Host module registration and lifecycle callbacks. */
extern struct info *infos; /* In-memory metadata for each loaded room. */
extern char region_key[]; /* Btrieve key used when loading region records. */
extern long *findmask; /* Current restriction on eligible search recipients. */
extern char off_on[2][4]; /* Display labels for boolean options. */
extern char dirnames[NEXIT][10]; /* Full names indexed by exit direction. */
extern char dirshort[NEXIT][3]; /* Abbreviations indexed by exit direction. */
extern int prompt; /* Whether the current input cycle still needs a prompt. */
extern FILE *export_file; /* Stream for the active room import or export. */
extern int hotel_state; /* Host module state assigned to the Hotel. */
extern FILE *hotel_mb; /* Hotel message catalog. */
extern BTVFILE *room_db; /* Btrieve handle for the room records. */
extern BTVFILE *user_db; /* Btrieve handle for guest settings and related text records. */
extern BTVFILE *env_db; /* Btrieve handle for the Hotel environment records. */
extern int input_length; /* Configured maximum length of Hotel input. */
extern int screen_pause; /* Screen pause option used for Hotel output. */
extern char *key_textvar; /* Key required to use text-variable markup. */
extern char *key_textfile; /* Key required to use text-file markup. */
extern char *key_seeinv; /* Key required to see invisible users. */
extern int reflow_column; /* Current column used when wrapping output. */
extern void *rooms; /* Block array holding loaded room records. */
extern void *options; /* Block array of saved options indexed by channel. */
extern struct guest *guests; /* Per-channel Hotel guest state. */
extern struct region *regions; /* Region definitions loaded from the Hotel database. */
extern struct room *room; /* Room record for the channel currently selected. */
extern struct info *info; /* In-memory metadata for the current room. */
extern struct guest *guest; /* Hotel state of the channel currently selected. */
extern struct options *opts; /* Saved options for the channel currently selected. */
extern struct room *known; /* Room record retained by the room lookup. */
extern long all_users[NMASK]; /* Mask covering the channels available to the Hotel. */
extern long findusers[NMASK]; /* Working storage for the search restriction mask. */
extern int find_all; /* Broadcast selection from the last recipient search. */
extern long found[NMASK]; /* Channels matched by the last recipient search. */
extern long outmask[NMASK]; /* Channels selected for the current output. */
extern int nmask; /* Number of words used in a channel mask. */
extern long ascii_ok[8]; /* Whether the current output may include extended characters. */
extern int masque_check; /* Whether lookups may match masquerade names. */
extern char *global_types; /* Room types applied when checking all rooms. */
extern int max_rooms; /* Configured capacity of the room table. */
extern int max_regions; /* Configured capacity of the region table. */

extern int nhooks; /* Number of registered add-on callbacks. */
extern long hook_events; /* Combined event mask of the registered add-ons. */
extern struct hook hooks[MAXHOOKS]; /* Add-on callbacks and their matching room types. */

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
