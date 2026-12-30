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
#define USERSIZ   32               /* user-ids in our files                */
#define TYPESIZ   128              /* types of a room                      */
#define DESCSIZ   80
#define TEXTSIZ   4000             /* long descriptions, news, environment */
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

struct room {                      /* a room; record of ANXHRMS2.DAT       */
     USHORT number;                /*   0=empty, 1=lobby                   */
     CHAR name[NAMSIZ];
     CHAR owner[USERSIZ];
     LONG flags;
     CHAR desc[DESCSIZ];
     CHAR deskey[KEYSIZ];          /*   keys: to describe it, enter,       */
     CHAR entkey[KEYSIZ];          /*   invite others, give keys, make it  */
     CHAR invkey[KEYSIZ];          /*   private, knock, connect it         */
     CHAR givkey[KEYSIZ];
     CHAR prvkey[KEYSIZ];
     CHAR knokey[KEYSIZ];
     CHAR conkey[KEYSIZ];
     USHORT exits[NEXIT];          /*   0=wall                             */
     CHAR holders[NHOLDER][USERSIZ];
     CHAR types[TYPESIZ];
};
#define OLDMEN    0x0004L          /*   flags: some were types in 1.x      */
#define OLDWOMEN  0x0008L
#define OLDANON   0x0040L
#define OLDMASQ   0x0400L
#define KNOCKABLE 0x0800L
#define CANGOTO   0x1000L
#define OLDNONAME 0x2000L
#define DEADBOLT  0x4000L          /*     keys don't work                  */
#define LONGDESC  0x8000L

struct info {                      /* more about a room in memory          */
     LONG spare[8];
     LONG hooks;                   /*   add-ons for its types              */
     CHAR exits[NEXIT];            /*   HotelRegisterExit()                */
     USHORT region;
     USHORT index;
     SHORT spare2;
};
#define HOOKEXIT  1                /*   exits: an add-on handles it        */
#define HIDEEXIT  2                /*     not shown                        */

struct region {                    /* rooms with something in common       */
     USHORT number;
     CHAR name[NAMSIZ];
     USHORT first;                 /*   its rooms                          */
     USHORT last;
     SHORT flags;
     CHAR types[TYPESIZ];          /*   of all of its rooms                */
     CHAR yellkey[KEYSIZ];
};
#define SEEOUT    1                /*   flags: seen from outside           */
#define SEEIN     2                /*     and from inside                  */

struct options {                   /* of a user                            */
     LONG flags;
     USHORT firstroom;
     SHORT color;                  /*   of their own words                 */
     CHAR entmsg[DESCSIZ];         /*   others see this                    */
     CHAR exitmsg[DESCSIZ];
     CHAR masque[USERSIZ];         /*   name in masquerade rooms           */
     CHAR desc[DESCSIZ];
     ULONG banned;                 /*   until this time                    */
     USHORT bandate;               /*     since                            */
     USHORT bantime;
     USHORT starroom;              /*   private room                       */
     SHORT spare;
};
#define BEENHERE  0x0001L
#define FULLDESC  0x0002L          /*   always long descriptions           */
#define SEEOWN    0x0004L          /*   sees their own words               */
#define NOPAGE    0x0008L
#define LOGGEDON  0x4000L

struct guest {                     /* for every user                       */
     USHORT flags;                 /*   what the user may do in this room  */
     SHORT colors;                 /*   color codes everywhere?            */
     USHORT room;
     struct room *rm;
     struct info *inf;
     USHORT number;                /*   name in dark rooms                 */
     LONG knocked;                 /*   when the user did that             */
     LONG inout;
     LONG screamed;                /*   can't come back before this time   */
     LONG active;
     USHORT captured;              /*   can't leave this room              */
     LONG knows[NMASK];            /*   these users want to hear them       */
     LONG invited[NMASK];
     INT dirkey;                   /*   directory: order, where it is      */
     CHAR dirname[DESCSIZ];
     CHAR spinner;
     SHORT (*input)(VOID);         /*   HotelCaptureRoomInput()            */
     SHORT (*cycle)(SHORT stop);   /*   HotelCaptureCycles()               */
     SHORT whisper[NAGAIN];        /*   to whom: user+1, 0=nobody          */
     USHORT whispall;              /*     EVERYONE or ALLBUT               */
     SHORT direct[NAGAIN];
     USHORT dirall;
     SHORT page[NAGAIN];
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

struct descrec {                   /* records in ANXHUSR2.DAT: long        */
     CHAR key[USERSIZ];            /*   description of a room              */
     SHORT flags;
     USHORT start;                 /*   of the text                        */
     CHAR text[TEXTSIZ];           /*   begins with an empty line          */
};
#define TEXTVARS  1                /*   flags: may have variables          */
#define TEXTFILES 2                /*     and files                        */

struct newsrec {                   /* newsflash                            */
     CHAR key[USERSIZ];
     USHORT date;
     USHORT time;
     CHAR subject[70];
     USHORT start;                 /*   of the text                        */
     CHAR text[TEXTSIZ];
};

struct regrec {                    /* region                               */
     CHAR key[USERSIZ];
     struct region region;
};

struct userrec {                   /* user                                 */
     CHAR key[USERSIZ];
     struct options options;
};

struct envrec {                    /* record of ANXHENV2.DAT: the page of a*/
     CHAR key[USERSIZ];            /*   user or add-on in the environment  */
     USHORT start;
     CHAR text[TEXTSIZ];
};

struct hook {                      /* an add-on                            */
     CHAR desc[NAMSIZ];
     CHAR type[KEYSIZ];            /*   works in rooms of this type        */
     LONG mask;                    /*   its bit                            */
     INT (*rou)(LONG event,SHORT arg,CHAR *text);
     LONG events;                  /*   it wants to know                   */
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

#define ROOM(n) ((struct room *)ptrblok(rooms,(USHORT)(n)))
#define OPTIONS(n) ((struct options *)ptrblok(options,(USHORT)(n)))

                                   /* is a user in the hotel, in a room?   */
#define ISIN(n) (usroff(n)->usrcls == ACTUSR && usroff(n)->state == hotel_state && usroff(n)->substt > 0)
#define INROOM(n) (usroff(n)->usrcls == ACTUSR && usroff(n)->state == hotel_state && usroff(n)->substt == 1)
#define CANSEE ((!(othusp->flags&INVISB)) || haskey(key_seeinv))
#define OTHER(n) othusn=(n); othusp=usroff(n); othuap=uacoff(n)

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
#define OFFSET(type,field) ((USHORT)(INT)&((struct type *)0)->field)
#define LASTFOUND HotelNextMask(found,-1)

extern struct module hotel_module;
extern struct info *infos;
extern CHAR region_key[];
extern LONG *findmask;
extern CHAR *off_on[2];
extern CHAR *dirnames[NEXIT];
extern CHAR *dirshort[NEXIT];
extern GBOOL prompt;
extern FILE *export_file;
extern INT hotel_state;
extern HMCVFILE hotel_mb;
extern DFAFILE *room_db;
extern DFAFILE *user_db;
extern DFAFILE *env_db;
extern INT input_length;
extern GBOOL screen_pause;
extern CHAR *key_textvar;
extern CHAR *key_textfile;
extern CHAR *key_seeinv;
extern INT reflow_column;
extern VOID *rooms;
extern VOID *options;
extern struct guest *guests;
extern struct region *regions;
extern struct room *room;
extern struct info *info;
extern struct guest *guest;
extern struct options *opts;
extern struct room *known;
extern LONG all_users[NMASK];
extern LONG findusers[NMASK];
extern LONG find_all;
extern LONG found[NMASK];
extern LONG outmask[NMASK];
extern INT nmask;
extern LONG ascii_ok[8];
extern GBOOL masque_check;
extern CHAR *global_types;
extern INT max_rooms;
extern INT max_regions;

extern INT nhooks;
extern LONG hook_events;
extern struct hook hooks[MAXHOOKS];

                                   /* ANXHOTEL.C                           */
CHAR *color_code(INT color);
CHAR *room_name(USHORT number,SHORT tell);
USHORT room_number(CHAR *name,SHORT tell);
INT load_room(CHAR *name,USHORT number);
VOID save_room(struct room *rm,SHORT check);
VOID init_room(INT index);
GBOOL leave_hotel(VOID);
VOID save_options(INT user);
CHAR *guest_name(INT user,SHORT how);
CHAR *find_users(CHAR *names,INT how);
VOID left_room(INT user,struct room *rm,INT how);
VOID goes_away(INT user,struct room *rm);
VOID comes_back(INT user,struct room *rm);
GBOOL move_user(INT user,USHORT to,USHORT from);
VOID switch_user(INT user);
GBOOL page_user(SHORT client);

                                   /* ANXHEDIT.C                           */
VOID edit_region(INT number);
VOID edit_options(VOID);
SHORT desc_done(SHORT aborted);
SHORT news_done(SHORT aborted);

                                   /* ANXHAPI.C                            */
INT EXPORT HotelAddHook(CHAR *type,LONG events,INT (*rou)(LONG,SHORT,CHAR *),CHAR *desc);
SHORT EXPORT HotelRemoveHook(INT number);
VOID EXPORT HotelReplyType(INT number,CHAR *type,CHAR *text);
VOID EXPORT HotelReplyExport(CHAR *text);
VOID *EXPORT HotelCaptureRoomInput(SHORT (*rou)(VOID));
VOID EXPORT HotelCaptureCycles(SHORT (*rou)(SHORT));
CHAR *EXPORT HotelGetEnv(CHAR *page,CHAR *name,CHAR *deflt);
SHORT EXPORT HotelPutEnv(CHAR *page,CHAR *name,CHAR *value);
CHAR *EXPORT HotelUserPronoun(INT user,INT person,INT what,INT how);
CHAR *EXPORT HotelFindUsers(CHAR *names,INT how);
INT EXPORT HotelCountFound(VOID);
CHAR *EXPORT HotelAnsiColor(INT color);
CHAR *EXPORT HotelColorizeANSI(INT fore,INT back,INT blink,INT *length);
SHORT EXPORT HotelColorizeString(CHAR *text,INT size);
SHORT EXPORT HotelUnColorizeString(CHAR *text);
SHORT EXPORT HotelTransTextVars(CHAR *text,INT size);
VOID EXPORT HotelReflowText(CHAR *text,INT column);
SHORT EXPORT HotelInsertTextFiles(CHAR *text,INT size);
SHORT EXPORT HotelRoomHasType(USHORT number,CHAR *type);
SHORT EXPORT HotelTypeInList(CHAR *type,CHAR *list);
VOID EXPORT HotelSetFindMask(LONG *mask,USHORT number,INT who);
LONG *EXPORT HotelGetFindMask(VOID);
LONG *EXPORT HotelGetOutputMask(VOID);
SHORT EXPORT HotelOutput(USHORT how);
VOID EXPORT HotelPrintPrompt(VOID);
VOID EXPORT HotelDontPrintPrompt(VOID);
SHORT EXPORT HotelRoomOutput(USHORT number,INT user);
SHORT EXPORT HotelRoomOutputAll(USHORT number);
INT EXPORT HotelNextMask(LONG *mask,INT user);
VOID EXPORT HotelANDMask(LONG *mask,LONG *mask2);
VOID EXPORT HotelXORMask(LONG *mask,LONG *mask2);
INT EXPORT HotelCountMask(LONG *mask);
GBOOL EXPORT HotelMoveUser(USHORT number);
VOID EXPORT HotelRegisterExit(USHORT number,INT exit,USHORT flags);
INT EXPORT HotelParseDirection(CHAR *text);
SHORT EXPORT HotelCopyAnsi(CHAR *to,CHAR *from,INT size);
INT EXPORT HotelAnsiLen(CHAR *text);
INT call_hooks(INT user,LONG event,LONG mask,USHORT number,INT arg);
VOID show_types(VOID);
LONG type_hooks(CHAR *types);

#endif
