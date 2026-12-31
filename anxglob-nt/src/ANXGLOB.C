/***************************************************************************
 *                                                                         *
 *   ANXGLOB.C                                                             *
 *                                                                         *
 *   Annex Globals 1.04 for Worldgroup NT, 19 January 1999, by annex.com,  *
 *   Inc. (Randall R. Spangler).                                           *
 *                                                                         *
 *   Global commands: who is online, where they are, going there, logon    *
 *   and logoff messages, tag lines, the tools of the staff, commands      *
 *   that show a text, and the text variables that go with them.  What it  *
 *   knows about a user is in ANXGLOB.DAT.                                 *
 *                                                                         *
 *   Rebuilt from ANXGLOB.DLL: the names of the exported functions are     *
 *   the original ones, those of the messages come from ANXGLOB.MSG, the   *
 *   others and the comments are ours.                                     *
 *                                                                         *
 ***************************************************************************/

#include "gcomm.h"
#define onsysn onsysn_later        /* in MAJORBBS.H of Worldgroup 3.00     */
#include "majorbbs.h"              /*   "invis" is an INT, but a GBOOL in  */
#undef onsysn                      /*   later ones like ours               */
INT onsysn(const CHAR *uid,INT invis);
#include "brkthu.h"
#include "anxglob.h"
#include "anxaddon.h"
#include "anxact.h"
#include "anxgenlk.h"
#include "licglob.h"
#include <stdarg.h>
#include <time.h>

#define VERSION   "1.04"
#define RECVERS   2                /* version of the records               */
#define FOREVER   0x7FFFFFFFL      /* suspended until: no end              */
#define TAGSIZ    40               /* tag line, logon and logoff messages  */
#define IPSIZ     16               /* internet address                     */
#define NDAYS     31               /* days that the time is kept of        */
#define NTEXTS    32               /* commands that show a text            */
#define MAXSTART  32               /* different first letters of commands  */
#define LINSIZ    256              /* command line                         */
#define TXTSIZ    8192             /* longest file for _F_                 */
#define SCRATCH   1024             /* keys, for the text variables         */
#define PAGSIZ    16               /* name of a page, for "back"           */
#define FINDSIZ   30               /* text to search for                   */
#define MASKSIZ   8                /* a bit for each of 256 channels       */
#define OUTROOM   512              /* room wanted in the output buffer     */
#define PERCYCLE  32               /* accounts looked at in a cycle        */
#define OLDDATE   10000000L        /* birthday is YYYYMMDD, not MM/DD/YY   */
#define DAYSECS   86400L

#define WANTON    1L               /* flags: sees the logon messages       */
#define WANTOFF   2L               /*   and the logoff messages            */
#define WANTLIST  4L               /*   long list of users at logon        */
#define WANTBUSY  8L               /*   is busy                            */

#define FINVIS    1                /* find_online(): invisible users too   */
#define FQUIET    2                /*   without messages                   */
#define FANY      4                /*   not logged on yet as well          */
#define FEXACT    8                /*   only the whole name                */

#define AREASON   1                /* audit(): always tell the staff       */
#define ANOADD    2                /*   without the user notes             */

struct record {                    /* a record of ANXGLOB.DAT              */
     CHAR userid[UIDSIZ];          /*   (key 0)                            */
     USHORT version;
     LONG flags;
     CHAR logon[TAGSIZ];           /*   what others see at the logon       */
     CHAR logoff[TAGSIZ];          /*   and at the logoff                  */
     CHAR tag[TAGSIZ];
     ULONG suspended;              /*   until then                         */
     LONG laston;
     CHAR lastip[IPSIZ];
     ULONG days[NDAYS];            /*   seconds online, 0=today            */
     LONG total;
     LONG calls;
     LONG today;                   /*   calls today                        */
     LONG lastcall;                /*   seconds                            */
};

struct autoval {                   /* HVSAVUSR.DAT, of the HVS validator   */
     CHAR userid[UIDSIZ];
     CHAR area[4];                 /*   phone number                       */
     CHAR exchange[4];
     CHAR number[5];
     CHAR email[157];
};

struct finding {                   /* a search in all accounts             */
     CHAR key[KEYSIZ];             /*   key or text variable               */
     CHAR userid[UIDSIZ];          /*   the last one that was looked at    */
     CHAR text[FINDSIZ];
};

struct person {                    /* for every channel                    */
     LONG flags;                   /*   as in the record                   */
     LONG laston;
     USHORT waited;                /*   1=others wait until not busy       */
     CHAR tag[TAGSIZ];
     ULONG waiting[MASKSIZ];       /*   the ones this user waits for       */
     union {                       /*   what is being listed               */
          INT channel;
          struct finding find;
     } list;
     VOID (*polrou)();
};

struct command {                   /* a command that can be used           */
     INT restricted;               /*   needs a key of the staff           */
     CHAR *name;
     CHAR *shortcut;
     CHAR *key;
     INT help;                     /*   message with a line of help        */
     VOID (*helprou)();            /*   or a routine that shows it         */
     INT (*routine)();             /*   1=done, 0=not for me, -1=no prompt */
};

extern CHAR *(* WGSEXP alsofusr)(CHAR *userid);     /* GALALIAS.DLL        */

VOID EXPORT init__anxglob(VOID);
VOID EXPORT tvars_start(VOID);
VOID EXPORT tvars_end(VOID);
VOID EXPORT globc_start(VOID);
VOID EXPORT globc_end(VOID);
SHORT EXPORT anxversion__me(struct anxversion *answer);
INT EXPORT anxrequest__me(INT what,VOID *answer);
VOID EXPORT reload__anxglob(VOID);
SHORT EXPORT anxreload__me(SHORT again);
SHORT EXPORT anxunload__me(SHORT forgood);
VOID EXPORT end_funcs(VOID);
GBOOL glob_logon(VOID);
VOID glob_hangup(VOID);
VOID glob_cleanup(VOID);
VOID glob_delete_account(CHAR *userid);
VOID glob_finish(VOID);
VOID connected(VOID);
VOID disconnected(VOID);
SHORT read_record(struct record *rec,CHAR *userid);
VOID save_record(struct record *rec);
VOID load_person(INT channel);
INT split_reason(CHAR *text);
SHORT find_online(CHAR *name,INT flags);
SHORT find_account(CHAR *name);
INT audit(CHAR *command,INT flags);
VOID not_busy(SHORT loggedoff);

CHAR dllversion[]="[[[DLLVERSION=1.04]]]"; /* Embedded DLL version marker. */
ULONG anxproductid=ACTPRODID;      /* what the activation is for           */
CHAR anxproduct[]=ACTPRODUCT; /* Product name exposed to the module loader. */

struct module glob_module={        /* module interface block               */
     "",                           /*   name used to refer to this module  */
     glob_logon,                   /*   user logon supplemental routine      */
     NULL,                         /*   input routine if selected            */
     dfsthn,                       /*   status-input routine if selected     */
     NULL,                         /*   "injoth" routine for this module     */
     NULL,                         /*   user logoff supplemental routine     */
     glob_hangup,                  /*   hangup (lost carrier) routine        */
     glob_cleanup,                 /*   midnight cleanup routine             */
     glob_delete_account,          /*   delete-account routine               */
     glob_finish                   /*   finish-up (sys shutdown) routine     */
};

CHAR start_chars[MAXSTART+1]="";   /* first letters of all commands        */
INT nstart=0; /* Number of pending connection-start records. */
struct command *commands=NULL; /* Global command definitions and access requirements. */
INT ncommands=0; /* Number of configured global commands. */
INT menu_module=-1;                /* module that shows menus, see         */
DFAFILE *autoval_dat=NULL;         /*   other_menu()                       */
CHAR (*back)[PAGSIZ]=NULL;         /* page where everybody was             */
CHAR *file_text=NULL; /* Reusable buffer holding expanded text-file contents. */
ULONG jump_tick=0;                 /* a jump calls the handler again       */
INT jump_channel=-1; /* Channel that initiated the most recent jump. */
SHORT secrets=0;                   /* may the text variables tell more?    */
SHORT show_password=0; /* Whether configured account output may include password text. */
struct record *shown=NULL;         /* and whose record is it?              */
CHAR next_command[290]="";         /* command to do after this one         */
CHAR *nothing=""; /* Shared empty string. */
LONG calls0=0;                     /* totals at midnight                   */
LONG accounts0=0; /* Account counter saved for today's starting baseline. */
LONG uploads0=0; /* Upload counter saved for today's starting baseline. */
LONG downloads0=0; /* Download counter saved for today's starting baseline. */

CHAR *help_name,*help_shortcut,*help_key;            /* the names and keys of the commands   */
CHAR *oinfo_name,*oinfo_shortcut,*oinfo_key;
CHAR *jump_name,*jump_shortcut,*jump_key;
CHAR *join_name,*join_shortcut,*join_key;
CHAR *back_name,*back_shortcut,*back_key;
CHAR *ulist_name,*ulist_shortcut,*ulist_key;
CHAR *ulong_name,*ulong_shortcut,*ulong_key;
CHAR *msgon_name,*msgon_shortcut,*msgon_key;
CHAR *msgof_name,*msgof_shortcut,*msgof_key;
CHAR *msgtg_name,*msgtg_shortcut,*msgtg_key;
CHAR *llist_name,*llist_shortcut,*llist_key;
CHAR *busy_name,*busy_shortcut,*busy_key;
CHAR *relog_name,*relog_shortcut,*relog_key;
CHAR *ximm_name,*ximm_shortcut,*ximm_key;
CHAR *ansi_name,*ansi_shortcut,*ansi_key;
CHAR *echo_name,*echo_shortcut,*echo_key;
CHAR *spause_name,*spause_shortcut,*spause_key;
CHAR *edty_name,*edty_shortcut,*edty_key;
CHAR *punb_name,*punb_shortcut,*punb_key;
CHAR *text_name[NTEXTS]; /* Name of the global text-expansion command. */
CHAR *text_shortcut[NTEXTS]; /* Shortcut for the global text-expansion command. */
CHAR *text_key[NTEXTS]; /* Key required to invoke the global text-expansion command. */
CHAR *msgcl_name,*msgcl_shortcut,*msgcl_key;
CHAR *moof_name,*moof_shortcut,*moof_key;
CHAR *kick_name,*kick_shortcut,*kick_key;
CHAR *sus_name,*sus_shortcut,*sus_key;
CHAR *wall_name,*wall_shortcut,*wall_key;
CHAR *kfind_name,*kfind_shortcut,*kfind_key;
CHAR *kgive_name,*kgive_shortcut,*kgive_key;
CHAR *cswit_name,*cswit_shortcut,*cswit_key;
CHAR *postd_name,*postd_shortcut,*postd_key;
CHAR *delu_name,*delu_shortcut,*delu_key;
CHAR *postc_name,*postc_shortcut,*postc_key;
CHAR *unbus_name,*unbus_shortcut,*unbus_key;
CHAR *invis_name,*invis_shortcut,*invis_key;
CHAR *verif_name,*verif_shortcut,*verif_key;
CHAR *nfind_name,*nfind_shortcut,*nfind_key;
CHAR *spage_name,*spage_shortcut,*spage_key;
CHAR *rtime_name,*rtime_shortcut,*rtime_key;
CHAR *usrch_name,*usrch_shortcut,*usrch_key;
INT glob_state;                    /* our module number                    */
struct command *current;           /* the command that is being done       */
CHAR *use_key;                     /* key to use the commands              */
CHAR *invisible_key;               /*   to see invisible users             */
CHAR *staff_key;                   /*   to see what the staff does         */
CHAR *eat_end;                     /* lines that end so are thrown away    */
CHAR *logon_file; /* Text file shown during the Globals logon sequence. */
CHAR *default_list;                /* kind of list                         */
SHORT default_flags; /* Initial Globals preferences for an account without a record. */
CHAR *location_variable;           /* text variable: where is the user?    */
LONG kick_time;                    /* seconds                              */
CHAR *limited_keys;                /* only the sysop gives these           */
LONG hour_credits; /* Number of credits corresponding to one hour. */
CHAR *add_command;                 /* command that adds a user note        */
CHAR *verify_class1;               /* what a verified user gets            */
LONG verify_credits1;
INT verify_days1;
CHAR *verify_class2;
LONG verify_credits2;
INT verify_days2;
CHAR *verify_keys;                 /*   not for users with these keys      */
CHAR *new_key;                     /* new users have this key              */
CHAR *not_new_key;                 /*   but not this one                   */
CHAR *menu_format;                 /* for the text variables               */
CHAR *menu_variable; /* Host text variable used to identify the current menu. */
CHAR *relog_module;
CHAR *at_logon;
CHAR *at_signup;
CHAR *in_client;
CHAR *is_busy; /* Busy status text for the current user. */
CHAR *is_not_busy; /* Available status text for the current user. */
CHAR *other_busy; /* Busy status text for the other user. */
CHAR *other_not_busy; /* Available status text for the other user. */
CHAR *other_gone; /* Status text for a user who has disconnected. */
CHAR *color_invisible; /* User-list color for invisible users. */
CHAR *color_sysop; /* User-list color for system operators. */
CHAR *color_staff; /* User-list color for staff accounts. */
CHAR *color_host; /* User-list color for hosts. */
CHAR *color_new; /* User-list color for new accounts. */
CHAR *color_others; /* Default user-list color. */
CHAR *ip_variable;                 /* text variable: internet address      */
CHAR *ip_dialup;                   /*   what it is without one             */
CHAR *ip_instead;                  /*   and what we show then              */
SHORT show_birthdays; /* Whether to include birthday announcements. */
HMCVFILE glob_mb;                  /* messages                             */
DFAFILE *glob_dat; /* Btrieve file containing the Globals account records. */
struct person *people;             /* every channel                        */
CHAR *scratch; /* Shared formatting and lookup workspace. */
CHAR *to_name;                     /* split_reason(): name in the command  */
CHAR to_userid[UIDSIZ];            /*   the full name                      */
CHAR *to_reason;                   /*   and the text after it              */

/* Used by ANXACT.C. */
VOID
scramble(
ULONG *number)
{
     *number=*number^(*number*ACTSTEP);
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

     fp=fopen("ANXGLOB.OUT","at");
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

/* Mark the start of the module's text-variable routines. */
VOID EXPORT
tvars_start(VOID)
{
}

/* Compact the string in place, dropping line-feed characters. */
VOID
strip_linefeeds(
CHAR *text)
{
     CHAR *cp;
     CHAR *to;

     for (cp=to=text ; *cp != '\0' ; cp++) {
          if (*cp != '\n') {
               *to++=*cp;
          }
     }
     *to='\0';
}

/* Expand a text file as a variable, guarding against recursive
 * inclusion. */
CHAR *
tv_file(
CHAR *name)
{
     static SHORT inside=0; /* Recursion guard for text-file expansion. */
     CHAR filename[GCMAXFNM]; /* Resolved path of the file to expand. */
     CHAR *cp;
     FILE *fp; /* Stream for the text file being expanded. */

     if (inside) {
          return("");
     }
     stzcpy(filename,name+3,GCMAXFNM);
     for (cp=filename ; *cp != '\0' ; cp++) {
          if (*cp == '?') {
               *cp='.';
          }
     }
     if (file_text != NULL) {
          memset(file_text,0,TXTSIZ);
     }
     else {
          file_text=alczer(TXTSIZ);
     }
     fp=fopen(filename,"rb");
     if (fp == NULL) {
          return(file_text);
     }
     vdaptr[fread(file_text,1,TXTSIZ-1,fp)]='\0';
     strip_linefeeds(file_text);
     inside=1;
     xlttxv(file_text,TXTSIZ);
     inside=0;
     return(file_text);
}

CHAR *blank=""; /* Fallback display string for unavailable values. */

#define OTHER_GONE (othusn < 0 || othusn >= nterms)

/* Format the account's minutes online over the requested interval. */
CHAR *
tv_time_used(
CHAR *name)                        /*   to m days ago                      */
{
     static CHAR text[16];
     struct record rec;
     CHAR *cp;
     INT from; /* First day in the requested usage interval. */
     INT to; /* Last day in the requested usage interval. */
     INT i;
     LONG seconds;

     for (cp=name ; *cp != '\0' && !isdigit(*cp) ; cp++) {
     }
     from=max(0,min(30,atol(cp)));
     for (cp=name ; *cp != '\0' && isdigit(*cp) ; cp++) {
     }
     for (cp=name ; *cp != '\0' && !isdigit(*cp) ; cp++) {
     }
     to=max(from,min(30,atol(cp)));
     if (!read_record(&rec,usaptr->userid)) {
          return("???");
     }
     seconds=0;
     for (i=from ; i <= to ; i++) {
          seconds+=rec.days[i];
     }
     if (from == 0) {
          seconds+=lngtck-usrptr->tckonl;
     }
     if (seconds == 0) {
          return("0");
     }
     if (seconds < 60) {
          return("<1");
     }
     sprintf(text,"%ld",seconds/60);
     return(text);
}

/* Time since the server was started. */
CHAR *
tv_uptime(VOID)
{
     static CHAR text[10];

     sprintf(text,"%ld:%02ld:%02ld",lngtck/3600,(lngtck/60)%60,lngtck%60);
     return(text);
}

/* Where is the user? */
CHAR *
tv_location(VOID)
{
     if (usrptr->state != 0) {
          return(module[usrptr->state]->descrp);
     }
     return(mnuoff(usrnum)->mnuttl);
}

/* Where is the other user? */
CHAR *
tv_other_location(VOID)
{
     if (OTHER_GONE) {
          return(blank);
     }
     othusp=usroff(othusn);
     switch (othusp->usrcls) {
     case VACANT:
          return(blank);
     case ONLINE:
          return(at_logon);
     case BBSPRV:
          return(module[othusp->state]->descrp);
     case SUPIPG:
          return(at_signup);
     default:
          if (othusp->state != 0) {
               return(module[othusp->state]->descrp);
          }
          return(mnuoff(othusn)->mnuttl);
     }
}

/* The same, with the name on the menu. */
CHAR *
tv_other_menu(VOID)
{
     static CHAR text[80];
     CHAR *cp;
     INT i;

     if (OTHER_GONE) {
          return(blank);
     }
     othusp=usroff(othusn);
     switch (othusp->usrcls) {
     case VACANT:
          return(blank);
     case ONLINE:
          return(at_logon);
     case BBSPRV:
          return(module[othusp->state]->descrp);
     case SUPIPG:
          return(at_signup);
     }
     if (othusp->usrcls < ACTUSR) {
          return(module[othusp->state]->descrp);
     }
     if (othusp->flags&ISGCSU) {
          return(in_client);
     }
     if (menu_module >= 0 && othusp->state == menu_module) {
          cp=anxevaltvar(menu_variable);
          if (*cp != '\0') {
               sprintf(text,menu_format,cp);
               return(text);
          }
     }
     dfaSetBlk(mnubb);
     sprintf(text,"A%s",mnuoff(othusn)->parpag);
     if (!dfaAcqEQ(menupg,text,0)) {
          stzcpy(text,mnuoff(othusn)->mnuttl,TAGSIZ);
          if (*text != '\0') {
               return(text);
          }
          return(module[othusp->state]->descrp);
     }
     dfaRstBlk();
     stzcpy(text,mnuoff(othusn)->mnuttl,TAGSIZ);
     for (i=0 ; i < menupg->npages ; i++) {
          if (sameas(menupg->page[i].destpage,mnuoff(othusn)->curpag)) {
               stzcpy(text,menupg->page[i].shortd,TAGSIZ);
               break;
          }
     }
     return(text);
}

/* Return configured busy or available text for the current channel. */
CHAR *
tv_busy(VOID)
{
     return((usrptr->flags&NOINJO) ? is_busy : is_not_busy);
}

/* Return busy text for the other user if still online. */
CHAR *
tv_other_busy(VOID)
{
     if (OTHER_GONE) {
          return(other_gone);
     }
     othusp=usroff(othusn);
     return((othusp->flags&NOINJO) ? other_busy : other_not_busy);
}

/* Format the selected account's privileges and status flags. */
CHAR *
tv_account_flags(VOID)
{
     static CHAR text[40];

     *text='\0';
     if (usaptr->flags&HASMST) {
          strcat(text,"Master ");
     }
     if (usaptr->flags&UNDAXS) {
          strcat(text,"Protect ");
     }
     if (usaptr->flags&SUSPEN) {
          strcat(text,"Suspended ");
     }
     if (usaptr->flags&DELTAG) {
          strcat(text,"Delete ");
     }
     return(text);
}

/* Format the channel's live status flags. */
CHAR *
tv_user_flags(VOID)
{
     static CHAR text[40];

     *text='\0';
     if (usrptr->flags&NOINJO) {
          strcat(text,"Busy ");
     }
     if (usrptr->flags&BYEBYE) {
          strcat(text,"Moofing ");
     }
     if (usrptr->flags&OPCHAT) {
          strcat(text,"SysChat ");
     }
     if (usrptr->flags&NOGLOB) {
          strcat(text,"NoGlobals ");
     }
     if (usrptr->flags&INVISB) {
          strcat(text,"Invisible ");
     }
     if (usrptr->flags&ISGCSU) {
          strcat(text,"C/S ");
     }
     return(text);
}

/* Month and day. */
CHAR *
tv_birthday(VOID)
{
     static CHAR text[40];
     CHAR *cp;
     USHORT date;

     cp=usaptr->birthd;
     if (cp[2] == '/') {
          sprintf(text,"%5.5s",cp);
     }
     else if (atol(cp) > OLDDATE) {
          sprintf(text,"%2.2s/%2.2s",cp+4,cp+6);
     }
     else {
          return("???");
     }
     date=dcdate(text);
     stlcpy(text,prndat(PRND_MMMDY,date,','),TAGSIZ);
     strtok(text,",");
     return(text);
}

/* The user has to go. */
CHAR *
tv_disconnect(VOID)
{
     setmbk(glob_mb);
     byenow(BYENOW);
     rstmbk();
     return(nothing);
}

/* Start the other user's logoff and restore the current channel. */
CHAR *
tv_other_disconnect(VOID)
{
     INT channel=usrnum;

     if (OTHER_GONE) {
          return(nothing);
     }
     setmbk(glob_mb);
     curusr(othusn);
     byenow(BYENOW);
     curusr(channel);
     rstmbk();
     return(nothing);
}

/* Choose the other online user's display color based on their status. */
CHAR *
tv_other_color(VOID)
{
     if (OTHER_GONE) {
          return(blank);
     }
     othusp=usroff(othusn);
     othuap=uacoff(othusn);
     if (othusp->flags&INVISB) {
          return(color_invisible);
     }
     if (othkey("SYSOP")) {
          return(color_sysop);
     }
     if (othkey("STAFF")) {
          return(color_staff);
     }
     if (othkey("HOST")) {
          return(color_host);
     }
     if (othkey("NEW")) {
          return(color_new);
     }
     return(color_others);
}

/* Return the other online user's saved tag line. */
CHAR *
tv_other_tag(VOID)
{
     if (OTHER_GONE) {
          return(blank);
     }
     return(people[othusn].tag);
}

/* Format the other online user's birthday, handling legacy dates. */
CHAR *
tv_other_birthday(VOID)
{
     static CHAR text[12];
     CHAR *cp;

     if (OTHER_GONE) {
          return(blank);
     }
     cp=uacoff(othusn)->birthd;
     if (cp[2] == '/') {
          return(cp);
     }
     if (atol(cp) < OLDDATE) {
          return("???");
     }
     sprintf(text,"%2.2s/%2.2s/%2.2s",cp+4,cp+6,cp+2);
     return(text);
}

/* Format the time of the current caller's previous logon. */
CHAR *
tv_last_on(VOID)
{
     static CHAR text[16];
     struct tm *tm;

     tm=localtime(&people[usrnum].laston);
     if (tm != NULL) {
          sprintf(text,"%ld:%02ld:%02ld",tm->tm_hour,tm->tm_min,tm->tm_sec);
     }
     else {
          strcpy(text,"new user");
     }
     return(text);
}

/* Return the password text only when the option and access both allow
 * it. */
CHAR *
tv_password(VOID)
{
     if (!show_password || !secrets) {
          return("???");
     }
     return(usaptr->psword);
}

/* Return the selected account's keys when private fields may be shown. */
CHAR *
tv_user_keys(VOID)
{
     if (!secrets) {
          return(blank);
     }
     if (!getlst(usaptr->userid,scratch)) {
          *scratch='\0';
     }
     return(scratch);
}

/* Format the selected class's keys when private fields are allowed. */
CHAR *
tv_class_keys(VOID)
{
     if (!secrets) {
          return(blank);
     }
     sprintf(scratch,"&%s",usaptr->curcls);
     if (!getlst(scratch,scratch)) {
          *scratch='\0';
     }
     return(scratch);
}

/* Format the account's suspension expiry when private fields may be
 * shown. */
CHAR *
tv_suspended(VOID)
{
     static CHAR text[40];
     static CHAR *none="-";
     static CHAR *forever="indefinitely";
     struct tm *tm;

     if (!secrets || shown == NULL) {
          return(blank);
     }
     if (shown->suspended == 0 || time(NULL) > shown->suspended) {
          return(none);
     }
     if (shown->suspended == FOREVER) {
          return(forever);
     }
     tm=localtime((LONG *)&shown->suspended);
     if (tm != NULL) {
          sprintf(text,"until %ld:%02ld:%02ld on %ld/%02ld/%02ld",tm->tm_hour,tm->tm_min,tm->tm_sec,
                  tm->tm_mon+1,tm->tm_mday,tm->tm_year);
     }
     else {
          *text='\0';
     }
     return(text);
}

/* Date and time, in words. */
CHAR *
tv_now(VOID)
{
     static CHAR text[80];
     static CHAR *days[]={"Sunday","Monday","Tuesday","Wednesday","Thursday","Friday","Saturday"};
     static CHAR *months[]={"January","February","March","April","May","June","July","August",
                            "September","October","November","December"};
     LONG now;
     struct tm *tm;
     INT hour;

     now=time(NULL);
     tm=localtime(&now);
     if (tm != NULL) {
          hour=tm->tm_hour%12;
          if (hour == 0) {
               hour=12;
          }
          sprintf(text,"%d:%02d:%02d %s on %s, %s %d, %d",hour,tm->tm_min,tm->tm_sec,
                  tm->tm_hour/12 ? "PM" : "AM",days[tm->tm_wday],months[tm->tm_mon],tm->tm_mday,
                  tm->tm_year+1900);
     }
     else {
          *text='\0';
     }
     return(text);
}

/* Busy while something is written. */
CHAR *
tv_edit_start(VOID)
{
     usrptr->flags|=NOINJO;
     return(nothing);
}

/* Clear temporary busy status after editing unless the caller requested
 * it. */
CHAR *
tv_edit_end(VOID)
{
     if (usrnum < 0 || usrnum >= nterms) {
          return(nothing);
     }
     if (!(people[usrnum].flags&WANTBUSY)) {
          usrptr->flags&=~NOINJO;
     }
     return(nothing);
}

/* Return the selected account's alias in a reusable buffer. */
CHAR *
tv_alias(VOID)
{
     static CHAR text[IPSIZ];

     stzcpy(text,(*alsofusr)(usaptr->userid),IPSIZ);
     return(text);
}

/* Internet address. */
CHAR *
tv_ip(VOID)
{
     CHAR *cp;

     cp=anxevaltvar(ip_variable);
     if (*cp == '\0') {
          return("???");
     }
     if (sameto(ip_dialup,cp)) {
          return(ip_instead);
     }
     return(cp);
}

/* Return the selected account's last saved IP address. */
CHAR *
tv_last_ip(VOID)
{
     static CHAR text[IPSIZ];
     struct record rec;

     if (!read_record(&rec,usaptr->userid)) {
          return("???");
     }
     stzcpy(text,rec.lastip,IPSIZ);
     return(text);
}

/* Of all users. */
CHAR *
tv_calls_today(VOID)
{
     static CHAR text[10];

     sprintf(text,"%ld",atol(anxevaltvar("TOTAL_CALLS"))-calls0);
     return(text);
}

/* Format the increase in accounts since the saved daily baseline. */
CHAR *
tv_accounts_today(VOID)
{
     static CHAR text[10];

     sprintf(text,"%ld",atol(anxevaltvar("TOTAL_ACCOUNTS"))-accounts0);
     return(text);
}

/* Format uploads counted since the saved daily baseline. */
CHAR *
tv_uploads_today(VOID)
{
     static CHAR text[10];

     sprintf(text,"%ld",atol(anxevaltvar("UPLOADS"))-uploads0);
     return(text);
}

/* Format downloads counted since the saved daily baseline. */
CHAR *
tv_downloads_today(VOID)
{
     static CHAR text[10];

     sprintf(text,"%ld",atol(anxevaltvar("DOWNLOADS"))-downloads0);
     return(text);
}

/* Return the selected account's stored lifetime call count. */
CHAR *
tv_user_calls(VOID)
{
     static CHAR text[16];
     struct record rec;

     if (!read_record(&rec,usaptr->userid)) {
          return("0");
     }
     sprintf(text,"%ld",rec.calls);
     return(text);
}

/* Return the selected account's stored daily call count. */
CHAR *
tv_user_calls_today(VOID)
{
     static CHAR text[16];
     struct record rec;

     if (!read_record(&rec,usaptr->userid)) {
          return("0");
     }
     sprintf(text,"%ld",rec.today);
     return(text);
}

/* Minutes online, ever. */
CHAR *
tv_user_time(VOID)
{
     static CHAR text[16];
     struct record rec;
     LONG seconds;

     if (!read_record(&rec,usaptr->userid)) {
          return("0");
     }
     seconds=rec.total+(lngtck-usrptr->tckonl);
     if (seconds == 0) {
          return("0");
     }
     if (seconds < 60) {
          return("<1");
     }
     sprintf(text,"%ld",seconds/60);
     return(text);
}

/* Minutes online, the last time. */
CHAR *
tv_last_call(VOID)
{
     static CHAR text[16];
     struct record rec;
     LONG seconds;

     if (!read_record(&rec,usaptr->userid)) {
          return("?");
     }
     seconds=rec.lastcall;
     if (seconds == 0) {
          return("0");
     }
     if (seconds < 60) {
          return("<1");
     }
     sprintf(text,"%ld",seconds/60);
     return(text);
}

/* Return the selected account's saved logon message. */
CHAR *
tv_logon_message(VOID)
{
     static CHAR text[TAGSIZ];
     struct record rec;

     if (!read_record(&rec,usaptr->userid)) {
          return("");
     }
     stzcpy(text,rec.logon,TAGSIZ);
     return(text);
}

/* Return the selected account's saved logoff message. */
CHAR *
tv_logoff_message(VOID)
{
     static CHAR text[TAGSIZ];
     struct record rec;

     if (!read_record(&rec,usaptr->userid)) {
          return("");
     }
     stzcpy(text,rec.logoff,TAGSIZ);
     return(text);
}

/* What the HVS validator knows. */
CHAR *
tv_validated_email(VOID)
{
     static CHAR text[60];
     struct autoval val;
     SHORT found;

     if (autoval_dat == NULL) {
          return("(not using autovalidator)");
     }
     memset(&val,0,sizeof(struct autoval));
     dfaSetBlk(autoval_dat);
     found=dfaAcqEQ(&val,usaptr->userid,0);
     dfaRstBlk();
     if (!found || *val.email == '\0') {
          return("(none)");
     }
     stzcpy(text,val.email,60);
     return(text);
}

/* Look up the selected account's validated phone text. */
CHAR *
tv_validated_phone(VOID)
{
     static CHAR text[20];
     struct autoval val;
     SHORT found;

     if (autoval_dat == NULL) {
          return("(not using autovalidator)");
     }
     memset(&val,0,sizeof(struct autoval));
     dfaSetBlk(autoval_dat);
     found=dfaAcqEQ(&val,usaptr->userid,0);
     dfaRstBlk();
     if (!found || *val.area == '\0') {
          return("(none)");
     }
     sprintf(text,"(%3.3s) %3.3s-%4.4s",val.area,val.exchange,val.number);
     return(text);
}

/* Format the account's screen length or continuous-scroll setting. */
CHAR *
tv_screen_length(VOID)
{
     static CHAR text[20];

     if (usaptr->scnbrk == CTNUOS) {
          return("CONTINUOUS");
     }
     sprintf(text,"%d lines",usaptr->scnbrk-2);
     return(text);
}

/* Return the selected account's ANSI setting as ON or OFF. */
CHAR *
tv_ansi(VOID)
{
     return((usaptr->ansifl&ANSON) ? "ON" : "OFF");
}

/* Mark the end of the text-variable routines. */
VOID EXPORT
tvars_end(VOID)
{
}

/* Mark the start of the Globals command handlers. */
VOID EXPORT
globc_start(VOID)
{
}

/* Lines of help with more in them. */
VOID
help_ulist(VOID)
{
     prfmsg(HLPULIST,ulist_name,ulist_shortcut,ulist_name);
}

/* Print help for the jump command and its return command. */
VOID
help_jump(VOID)
{
     prfmsg(HLPJUMP,jump_name,jump_shortcut,back_name);
}

/* Print help for the command that returns to a saved page. */
VOID
help_back(VOID)
{
     prfmsg(HLPBACK,back_name,back_shortcut,jump_name);
}

/* Sort staff commands after regular commands, then by name. */
INT
compare_commands(
const VOID *first,
const VOID *second)
{
     INT one=*(INT *)first;
     INT two=*(INT *)second;
     INT diff;

     diff=commands[one].restricted-commands[two].restricted;
     if (diff != 0) {
          return(diff);
     }
     return(stricmp(commands[one].name,commands[two].name));
}

/* The commands this user has. */
INT
do_help(VOID)
{
     INT *list;
     INT count;
     INT i;
     INT j;

     list=(INT *)alczer(ncommands*sizeof(INT));
     count=0;
     prfmsg(HELPHDR,VERSION);
     for (i=0 ; i < ncommands ; i++) {
          if (*commands[i].name != '\0' && haskey(commands[i].key)) {
               list[count++]=i;
          }
     }
     qsort(list,count-1,sizeof(INT),compare_commands);
     for (j=0 ; j < count ; j++) {
          i=list[j];
          if (commands[i].helprou != NULL) {
               (*commands[i].helprou)();
          }
          else {
               prfmsg(commands[i].help,commands[i].name,commands[i].shortcut);
          }
     }
     if (*eat_end != '\0') {
          prfmsg(HLPEEND,eat_end);
     }
     prfmsg(HELPTRL);
     galfree(list);
     return(1);
}

/* Show a text, then maybe a command. */
INT
do_text(VOID)
{
     INT which=current->help-HLPTXT01;
     CHAR rest[LINSIZ]="";
     CHAR *cp;

     prfmsg(TEXT01+which);
     outprf(usrnum);
     if (margc > 1) {
          cp=margv[1];
          rstrin();
          stlcpy(rest,cp,LINSIZ);
     }
     cp=getMsgBlk(MACTXT01+which*3);
     if (*cp == '\0') {
          return(1);
     }
     stzcpy(input,cp,LINSIZ);
     if (*rest != '\0') {
          stlcat(input," ",LINSIZ);
          stlcat(input,rest,LINSIZ);
     }
     parsin();
     hdlinp();
     return(-1);
}

/* About a user, online or not. */
INT
do_oinfo(VOID)
{
     static INT general[]={OINFOGN,OINFOGH,OINFOGS,OINFOGY};
     static INT online[]={OINFONN,OINFONH,OINFONS,OINFONY};
     static INT offline[]={OINFOFN,OINFOFH,OINFOFS,OINFOFY};
     INT channel=usrnum;
     struct clstab *cls=usrptr->cltptr;
     ULONG tckonl=usrptr->tckonl;
     struct record rec;
     INT level;

     if (margc < 2 || sameas(margv[1],"?")) {
          prfmsg(OINFOHLP,oinfo_name,oinfo_name,oinfo_name);
          return(1);
     }
     if (hasmkey(KEYOISYS)) {
          level=3;
     }
     else if (hasmkey(KEYOISTF)) {
          level=2;
     }
     else if (hasmkey(KEYOIHST)) {
          level=1;
     }
     else {
          level=0;
     }
     if (margc > 2 && sameto(margv[1],"/PASS")) {
          show_password=1;
          split_reason(margv[2]);
     }
     else {
          split_reason(margv[1]);
     }
     if (!find_account(to_name)) {
          return(1);
     }
     if (find_online(to_name,FQUIET+FEXACT)) {
          curusr(othusn);
          secrets=1;
          read_record(&rec,othuap->userid);
          shown=&rec;
          prfmsg(OINFOHDR);
          prfmsg(general[level]);
          prfmsg(online[level]);
          prfmsg(OINFOFTR);
          secrets=show_password=0;
          curusr(channel);
          return(1);
     }
     read_record(&rec,to_name);
     stzcpy(people[usrnum].tag,rec.tag,TAGSIZ);
     people[usrnum].laston=rec.laston;
     memcpy(vdatmp,usaptr,sizeof(struct usracc));
     dfaSetBlk(accbb);
     dfaGetEQ(usaptr,to_name,0);
     dfaRstBlk();
     usrptr->cltptr=fndcls(usaptr->curcls);
     usrptr->tckonl=lngtck;
     othusn=usrnum;
     othusp=usrptr;
     othuap=usaptr;
     shown=&rec;
     secrets=1;
     prfmsg(OINFOHDR);
     prfmsg(general[level]);
     prfmsg(offline[level]);
     prfmsg(OINFOFTR);
     secrets=show_password=0;
     memcpy(usaptr,vdatmp,sizeof(struct usracc));
     usrptr->cltptr=cls;
     usrptr->tckonl=tckonl;
     load_person(usrnum);
     return(1);
}

/* The user has to go. */
INT
throw_off(
SHORT kick)                        /*   and can't come back for a while?   */
{
     CHAR *command;
     INT channel;
     INT message;
     LONG until;

     if (kick) {
          command=kick_name;
     }
     else {
          command=moof_name;
     }
     channel=usrnum;
     message=MOOFTARG;
     if (margc < 2 || sameas(margv[1],"?")) {
          if (kick) {
               prfmsg(KICKHLP,l2as(kick_time/60),command,command,command);
          }
          else {
               prfmsg(MOOFHLP,command,command,command);
          }
          return(1);
     }
     split_reason(margv[1]);
     if (!find_online(to_name,FANY)) {
          return(1);
     }
     if (!audit(kick ? kick_name : moof_name,0)) {
          return(1);
     }
     if ((othusp->flags&MASTER) && !(usrptr->flags&MASTER)) {
          message=MOOFNOSY;
          othusn=usrnum;
     }
     if (kick) {
          read_record((struct record *)vdatmp,othuap->userid);
          until=time(NULL)+kick_time;
          if (((struct record *)vdatmp)->suspended < until) {
               ((struct record *)vdatmp)->suspended=until;
               save_record((struct record *)vdatmp);
          }
     }
     curusr(othusn);
     prfmsg(kick ? KICKSUCC : MOOFSUCC,l2as(kick_time/60));
     outprf(channel);
     clrprf();
     byenow(message);
     curusr(channel);
     return(1);
}

/* Start the standard forced logoff for a user. */
INT
do_moof(VOID)
{
     return(throw_off(0));
}

/* Disconnect a user immediately through the staff command. */
INT
do_kick(VOID)
{
     return(throw_off(1));
}

/* Set or clear an account suspension and record the staff action. */
INT
do_suspend(VOID)
{
     CHAR how[10];
     LONG until; /* Expiration time selected for the suspension. */
     CHAR line[32];
     CHAR unit; /* Unit suffix used in the duration argument. */

     if (margc < 3 || sameas(margv[1],"?")) {
          prfmsg(SUSHLP,sus_name,sus_name,sus_name);
          return(1);
     }
     stzcpy(how,margv[1],10);
     strlwr(how);
     if (*how == 'i') {
          until=FOREVER;
     }
     else if (sameas(how,"u") || sameas(how,"0")) {
          until=0;
     }
     else {
          until=atol(how);
          unit=tolower(how[strlen(how)-1]);
          if (!islower(unit)) {
               unit='d';
          }
          switch (unit) {
          case 'd':
               until*=24;
          case 'h':
               until*=60;
          case 'm':
               until*=60;
          case 's':
               break;
          }
          until+=time(NULL);
     }
     split_reason(margv[2]);
     if (!find_account(to_name)) {
          return(1);
     }
     dfaSetBlk(accbb);
     dfaGetEQ(vdatmp,to_name,0);
     dfaRstBlk();
     if ((((struct usracc *)vdatmp)->flags&HASMST) && until != 0) {
          prfmsg(SUSNOSYS,to_name);
          return(1);
     }
     sprintf(line,"%s %s",sus_name,how);
     if (!audit(line,AREASON)) {
          return(1);
     }
     read_record((struct record *)vdatmp,to_name);
     ((struct record *)vdatmp)->suspended=until;
     save_record((struct record *)vdatmp);
     if (until != 0) {
          dfaSetBlk(accbb);
          dfaGetEQ(vdatmp,to_name,0);
          ((struct usracc *)vdatmp)->flags|=SUSPEN;
          dfaUpdate(vdatmp);
          dfaRstBlk();
     }
     if (until != 0 && onbbs(to_name,1)) {
          kilchn(uisusn);
     }
     if (until == 0) {
          prfmsg(SUSUNDO,to_name);
     }
     else if (until == FOREVER) {
          prfmsg(SUSINDEF,to_name);
     }
     else {
          prfmsg(SUSSUCC,to_name,asctime(localtime(&until)));
     }
     return(1);
}

/* A message to everybody. */
INT
do_wall(VOID)
{
     CHAR key[KEYSIZ]="";
     CHAR *text;

     if (margc < 2 || sameas(margv[1],"?")) {
          prfmsg(WALLHLP,wall_name,wall_name,wall_name);
          return(1);
     }
     if (sameto("key:",margv[1])) {
          if (margc < 3) {
               prfmsg(WALLHLP,wall_name,wall_name,wall_name);
               return(1);
          }
          stzcpy(key,margv[1]+4,KEYSIZ);
          strupr(key);
     }
     text=margv[*key != '\0' ? 2 : 1];
     rstrin();
     prfmlt(WALLMSG,text);
     for (othusn=0 ; othusn < nterms ; othusn++) {
          othusp=usroff(othusn);
          othuap=uacoff(othusn);
          if (othusp->usrcls >= SUPLON && (*key == '\0' || othkey(key))) {
               injoth();
          }
     }
     clrmlt();
     prfmsg(*key != '\0' ? WALLSUCK : WALLSUCC,key);
     outprf(usrnum);
     return(1);
}

/* Go to another menu page and save the current page for the return
 * command. */
INT
do_jump(VOID)
{
     CHAR page[PAGSIZ];

     if (usrptr->usrcls < ACTUSR) {
          return(0);
     }
     if (usrnum == jump_channel && lngtck == jump_tick) {
          return(0);
     }
     if (margc < 2 || sameas(margv[1],"?")) {
          prfmsg(JUMPHELP,jump_name,jump_name,jump_name);
          return(1);
     }
     prfmsg(JUMPSAV,mnuoff(usrnum)->curpag,back_name);
     prf("\1\1\1");
     outprf(usrnum);
     clrprf();
     if (back != NULL) {
          stzcpy(back[usrnum],mnuoff(usrnum)->curpag,PAGSIZ);
     }
     stzcpy(page,margv[1],PAGSIZ);
     sprintf(input,"/GO %s",page);
     parsin();
     jump_channel=usrnum;
     jump_tick=lngtck;
     hdlinp();
     jump_channel=-1;
     return(-1);
}

/* Where we were before. */
INT
do_back(VOID)
{
     CHAR *page;

     if (back == NULL) {
          return(0);
     }
     if (usrptr->usrcls < ACTUSR) {
          return(0);
     }
     if (usrnum == jump_channel && lngtck == jump_tick) {
          return(0);
     }
     page=back[usrnum];
     if (*page == '\0') {
          prfmsg(BACKHELP,back_name,jump_name,jump_name,back_name,jump_name);
          return(1);
     }
     prfmsg(BACKLOAD,page);
     prf("\1\1\1");
     outprf(usrnum);
     clrprf();
     sprintf(input,"/GO %s",page);
     parsin();
     jump_channel=usrnum;
     jump_tick=lngtck;
     hdlinp();
     jump_channel=-1;
     return(-1);
}

/* Where another user is. */
INT
do_join(VOID)
{
     INT state;

     if (usrptr->usrcls < ACTUSR) {
          return(0);
     }
     if (usrnum == jump_channel && lngtck == jump_tick) {
          return(0);
     }
     if (margc < 2 || sameas(margv[1],"?")) {
          prfmsg(JOINHELP,join_name,join_name,join_name);
          return(1);
     }
     split_reason(margv[1]);
     if (!find_online(to_name,0)) {
          return(1);
     }
     if (othusp->usrcls < ACTUSR) {
          prfmsg(JOINNACT,othuap->userid);
          return(1);
     }
     prfmsg(JUMPSAV,mnuoff(usrnum)->curpag,back_name);
     if (back != NULL) {
          stzcpy(back[usrnum],mnuoff(usrnum)->curpag,PAGSIZ);
     }
     state=othusp->state;
     prfmsg(JOINING,othuap->userid,state != 0 ? module[state]->descrp : mnuoff(othusn)->mnuttl);
     prf("\1\1\1");
     outprf(usrnum);
     clrprf();
     sprintf(input,"/GO %s",mnuoff(othusn)->curpag);
     parsin();
     jump_channel=usrnum;
     jump_tick=lngtck;
     hdlinp();
     jump_channel=-1;
     return(-1);
}

/* Who is online, in groups. */
INT
do_ulist(VOID)
{
     GBOOL hidden=haskey(invisible_key);
     INT style;
     INT count=0;
     CHAR **list;
     INT header;
     INT group;
     INT item;
     INT trailer;
     INT many;
     INT first;
     INT next;
     CHAR text[50];
     CHAR *line;
     CHAR *cp;
     INT i;
     INT j;
     INT rows;

     line=vdatmp+nterms*sizeof(CHAR *);
     list=(CHAR **)vdatmp;
     if (margc < 2) {
          margc=2;
          margv[1]=margv[0]+strlen(margv[0])+2;
          strcpy(margv[1],default_list);
     }
     if (sameas(margv[1],"HELP") || sameas(margv[1],"?")) {
          prfmsg(ULSTHELP,ulist_name,ulist_name,ulist_name);
          return(1);
     }
     style=toupper(*margv[1]);
     switch (style) {
     case 'S':
          header=ULSTHSEX;
          group=ULSTSSEX;
          item=ULSTISEX;
          trailer=ULSTTSEX;
          break;
     case 'C':
          header=ULSTHCLA;
          group=ULSTSCLA;
          item=ULSTICLA;
          trailer=ULSTTCLA;
          break;
     case 'L':
          header=ULSTHLOC;
          group=ULSTSLOC;
          item=ULSTILOC;
          trailer=ULSTTLOC;
          break;
     case 'B':
          header=ULSTHBAU;
          group=ULSTSBAU;
          item=ULSTIBAU;
          trailer=ULSTTBAU;
          break;
     case 'T':
          header=ULSTHTIM;
          group=ULSTSTIM;
          item=ULSTITIM;
          trailer=ULSTTTIM;
          break;
     case 'N':
     default:
          style='N';
          header=ULSTHNAM;
          group=ULSTSNAM;
          item=ULSTINAM;
          trailer=ULSTTNAM;
          break;
     }
     for (othusn=0 ; othusn < nterms ; othusn++) {
          othusp=usroff(othusn);
          othuap=uacoff(othusn);
          if ((j=incusr(othusn,1,hidden)) <= SUPLON) {
               continue;
          }
          switch (style) {
          case 'S':
               stlcpy(text,othuap->sex == 'M' ? "Male" : othuap->sex == 'F' ? "Female" : "?",50);
               break;
          case 'C':
               stlcpy(text,othuap->curcls,50);
               break;
          case 'L':
               cp=anxevaltvar(location_variable);
               stlcpy(text,*cp != '\0' ? cp : tv_other_menu(),50);
               break;
          case 'B':
               sprintf(text,"%5ld",othusp->baud);
               break;
          case 'T':
               i=(lngtck-othusp->tckonl)/60;
               if (i < 6) {
                    strcpy(text,"  0 -   5 minutes");
               }
               else if (i < 16) {
                    strcpy(text,"  6 -  15 minutes");
               }
               else if (i < 31) {
                    strcpy(text," 16 -  30 minutes");
               }
               else if (i < 61) {
                    strcpy(text," 31 -  60 minutes");
               }
               else if (i < 121) {
                    strcpy(text," 61 - 120 minutes");
               }
               else {
                    strcpy(text,"121 or more minutes");
               }
               break;
          case 'N':
               *text='\0';
               break;
          }
          sprintf(line,"%-49.49s %s",text,othuap->userid);
          list[count++]=line;
          line+=80;
     }
     sortstgs(list,count);
     for (j=0 ; j < count ; j++) {
          list[j][49]='\0';
          depad(list[j]);
     }
     prfmsg(header);
     outprf(usrnum);
     for (first=0 ; first < count ; first=next) {
          for (next=first+1 ; next < count ; next++) {
               if (!sameas(list[first],list[next])) {
                    break;
               }
          }
          prfmsg(group,list[first]);
          many=next-first;
          rows=(many+2)/3;
          for (j=0 ; j < rows ; j++) {
               for (i=0 ; i < rows*3 && i+j < many ; i+=rows) {
                    onsysn(list[first+i+j]+50,hidden);
                    prfmsg(item,othuap->userid);
                    outprf(usrnum);
               }
               prf("\r");
          }
     }
     prfmsg(trailer);
     outprf(usrnum);
     return(1);
}

/* The long list, part by part. */
VOID
poll_ulong(VOID)
{
     INT channel=usrnum;
     INT hidden;
     SHORT private;

     setmbk(glob_mb);
     hidden=haskey(invisible_key);
     private=hasmkey(KEYSEEPR);
     for (othusn=people[usrnum].list.channel ; othusn < nterms ; othusn++) {
          othusp=usroff(othusn);
          othuap=uacoff(othusn);
          if (btuoba(usrnum) < OUTROOM) {
               people[usrnum].list.channel=othusn;
               people[usrnum].polrou=poll_ulong;
               begin_polling(usrnum,poll_ulong);
               rstmbk();
               return;
          }
          switch (incusr(othusn,1,hidden)) {
          case BBSPRV:
               if (private) {
                    curusr(othusn);
                    prfmsg(ULONGPRV);
                    outprf(channel);
                    curusr(channel);
               }
               break;
          case ONLINE:
               curusr(othusn);
               prfmsg(ULONGCON);
               outprf(channel);
               curusr(channel);
               break;
          case SUPIPG:
               curusr(othusn);
               prfmsg(ULONGSUP);
               outprf(channel);
               curusr(channel);
               break;
          case SUPLON:
               curusr(othusn);
               prfmsg(ULONGLON);
               outprf(channel);
               curusr(channel);
               break;
          case SUPLOF:
               curusr(othusn);
               prfmsg(ULONGLOF);
               outprf(channel);
               break;
          case ACTUSR:
               curusr(othusn);
               prfmsg((othusp->flags&ISGCSU) ? ULONGCS : ULONGUSR);
               outprf(channel);
               curusr(channel);
               break;
          }
     }
     prfmsg(ULONGFTR);
     outprf(usrnum);
     rstmbk();
     people[usrnum].polrou=NULL;
     stop_polling(usrnum);
     injacr();
}

/* Who is online, a line for each. */
INT
do_ulong(VOID)
{
     if (margc > 1 && (sameas(margv[1],"HELP") || sameas(margv[1],"?"))) {
          prfmsg(ULONGHLP,ulong_name,ulong_name,ulong_name);
          return(1);
     }
     prfmsg(ULONGHDR);
     outprf(usrnum);
     people[usrnum].list.channel=0;
     poll_ulong();
     return(-1);
}

#define OWNREC ((struct record *)vdatmp)

/* What others see when I log on. */
INT
do_logon_message(VOID)
{
     read_record(OWNREC,usaptr->userid);
     if (margc == 1 || sameas(margv[1],"HELP") || sameas(margv[1],"?")) {
          prfmsg(MSGONHLP,OWNREC->logon,msgon_name,msgon_name,msgon_name,msgon_name);
          return(1);
     }
     if (margc == 2) {
          if (sameas(margv[1],"ON")) {
               OWNREC->flags|=WANTON;
               people[usrnum].flags=OWNREC->flags;
               save_record(OWNREC);
               prfmsg(MSGONYES);
               return(1);
          }
          if (sameas(margv[1],"OFF")) {
               OWNREC->flags&=~WANTON;
               people[usrnum].flags=OWNREC->flags;
               save_record(OWNREC);
               prfmsg(MSGONNO);
               return(1);
          }
          if (sameas(margv[1],"CLEAR")) {
               *OWNREC->logon='\0';
               save_record(OWNREC);
               prfmsg(MSGONCLR);
               return(1);
          }
     }
     rstrin();
     stpans(margv[1]);
     stzcpy(OWNREC->logon,margv[1],TAGSIZ);
     save_record(OWNREC);
     prfmsg(MSGONSET,OWNREC->logon);
     return(1);
}

/* And when I log off. */
INT
do_logoff_message(VOID)
{
     read_record(OWNREC,usaptr->userid);
     if (margc == 1 || sameas(margv[1],"HELP") || sameas(margv[1],"?")) {
          prfmsg(MSGOFHLP,OWNREC->logoff,msgof_name,msgof_name,msgof_name,msgof_name);
          return(1);
     }
     if (margc == 2) {
          if (sameas(margv[1],"ON")) {
               OWNREC->flags|=WANTOFF;
               people[usrnum].flags=OWNREC->flags;
               save_record(OWNREC);
               prfmsg(MSGOFYES);
               return(1);
          }
          if (sameas(margv[1],"OFF")) {
               OWNREC->flags&=~WANTOFF;
               people[usrnum].flags=OWNREC->flags;
               save_record(OWNREC);
               prfmsg(MSGOFNO);
               return(1);
          }
          if (sameas(margv[1],"CLEAR")) {
               *OWNREC->logoff='\0';
               save_record(OWNREC);
               prfmsg(MSGOFCLR);
               return(1);
          }
     }
     rstrin();
     stpans(margv[1]);
     stzcpy(OWNREC->logoff,margv[1],TAGSIZ);
     save_record(OWNREC);
     prfmsg(MSGOFSET,OWNREC->logoff);
     return(1);
}

/* Tag line in the lists. */
INT
do_tag(VOID)
{
     read_record(OWNREC,usaptr->userid);
     if (margc == 1 || sameas(margv[1],"HELP") || sameas(margv[1],"?")) {
          prfmsg(MSGTGHLP,OWNREC->tag,msgtg_name,msgtg_name,msgtg_name);
          return(1);
     }
     if (margc == 2 && sameas(margv[1],"CLEAR")) {
          *people[usrnum].tag='\0';
          *OWNREC->tag='\0';
          save_record(OWNREC);
          prfmsg(MSGTGCLR);
          return(1);
     }
     rstrin();
     stpans(margv[1]);
     stzcpy(OWNREC->tag,margv[1],TAGSIZ);
     stzcpy(people[usrnum].tag,margv[1],TAGSIZ);
     save_record(OWNREC);
     prfmsg(MSGTGSET,OWNREC->tag);
     return(1);
}

/* The long list at logon: yes or no. */
INT
do_logon_list(VOID)
{
     read_record(OWNREC,usaptr->userid);
     if (margc > 1) {
          prfmsg(LLISTHLP,(OWNREC->flags&WANTLIST) ? "" : " NOT",llist_name,llist_name,llist_name);
          return(1);
     }
     OWNREC->flags^=WANTLIST;
     people[usrnum].flags=OWNREC->flags;
     save_record(OWNREC);
     prfmsg((OWNREC->flags&WANTLIST) ? LLISTON : LLISTOFF);
     return(1);
}

/* The messages of another user. */
INT
do_clear_messages(VOID)
{
     INT rc;

     if (margc < 2 || sameas(margv[1],"?")) {
          prfmsg(MSGCLHLP,msgcl_name,msgcl_name,msgcl_name);
          return(1);
     }
     split_reason(margv[1]);
     if (!find_account(to_name) || !read_record(OWNREC,to_name)) {
          prfmsg(MSGCLNOU,to_name);
          return(1);
     }
     rc=audit(msgcl_name,0);
     if (!rc) {
          return(1);
     }
     if (rc != 2) {
          write_log("    Logon was..: %s\n",OWNREC->logon);
          write_log("    Logoff was.: %s\n",OWNREC->logoff);
          write_log("    Tagline was: %s\n",OWNREC->tag);
     }
     *OWNREC->logon=*OWNREC->logoff=*OWNREC->tag='\0';
     save_record(OWNREC);
     if (find_online(to_name,FINVIS+FQUIET+FANY+FEXACT)) {
          load_person(othusn);
     }
     prfmsg(MSGCLEAR,OWNREC->userid);
     return(1);
}

#define ACCOUNT ((struct usracc *)vdatmp)

/* Who has a key: some at a time. */
VOID
poll_kfind(VOID)
{
     struct finding *find=&people[usrnum].list.find;
     INT count=PERCYCLE;

     setmbk(glob_mb);
     while (TRUE) {
          if (btuoba(usrnum) < OUTROOM || --count < 0) {
               people[usrnum].polrou=poll_kfind;
               begin_polling(usrnum,poll_kfind);
               rstmbk();
               return;
          }
          dfaSetBlk(accbb);
          if (!dfaAcqGT(vdatmp,find->userid,0)) {
               dfaRstBlk();
               break;
          }
          dfaRstBlk();
          stzcpy(find->userid,ACCOUNT->userid,UIDSIZ);
          if (!uidkey(find->userid,find->key)) {
               continue;
          }
          if (ACCOUNT->flags&HASMST) {
               prfmsg(KFINDMAS,ACCOUNT->userid);
          }
          else if (!getlst(find->userid,NULL)
           || !findkey(find->key,kysbuf+KLSTOF,0)) {
               prfmsg(KFINDCLS,ACCOUNT->userid,ACCOUNT->curcls);
          }
          else {
               prfmsg(KFINDPER,ACCOUNT->userid);
          }
          outprf(usrnum);
     }
     prfmsg(KFINDFTR,find->key);
     outprf(usrnum);
     rstmbk();
     people[usrnum].polrou=NULL;
     stop_polling(usrnum);
     injacr();
}

/* Start or cancel the background search for accounts with a key. */
INT
do_kfind(VOID)
{
     struct finding *find=&people[usrnum].list.find;

     if (people[usrnum].polrou == poll_kfind) {
          prfmsg(KFINDABO,find->key,find->userid);
          people[usrnum].polrou=NULL;
          stop_polling(usrnum);
          injacr();
          return(1);
     }
     if (margc < 2 || sameas(margv[1],"?")) {
          prfmsg(KFINDHLP,kfind_name,kfind_name,kfind_name);
          return(1);
     }
     prfmsg(KFINDHDR,margv[1],kfind_name);
     *find->userid='\0';
     stzcpy(find->key,margv[1],KEYSIZ);
     poll_kfind();
     return(-1);
}

/* Who is new. */
VOID
poll_nfind(VOID)
{
     struct finding *find=&people[usrnum].list.find;
     INT count=PERCYCLE;

     setmbk(glob_mb);
     while (TRUE) {
          if (btuoba(usrnum) < OUTROOM || --count < 0) {
               people[usrnum].polrou=poll_nfind;
               begin_polling(usrnum,poll_nfind);
               rstmbk();
               return;
          }
          dfaSetBlk(accbb);
          if (!dfaAcqGT(vdatmp,find->userid,0)) {
               dfaRstBlk();
               break;
          }
          dfaRstBlk();
          stzcpy(find->userid,ACCOUNT->userid,UIDSIZ);
          if (!uidkey(find->userid,new_key) || uidkey(find->userid,not_new_key)) {
               continue;
          }
          prfmsg(NFINDPER,ACCOUNT->userid,ACCOUNT->usrnam,ACCOUNT->usrpho,ncdate(ACCOUNT->credat));
          outprf(usrnum);
     }
     prfmsg(NFINDFTR);
     outprf(usrnum);
     rstmbk();
     people[usrnum].polrou=NULL;
     stop_polling(usrnum);
     injacr();
}

/* Start or cancel the background search by user name. */
INT
do_nfind(VOID)
{
     struct finding *find=&people[usrnum].list.find;

     if (people[usrnum].polrou == poll_nfind) {
          prfmsg(NFINDABO,find->userid);
          people[usrnum].polrou=NULL;
          stop_polling(usrnum);
          injacr();
          return(1);
     }
     if (margc == 2 && sameas(margv[1],"?")) {
          prfmsg(NFINDHLP,nfind_name,nfind_name,nfind_name);
          return(1);
     }
     prfmsg(NFINDHDR,kfind_name);
     *find->userid='\0';
     poll_nfind();
     return(-1);
}

/* Report or toggle the caller's persistent busy preference. */
INT
do_busy(VOID)
{
     read_record(OWNREC,usaptr->userid);
     if (margc > 1) {
          prfmsg(BUSYHLP,(OWNREC->flags&WANTBUSY) ? "ON" : "OFF",busy_name,busy_name,busy_name);
          return(1);
     }
     OWNREC->flags^=WANTBUSY;
     people[usrnum].flags=OWNREC->flags;
     save_record(OWNREC);
     if (OWNREC->flags&WANTBUSY) {
          usrptr->flags|=NOINJO;
          prfmsg(BUSYON,busy_name);
     }
     else {
          usrptr->flags&=~NOINJO;
          prfmsg(BUSYOFF,busy_name);
     }
     return(1);
}

/* Report or toggle ANSI handling for the current account. */
INT
do_ansi(VOID)
{
     if (margc > 1) {
          prfmsg(ANSIHLP,(usaptr->ansifl&ANSON) ? "ON" : "OFF",ansi_name,ansi_name,ansi_name);
          return(1);
     }
     if (usaptr->ansifl&ANSON) {
          usaptr->ansifl=ANSMAN;
          btucmd(usrnum,"]");
          prfmsg(ANSIOFF,ansi_name);
     }
     else {
          usaptr->ansifl=ANSMAN+ANSON;
          btucmd(usrnum,"[");
          prfmsg(ANSION,ansi_name);
     }
     return(1);
}

/* Report or toggle the caller's visibility. */
INT
do_invisible(VOID)
{
     if (margc > 1) {
          prfmsg(INVISHLP,(usrptr->flags&INVISB) ? "INVISIBLE" : "VISIBLE",invis_name,invis_name,invis_name);
          return(1);
     }
     if (usrptr->flags&INVISB) {
          usrptr->flags&=~INVISB;
          usaptr->flags&=~GOINVB;
          prfmsg(INVISOFF,invis_name);
     }
     else {
          usrptr->flags|=INVISB;
          usaptr->flags|=GOINVB;
          prfmsg(INVISON,invis_name);
     }
     return(1);
}

/* Set terminal echo or show the allowed settings. */
INT
do_echo(VOID)
{
     if (margc == 1) {
          prfmsg(ECHOHLP,echo_name,echo_name,echo_name);
     }
     else if (sameas(margv[1],"OFF")) {
          btuech(usrnum,0);
          prfmsg(ECHOOFF,echo_name);
     }
     else if (sameas(margv[1],"ON")) {
          btuech(usrnum,2);
          prfmsg(ECHOON,echo_name);
     }
     else if (sameas(margv[1],"PLEX")) {
          btuech(usrnum,1);
          prfmsg(ECHOPLEX,echo_name);
     }
     else {
          prfmsg(ECHOHLP,echo_name,echo_name,echo_name);
     }
     return(1);
}

/* Set or report the terminal's page length. */
INT
do_screen_pause(VOID)
{
     CHAR text[20]="CONTINUOUS";

     if (usaptr->scnbrk > CTNUOS) {
          sprintf(text,"%d lines",usaptr->scnbrk-2);
     }
     if (margc > 1 && atol(margv[1]) < 10 && !sameas(margv[1],"OFF")) {
          prfmsg(SPAUHLP,spause_name,spause_name,spause_name,text);
          return(1);
     }
     if (margc > 1) {
          usaptr->scnbrk=atol(margv[1])+2;
     }
     else if (usaptr->scnbrk > CTNUOS) {
          usaptr->scnbrk=CTNUOS;
     }
     else {
          usaptr->scnbrk=usaptr->scnfse;
     }
     if (usaptr->scnbrk > CTNUOS) {
          prfmsg(SPAUSEON,usaptr->scnbrk-2,spause_name);
     }
     else {
          prfmsg(SPAUSEOF,spause_name);
     }
     rstrxf();
     return(1);
}

/* Line editor or full screen editor. */
INT
do_editor(VOID)
{
     if (margc > 1) {
          prfmsg(EDTYHLP,(usaptr->usrprf&PRFLIN) ? "LINE" : "FSE",edty_name,edty_name,edty_name);
          return(1);
     }
     if (usaptr->usrprf&PRFLIN) {
          usaptr->usrprf&=~PRFLIN;
          prfmsg(EDTYFSE,edty_name);
     }
     else {
          usaptr->usrprf|=PRFLIN;
          prfmsg(EDTYLINE,edty_name);
     }
     return(1);
}

/* Log on again. */
INT
do_relog(VOID)
{
     INT i;

     if (margc > 1) {
          prfmsg(RELOGHLP,relog_name,relog_name,relog_name);
          return(1);
     }
     if (sameas(module[usrptr->state]->descrp,relog_module)) {
          prfmsg(RELOGNOH,relog_name);
          return(1);
     }
     if (usrptr->usrcls == ACTUSR) {
          usrptr->flags&=~CONCEX;
          for (i=0 ; i < 5 && usrptr->state != 0 ; i++) {
               strcpy(input,"x");
               parsin();
               hdlinp();
               btuclo(usrnum);
          }
          if (usrptr->state != 0) {
               prfmsg(RELOGNOH,relog_name);
               return(1);
          }
     }
     setmbk(glob_mb);
     prfmsg(RELOGGIN);
     btuinj(usrnum,RELOG);
     return(-1);
}

/* Log off at once. */
INT
do_leave(VOID)
{
     if (margc > 1) {
          prfmsg(XIMMHLP,ximm_name,ximm_name,ximm_name);
          return(1);
     }
     byenow(XIMMED);
     return(-1);
}

/* KEY gives it, -KEY takes it away. */
INT
do_give_key(VOID)
{
     SHORT give=1;
     CHAR line[40];
     CHAR key[KEYSIZ];

     if (margc < 3 || sameas(margv[1],"?")) {
          prfmsg(KGIVEHLP,kgive_name,kgive_name,kgive_name);
          return(1);
     }
     if (*margv[1] == '-') {
          give=0;
          margv[1]++;
     }
     strcpy(key,strupr(margv[1]));
     split_reason(margv[2]);
     if (!find_account(to_name)) {
          return(1);
     }
     if (findkey(key,limited_keys,0) && !(usrptr->flags&MASTER)) {
          prfmsg(KGIVERES,key);
          return(1);
     }
     sprintf(line,"%s %s%s",kgive_name,give ? "" : "-",key);
     if (!audit(line,0)) {
          return(1);
     }
     if (give) {
          givkey(to_name,key);
          prfmsg(KGIVEGIV,key,to_name);
     }
     else {
          rmvkey(to_name,key);
          prfmsg(KGIVERMV,key,to_name);
     }
     return(1);
}

/* Does the class have a limited key? */
SHORT
class_is_limited(
CHAR *name)
{
     CHAR ring[32];
     CHAR *cp;

     sprintf(ring,"&%s",name);
     if (!getlst(ring,NULL)) {
          return(0);
     }
     for (cp=strtok(kysbuf+KLSTOF," ") ; cp != NULL ; cp=strtok(NULL," ")) {
          if (findkey(cp,limited_keys,0)) {
               return(1);
          }
     }
     return(0);
}

/* CLASS or CLASS:days. */
INT
do_class(VOID)
{
     INT channel=usrnum;
     INT days=0;
     CHAR name[32];
     CHAR line[120];
     CHAR *cp;
     struct usracc *acct;
     struct clstab *cls;

     if (margc < 3 || sameas(margv[1],"?")) {
          prfmsg(CSWITHLP,cswit_name,cswit_name,cswit_name);
          return(1);
     }
     stzcpy(name,strupr(margv[1]),30);
     strtok(name,":");
     cp=strtok(NULL,":");
     if (cp != NULL) {
          days=max(0,atol(cp));
     }
     split_reason(margv[2]);
     if (!find_account(to_name)) {
          return(1);
     }
     if (find_online(to_name,FINVIS+FQUIET+FANY+FEXACT)) {
          acct=othuap;
     }
     else {
          dfaSetBlk(accbb);
          dfaGetEQ(vdatmp,to_name,0);
          dfaRstBlk();
          acct=(struct usracc *)vdatmp;
     }
     cls=fndcls(name);
     if (cls == NULL) {
          prfmsg(CSWITBAD,name);
          return(1);
     }
     if (class_is_limited(name) && !(usrptr->flags&MASTER)) {
          prfmsg(CSWITRES,name);
          return(1);
     }
     if (class_is_limited(acct->prmcls) && !(usrptr->flags&MASTER)) {
          prfmsg(CSWITRSU,to_name,acct->prmcls);
          return(1);
     }
     if (!(cls->flags&DAYEXP) && days != 0) {
          prfmsg(CSWITEXP,name);
          return(1);
     }
     if (days != 0) {
          sprintf(line,"%s %s:%d",cswit_name,name,days);
     }
     else {
          sprintf(line,"%s %s",cswit_name,name);
     }
     if (acct->daystt != 0) {
          sprintf(line+strlen(line)," (was %s:%d)",acct->prmcls,acct->daystt);
     }
     else {
          sprintf(line+strlen(line)," (was %s)",acct->prmcls);
     }
     if (!audit(line,0)) {
          return(1);
     }
     strcpy(acct->curcls,cls->clname);
     strcpy(acct->prmcls,cls->clname);
     acct->daystt=(cls->flags&DAYEXP) ? (days != 0 ? days : cls->dftday) : 0;
     acct->fgvdys=0;
     dfaSetBlk(accbb);
     dfaGetEQ(NULL,acct->userid,0);
     dfaUpdate(acct);
     dfaRstBlk();
     if (acct == othuap) {
          curusr(othusn);
          loadkeys(acct->curcls);
          curusr(channel);
     }
     prfmsg(CSWITSUC,acct->userid,name,(cls->flags&DAYEXP) ? l2as(acct->daystt) : "UNLIMITED");
     return(1);
}

/* Post a membership day adjustment to an account. */
INT
do_post_days(VOID)
{
     CHAR line[32];
     struct usracc *acct; /* Record for the account receiving the adjustment. */
     INT days; /* Signed adjustment to membership days. */

     if (margc < 3 || atol(margv[1]) == 0) {
          prfmsg(PDAYSHLP,postd_name,postd_name,postd_name);
          return(1);
     }
     split_reason(margv[2]);
     if (!find_account(to_name)) {
          return(1);
     }
     days=atol(margv[1]);
     if (find_online(to_name,FINVIS+FQUIET+FANY+FEXACT)) {
          acct=othuap;
     }
     else {
          dfaSetBlk(accbb);
          dfaGetEQ(vdatmp,to_name,0);
          dfaRstBlk();
          acct=(struct usracc *)vdatmp;
     }
     if (!(fndcls(acct->prmcls)->flags&DAYEXP)) {
          prfmsg(PDAYSEXP,to_name,acct->prmcls);
          return(1);
     }
     if (days < 0 && -days >= acct->daystt) {
          days=1-acct->daystt;
     }
     sprintf(line,"%s %d",postd_name,days);
     if (!audit(line,0)) {
          return(1);
     }
     acct->daystt+=days;
     dfaSetBlk(accbb);
     dfaGetEQ(NULL,acct->userid,0);
     dfaUpdate(acct);
     dfaRstBlk();
     prfmsg(PDAYSSUC,days,acct->userid,acct->daystt,acct->prmcls);
     return(1);
}

/* Post a credit or time adjustment to the named account. */
INT
do_post_credits(VOID)
{
     CHAR how[20];
     CHAR line[32];
     struct usracc *acct; /* Record for the account receiving the adjustment. */
     LONG credits; /* Adjustment converted to account credits. */

     if (margc < 3 || atol(margv[1]) == 0) {
          prfmsg(PCREDHLP,postc_name,postc_name,postc_name,postc_name,postc_name,postc_name);
          return(1);
     }
     stzcpy(how,margv[1],20);
     strupr(how);
     split_reason(margv[2]);
     if (!find_account(to_name)) {
          return(1);
     }
     credits=atol(margv[1]);
     if (find_online(to_name,FINVIS+FQUIET+FANY+FEXACT)) {
          acct=othuap;
     }
     else {
          dfaSetBlk(accbb);
          dfaGetEQ(vdatmp,to_name,0);
          dfaRstBlk();
          acct=(struct usracc *)vdatmp;
     }
     if (strchr(how,'H') != NULL) {
          credits*=hour_credits;
     }
     sprintf(line,"%s %s",postc_name,how);
     if (!audit(line,0)) {
          return(1);
     }
     acct->creds+=credits;
     acct->totcreds+=credits;
     if (strchr(how,'P') != NULL) {
          acct->totpaid+=credits;
     }
     dfaSetBlk(accbb);
     dfaGetEQ(NULL,to_name,0);
     dfaUpdate(acct);
     dfaRstBlk();
     prfmsg(PCREDSUC,l2as(atol(how)),strchr(how,'P') != NULL ? "PAID" : "FREE",
            strchr(how,'H') != NULL ? "HOURS" : "credits",to_name,l2as(acct->creds));
     return(1);
}

/* The time online of today. */
INT
do_reset_time(VOID)
{
     struct usracc *acct;
     struct user *usp=NULL;

     if (margc < 2) {
          prfmsg(RTIMEHLP,rtime_name,rtime_name,rtime_name);
          return(1);
     }
     split_reason(margv[1]);
     if (!find_account(to_name)) {
          return(1);
     }
     if (find_online(to_name,FINVIS+FQUIET+FANY+FEXACT)) {
          acct=othuap;
          usp=othusp;
     }
     else {
          dfaSetBlk(accbb);
          dfaGetEQ(vdatmp,to_name,0);
          dfaRstBlk();
          acct=(struct usracc *)vdatmp;
     }
     if (!audit(rtime_name,0)) {
          return(1);
     }
     acct->timtdy=0;
     if (usp != NULL) {
          usp->minut4=0;
     }
     dfaSetBlk(accbb);
     dfaGetEQ(NULL,acct->userid,0);
     dfaUpdate(acct);
     dfaRstBlk();
     prfmsg(RTIMESUC,acct->userid);
     return(1);
}

/* The user is who he says he is. */
INT
do_verify(VOID)
{
     INT channel=usrnum;
     INT second=0;
     CHAR name[32];
     CHAR line[60];
     struct usracc *acct;
     CHAR *cp;

     if (margc < 3 || sameas(margv[1],"?")) {
          prfmsg(VERIFHLP,verify_class1,verify_class2,verif_name,verif_name,verify_class1);
          return(1);
     }
     strcpy(name,margv[1]);
     strupr(name);
     if (sameto(name,verify_class1)) {
          second=0;
     }
     else if (sameto(name,verify_class2)) {
          second=1;
     }
     split_reason(margv[2]);
     if (!find_account(to_name)) {
          return(1);
     }
     if (find_online(to_name,FINVIS+FQUIET+FANY+FEXACT)) {
          acct=othuap;
     }
     else {
          dfaSetBlk(accbb);
          dfaGetEQ(vdatmp,to_name,0);
          dfaRstBlk();
          acct=(struct usracc *)vdatmp;
     }
     if (fndcls(name) == NULL) {
          prfmsg(CSWITBAD,name);
          return(1);
     }
     if (class_is_limited(acct->prmcls) && !(usrptr->flags&MASTER)) {
          prfmsg(CSWITRSU,to_name,acct->prmcls);
          return(1);
     }
     strcpy(line,verify_keys);
     for (cp=strtok(line,"|") ; cp != NULL ; cp=strtok(NULL,"|")) {
          if (uidkey(to_name,cp)) {
               prfmsg(VERIFBAN,to_name);
               return(1);
          }
     }
     sprintf(line,"%s %s",verif_name,name);
     if (!audit(line,0)) {
          return(1);
     }
     strcpy(acct->curcls,name);
     strcpy(acct->prmcls,name);
     acct->daystt=second ? verify_days2 : verify_days1;
     acct->fgvdys=0;
     acct->creds+=second ? verify_credits2 : verify_credits1;
     acct->totcreds+=second ? verify_credits2 : verify_credits1;
     dfaSetBlk(accbb);
     dfaGetEQ(NULL,to_name,0);
     dfaUpdate(acct);
     dfaRstBlk();
     if (acct == othuap) {
          curusr(othusn);
          loadkeys(acct->curcls);
          curusr(channel);
     }
     prfmsg(VERIFSUC,to_name,name);
     return(1);
}

/* Delete an account, or don't. */
INT
do_delete(VOID)
{
     if (margc < 2 || sameas(margv[1],"?")) {
          prfmsg(DELUHLP,delu_name,delu_name,delu_name);
          return(1);
     }
     split_reason(margv[1]);
     if (!find_account(to_name)) {
          return(1);
     }
     dfaSetBlk(accbb);
     dfaGetEQ(vdatmp,to_name,0);
     dfaRstBlk();
     if (ACCOUNT->flags&UNDAXS) {
          prfmsg(DELNOSYS,to_name);
          return(1);
     }
     if (!audit(delu_name,AREASON)) {
          return(1);
     }
     if (ACCOUNT->flags&DELTAG) {
          ACCOUNT->flags&=~DELTAG;
          dfaSetBlk(accbb);
          dfaGetEQ(NULL,vdatmp,0);
          dfaUpdate(vdatmp);
          dfaRstBlk();
          prfmsg(DELUUNDO,to_name);
     }
     else if (delacct(to_name)) {
          prfmsg(DELUFAIL,to_name);
     }
     else {
          prfmsg(DELUSUCC,to_name);
     }
     return(1);
}

/* Another user isn't busy any more. */
INT
do_unbusy(VOID)
{
     if (margc < 2 || sameas(margv[1],"?")) {
          prfmsg(UNBUSHLP,unbus_name,unbus_name,unbus_name);
          return(1);
     }
     split_reason(margv[1]);
     if (!find_online(to_name,FANY)) {
          return(1);
     }
     if (!audit(unbus_name,0)) {
          return(1);
     }
     read_record(OWNREC,othuap->userid);
     OWNREC->flags&=~WANTBUSY;
     people[othusn].flags=OWNREC->flags;
     save_record(OWNREC);
     othusp->flags&=~NOINJO;
     prfmsg(UNBUSIED,othuap->userid);
     return(1);
}

/* Tell me when that user isn't busy. */
INT
do_page_not_busy(VOID)
{
     ULONG bit;
     INT word;

     if (margc < 2 || sameas(margv[1],"?")) {
          prfmsg(PUNBHLP,punb_name,punb_name,punb_name);
          return(1);
     }
     split_reason(margv[1]);
     if (!find_online(to_name,0)) {
          return(1);
     }
     bit=1<<(othusn%32);
     word=othusn/8;
     people[usrnum].waiting[word]^=bit;
     people[othusn].waited|=1;
     prfmsg((people[usrnum].waiting[word]&bit) ? PUNBON : PUNBOFF,othuap->userid);
     return(1);
}

/* A message, also if the user is busy. */
INT
do_staff_page(VOID)
{
     SHORT busy=0;

     if (margc < 2 || sameas(margv[1],"?")) {
          prfmsg(SPAGEHLP,spage_name,spage_name,spage_name);
          return(1);
     }
     split_reason(margv[1]);
     if (!find_online(to_name,FANY)) {
          return(1);
     }
     if (!(usrptr->flags&MASTER) && !audit(spage_name,ANOADD)) {
          return(1);
     }
     if (othusp->flags&NOINJO) {
          busy=1;
          othusp->flags&=~NOINJO;
     }
     clrmlt();
     prfmlt(SPAGETXT,to_reason);
     injoth();
     clrmlt();
     if (busy) {
          othusp->flags|=NOINJO;
     }
     prfmsg(SPAGESUC,to_name);
     return(1);
}

                                   /* text variables to search in          */
CHAR *safe_variables="ANXG_AFLAGS ANXG_ALIAS ANXG_ANSI ANXG_BDAY ANXG_CKEYS ANXG_LASTCALL ANXG_LASTIP ANXG_LASTON ANXG_MSGOFF ANXG_MSGON ANXG_OBDAY ANXG_OTAG ANXG_SCRLEN ANXG_SUSPEND ANXG_VALEMAIL ANXG_VALPHONE ANXG_UCALLS ANXG_UCALLST ANXG_UKEYS ANXG_UTIME AGE ADDRESS1 ADDRESS2 CALL_TIME_LIMIT CLASS COMPANY CREATION_DATE CREDITS DAY_TIME_LIMIT DAYS_LEFT LAST_ON NAME OTHUNOTE PHONE SEX SYSTEM_TYPE USERID"; /* Configured list of text variables for general use. */
CHAR *private_variables="IP PHONE NAME USERID DOB"; /* Configured list of text variables for privileged use. */

/* Accounts with a text in a variable. */
VOID
poll_search(VOID)
{
     struct clstab *cls=usrptr->cltptr;
     struct finding *find=&people[usrnum].list.find;
     INT count=PERCYCLE;
     struct usracc saved;
     struct record rec;
     CHAR text[LINSIZ];

     setmbk(glob_mb);
     memcpy(&saved,usaptr,sizeof(struct usracc));
     while (TRUE) {
          if (btuoba(usrnum) < OUTROOM || --count < 0) {
               people[usrnum].polrou=poll_search;
               begin_polling(usrnum,poll_search);
               rstmbk();
               return;
          }
          dfaSetBlk(accbb);
          if (!dfaAcqGT(vdatmp,find->userid,0)) {
               dfaRstBlk();
               break;
          }
          dfaRstBlk();
          stzcpy(find->userid,ACCOUNT->userid,UIDSIZ);
          read_record(&rec,find->userid);
          stzcpy(people[usrnum].tag,rec.tag,TAGSIZ);
          people[usrnum].laston=rec.laston;
          memcpy(usaptr,vdatmp,sizeof(struct usracc));
          usrptr->cltptr=fndcls(usaptr->curcls);
          othusn=usrnum;
          othusp=usrptr;
          othuap=usaptr;
          shown=&rec;
          secrets=1;
          stlcpy(text,anxevaltvar(find->key),LINSIZ);
          secrets=0;
          memcpy(usaptr,&saved,sizeof(struct usracc));
          usrptr->cltptr=cls;
          load_person(usrnum);
          if (samein(find->text,text)) {
               prfmsg(USRCHPER,find->userid,text);
               outprf(usrnum);
          }
     }
     prfmsg(USRCHFTR);
     outprf(usrnum);
     rstmbk();
     people[usrnum].polrou=NULL;
     stop_polling(usrnum);
     injacr();
}

/* Start or cancel the background account text search. */
INT
do_search(VOID)
{
     struct finding *find=&people[usrnum].list.find;
     CHAR *variables=private_variables;

     if (people[usrnum].polrou == poll_search) {
          prfmsg(USRCHABO,find->userid);
          people[usrnum].polrou=NULL;
          stop_polling(usrnum);
          injacr();
          return(1);
     }
     if (margc < 3 || sameas(margv[1],"?")) {
          prfmsg(USRCHHLP,variables,usrch_name,usrch_name,usrch_name);
          return(1);
     }
     strupr(margv[1]);
     stzcpy(find->key,margv[1],KEYSIZ);
     if (!findkey(find->key,variables,0)) {
          prfmsg(USRCHNOV,variables);
          return(1);
     }
     rstrin();
     stzcpy(find->text,margv[2],FINDSIZ);
     prfmsg(USRCHHDR,find->key,find->text,usrch_name);
     *find->userid='\0';
     poll_search();
     return(-1);
}

/* Mark the end of the global command routines. */
VOID EXPORT
globc_end(VOID)
{
}

ANXPRODVERSION("Annex Globals",VERSION)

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
     INT i;

     galfree(use_key);
     galfree(invisible_key);
     galfree(staff_key);
     galfree(eat_end);
     for (i=0 ; i < ncommands ; i++) {
          galfree(commands[i].name);
          galfree(commands[i].shortcut);
          galfree(commands[i].key);
     }
     galfree(default_list);
     galfree(location_variable);
     galfree(logon_file);
     galfree(limited_keys);
     galfree(add_command);
     galfree(menu_format);
     galfree(menu_variable);
     galfree(relog_module);
     galfree(verify_class1);
     galfree(verify_class2);
     galfree(verify_keys);
     galfree(new_key);
     galfree(not_new_key);
     galfree(at_logon);
     galfree(at_signup);
     galfree(in_client);
     galfree(is_busy);
     galfree(is_not_busy);
     galfree(other_busy);
     galfree(other_not_busy);
     galfree(other_gone);
     galfree(color_invisible);
     galfree(color_sysop);
     galfree(color_staff);
     galfree(color_host);
     galfree(color_new);
     galfree(color_others);
     galfree(ip_variable);
     galfree(ip_dialup);
     galfree(ip_instead);
     if (**back != '\0') {
          galfree(back);
     }
     back=NULL;
     if (commands != NULL) {
          galfree(commands);
          commands=NULL;
     }
     ncommands=0;
}

/* Stgopt(), [[ stands for ESC [. */
CHAR *
color_option(
INT msgnum)
{
     CHAR *option;
     CHAR *cp;

     option=stgopt(msgnum);
     for (cp=option ; *cp != '\0' ; cp++) {
          if (cp[0] == '[' && cp[1] == '[') {
               *cp='\x1b';
          }
     }
     return(option);
}

VOID add_start(INT letter);

                                   /* put a command in the list            */
#define ADDCOMMAND(cmdname,cmdshort,cmdkey,helpmsg,helpfunc,func) \
     commands=(struct command *)alcrsz(commands,ncommands*sizeof(struct command), \
                                       (ncommands+1)*sizeof(struct command)); \
     commands[ncommands].name=cmdname; \
     commands[ncommands].shortcut=cmdshort; \
     commands[ncommands].key=cmdkey; \
     commands[ncommands].help=helpmsg; \
     commands[ncommands].helprou=helpfunc; \
     commands[ncommands].routine=func; \
     commands[ncommands].restricted=(*commands[ncommands].key != '\0' \
                                  && findkey(commands[ncommands].key,limited_keys,0)) ? 1 : 0; \
     add_start(*cmdname); \
     add_start(*cmdshort); \
     ncommands++;

                                   /* read the options of a command, too   */
#define COMMAND(cmd,namemsg,shortmsg,keymsg,helpmsg,helpfunc,func) \
     cmd##_name=stgopt(namemsg); \
     cmd##_shortcut=stgopt(shortmsg); \
     cmd##_key=stgopt(keymsg); \
     ADDCOMMAND(cmd##_name,cmd##_shortcut,cmd##_key,helpmsg,helpfunc,func)

/* Read the options, at any time. */
VOID EXPORT
reload__anxglob(VOID)
{
     static GBOOL loaded=FALSE;
     INT i;

     setmbk(glob_mb);
     if (loaded) {
          free_options();
     }
     else {
          loaded=TRUE;
     }
     nstart=0;
     use_key=stgopt(KEYUSE);
     invisible_key=stgopt(KEYSEEIN);
     staff_key=stgopt(KEYSEEST);
     limited_keys=stgopt(KEYKGLIM);
     eat_end=stgopt(EATEND);
     COMMAND(ulong,CMDULONG,CSCULONG,KEYULONG,HLPULONG,NULL,do_ulong)
     COMMAND(ulist,CMDULIST,CSCULIST,KEYULIST,HLPULIST,help_ulist,do_ulist)
     COMMAND(oinfo,CMDOINFO,CSCOINFO,KEYOINFO,HLPOINFO,NULL,do_oinfo)
     COMMAND(jump,CMDJUMP,CSCJUMP,KEYJUMP,HLPJUMP,help_jump,do_jump)
     COMMAND(back,CMDBACK,CSCBACK,KEYJUMP,HLPBACK,help_back,do_back)
     COMMAND(join,CMDJOIN,CSCJOIN,KEYJOIN,HLPJOIN,NULL,do_join)
     COMMAND(msgon,CMDMSGON,CSCMSGON,KEYMSGON,HLPMSGON,NULL,do_logon_message)
     COMMAND(msgof,CMDMSGOF,CSCMSGOF,KEYMSGOF,HLPMSGOF,NULL,do_logoff_message)
     COMMAND(msgtg,CMDMSGTG,CSCMSGTG,KEYMSGTG,HLPMSGTG,NULL,do_tag)
     COMMAND(llist,CMDLLIST,CSCLLIST,KEYLLIST,HLPLLIST,NULL,do_logon_list)
     COMMAND(busy,CMDBUSY,CSCBUSY,KEYBUSY,HLPBUSY,NULL,do_busy)
     COMMAND(punb,CMDPUNB,CSCPUNB,KEYPUNB,HLPPUNB,NULL,do_page_not_busy)
     COMMAND(relog,CMDRLOG,CSCRLOG,KEYRLOG,HLPRLOG,NULL,do_relog)
     COMMAND(ximm,CMDXIMM,CSCXIMM,KEYXIMM,HLPXIMM,NULL,do_leave)
     COMMAND(ansi,CMDANSI,CSCANSI,KEYANSI,HLPANSI,NULL,do_ansi)
     COMMAND(echo,CMDECHO,CSCECHO,KEYECHO,HLPECHO,NULL,do_echo)
     COMMAND(spause,CMDSPAU,CSCSPAU,KEYSPAU,HLPSPAU,NULL,do_screen_pause)
     COMMAND(edty,CMDEDTY,CSCEDTY,KEYEDTY,HLPEDTY,NULL,do_editor)
     for (i=0 ; i < NTEXTS ; i++) {
          text_name[i]=stgopt(CMDTXT01+i*3);
          text_shortcut[i]=stgopt(CSCTXT01+i*3);
          text_key[i]=stgopt(KEYTXT01+i);
          ADDCOMMAND(text_name[i],text_shortcut[i],text_key[i],HLPTXT01+i,NULL,do_text)
     }
     COMMAND(msgcl,CMDMSGCL,CSCMSGCL,KEYMSGCL,HLPMSGCL,NULL,do_clear_messages)
     COMMAND(moof,CMDMOOF,CSCMOOF,KEYMOOF,HLPMOOF,NULL,do_moof)
     COMMAND(kick,CMDKICK,CSCKICK,KEYKICK,HLPKICK,NULL,do_kick)
     COMMAND(sus,CMDSUS,CSCSUS,KEYSUS,HLPSUS,NULL,do_suspend)
     COMMAND(wall,CMDWALL,CSCWALL,KEYWALL,HLPWALL,NULL,do_wall)
     COMMAND(kfind,CMDKFIND,CSCKFIND,KEYKFIND,HLPKFIND,NULL,do_kfind)
     COMMAND(kgive,CMDKGIVE,CSCKGIVE,KEYKGIVE,HLPKGIVE,NULL,do_give_key)
     COMMAND(cswit,CMDCSWIT,CSCCSWIT,KEYCSWIT,HLPCSWIT,NULL,do_class)
     COMMAND(postd,CMDPOSTD,CSCPOSTD,KEYPOSTD,HLPPOSTD,NULL,do_post_days)
     COMMAND(delu,CMDDELU,CSCDELU,KEYDELU,HLPDELU,NULL,do_delete)
     COMMAND(postc,CMDPOSTC,CSCPOSTC,KEYPOSTC,HLPPOSTC,NULL,do_post_credits)
     COMMAND(unbus,CMDUNBUS,CSCUNBUS,KEYUNBUS,HLPUNBUS,NULL,do_unbusy)
     COMMAND(invis,CMDINVIS,CSCINVIS,KEYINVIS,HLPINVIS,NULL,do_invisible)
     COMMAND(spage,CMDSPAGE,CSCSPAGE,KEYSPAGE,HLPSPAGE,NULL,do_staff_page)
     COMMAND(rtime,CMDRTIME,CSCRTIME,KEYRTIME,HLPRTIME,NULL,do_reset_time)
     COMMAND(usrch,CMDUSRCH,CSCUSRCH,KEYUSRCH,HLPUSRCH,NULL,do_search)
     COMMAND(verif,CMDVERIF,CSCVERIF,KEYVERIF,HLPVERIF,NULL,do_verify)
     commands[ncommands-1].restricted=1;
     COMMAND(nfind,CMDNFIND,CSCNFIND,KEYNFIND,HLPNFIND,NULL,do_nfind)
     commands[ncommands-1].restricted=1;
     COMMAND(help,CMDHELP,CSCHELP,KEYUSE,HLPHELP,NULL,do_help)
     default_flags=0;
     if (ynopt(DEFSEEON)) {
          default_flags|=WANTON;
     }
     if (ynopt(DEFSEEOF)) {
          default_flags|=WANTOFF;
     }
     if (ynopt(DEFSEELL)) {
          default_flags|=WANTLIST;
     }
     kick_time=lngopt(KICKMINS,1,999999L)*60;
     default_list=stgopt(DEFULIST);
     location_variable=stgopt(VARULIST);
     logon_file=stgopt(LONTXFIL);
     hour_credits=lngopt(CREDHOUR,0,999999L);
     add_command=stgopt(CMDUNADD);
     verify_class1=stgopt(VERIFCL1);
     verify_credits1=lngopt(VERIFCR1,0,999999L);
     verify_days1=numopt(VERIFDA1,0,9999);
     verify_class2=stgopt(VERIFCL2);
     verify_credits2=lngopt(VERIFCR2,0,999999L);
     verify_days2=numopt(VERIFDA2,0,9999);
     verify_keys=stgopt(VERIFNOK);
     new_key=stgopt(KEYNEWUY);
     not_new_key=stgopt(KEYNEWUN);
     menu_format=color_option(OMENUFMT);
     menu_variable=stgopt(OMENUTVN);
     relog_module=stgopt(RLOGRLM);
     at_logon=color_option(TVLLOGST);
     at_signup=color_option(TVLNEWUS);
     in_client=color_option(TVLCSMOD);
     is_busy=color_option(TVUBUSYY);
     is_not_busy=color_option(TVUBUSYN);
     other_busy=color_option(TVOBUSYY);
     other_not_busy=color_option(TVOBUSYN);
     other_gone=color_option(TVOBUSYU);
     color_invisible=color_option(TVCOLINV);
     color_sysop=color_option(TVCOLSYS);
     color_staff=color_option(TVCOLSTA);
     color_host=color_option(TVCOLHOS);
     color_new=color_option(TVCOLNEW);
     color_others=color_option(TVCOLDEF);
     ip_variable=stgopt(TVIPTVAR);
     ip_dialup=stgopt(TVIPDIAL);
     ip_instead=stgopt(TVIPDDIS);
     show_birthdays=ynopt(BDAYSHOW);
     add_start(*help_name);
     add_start(*help_shortcut);
     for (i=0 ; i < NTEXTS ; i++) {
          add_start(*text_name[i]);
          add_start(*text_shortcut[i]);
     }
     if (*back_name != '\0') {
          back=(CHAR (*)[PAGSIZ])alczer(nterms*PAGSIZ);
     }
     rstmbk();
}

/* When all modules are there: find the. */
VOID
glob_started(VOID)
{                                  /*   one that shows menus               */
     CHAR *name;

     setmbk(glob_mb);
     name=anxstgopt(OMENUMOD);
     for (menu_module=0 ; menu_module < nmods ; menu_module++) {
          if (sameas(module[menu_module]->descrp,name)) {
               break;
          }
     }
     if (menu_module >= nmods) {
          menu_module=-1;
     }
     rstmbk();
}

/* The totals at midnight. */
VOID
read_totals(VOID)
{
     CHAR line[80];
     FILE *fp;

     fp=fopen("ANXGLOB.CFG","rt");
     if (fp != NULL) {
          fgets(line,80,fp);
          calls0=fgets(line,80,fp) != NULL ? atol(line) : 0;
          accounts0=fgets(line,80,fp) != NULL ? atol(line) : 0;
          uploads0=fgets(line,80,fp) != NULL ? atol(line) : 0;
          downloads0=fgets(line,80,fp) != NULL ? atol(line) : 0;
          fclose(fp);
     }
}

/* Save system counter baselines to the Globals config file. */
VOID
write_totals(VOID)
{
     FILE *fp;
     CHAR *cp;

     fp=fopen("ANXGLOB.CFG","wt");
     if (fp != NULL) {
          fprintf(fp,";Annex Globals config file\n");
          cp=anxevaltvar("TOTAL_CALLS");
          fprintf(fp,"%s Total_Calls\n",*cp != '\0' ? cp : "0");
          cp=anxevaltvar("TOTAL_ACCOUNTS");
          fprintf(fp,"%s Total_Accounts\n",*cp != '\0' ? cp : "0");
          cp=anxevaltvar("UPLOADS");
          fprintf(fp,"%s Uploads\n",*cp != '\0' ? cp : "0");
          cp=anxevaltvar("DOWNLOADS");
          fprintf(fp,"%s Downloads\n",*cp != '\0' ? cp : "0");
          fclose(fp);
     }
}

INT global_command(VOID);
INT check_logon(CHAR *userid);
INT logged_on(VOID);

/* Start, also when loaded again. */
SHORT EXPORT
anxreload__me(
SHORT again)
{
     INT i;

     if (!anxLoaderInit() && again) {
          return(0);
     }
     if (!(*anxDclvda)(max(608,nterms*84))) {
          shocst("ANXGLOB RELOAD ERROR","(existing VDA is too small)");
          return(0);
     }
     stzcpy(glob_module.descrp,gmdnam("ANXGLOB.MDF"),MNMSIZ);
     glob_state=(*anxRegisterModule)(&glob_module);
     glob_mb=opnmsg("ANXGLOB.MCV");
     glob_dat=dfaOpen("ANXGLOB.DAT",sizeof(struct record),NULL);
     if (ynopt(HAVEHVAV)) {
          autoval_dat=dfaOpen("HVSAVUSR.DAT",sizeof(struct autoval),NULL);
     }
     reload__anxglob();
     read_totals();
     checkact(anxstgopt(SERIAL),anxproduct);
     showact("Annex Globals","(only works for MASTER keyholders)");
     people=(struct person *)alczer(nterms*sizeof(struct person));
     scratch=alczer(SCRATCH);
     (*anxRegisterTextvar)(anxstgopt(TVARUPTM),tv_uptime);
     (*anxRegisterTextvar)(anxstgopt(TVARULOC),tv_location);
     (*anxRegisterTextvar)(anxstgopt(TVAROLOC),tv_other_location);
     (*anxRegisterTextvar)(anxstgopt(TVAROMEN),tv_other_menu);
     (*anxRegisterTextvar)(anxstgopt(TVARBUSY),tv_busy);
     (*anxRegisterTextvar)(anxstgopt(TVARBUS2),tv_other_busy);
     (*anxRegisterTextvar)(anxstgopt(TVARDISU),tv_disconnect);
     (*anxRegisterTextvar)(anxstgopt(TVARDISO),tv_other_disconnect);
     (*anxRegisterTextvar)(anxstgopt(TVAROCOL),tv_other_color);
     (*anxRegisterTextvar)(anxstgopt(TVAROTAG),tv_other_tag);
     (*anxRegisterTextvar)(anxstgopt(TVAROBDY),tv_other_birthday);
     (*anxRegisterTextvar)(anxstgopt(TVARLAST),tv_last_on);
     (*anxRegisterTextvar)(anxstgopt(TVARPASW),tv_password);
     (*anxRegisterTextvar)(anxstgopt(TVARUKEY),tv_user_keys);
     (*anxRegisterTextvar)(anxstgopt(TVARCKEY),tv_class_keys);
     (*anxRegisterTextvar)(anxstgopt(TVARSUSP),tv_suspended);
     (*anxRegisterTextvar)(anxstgopt(TVARNTIM),tv_now);
     (*anxRegisterTextvar)("ANXG_EDSTART",tv_edit_start);
     (*anxRegisterTextvar)("ANXG_EDEND",tv_edit_end);
     (*anxRegisterTextvar)(anxstgopt(TVARAFLG),tv_account_flags);
     (*anxRegisterTextvar)(anxstgopt(TVARUFLG),tv_user_flags);
     (*anxRegisterTextvar)(anxstgopt(TVARBDAY),tv_birthday);
     (*anxRegisterTextvar)(anxstgopt(TVARALIA),tv_alias);
     (*anxRegisterTextvar)(anxstgopt(TVARIP),tv_ip);
     (*anxRegisterTextvar)(anxstgopt(TVARLAIP),tv_last_ip);
     (*anxRegisterTextvar)(anxstgopt(TVARTCAL),tv_calls_today);
     (*anxRegisterTextvar)(anxstgopt(TVARTACC),tv_accounts_today);
     (*anxRegisterTextvar)(anxstgopt(TVARTUPL),tv_uploads_today);
     (*anxRegisterTextvar)(anxstgopt(TVARTDNL),tv_downloads_today);
     (*anxRegisterTextvar)(anxstgopt(TVARUCAL),tv_user_calls);
     (*anxRegisterTextvar)(anxstgopt(TVARUTIM),tv_user_time);
     (*anxRegisterTextvar)(anxstgopt(TVARUCLT),tv_user_calls_today);
     (*anxRegisterTextvar)(anxstgopt(TVARULNM),tv_logon_message);
     (*anxRegisterTextvar)(anxstgopt(TVARULFM),tv_logoff_message);
     (*anxRegisterTextvar)(anxstgopt(TVARULCL),tv_last_call);
     (*anxRegisterTextvar)(anxstgopt(TVARAVEM),tv_validated_email);
     (*anxRegisterTextvar)(anxstgopt(TVARAVPH),tv_validated_phone);
     (*anxRegisterTextvar)(anxstgopt(TVARUSLN),tv_screen_length);
     (*anxRegisterTextvar)(anxstgopt(TVARUANS),tv_ansi);
     (*anxRegisterTextvar)("_F_",tv_file);
     (*anxRegisterTextvar)("_ANXGUSE",tv_time_used);
     (*anxRegisterGlobalFix)(global_command,numopt(GLOBPRIO,1,1000));
     anxgenfunc(GENLOGGEDON,logged_on,GENPRIO);
     anxgenfunc(GENCHECK,check_logon,GENPRIO);
     (*anxHookVoid)(conhdl,connected);
     (*anxHookVoid)(dschdl,disconnected);
     setmbk(glob_mb);
     if (ynopt(NORECNT) && isfile("wgsabsd.flg")) {
          shocst("Globals preventing recount!","(warning: system must have crashed today)");
          unlink("wgsabsd.flg");
     }
     rstmbk();
     if (again) {
          for (i=0 ; i < nterms ; i++) {
               if (usroff(i)->usrcls >= SUPLON) {
                    load_person(i);
               }
          }
     }
     if (again) {
          glob_started();
     }
     else {
          rtkick(1,glob_started);
     }
     shocst("Annex Globals 1.04","(init ok, %d start chars)",nstart);
     return(1);
}

/* Run the module reload entry point for its initial load. */
VOID EXPORT
init__anxglob(VOID)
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

     anxgenfunc(GENLOGGEDON+GENREMOVE,logged_on,0);
     anxgenfunc(GENCHECK+GENREMOVE,check_logon,0);
     for (i=0 ; i < nterms ; i++) {
          if (usroff(i)->polrou == people[i].polrou) {
               stop_polling(i);
          }
     }
     free_options();
     galfree(people);
     galfree(scratch);
     if (file_text != NULL) {
          galfree(file_text);
          file_text=NULL;
     }
     clsmsg(glob_mb);
     dfaClose(glob_dat);
     if (autoval_dat != NULL) {
          dfaClose(autoval_dat);
     }
     (*anxUnregisterTextvar)(tv_uptime);
     (*anxUnregisterTextvar)(tv_location);
     (*anxUnregisterTextvar)(tv_other_location);
     (*anxUnregisterTextvar)(tv_other_menu);
     (*anxUnregisterTextvar)(tv_disconnect);
     (*anxUnregisterTextvar)(tv_other_disconnect);
     (*anxUnregisterTextvar)(tv_busy);
     (*anxUnregisterTextvar)(tv_other_busy);
     (*anxUnregisterTextvar)(tv_other_tag);
     (*anxUnregisterTextvar)(tv_other_color);
     (*anxUnregisterTextvar)(tv_other_birthday);
     (*anxUnregisterTextvar)(tv_last_on);
     (*anxUnregisterTextvar)(tv_password);
     (*anxUnregisterTextvar)(tv_user_keys);
     (*anxUnregisterTextvar)(tv_class_keys);
     (*anxUnregisterTextvar)(tv_suspended);
     (*anxUnregisterTextvar)(tv_now);
     (*anxUnregisterTextvar)(tv_edit_start);
     (*anxUnregisterTextvar)(tv_edit_end);
     (*anxUnregisterTextvar)(tv_account_flags);
     (*anxUnregisterTextvar)(tv_user_flags);
     (*anxUnregisterTextvar)(tv_birthday);
     (*anxUnregisterTextvar)(tv_alias);
     (*anxUnregisterTextvar)(tv_ip);
     (*anxUnregisterTextvar)(tv_last_ip);
     (*anxUnregisterTextvar)(tv_calls_today);
     (*anxUnregisterTextvar)(tv_accounts_today);
     (*anxUnregisterTextvar)(tv_uploads_today);
     (*anxUnregisterTextvar)(tv_downloads_today);
     (*anxUnregisterTextvar)(tv_user_calls);
     (*anxUnregisterTextvar)(tv_user_time);
     (*anxUnregisterTextvar)(tv_user_calls_today);
     (*anxUnregisterTextvar)(tv_logon_message);
     (*anxUnregisterTextvar)(tv_logoff_message);
     (*anxUnregisterTextvar)(tv_last_call);
     (*anxUnregisterTextvar)(tv_validated_email);
     (*anxUnregisterTextvar)(tv_validated_phone);
     (*anxUnregisterTextvar)(tv_screen_length);
     (*anxUnregisterTextvar)(tv_ansi);
     (*anxUnregisterTextvar)(tv_file);
     (*anxUnregisterTextvar)(tv_time_used);
     (*anxUnregisterGlobal)(global_command);
     (*anxUnHookVoid)(conhdl,connected);
     (*anxUnHookVoid)(dschdl,disconnected);
     (*anxUnregisterModule)(&glob_module);
     return(1);
}

/* Unload the module from the host shutdown callback. */
VOID
glob_finish(VOID)
{
     anxunload__me(0);
}

/* Midnight: a new day for everybody,. */
VOID
glob_cleanup(VOID)
{                                  /*   and the list of birthdays          */
     INT ntoday=0;
     INT nnext=0;
     USHORT day;
     USHORT nextday;
     INT most=vdasiz/(2*UIDSIZ);
     CHAR *today_list=vdaptr;
     CHAR *next_list=today_list+most*UIDSIZ;
     ULONG now;
     USHORT date;
     CHAR userid[UIDSIZ]="";
     struct record rec;
     CHAR text[40];
     CHAR text2[40];
     CHAR *cp;
     INT i;
     FILE *fp;

     now=time(NULL);
     cp=ACCOUNT->birthd;
     write_totals();
     setmbk(glob_mb);
     day=today();
     if (!ynopt(BDAYMCUD)) {
          day=datofc(cofdat(day)+1);
     }
     day&=0x1FF;
     nextday=datofc(cofdat(day)+1)&0x1FF;
     dfaSetBlk(accbb);
     while (dfaAcqGT(vdatmp,userid,0)) {
          stlcpy(userid,ACCOUNT->userid,UIDSIZ);
          read_record(&rec,userid);
          memmove(&rec.days[1],&rec.days[0],(NDAYS-1)*sizeof(LONG));
          rec.days[0]=0;
          rec.today=0;
          if (rec.suspended > now || rec.suspended == FOREVER) {
               ACCOUNT->flags|=SUSPEN;
               dfaUpdate(vdatmp);
          }
          else if (rec.suspended != 0 && rec.suspended < now) {
               rec.suspended=0;
               ACCOUNT->flags&=~SUSPEN;
               dfaUpdate(vdatmp);
          }
          save_record(&rec);
          if (cp[2] == '/') {
               sprintf(text,"%5.5s",cp);
          }
          else if (atol(cp) > OLDDATE) {
               sprintf(text,"%2.2s/%2.2s",cp+4,cp+6);
          }
          date=dcdate(text)&0x1FF;
          if (date == day && ntoday < most) {
               stzcpy(today_list+ntoday++*UIDSIZ,ACCOUNT->userid,UIDSIZ);
          }
          if (date == nextday && nnext < most) {
               stzcpy(next_list+nnext++*UIDSIZ,ACCOUNT->userid,UIDSIZ);
          }
     }
     dfaRstBlk();
     if (ntoday == 0 && nnext == 0) {
          unlink("ANXGLBDY.TXT");
          return;
     }
     clrprf();
     stlcpy(text,prndat(PRND_MMMDY,day,','),40);
     strtok(text,",");
     stlcpy(text2,prndat(PRND_MMMDY,nextday,','),40);
     strtok(text2,",");
     prfmsg(BDAYHDR,text,text2);
     for (i=0 ; i < ntoday || i < nnext ; i++) {
          prfmsg(BDAYITEM,i < ntoday ? today_list+i*UIDSIZ : "",i < nnext ? next_list+i*UIDSIZ : "");
     }
     prfmsg(BDAYFTR);
     *prfptr='\0';
     fp=fopen("ANXGLBDY.TXT","wb");
     if (fp != NULL) {
          fwrite(prfbuf,1,strlen(prfbuf),fp);
          fclose(fp);
     }
}

/* Get a record: is there one? */
SHORT
read_record(
struct record *rec,
CHAR *userid)
{
     SHORT found;

     memset(rec,0,sizeof(struct record));
     dfaSetBlk(glob_dat);
     found=dfaAcqEQ(rec,userid,0);
     dfaRstBlk();
     if (rec->version < 1) {
          stzcpy(rec->userid,userid,UIDSIZ);
          rec->flags=default_flags;
          rec->version=1;
     }
     if (rec->version < 2) {
          strcpy(rec->lastip,"???");
          rec->version=RECVERS;
     }
     return(found);
}

/* Insert or update the Globals Btrieve record by user ID. */
VOID
save_record(
struct record *rec)
{
     dfaSetBlk(glob_dat);
     if (dfaAcqEQ(NULL,rec->userid,0)) {
          dfaUpdateV(rec,sizeof(struct record));
     }
     else {
          dfaInsertV(rec,sizeof(struct record));
     }
     dfaRstBlk();
}

/* What we need of the record. */
VOID
load_person(
INT channel)
{
     read_record(OWNREC,uacoff(channel)->userid);
     people[channel].flags=OWNREC->flags;
     people[channel].laston=OWNREC->laston;
     stzcpy(people[channel].tag,OWNREC->tag,TAGSIZ);
}

/* Delete the account's Globals record from the database. */
VOID
glob_delete_account(
CHAR *userid)
{
     dfaSetBlk(glob_dat);
     if (dfaAcqEQ(NULL,userid,0)) {
          dfaDelete();
     }
     dfaRstBlk();
}

/* Suspended users can't log on. */
INT
check_logon(
CHAR *userid)
{
     CHAR text[20];
     struct record rec;
     LONG left;

     read_record(&rec,userid);
     if (rec.suspended != 0 && time(NULL) < rec.suspended) {
          left=rec.suspended-time(NULL);
          if (rec.suspended == FOREVER) {
               strcpy(text,"eternity");
          }
          else if (left < 60) {
               strcpy(text,"minute");
          }
          else if (left < 3600) {
               sprintf(text,"%ld minutes",left/60);
          }
          else if (left < DAYSECS) {
               sprintf(text,"%ld hours",left/3600);
          }
          else {
               sprintf(text,"%ld days",left/DAYSECS);
          }
          setmbk(glob_mb);
          byenow(SUSLOGON,text);
          rstmbk();
          shochl("Suspended user (hanging up)",9,baudat(usrptr->baud,0));
          return(3);
     }
     if (rec.suspended != 0) {
          rec.suspended=0;
          dfaSetBlk(accbb);
          dfaGetEQ(vdatmp,userid,0);
          ACCOUNT->flags&=~SUSPEN;
          dfaUpdate(vdatmp);
          dfaRstBlk();
     }
     return(0);
}

/* Who was busy still is. */
INT
logged_on(VOID)
{
     read_record(OWNREC,usaptr->userid);
     if (OWNREC->flags&WANTBUSY) {
          if (!haskey(use_key) || !haskey(busy_key)) {
               OWNREC->flags&=~WANTBUSY;
               save_record(OWNREC);
          }
          else {
               usrptr->flags|=NOINJO;
          }
     }
     return(1);
}

/* Handle the logon prompt and display associated messages. */
GBOOL
glob_logon(VOID)
{
     FILE *fp;

     setmbk(glob_mb);
     if (usrptr->substt == 1) {
          return(1);
     }
     if (usrptr->substt == 2) {
          if (usrptr->flags&INJOIP) {
               prfmsg(LONTXPMT);
               outprf(usrnum);
               return(1);
          }
          return(0);
     }
     if (!activated) {
          if (usrptr->flags&MASTER) {
               static CHAR nag[]="Annex Globals is unregistered.  Please register it so all of your users can\renjoy its features!\r";

               prf(nag);
          }
          else {
               return(0);
          }
     }
     if (!(usrptr->flags&WSGCSU)) {
          connected();
     }
     usrptr->substt=1;
     if (haskey(use_key)) {
          prfmsg(LOGON,VERSION,help_name);
          outprf(usrnum);
          if (people[usrnum].flags&WANTBUSY) {
               prfmsg(BUSYLON,busy_name);
               outprf(usrnum);
          }
          if (people[usrnum].flags&WANTLIST) {
               do_ulong();
          }
     }
     if (hasmkey(KEYLONTX) && *logon_file != '\0') {
          if (show_birthdays) {
               fp=fopen("ANXGLBDY.TXT","rb");
               if (fp != NULL) {
                    vdaptr[fread(vdaptr,1,vdasiz,fp)]='\0';
                    strip_linefeeds(vdaptr);
                    prf("%s",vdaptr);
                    outprf(usrnum);
                    fclose(fp);
               }
          }
          fp=fopen(logon_file,"rb");
          if (fp == NULL) {
               return(0);
          }
          vdaptr[fread(vdaptr,1,vdasiz,fp)]='\0';
          strip_linefeeds(vdaptr);
          xlttxv(vdaptr,vdasiz);
          prf("%s",vdaptr);
          outprf(usrnum);
          fclose(fp);
          prfmsg(LONTXPMT);
          outprf(usrnum);
          usrptr->substt=2;
          return(1);
     }
     return(0);
}

/* Clear transient channel state and record the disconnect when
 * applicable. */
VOID
glob_hangup(VOID)
{
     setmbk(glob_mb);
     jump_tick=0;
     jump_channel=-1;
     if (back != NULL) {
          memset(back[usrnum],0,PAGSIZ);
     }
     if (!(usrptr->flags&WSGCSU)) {
          disconnected();
     }
     rstmbk();
}

/* A user has logged on: tell others. */
VOID
connected(VOID)
{
     setmbk(glob_mb);
     load_person(usrnum);
     OWNREC->laston=time(NULL);
     stzcpy(OWNREC->lastip,tv_ip(),IPSIZ);
     OWNREC->calls++;
     OWNREC->today++;
     save_record(OWNREC);
     if (!(usrptr->flags&INVISB)) {
          prfmlt(USRLOGON,OWNREC->logon);
          for (othusn=0 ; othusn < nterms ; othusn++) {
               if (othusn != usrnum && usroff(othusn)->usrcls == ACTUSR
                && (people[othusn].flags&WANTON)) {
                    injoth();
               }
          }
          clrmlt();
     }
     rstmbk();
}

/* A user has logged off. */
VOID
disconnected(VOID)
{
     setmbk(glob_mb);
     not_busy(1);
     read_record(OWNREC,usaptr->userid);
     OWNREC->laston=time(NULL);
     OWNREC->lastcall=lngtck-usrptr->tckonl;
     OWNREC->total+=OWNREC->lastcall;
     OWNREC->days[0]+=OWNREC->lastcall;
     save_record(OWNREC);
     if (!(usrptr->flags&INVISB)) {
          prfmlt(USRLOGOF,OWNREC->logoff);
          for (othusn=0 ; othusn < nterms ; othusn++) {
               if (othusn != usrnum && usroff(othusn)->usrcls == ACTUSR
                && (people[othusn].flags&WANTOFF)) {
                    injoth();
               }
          }
          clrmlt();
     }
     memset(&people[usrnum],0,sizeof(struct person));
     rstmbk();
}

/* A command starts with this letter. */
VOID
add_start(
INT letter)
{
     if (letter == '\0' || strchr(start_chars,letter) != NULL) {
          return;
     }
     if (nstart == MAXSTART) {
          shocst("ERROR: ANNEX GLOBALS","(Globals start with too many different characters)");
          return;
     }
     start_chars[nstart++]=letter;
     start_chars[nstart]='\0';
}

/* Separate the target account name from an optional colon-delimited
 * reason. */
INT
split_reason(
CHAR *text)                        /*   0=nothing, 1=a name, 2=both        */
{
     CHAR *cp;

     to_name=to_reason=nothing;
     if (text == NULL || *text == '\0') {
          return(0);
     }
     rstrin();
     to_name=strtok(text,":\t\r\n");
     if (to_name == NULL) {
          return(0);
     }
     depad(to_name);
     cp=strtok(NULL,"\t\r\n");
     if (cp == NULL) {
          return(1);
     }
     to_reason=unpad(skpwht(cp));
     return(2);
}

/* A user who is online: othusn etc. */
SHORT
find_online(
CHAR *name,
INT flags)
{
     INT found=-1;
     INT i;

     if (name == NULL || *name == '\0') {
          return(0);
     }
     depad(name);
     if (haskey(invisible_key)) {
          flags|=FINVIS;
     }
     for (i=0 ; i < nterms ; i++) {
          if (!(flags&FANY) && usroff(i)->usrcls < SUPLON) {
               continue;
          }
          if ((usroff(i)->flags&INVISB) && !(flags&FINVIS)) {
               continue;
          }
          if (sameas(name,uacoff(i)->userid)) {
               found=i;
               break;
          }
          if (!(flags&FEXACT) && sameto(name,uacoff(i)->userid)) {
               if (found == -1) {
                    found=i;
               }
               else {
                    if (!(flags&FQUIET)) {
                         prfmsg(FINDMULT,name,uacoff(found)->userid,uacoff(i)->userid);
                    }
                    return(0);
               }
          }
     }
     if (found < 0) {
          if (!(flags&FQUIET)) {
               prfmsg(FINDNONE,name);
          }
          return(0);
     }
     othusn=found;
     othusp=usroff(othusn);
     othuap=uacoff(othusn);
     stzcpy(to_userid,othuap->userid,UIDSIZ);
     to_name=to_userid;
     return(1);
}

/* A user, also when not online. */
SHORT
find_account(
CHAR *name)
{
     if (name == NULL || *name == '\0') {
          return(0);
     }
     to_name=name;
     dfaSetBlk(accbb);
     if (dfaQueryEQ(to_name,0)) {
          stzcpy(to_userid,accbb->key,UIDSIZ);
          to_name=to_userid;
          dfaRstBlk();
          return(1);
     }
     if (!dfaQueryGT(to_name,0) || !sameto(to_name,accbb->key)) {
          prfmsg(MATCHNON,to_name);
          dfaRstBlk();
          return(0);
     }
     stzcpy(to_userid,accbb->key,UIDSIZ);
     if (dfaQueryNX() && sameto(to_name,accbb->key)) {
          prfmsg(MATCHMUL,to_name,to_userid,accbb->key);
          dfaRstBlk();
          return(0);
     }
     dfaRstBlk();
     to_name=to_userid;
     return(1);
}

/* The staff does something to a user. */
INT
audit(
CHAR *command,
INT flags)
{
     INT channel=othusn;
     CHAR line[200];
     CHAR reason[64];

     if (*to_reason == '\0' && !(usrptr->flags&MASTER)) {
          prfmsg(NOREASON,command,command,to_name);
          return(0);
     }
     write_log("Audit: %-29s did %s %s:%s\n",usaptr->userid,command,to_name,
               *to_reason != '\0' ? to_reason : "(no reason)");
     if ((flags&AREASON) && *to_reason == '\0') {
          to_reason="some reason";
     }
     if (*to_reason == '\0') {
          return(1);
     }
     sprintf(line,"%s %s",command,to_name);
     stlcpy(reason,to_reason,64);
     shocst(line,"(by %s, for %s)",usaptr->userid,reason);
     if (*add_command != '\0' && !(flags&ANOADD)) {
          sprintf(next_command,"%s %s:%s (for %s)",add_command,to_name,command,to_reason);
     }
     prfmlt(AUDITREA,usaptr->userid,command,to_name,to_reason);
     for (othusn=0 ; othusn < nterms ; othusn++) {
          othusp=usroff(othusn);
          othuap=uacoff(othusn);
          if (othusp->usrcls >= SUPLON && othkey(staff_key)) {
               injoth();
          }
     }
     clrmlt();
     othusn=channel;
     othusp=usroff(othusn);
     othuap=uacoff(othusn);
     return(1);
}

/* Tell those who waited for this user. */
VOID
not_busy(
SHORT loggedoff)
{
     ULONG bit;
     INT word;
     INT i;

     bit=1<<(usrnum%32);
     word=usrnum/8;
     setmbk(glob_mb);
     people[usrnum].waited&=~1;
     for (i=0 ; i < nterms ; i++) {
          othusn=i;
          othusp=usroff(othusn);
          othuap=uacoff(othusn);
          if (othusp->usrcls >= SUPLON && (people[i].waiting[word]&bit)) {
               people[i].waiting[word]&=~bit;
               if (!(usrptr->flags&INVISB) || othkey(invisible_key)) {
                    prfmlt(loggedoff ? PUNBLOGO : PUNBNOW);
                    injoth();
                    clrmlt();
               }
          }
     }
     rstmbk();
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
     prf("%s ","ANXGLOB");
     prf("%s\r",l2as(activated));
     outprf(usrnum);
     prf("%s\r",anxevaltvar(margv[1]));
     outprf(usrnum);
}

/* Global command handler. */
INT
global_command(VOID)
{
     INT rc=0;
     INT i;

     if ((people[usrnum].waited&1) && !(usrptr->flags&NOINJO)) {
          not_busy(0);
     }
     if (margc == 0) {
          return(0);
     }
     tell_vendor();
     if (jump_channel >= 0 && usrnum != jump_channel) {
          jump_channel=-1;
     }
     if (!activated && !(usrptr->flags&MASTER)) {
          return(0);
     }
     if (*eat_end != '\0' && samend(margv[margc-1],eat_end)) {
          setmbk(glob_mb);
          prfmsg(ATELINE);
          outprf(usrnum);
          rstmbk();
          return(1);
     }
     if (!(usrptr->flags&NOINJO) && (people[usrnum].flags&WANTBUSY)
      && haskey(use_key) && haskey(busy_key)) {
          usrptr->flags|=NOINJO;
     }
     if (strchr(start_chars,*margv[0]) == NULL) {
          return(0);
     }
     if (!haskey(use_key)) {
          return(0);
     }
     setmbk(glob_mb);
     for (i=0,current=commands ; i < ncommands ; i++,current++) {
          if (sameas(margv[0],current->name) || sameas(margv[0],current->shortcut)) {
               if (haskey(current->key)) {
                    rc=(*current->routine)();
               }
               break;
          }
     }
     if (rc) {
          prf("");
          outprf(usrnum);
     }
     rstmbk();
     if (*next_command != '\0') {
          stzcpy(input,next_command,LINSIZ);
          parsin();
          *next_command='\0';
          return(0);
     }
     return(rc);
}

/* Mark the end of the module routines. */
VOID EXPORT
end_funcs(VOID)
{
}
