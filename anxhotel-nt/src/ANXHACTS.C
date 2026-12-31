/***************************************************************************
 *                                                                         *
 *   ANXHACTS.C                                                            *
 *                                                                         *
 *   HOTELeconference Actions 2.00 for Worldgroup NT, 12 June 1998, by     *
 *   annex.com, Inc. (Randall R. Spangler).                                *
 *                                                                         *
 *   Actions ("smile", "hug sysop") in the rooms of the hotel and, after a *
 *   prefix, anywhere on the BBS.  An action belongs to a class; users     *
 *   choose for each class whether they use it, and whether in public.     *
 *   Sysops change actions and classes with the FEdit II full-screen       *
 *   editor.                                                               *
 *                                                                         *
 *   Rebuilt from ANXHACTS.DLL: the names of the exported functions are    *
 *   the original ones, those of the messages come from ANXHACTS.MSG, the  *
 *   others and the comments are ours.                                     *
 *                                                                         *
 ***************************************************************************/

#include "gcomm.h"
#include "majorbbs.h"
#include "anxhacts.h"
#include "anxaddon.h"
#include "anxact.h"
#include "anxfe2.h"
#include "licacts.h"

#define NAMESIZ   16               /* actions, classes, types of rooms     */
#define MAXCLASS  32
#define NSETTING  14               /* classes in the settings editor       */
#define DESCSIZ   40
#define NAMEROOM  57               /* class and description in the editor  */

struct class {                     /* a class; also in ANXHACT2.DAT        */
     CHAR mark;                    /*   space: a class, not an action      */
     CHAR name[NAMESIZ-1]; /* Name that identifies the action class. */
     CHAR key[KEYSIZ];             /*   to use its actions                 */
     CHAR type[NAMESIZ];           /*   rooms where it works               */
     CHAR nottype[NAMESIZ];        /*     and where it does not            */
     SHORT color;                  /*   in lists; 0=class was deleted      */
     CHAR desc[DESCSIZ]; /* Description displayed in the class list. */
     CHAR seekey[KEYSIZ];          /*   to see its actions                 */
};

struct record {                    /* an action in ANXHACT2.DAT            */
     CHAR name[NAMESIZ]; /* Stored action name used for lookup. */
     CHAR class[NAMESIZ]; /* Name of the class containing the action. */
     CHAR key[KEYSIZ]; /* Key required to use the action. */
     SHORT spare; /* Reserved record space. */
     SHORT self;                   /*   where the texts are, -1=none: what */
     SHORT simple;                 /*   the user sees, others see if there */
     SHORT withtext;               /*   is nothing behind the action, with */
     SHORT withuser;               /*   a text, a user, and both           */
     SHORT withboth; /* Response text when actor and target are both named. */
     CHAR text[900]; /* Storage for the action's response strings. */
};

struct action {                    /* an action in memory                  */
     CHAR name[NAMESIZ]; /* Name entered for the action being edited. */
     INT class; /* Index of the action's selected class. */
     CHAR key[KEYSIZ]; /* Access key entered for the action. */
};

struct settings {                  /* a user in the settings editor        */
     struct fe2field fields[2*NSETTING+6]; /* Field descriptors used by the settings editor. */
     struct fe2session session; /* FEdit II session for the caller's settings. */
     INT state;                    /*   where the user was before          */
     INT substt; /* Host input substate to restore after editing. */
     SHORT local; /* Whether room actions are enabled. */
     SHORT global; /* Whether global actions are enabled. */
     SHORT gsecret; /* Whether global actions are private by default. */
     SHORT others; /* Whether to receive actions involving other users. */
     INT class[NSETTING];          /*   shown in this line, -1=none        */
     CHAR name[NSETTING][NAMEROOM]; /* User-visible names of the available settings. */
     SHORT setting[NSETTING]; /* Editable values for the action class settings. */
};
#define DONTUSE   0                /*   settings of a class                */
#define SECRETLY  1
#define PUBLICLY  2

struct player {                    /* for every user                       */
     USHORT flags; /* Preferences and state flags for the channel. */
     USHORT access; /* Action permissions available to the channel. */
     LONG allowed;                 /*   classes the user has the key for   */
     LONG here;                    /*     that work in this room           */
     LONG nouse;                   /*     the user doesn't want            */
     LONG secret;                  /*     are done secretly                */
     LONG unseen;                  /*     the user may not even see        */
     struct settings *editor; /* Active settings editor for the channel. */
};
#define LOCAL     0x0001           /*   flags: actions in the room         */
#define GLOBAL    0x0004           /*     and anywhere                     */
#define NOOTHERS  0x0008           /*     not those done to others         */
#define GSECRET   0x0010           /*     always secretly                  */
#define CHOSEN    0x4000           /*     user has looked at the settings  */
#define CANLOCAL  0x0001           /*   access: may use actions            */
#define CANGLOBAL 0x0002           /*     globally                         */
#define KNOWN     0x4000           /*     this is known                    */

#define ISSET(flag) (plr->flags&(flag) ? 1 : 0)
#define RANDOM(n) (rand()*(n)/(INT)(RAND_MAX+1))
#define TAKEOUT(mask,n) ((mask)[(n)/32]&=~(1L<<((n)%32)))

VOID EXPORT init__anxhacts(VOID);
SHORT EXPORT anxversion__me(struct anxversion *answer);
VOID EXPORT reload__anxhacts(VOID);
VOID EXPORT end_funcs(VOID);
VOID acts_access(VOID);
CHAR *var_prefix(VOID);
CHAR *var_action(VOID);
GBOOL acts_logon(VOID);
VOID acts_hangup(VOID);
VOID acts_finish(VOID);
INT class_event(INT event,INT field,CHAR *key);
INT action_event(INT event,INT field,CHAR *key);
INT action_key(INT field,INT key);
INT settings_event(INT event,INT field,CHAR *key);
INT settings_key(INT field,INT key);
GBOOL insert_action(VOID);
GBOOL update_action(VOID);
GBOOL put_class(INT number);
INT acts_global(VOID);
VOID load_actions(VOID);
GBOOL find_action(CHAR *name,SHORT check);
VOID action_help(VOID);
GBOOL do_action(VOID);
VOID list_actions(CHAR *class,CHAR *match,SHORT usable);
VOID all_rooms(VOID);
VOID get_settings(VOID);
VOID put_settings(VOID);
INT acts_command(VOID);
INT acts_hook(LONG event,SHORT arg,CHAR *text);

CHAR dllversion[]="[[[DLLVERSION=2.00]]]"; /* Embedded DLL version marker. */
ULONG anxproductid=ACTPRODID;      /* what the activation is for           */
CHAR anxproduct[]=ACTPRODUCT; /* Product name exposed to the module loader. */

struct module acts_module={        /* module interface block               */
     "",                           /*   name used to refer to this module  */
     acts_logon,                   /*   user logon supplemental routine      */
     NULL,                         /*   input routine if selected            */
     NULL,                         /*   status-input routine if selected     */
     NULL,                         /*   "injoth" routine for this module     */
     NULL,                         /*   user logoff supplemental routine     */
     acts_hangup,                  /*   hangup (lost carrier) routine        */
     NULL,                         /*   midnight cleanup routine             */
     NULL,                         /*   delete-account routine               */
     acts_finish                   /*   finish-up (sys shutdown) routine     */
};

GBOOL hotel_there=FALSE; /* Whether the Hotel module is available. */
USHORT default_flags=0;            /* settings of new users                */
struct class *classes=NULL; /* Loaded action classes indexed by class number. */
INT nclasses=0; /* Number of action classes currently loaded. */
INT default_class=0;               /* the one called DEFAULT               */
struct action *actions=NULL;       /* in alphabetical order                */
struct player *players=NULL;       /* every user                           */
CHAR flags_entry[]="ACTU:";        /* in the hotel's "environment"         */
CHAR nouse_entry[]="ACTN:"; /* Hotel environment entry for disabled action classes. */
CHAR secret_entry[]="ACTS:"; /* Hotel environment entry for private action preferences. */
LONG global_classes=0L;            /* classes that work globally           */

INT acts_handle;                   /* our hook in the hotel                */
INT per_line;                      /* actions in a line of the list        */
CHAR prefix;                       /* of global actions, 0=none            */
INT max_actions; /* Configured upper limit on loaded actions. */
CHAR *global_types;                /* types of rooms that count globally   */
CHAR *default_nouse;               /* classes of new users                 */
CHAR *default_secret;
GBOOL allow_textvar;               /* text variables in actions?           */
HMCVFILE acts_mb;                  /* messages                             */
DFAFILE *acts_db;                  /* data base                            */
struct record *rec;                /*   a record                           */
INT nactions; /* Number of loaded actions. */
INT found;                         /* number of the action                 */
CHAR *template;                    /* the text to be shown                 */
CHAR *rest;                        /* what is behind the action and user   */
INT secretly;                      /* 1=yes, -1=publicly wanted            */
GBOOL said_secretly;               /* the text has told that               */
INT outroom;                       /* room left in vdatmp                  */
CHAR *outptr;                      /*   and where the text goes on         */
GBOOL globally;                    /* the action is a global one           */
LONG all_users[USRMASKSIZ/4];      /* users: with those who want only their*/
LONG old_users[USRMASKSIZ/4];      /*   own; before some were taken out    */
struct {                           /* action editor                        */
     INT state;                    /*   where the user was before          */
     INT substt;
     INT user;                     /*   Original: never set                */
     INT edited;                   /*   -1=editor is free                  */
     CHAR *class_names[MAXCLASS];
     CHAR name[NAMESIZ];           /*   the action                         */
     SHORT class;
     CHAR key[KEYSIZ];
     CHAR self[80];
     CHAR simple[160];
     CHAR withtext[160];
     CHAR withuser[160];
     CHAR withboth[160];
} acted;
CHAR cl_name[NAMESIZ]; /* Editable name of the selected class. */
CHAR cl_key[KEYSIZ]; /* Editable access key for the selected class. */
CHAR cl_type[NAMESIZ]; /* Editable room type that allows the class. */
CHAR cl_nottype[NAMESIZ]; /* Editable room type that excludes the class. */
SHORT cl_color; /* Editable display color for the selected class. */
CHAR cl_desc[DESCSIZ]; /* Editable description of the selected class. */
CHAR cl_seekey[KEYSIZ]; /* Editable key required to see the class. */
INT class_user;                    /* class editor: who, where             */
INT class_state; /* Host module state to restore after the class edit. */
INT class_substt; /* Host input substate to restore after the class edit. */
INT class_edited;                  /*   -1=editor is free                  */

INT action_tips[10]={              /* help for the fields below            */
     -1,AEDHCLAS,AEDHKEY,AEDHSELF,AEDHSIMP,AEDHSTXT,AEDHCPLX,AEDHCTXT,-1,-1
};

struct fe2field action_fields[]={ /* Field layout for the action editor. */
     {10,2,15,1,3,FE2LABEL,0,acted.name,
      "Name of the action currently being edited."},
     {34,2,14,1,3,FE2CHOICE,0,&acted.class,
      "What class is the action part of?",0,1,acted.class_names},
     {64,2,15,1,3,FE2TEXT,FE2NOSPC|FE2UPPER,acted.key,
      "What key is required to perform the action?"},
     {2,5,78,1,3,FE2TEXT,0,acted.self,
      "What should the person doing the action see?"},
     {2,7,78,2,3,FE2TEXT,FE2ASIS,acted.simple,
      "What should others see if the action is typed by itself?"},
     {2,10,78,2,3,FE2TEXT,FE2ASIS,acted.withtext,
      "What should others see if the action is typed with text?"},
     {2,13,78,2,3,FE2TEXT,FE2ASIS,acted.withuser,
      "What should others see if the action is typed with a username?"},
     {2,16,78,2,3,FE2TEXT,FE2ASIS,acted.withboth,
      "What should others see if the action is typed with a username and text?"},
     {2,22,78,1,63,FE2TIPS},
     {2,24,78,1,140,FE2ERROR}
};

struct fe2session action_session={ /* the action editor                    */
     action_fields,10,15,&acts_mb,AEFEDITB,0,action_event,action_key
};

INT class_tips[9]={ /* Contextual help for fields in the class editor. */
     -1,CEDHKEY,CEDHKEY,CEDHTYPE,CEDHNTYP,CEDHLCOL,CEDHDESC,-1,-1
};

struct fe2field class_fields[10]={ /* Field layout for the class editor. */
     {9,3,14,1,3,FE2TEXT,FE2FIXED,cl_name,
      "Name of the class currently being edited."},
     {45,5,15,1,3,FE2TEXT,FE2NOSPC|FE2UPPER,cl_seekey,
      "Users without this key won't even be able to see others doing these actions."},
     {45,6,15,1,3,FE2TEXT,FE2NOSPC|FE2UPPER,cl_key,
      "What key is required to perform actions in this class?"},
     {45,7,15,1,3,FE2TEXT,FE2NOSPC|FE2UPPER,cl_type,
      "Actions in this class will only work in a room with this type."},
     {45,8,15,1,3,FE2TEXT,FE2NOSPC|FE2UPPER,cl_nottype,
      "Actions in this class will only work in a room which is NOT this type."},
     {29,10,2,1,3,FE2SHORT,FE2MUST,&cl_color,
      "What color should actions in this class show up in an ACTION LIST? (1-15)",1,15},
     {29,13,39,1,3,FE2TEXT,0,cl_desc,
      "What type of actions are in this class?  Give a brief description."},
     {2,15,78,1,63,FE2TIPS},
     {2,17,78,1,140,FE2ERROR}
};

struct fe2session class_session={  /* the class editor                     */
     class_fields,9,15,&acts_mb,CEFEDITB,0,class_event
};

/* Used by ANXACT.C. */
VOID
scramble(
ULONG *number)
{
     *number=ACTPLUS+*number/ACTSTEP;
}

/***************************************************************************
 *   The class editor                                                      *
 ***************************************************************************/

GBOOL
edit_class(                        /* 1=started                            */
CHAR *name)
{
     struct class *cls;
     INT i;

     if (!fe2linked) {
          prfmsg(CEDDISAB);
          return(0);
     }
     if (class_edited >= 0) {
          prfmsg(CEDINUSE);
          return(0);
     }
     for (i=0 ; i < nclasses ; i++) {
          if (sameas(name,classes[i].name)) {
               break;
          }
     }
     cls=&classes[i];
     if (i >= MAXCLASS) {
          prfmsg(TOOMANYC);
          return(0);
     }
     if (i == nclasses) {
          setmem(&classes[i],sizeof(struct class),0);
          classes[i].mark=' ';
          stzcpy(classes[i].name,name,NAMESIZ-1);
     }
     class_user=usrnum;
     class_state=usrptr->state;
     class_substt=usrptr->substt;
     class_edited=i;
     stzcpy(cl_name,cls->name,NAMESIZ-1);
     stzcpy(cl_key,cls->key,KEYSIZ);
     stzcpy(cl_seekey,cls->seekey,KEYSIZ);
     stzcpy(cl_type,cls->type,NAMESIZ);
     stzcpy(cl_nottype,cls->nottype,NAMESIZ);
     cl_color=cls->color;
     stzcpy(cl_desc,cls->desc,DESCSIZ);
     i=(*sessionshow)(&class_session,0,-1);
     switch (i) {
     case 0:
          return(1);
     case 3:
          prfmsg(CEDNOANS);
          outprf(usrnum);
          return(0);
     default:
          prf("Can't start Action Class Editor! (reason=%d)\r",i);
          outprf(usrnum);
          return(0);
     }
}

/* Commit class changes when requested and tear down the class editor. */
VOID
class_done(
SHORT save)
{
     struct class *cls;

     cls=&classes[class_edited];
     setmbk(acts_mb);
     if (save) {
          cls->mark=' ';
          stzcpy(cls->name,cl_name,NAMESIZ-1);
          stzcpy(cls->key,cl_key,KEYSIZ);
          stzcpy(cls->seekey,cl_seekey,KEYSIZ);
          stzcpy(cls->type,cl_type,NAMESIZ);
          stzcpy(cls->nottype,cl_nottype,NAMESIZ);
          cls->color=cl_color;
          stzcpy(cls->desc,cl_desc,DESCSIZ);
          put_class(class_edited);
     }
     usrptr->state=class_state;
     usrptr->substt=class_substt;
     class_edited=-1;
     prfmsg(save ? CEDEXIT : CEDEXNS);
     outprf(usrnum);
     btumil(usrnum,256);
     btuinj(usrnum,CRSTG);
     rstmbk();
     all_rooms();
}

/* Called by FEdit II. */
INT
class_event(
INT event,
INT field,
CHAR *key)
{
     switch (event) {
     case FE2INFO:
          setmbk(acts_mb);
          prfmsg(CEFEDHLP);
          outprf(usrnum);
          rstmbk();
          return(0);
     case FE2FINFO:
          setmbk(acts_mb);
          if (class_tips[field] > 0) {
               prfmsg(class_tips[field]);
          }
          prf("\r");
          outprf(usrnum);
          rstmbk();
          return(0);
     case FE2SAVE:
          class_done(1);
          return(0);
     case FE2QUIT:
          class_done(0);
          return(0);
     }
     return(1);
}

/***************************************************************************
 *   The action editor                                                     *
 ***************************************************************************/

GBOOL
edit_action(                       /* 1=started                            */
CHAR *name)
{
     INT i;

     if (!fe2linked) {
          prfmsg(AEDDISAB);
          return(0);
     }
     if (acted.edited >= 0) {
          prfmsg(AEDINUSE);
          return(0);
     }
     if (find_action(name,0)) {
          dfaSetBlk(acts_db);
          dfaGetEQ(rec,actions[found].name,0);
          dfaRstBlk();
     }
     else {
          if (nactions == max_actions) {
               prfmsg(INSNOSPC);
               return(0);
          }
          found=nactions;
          setmem(rec,sizeof(struct record),0);
          stzcpy(rec->name,name,NAMESIZ);
          stzcpy(rec->class,classes[default_class].name,NAMESIZ);
     }
     acted.state=usrptr->state;
     acted.substt=usrptr->substt;
     acted.edited=found;
     stzcpy(acted.name,rec->name,NAMESIZ);
     stzcpy(acted.key,rec->key,KEYSIZ);
     for (i=0 ; i < nclasses ; i++) {
          acted.class_names[i]=classes[i].name;
     }
     acted.class=actions[found].class;
     action_fields[1].highest=nclasses;
     stzcpy(acted.self,rec->self >= 0 ? rec->text+rec->self : "",80);
     stzcpy(acted.simple,rec->simple >= 0 ? rec->text+rec->simple : "",160);
     stzcpy(acted.withtext,rec->withtext >= 0 ? rec->text+rec->withtext : "",160);
     stzcpy(acted.withuser,rec->withuser >= 0 ? rec->text+rec->withuser : "",160);
     stzcpy(acted.withboth,rec->withboth >= 0 ? rec->text+rec->withboth : "",160);
     i=(*sessionshow)(&action_session,0,-1);
     switch (i) {
     case 0:
          return(1);
     case 3:
          prfmsg(AEDNOANS);
          outprf(usrnum);
          return(0);
     default:
          prf("Can't start Action Editor! (reason=%d)\r",i);
          outprf(usrnum);
          return(0);
     }
}

                                   /* add a text to the record             */
#define PUTTEXT(where,source) \
     if (*source != '\0') { \
          rec->where=length; \
          length+=strlen(source)+1; \
          strcpy(rec->text+rec->where,source); \
     } \
     else { \
          rec->where=-1; \
     }

/* Save the edited action when requested and release the edit session. */
VOID
action_done(
SHORT save)
{
     INT length;

     setmbk(acts_mb);
     if (save) {
          stzcpy(rec->name,acted.name,NAMESIZ);
          stzcpy(rec->key,acted.key,KEYSIZ);
          stzcpy(rec->class,classes[acted.class].name,NAMESIZ);
          length=0;
          PUTTEXT(self,acted.self)
          PUTTEXT(simple,acted.simple)
          PUTTEXT(withtext,acted.withtext)
          PUTTEXT(withuser,acted.withuser)
          PUTTEXT(withboth,acted.withboth)
          if (find_action(rec->name,0)) {
               update_action();
          }
          else {
               insert_action();
          }
     }
     usrptr->state=acted.state;
     usrptr->substt=acted.substt;
     acted.edited=-1;
     prfmsg(save ? AEDEXIT : AEDEXNS);
     outprf(usrnum);
     btumil(usrnum,256);
     btuinj(usrnum,CRSTG);
     rstmbk();
}

#define CTRLD     4
#define CTRLK     11
#define CTRLP     16

/* Keys that action_event() handles. */
INT
action_key(
INT field,
INT key)
{
     switch (key) {
     case CTRLD:
     case CTRLK:
     case CTRLP:
          return(FE2OURKEY);
     }
     return(key);
}

/* Called by FEdit II. */
INT
action_event(
INT event,
INT field,
CHAR *key)
{
     switch (event) {
     case FE2INFO:
          setmbk(acts_mb);
          prfmsg(AEFEDHLP);
          outprf(usrnum);
          rstmbk();
          return(0);
     case FE2FINFO:
          setmbk(acts_mb);
          if (action_tips[field] > 0) {
               prfmsg(action_tips[field]);
          }
          prf("\r");
          outprf(usrnum);
          rstmbk();
          return(0);
     case FE2SAVE:
          action_done(1);
          return(0);
     case FE2QUIT:
          action_done(0);
          return(0);
     case FE2KEY:
          setmbk(acts_mb);
          switch (*key) {
          case CTRLD:
               prfmsg(AEHACODE);
               break;
          case CTRLK:
               prfmsg(AEHCCODE);
               break;
          case CTRLP:              /* show what it looks like              */
               prfmsg(AEPRVSTA);
               outprf(usrnum);
               strcpy(rec->name,acted.name);
               strcpy(rec->text,acted.simple);
               strcpy(rec->text+160,acted.withtext);
               strcpy(rec->text+320,acted.withuser);
               strcpy(rec->text+480,acted.withboth);
               rec->simple=(rec->text[0] != '\0' ? 0 : -1);
               rec->withtext=(rec->text[160] != '\0' ? 160 : -1);
               rec->withuser=(rec->text[320] != '\0' ? 320 : -1);
               rec->withboth=(rec->text[480] != '\0' ? 480 : -1);
               globally=FALSE;
               action_help();
               break;
          }
          outprf(usrnum);
          rstmbk();
          return(2);
     }
     return(1);
}

/***************************************************************************
 *   Changes of the data base                                              *
 ***************************************************************************/

GBOOL
delete_action(
CHAR *name)
{
     INT i;

     if (!find_action(name,0)) {
          prfmsg(DELNOFND,name);
          return(0);
     }
     prfmsg(DELACTN,name);
     dfaSetBlk(acts_db);
     if (dfaAcqEQ(NULL,name,0)) {
          dfaDelete();
     }
     dfaRstBlk();
     for (i=found+1 ; i < nactions ; i++) {
          movmem(&actions[i],&actions[i]-1,sizeof(struct action));
     }
     nactions--;
     return(1);
}

/* The one in rec. */
GBOOL
insert_action(VOID)
{
     INT i;
     INT j;
     INT n;

     if (nactions == max_actions) {
          prfmsg(INSNOSPC);
          return(0);
     }
     if (find_action(rec->name,0)) {
          prfmsg(INSEXIST,rec->name);
          return(0);
     }
     for (i=0 ; i < nactions ; i++) {
          if (stricmp(rec->name,actions[i].name) < 0) {
               break;
          }
     }
     for (n=nactions ; n > i ; n--) {
          memcpy(&actions[n],&actions[n]-1,sizeof(struct action));
     }
     nactions++;
     stzcpy(actions[i].name,rec->name,NAMESIZ);
     for (j=0 ; j < nclasses ; j++) {
          if (sameas(rec->class,classes[j].name)) {
               break;
          }
     }
     actions[i].class=j;
     stzcpy(actions[i].key,rec->key,KEYSIZ);
     dfaSetBlk(acts_db);
     if (dfaAcqEQ(NULL,rec->name,0)) {
          dfaUpdateV(rec,sizeof(struct record));
     }
     else {
          dfaInsertV(rec,sizeof(struct record));
     }
     dfaRstBlk();
     return(1);
}

/* The one in rec. */
GBOOL
update_action(VOID)
{
     INT i;

     if (!find_action(rec->name,0)) {
          prfmsg(UPDNOFND,rec->name);
          return(0);
     }
     for (i=0 ; i < nclasses ; i++) {
          if (sameas(rec->class,classes[i].name)) {
               break;
          }
     }
     actions[found].class=i;
     stzcpy(actions[found].key,rec->key,KEYSIZ);
     dfaSetBlk(acts_db);
     if (!dfaAcqEQ(NULL,rec->name,0)) {
          prfmsg(UPDNOBTV,rec->name);
          dfaRstBlk();
          return(0);
     }
     dfaUpdateV(rec,sizeof(struct record));
     dfaRstBlk();
     return(1);
}

/* Insert or update an action class in the database. */
GBOOL
put_class(
INT number)
{
     if (number == nclasses) {
          nclasses++;
     }
     setmem(rec,sizeof(struct record),0);
     memcpy(rec,&classes[number],sizeof(struct class));
     dfaSetBlk(acts_db);
     if (dfaAcqEQ(NULL,rec,0)) {
          dfaUpdateV(rec,sizeof(struct class));
     }
     else {
          dfaInsertV(rec,sizeof(struct class));
     }
     dfaRstBlk();
     return(1);
}

/***************************************************************************
 *   The settings editor                                                   *
 ***************************************************************************/

CHAR *setting_names[3]={ /* Labels displayed in the player settings editor. */
     "NO/DON'T RECEIVE","SECRETLY","PUBLICLY"
};

                                   /* a line for one class: setting, name  */
#define SETLINE(line) {62,line,16,1,10,FE2CHOICE,0,NULL, \
      "Set to NO if you don't want to receive actions in this class at all.",0,3,setting_names}
#define NAMLINE(line) {3,line,56,1,10,FE2LABEL}

struct fe2field settings_fields[2*NSETTING+6]={
     {26,3,3,1,10,FE2YESNO,0,NULL,
      "Do you want to be able to send actions to other users in the same room?"},
     {26,4,3,1,10,FE2YESNO,0,NULL,
      "Do you want to be able to send and receive actions anywhere on the BBS?"},
     {76,3,3,1,10,FE2YESNO,0,NULL,
      "If YES, you will always send globals secretly (overrides the settings below)."},
     {76,4,3,1,10,FE2YESNO,0,NULL,
      "If NO, you will only see global actions done specifically to you."},
     SETLINE(7),SETLINE(8),SETLINE(9),SETLINE(10),SETLINE(11),SETLINE(12),SETLINE(13),
     SETLINE(14),SETLINE(15),SETLINE(16),SETLINE(17),SETLINE(18),SETLINE(19),SETLINE(20),
     NAMLINE(7),NAMLINE(8),NAMLINE(9),NAMLINE(10),NAMLINE(11),NAMLINE(12),NAMLINE(13),
     NAMLINE(14),NAMLINE(15),NAMLINE(16),NAMLINE(17),NAMLINE(18),NAMLINE(19),NAMLINE(20),
     {2,22,78,1,63,FE2TIPS},
     {1,24,78,1,140,FE2ERROR}
};

struct fe2session settings_session={    /* the settings editor             */
     settings_fields,34,47,&acts_mb,UEDBACKG,0,settings_event,settings_key
};

INT pc_colors[16]={                /* ANSI colors as screen attributes     */
     0,8,12,10,14,9,13,11,15,4,2,6,1,5,3,7
};

/* Open the full-screen editor for the caller's action settings. */
GBOOL
edit_settings(VOID)
{
     struct player *plr;
     struct settings *set;
     INT i;
     INT n;

     plr=&players[usrnum];
     if (!fe2linked) {
          prfmsg(UEDDISAB);
          outprf(usrnum);
          return(0);
     }
     set=players[usrnum].editor=(struct settings *)alczer(sizeof(struct settings));
     memcpy(set->fields,settings_fields,sizeof(settings_fields));
     memcpy(&set->session,&settings_session,sizeof(struct fe2session));
     set->session.fields=set->fields;
     set->fields[0].data=&set->local;
     set->fields[1].data=&set->global;
     set->fields[2].data=&set->gsecret;
     set->fields[3].data=&set->others;
     for (i=0 ; i < NSETTING ; i++) {
          set->fields[4+i].data=&set->setting[i];
          set->fields[4+NSETTING+i].data=set->name[i];
     }
     set->local=ISSET(LOCAL);
     set->global=ISSET(GLOBAL);
     set->gsecret=ISSET(GSECRET);
     set->others=!ISSET(NOOTHERS);
     for (i=0,n=0 ; i < nclasses && n < NSETTING ; i++) {
          if (plr->allowed&(1L<<i) && !(plr->unseen&(1L<<i))) {
               sprintf(set->name[n],"%-15s  %s",classes[i].name,classes[i].desc);
               set->class[n]=i;
               if (plr->nouse&(1L<<i)) {
                    set->setting[n]=DONTUSE;
               }
               else if (plr->secret&(1L<<i)) {
                    set->setting[n]=SECRETLY;
               }
               else {
                    set->setting[n]=PUBLICLY;
               }
               set->fields[4+NSETTING+n].color=pc_colors[classes[i].color];
               n++;
          }
     }
     for ( ; n < NSETTING ; n++) {
          set->fields[4+n].flags|=FE2FIXED|FE2SKIP;
          set->fields[4+NSETTING+n].flags|=FE2FIXED|FE2SKIP;
          set->class[n]=-1;
     }
     set->state=usrptr->state;
     set->substt=usrptr->substt;
     i=(*sessionshow)(&set->session,0,-1);
     switch (i) {
     case 0:
          return(1);
     case 3:
          prfmsg(UEDNOANS);
          outprf(usrnum);
          return(0);
     default:
          prf("Can't start Action Settings Editor! (reason=%d)\r",i);
          outprf(usrnum);
          return(0);
     }
}

/* Apply accepted action preferences and release the editor state. */
VOID
settings_done(
SHORT save)
{
     struct settings *set;
     struct player *plr;
     LONG bit;
     INT i;

     set=players[usrnum].editor;
     plr=&players[usrnum];
     setmbk(acts_mb);
     if (save) {
          if (set->local) {
               plr->flags|=LOCAL;
          }
          else {
               plr->flags&=~LOCAL;
          }
          if (set->global) {
               plr->flags|=GLOBAL;
          }
          else {
               plr->flags&=~GLOBAL;
          }
          if (set->gsecret) {
               plr->flags|=GSECRET;
          }
          else {
               plr->flags&=~GSECRET;
          }
          if (!set->others) {
               plr->flags|=NOOTHERS;
          }
          else {
               plr->flags&=~NOOTHERS;
          }
          for (i=0 ; i < NSETTING ; i++) {
               if (set->class[i] < 0) {
                    break;
               }
               bit=1L<<set->class[i];
               switch (set->setting[i]) {
               case DONTUSE:
                    plr->nouse|=bit;
                    plr->secret&=~bit;
                    break;
               case SECRETLY:
                    plr->secret|=bit;
                    plr->nouse&=~bit;
                    break;
               case PUBLICLY:
                    plr->nouse&=~bit;
                    plr->secret&=~bit;
                    break;
               }
          }
          put_settings();
     }
     usrptr->state=set->state;
     usrptr->substt=set->substt;
     free(players[usrnum].editor);
     players[usrnum].editor=NULL;
     prfmsg(save ? UEDSAVE : UEDABORT);
     outprf(usrnum);
     rstmbk();
     injacr();
}

#define CTRLA     1

/* Called by FEdit II. */
INT
settings_event(
INT event,
INT field,
CHAR *key)
{
     struct settings *set;
     INT class;

     set=players[usrnum].editor;
     switch (event) {
     case FE2INFO:
          setmbk(acts_mb);
          prfmsg(UEDHELP);
          outprf(usrnum);
          rstmbk();
          return(0);
     case FE2FINFO:
          setmbk(acts_mb);
          switch (field) {
          case 0:
               prfmsg(UEDHLOCA);
               break;
          case 1:
               prfmsg(UEDHGLOB);
               break;
          case 2:
               prfmsg(UEDHGSEC);
               break;
          case 3:
               prfmsg(UEDHTOTH);
               break;
          default:
               prfmsg(UEDHCLAS);
               break;
          }
          prf("\r");
          outprf(usrnum);
          rstmbk();
          return(0);
     case FE2SAVE:
          settings_done(1);
          return(0);
     case FE2QUIT:
          settings_done(0);
          return(0);
     case FE2KEY:                  /* the actions of this class            */
          setmbk(acts_mb);
          switch (*key) {
          case CTRLA:
               if (field >= 4 && field <= 3+NSETTING) {
                    class=set->class[field-4];
                    prf("\x1b[0m\x1b[2J");
                    list_actions(classes[class].name,NULL,0);
               }
               break;
          }
          rstmbk();
          return(2);
     }
     return(1);
}

/* Keys that settings_event() handles. */
INT
settings_key(
INT field,
INT key)
{
     switch (key) {
     case CTRLA:
          return(FE2OURKEY);
     }
     return(key);
}

/***************************************************************************
 *   The module                                                            *
 ***************************************************************************/

ANXPRODVERSION("HOTELeconference Actions","2.00")

/* Read the options, at any time. */
VOID EXPORT
reload__anxhacts(VOID)
{
     static GBOOL loaded=FALSE;

     setmbk(acts_mb);
     if (loaded) {
          free(global_types);
          free(default_nouse);
          free(default_secret);
     }
     else {
          loaded=TRUE;
     }
     per_line=numopt(ACTPRROW,1,80);
     prefix=chropt(GLOBALCH);
     if (!ispunct(prefix) || prefix == ' ') {
          prefix='\0';
     }
     global_types=stgopt(GLOBALCL);
     allow_textvar=ynopt(ALLOWTVR);
     default_flags=0;
     if (tokopt(DEFLOCST,"OFF","ON",NULL)) {
          default_flags|=LOCAL;
     }
     if (tokopt(DEFGLOST,"OFF","ON",NULL)) {
          default_flags|=GLOBAL;
     }
     if (!ynopt(DEFTOMST)) {
          default_flags|=NOOTHERS;
     }
     if (ynopt(DEFGSCST)) {
          default_flags|=GSECRET;
     }
     default_nouse=stgopt(DEFNOUSE);
     default_secret=stgopt(DEFSECRT);
     rstmbk();
}

/* Register the actions module and set up its Hotel hooks. */
VOID EXPORT
init__anxhacts(VOID)
{
     INT events=HOTINPUT|HOTEXIT;
     INT i;

     anxLoaderInit();
     stzcpy(acts_module.descrp,gmdnam("ANXHACTS.MDF"),MNMSIZ);
     register_module(&acts_module);
     dclvda(sizeof(struct record));
     dclvda(4096);
     rec=(struct record *)alczer(1024);
     acts_mb=opnmsg("anxhacts.mcv");
     acts_db=dfaOpen("anxhact2.dat",sizeof(struct record),NULL);
     actchecked=activated=TRUE;    /* needs no code                        */
     reload__anxhacts();
     max_actions=numopt(MAXACTNS,1,1820); /* Configured upper limit on loaded actions. */
     hotel_there=HotelInitialize(); /* Whether the Hotel module is available. */
     if (hotel_there) {
          acts_handle=(*HotelAddHook)(stgopt(ACTRTYPE),events,acts_hook,"Actions 2.00");
          if (!acts_handle) {
               catastro("ACTIONS COULDN'T HOOK HOTELECONFERENCE");
          }
     }
     classes=(struct class *)alczer(MAXCLASS*sizeof(struct class)); /* Loaded action classes indexed by class number. */
     actions=(struct action *)alczer(max_actions*sizeof(struct action));
     players=(struct player *)alczer(nterms*sizeof(struct player));
     load_actions();
     acted.edited=-1;
     class_edited=-1;
     (*anxRegisterTextvar)(anxstgopt(TVARPRFX),var_prefix);
     (*anxRegisterTextvar)(anxstgopt(TVARACMD),var_action);
     (*anxHookVoid)(conhdl,acts_access);
     (*anxHookVoid)(dschdl,acts_hangup);
     if (fe2link()) {
          shocst("WARNING: actions editor","(ANXFED2 may be missing or the wrong version)");
     }
     if (prefix != '\0') {
          (*anxRegisterGlobalFix)(acts_global,numopt(GLOBPRIO,1,1000));
          shocst("HOTELeconference Actions 2.00","(%d actions, prefix '%c', compiled w. Hotel2.00 & 3.00b)",nactions,prefix);
          for (i=0 ; i < nclasses ; i++) {
               if (classes[i].nottype[0] != '\0'
                && (*HotelTypeInList)(classes[i].nottype,global_types)) {
                    continue;
               }
               if ((*HotelTypeInList)(classes[i].type,global_types)) {
                    global_classes|=1L<<i;
               }
          }
     }
     else {
          shocst("HOTELeconference actions 2.00","(%d actions, no globals, compiled w. Hotel2.00 & 3.00b)",nactions);
     }
}

/* What may the current user do? */
VOID
acts_access(VOID)
{
     struct player *plr;

     plr=&players[usrnum];
     setmbk(acts_mb);
     plr->access=KNOWN;
     if (!activated && !(usrptr->flags&MASTER)) {
          return;
     }
     if (!hasmkey(KEYACT)) {
          return;
     }
     plr->access|=CANLOCAL;
     if (hasmkey(KEYGLOBL)) {
          plr->access|=CANGLOBAL;
     }
     get_settings();
     rstmbk();
}

/* Set up the caller's action access and any logon prompts. */
GBOOL
acts_logon(VOID)
{
     struct player *plr;

     plr=&players[usrnum];
     acts_access();
     if (!plr->access&CANLOCAL) {
          return(0);
     }
     if (plr->access&CANGLOBAL && !(plr->flags&CHOSEN)) {
          setmbk(acts_mb);
          prfmsg(NOACTSET);
          outprf(usrnum);
     }
     return(0);
}

/* Release a caller's edit session and clear their action preferences in
 * memory. */
VOID
acts_hangup(VOID)
{
     if (players[usrnum].editor != NULL) {
          free(players[usrnum].editor);
     }
     if (usrnum == class_user) {
          class_edited=-1;
     }
     if (usrnum == acted.user) {
          acted.edited=-1;
     }
     setmem(&players[usrnum],sizeof(struct player),0);
}

/* Close the action database and message catalog at shutdown. */
VOID
acts_finish(VOID)
{
     clsmsg(acts_mb);
     dfaClose(acts_db);
}

/* Text variable: prefix of the globals. */
CHAR *
var_prefix(VOID)
{
     static CHAR disabled[]="(disabled)";
     static CHAR text[]="?";

     text[0]=prefix;
     return(prefix != '\0' ? text : disabled);
}

/* The global ACTION command. */
CHAR *
var_action(VOID)
{
     static CHAR disabled[]="(disabled)";
     static CHAR text[]="?ACTION";

     text[0]=prefix;
     return(prefix != '\0' ? text : disabled);
}

/* Commands typed anywhere on the BBS. */
INT
acts_global(VOID)
{
     CHAR *cp;

     if (margc == 0 || *margv[0] != prefix) {
          return(0);
     }
     globally=TRUE;
     if (usrptr->usrcls < ACTUSR) {
          setmbk(acts_mb);
          prfmsg(NOLOGYET);
          outprf(usrnum);
          rstmbk();
          return(0);
     }
     if (!(players[usrnum].access&CANGLOBAL)) {
          setmbk(acts_mb);
          prfmsg(NOACCGLO);
          outprf(usrnum);
          rstmbk();
          return(0);
     }
     cp=margv[0]+1;
     if (*cp == '\0') {
          setmbk(acts_mb);
          prfmsg(margc > 1 ? NOSPACES : HELPGACT);
          outprf(usrnum);
          rstmbk();
          return(1);
     }
     margv[0]++;
     if (usrptr->flags&MASTER && sameas(cp,"RESETEDITACT")) {
          acted.edited=class_edited=-1;
          setmbk(acts_mb);
          prfmsg(RESETECE);
          rstmbk();
          outprf(usrnum);
          return(1);
     }
     if (sameas(cp,"action") || sameas(cp,"a") || sameas(cp,"?") || sameas(cp,"help")) {
          setmbk(acts_mb);
          if (!acts_command()) {
               prfmsg(GLOBAERR);
          }
          rstmbk();
          outprf(usrnum);
          return(1);
     }
     if (!(players[usrnum].flags&GLOBAL)) {
          return(0);
     }
     if (!find_action(cp,1)) {
          setmbk(acts_mb);
          prfmsg(NOTACTN);
          outprf(usrnum);
          rstmbk();
          return(1);
     }
     if (usrptr->flags&INVISB && !hasmkey(KEYINVIS)) {
          setmbk(acts_mb);
          prfmsg(YOUINVIS);
          outprf(usrnum);
          rstmbk();
          return(1);
     }
     do_action();
     prf("");
     outprf(usrnum);
     return(1);
}

/***************************************************************************
 *   The texts of the actions                                              *
 ***************************************************************************/

CHAR *
text_color(                        /* "R", "R/b", "R//b": ANSI sequence    */
CHAR *code)
{
     CHAR letters[16]="krgybmcwKRGYBMCW";
     volatile INT blink=0;         /* (its last value is really stored)    */
     INT saved;
     INT fore;
     INT back;
     CHAR *cp;

     cp=code;
     for (fore=0 ; fore < 16 ; fore++) {
          if (letters[fore] == *cp) {
               break;
          }
     }
     if (*cp == 'n') {           /* any color                            */
          fore=RANDOM(7)+1;
     }
     else if (*cp == 'N') {
          fore=RANDOM(7)+9;
     }
     if (fore < 16) {
          cp++;
     }
     if (*cp == '\0' && fore < 16) {
          return((*HotelColorizeANSI)(fore,16,0,&saved));
     }
     if (*cp != '/') {
          return(NULL);
     }
     cp++;
     if (*cp == '\0') {
          blink=0;
          return((*HotelColorizeANSI)(-2,-2,-2,&saved));
     }
     if (*cp == '/') {
          blink=1;
          cp++;
          if (*cp == '\0') {
               return((*HotelColorizeANSI)(fore,16,blink,&saved));
          }
     }
     for (back=0 ; back < 16 ; back++) {
          if (letters[back] == *cp) {
               break;
          }
     }
     if (toupper(*cp) == 'N') {
          back=RANDOM(7)+1;
     }
     cp++;
     if (back < 16) {
          back%=8;
     }
     if (back == 16 || *cp != '\0') {
          return(NULL);
     }
     return((*HotelColorizeANSI)(fore,back,blink,&saved));
}

/* Read action and class definitions from the database into memory. */
VOID
load_actions(VOID)
{
     INT i;
     INT n;

     n=0;
     dfaSetBlk(acts_db);
     if (!dfaQueryLO(0)) {
          n=usrnum;
          usrnum=-1;
          shocst("No actions in anxhacts.dat!","(hope that's ok)");
          usrnum=n;
          nactions=0;
          return;
     }
     do {
          dfaAbsRec(rec,0);
          if (rec->name[0] == ' ') {
               if (sameas(rec->name," DEFAULT")) {
                    default_class=nclasses;
               }
               memcpy(&classes[nclasses],rec,sizeof(struct class));
               if (++nclasses >= MAXCLASS) {
                    catastro("TOO MANY ACTION CLASSES!");
               }
          }
          else {
               if (n >= max_actions) {
                    catastro("TOO MANY ACTIONS DEFINED!  INCREASE MAXACTNS CONFIG OPTION.");
               }
               stzcpy(actions[n].name,rec->name,NAMESIZ);
               for (i=0 ; i < nclasses ; i++) {
                    if (sameas(rec->class,classes[i].name)) {
                         break;
                    }
               }
               if (i == nclasses) {
                    i=default_class;
               }
               actions[n].class=i;
               stzcpy(actions[n].key,rec->key,KEYSIZ);
               n++;
          }
     } while (dfaQueryNX());
     nactions=n; /* Number of loaded actions. */
}

/* Sets found. */
GBOOL
find_action(
CHAR *name,
SHORT check)                       /*   only those the user may use        */
{
     INT low;
     INT high;
     INT middle;
     INT rc;
     LONG usable;

     low=0;
     high=nactions; /* Number of loaded actions. */
     while (low != high) {
          middle=(high+low)/2;
          rc=stricmp(name,actions[middle].name);
          if (rc < 0) {
               if (high == middle) {
                    return(0);
               }
               high=middle;
          }
          else if (rc > 0) {
               if (low == middle) {
                    return(0);
               }
               low=middle;
          }
          else {
               usable=players[usrnum].allowed
                &(globally ? global_classes : players[usrnum].here)
                &~players[usrnum].nouse
                &~players[usrnum].unseen;
               if (check && !((1L<<actions[middle].class)&usable)) {
                    return(0);
               }
               if (check && actions[middle].key[0] != '\0' && !haskey(actions[middle].key)) {
                    return(0);
               }
               found=middle;
               return(1);
          }
     }
     return(0);
}

/* What is between [ and ]. */
VOID
text_variable(
CHAR *name,
INT view,                          /*   0=for the user, 1=target, 2=others */
SHORT help)                        /*   in a help text                     */
{
     static CHAR nothing[]=""; /* Shared empty string. */
     static CHAR newline[]="\r";
     static CHAR ansi[]="\x1b[";
     static CHAR letter[]="A";
     static CHAR yourtext[]="your text";
     static CHAR error[]="[ERROR]";
     static CHAR fileerror[]="[FILE ERROR]";
     CHAR *cp;
     INT n;                        /*   who is meant; also a length        */
     FILE *fp;

     cp=NULL;
     n=1000;
     if (toupper(*name) == 'F') {  /* from, to                             */
          n=usrnum;
     }
     else if (toupper(*name) == 'T') {
          n=(help ? nterms : -1);
     }
     if (n < 1000) {
          if (sameas(name+1,"N")) {
               cp=(*HotelUserPronoun)(n,view,0,globally ? -1 : 1);
          }
          else if (sameas(name+1,"P")) {
               cp=(*HotelUserPronoun)(n,view,2,globally ? -1 : 1);
          }
          else if (sameas(name+1,"HE")) {
               cp=(*HotelUserPronoun)(n,view,0,0);
          }
          else if (sameas(name+1,"HIM")) {
               cp=(*HotelUserPronoun)(n,view,1,0);
          }
          else if (sameas(name+1,"HIS")) {
               cp=(*HotelUserPronoun)(n,view,2,0);
          }
          else if (sameas(name+1,"HISS")) {
               cp=(*HotelUserPronoun)(n,view,3,0);
          }
          else if (sameas(name+1,"SELF")) {
               cp=(*HotelUserPronoun)(n,view,4,0);
          }
     }
     if (cp == NULL && sameas(name,"NL")) {
          cp=newline;
     }
     else if (sameas(name,"E")) {
          cp=ansi;
     }
     else if (sameas(name,"TEXT")) {
          cp=(help ? yourtext : rest);
     }
     if (cp == NULL && sameas(name,"SECR")) {
          said_secretly=TRUE;
          if (secretly > 0 && !help) {
               cp=getasc(SECRTEXT);
          }
          else if (vdatmp != outptr && outptr[-1] == ' ') {
               cp=nothing;
               outptr--;
               outroom++;
          }
     }
     if (cp == NULL && sameto("S|",name)) {
          if ((*HotelCountFound)() == 1 || help) {
               cp=name+2;
          }
          else {
               cp=nothing;
          }
     }
     if (cp == NULL && sameto("P|",name)) {
          if ((*HotelCountFound)() > 1 && !help) {
               cp=name+2;
          }
          else {
               cp=nothing;
          }
     }
     if (cp == NULL && sameto("A|",name)) {
          fp=fopen(name+2,"rt");
          if (fp != NULL) {
               strcpy(outptr,"\r");
               if (vdatmp != outptr) {
                    pmlt("%s",vdatmp);
               }
               memset(vdatmp,vdasiz,0);     /* Original: does nothing      */
               outroom=vdasiz-1;
               outptr=vdatmp;
               while (fgets(vdatmp,vdasiz-1,fp) != NULL) {
                    n=strlen(vdatmp)-1;
                    if (vdatmp[n] == '\n') {
                         if (n != 0 && vdatmp[n-1] == '\r') {
                              vdatmp[n]='\0';
                         }
                         else {
                              vdatmp[n]='\r';
                         }
                    }
                    if (*vdatmp != '\0') {
                         pmlt("%s",vdatmp);
                    }
               }
               fclose(fp);
               memset(vdatmp,vdasiz,0);
               cp=nothing;
          }
          else {
               cp=fileerror;
          }
     }
     if (cp == NULL && allow_textvar && sameto("V|",name)) {
          cp=anxevaltvar(name+2);
     }
     if (cp == NULL && isdigit(*name)) {
          n=atoi(name);
          if (n > 0 && n < 256) {
               letter[0]=n;
               cp=letter;
          }
          else {
               cp=nothing;
          }
     }
     if (cp == NULL) {
          cp=text_color(name);
     }
     if (cp == NULL) {
          cp=error;
     }
     n=strlen(cp);
     if (n > outroom) {
          outroom=0;
          return;
     }
     strcpy(outptr,cp);
     outptr+=n;
     outroom-=n;
}

/* Fill in the template. */
VOID
show_text(
INT view,
SHORT help)
{
     CHAR *name;
     INT who;
     CHAR *cp;
     SHORT inside;

     inside=FALSE;
     prfmlt(globally ? ACTGLHDR : ACTSHHDR);
     memset(vdatmp,vdasiz,0);
     outroom=vdasiz-1;
     outptr=vdatmp;
     said_secretly=FALSE;
     (*HotelColorizeANSI)(-2,-2,-2,&who);
     for (cp=name=template ; *cp != '\0' ; cp++) {
          if (outroom < 300) {
               *outptr='\0';
               if (vdatmp != outptr) {
                    pmlt("%s",vdatmp);
               }
               memset(vdatmp,vdasiz,0);
               outroom=vdasiz-1;
               outptr=vdatmp;
          }
          if (inside) {
               if (*cp == ']') {
                    inside=FALSE;
                    *cp='\0';
                    text_variable(name,view,help);
                    *cp=']';
               }
          }
          else {
               if (*cp == '[') {
                    cp++;
                    name=cp;
                    if (*cp != '[') {
                         inside=TRUE;
                         continue;
                    }
               }
               if (*cp == ']') {
                    cp++;
               }
               *outptr=*cp;
               outptr++;
               outroom--;
          }
     }
     *outptr='\0';
     if (secretly > 0) {
          if (view == 0) {
               cp=getasc(SECRSELF);
               who=(help ? nterms : -1);
               if (strlen(cp)+100 < outroom) {
                    sprintf(outptr,cp,(*HotelUserPronoun)(who,view,0,1));
               }
          }
          else if (!said_secretly) {
               cp=getasc(SECRTAIL);
               if (strlen(cp) < outroom) {
                    strcpy(outptr,cp);
               }
          }
     }
     if (vdatmp != outptr) {
          pmlt("%s",vdatmp);
     }
     prfmlt(globally ? ACTGLTRL : ACTSHTRL);
}

/* On the action in rec. */
VOID
action_help(VOID)
{
     CHAR name[NAMESIZ+2];

     if (globally) {
          sprintf(name,"%c%s",prefix,rec->name);
     }
     else {
          strcpy(name,rec->name);
     }
     prfmlt(AHLPHEAD,name);
     if (rec->simple >= 0) {
          prfmlt(AHLPSIMP,name);
          template=rec->text+rec->simple;
          show_text(2,1);
     }
     if (rec->withuser >= 0) {
          prfmlt(AHLPCPLX,name);
          template=rec->text+rec->withuser;
          show_text(2,1);
     }
     if (rec->withtext >= 0) {
          prfmlt(AHLPSTXT,name);
          template=rec->text+rec->withtext;
          show_text(2,1);
     }
     if (rec->withboth >= 0) {
          prfmlt(AHLPCTXT,name);
          template=rec->text+rec->withboth;
          show_text(2,1);
     }
     prfmlt(AHLPTAIL);
     outmlt(usrnum);
     clrmlt();
}

/***************************************************************************
 *   Who gets to see an action                                             *
 ***************************************************************************/

GBOOL
global_users(VOID)                 /* take out those who can't be reached  */
{
     LONG *targets;
     LONG *users;
     INT i;

     targets=(LONG *)(*HotelGetFindMask)();
     users=(LONG *)(*HotelGetOutputMask)();
     memcpy(old_users,users,USRMASKSIZ);
     for (i=0 ; i < nterms ; i++) {
          if (!(players[i].flags&GLOBAL) || !(players[i].access&KNOWN)) {
               TAKEOUT(targets,i);
               TAKEOUT(users,i);
          }
     }
     if (!(*HotelCountMask)(users)) {
          memcpy(users,old_users,USRMASKSIZ);
          prfmsg(TUNOGLOB);
          return(0);
     }
     memcpy(old_users,users,USRMASKSIZ);
     for (i=0 ; i < nterms ; i++) {
          if (usroff(i)->flags&NOINJO) {
               TAKEOUT(targets,i);
               TAKEOUT(users,i);
          }
     }
     if (!(*HotelCountMask)(users)) {
          memcpy(users,old_users,USRMASKSIZ);
          prfmsg(TUBUSY);
          return(0);
     }
     return(1);
}

/* Those who want only their own. */
VOID
other_users(VOID)
{
     LONG *targets;
     LONG *users;
     INT i;

     targets=(LONG *)(*HotelGetFindMask)();
     users=(LONG *)(*HotelGetOutputMask)();
     memcpy(all_users,users,USRMASKSIZ);
     for (i=0 ; i < nterms ; i++) {
          if (players[i].flags&NOOTHERS) {
               TAKEOUT(targets,i);
               TAKEOUT(users,i);
          }
     }
}

/* Those who don't want this class. */
GBOOL
class_users(
SHORT complain)                    /*   is anybody left?                   */
{
     LONG *targets;
     LONG *users;
     LONG bit;
     INT i;

     targets=(LONG *)(*HotelGetFindMask)();
     users=(LONG *)(*HotelGetOutputMask)();
     bit=1L<<actions[found].class;
     memcpy(old_users,users,USRMASKSIZ);
     for (i=0 ; i < nterms ; i++) {
          if (players[i].unseen&bit) {
               TAKEOUT(targets,i);
               TAKEOUT(users,i);
          }
     }
     if (complain && !(*HotelCountMask)(users)) {
          memcpy(users,old_users,USRMASKSIZ);
          prfmsg(TUCANTSC,classes[actions[found].class].name);
          return(0);
     }
     memcpy(old_users,users,USRMASKSIZ);
     for (i=0 ; i < nterms ; i++) {
          if (players[i].nouse&bit) {
               TAKEOUT(targets,i);
               TAKEOUT(users,i);
          }
     }
     if (complain && !(*HotelCountMask)(users)) {
          memcpy(users,old_users,USRMASKSIZ);
          prfmsg(TUNOUSEC,classes[actions[found].class].name,classes[actions[found].class].name);
          return(0);
     }
     return(1);
}

/* The one that find_action() found. */
GBOOL
do_action(VOID)
{
     struct player *plr=&players[usrnum];
     CHAR unused1[10];             /* Original: not used                   */
     CHAR unused2[8];
     CHAR nobody[]="";
     SHORT needuser=FALSE;
     SHORT tryglobal=FALSE;
     INT how;
     CHAR *who;
     INT n;
     SHORT failed;

     setmbk(acts_mb);
     dfaSetBlk(acts_db);
     dfaGetEQ(rec,actions[found].name,0);
     dfaRstBlk();
     secretly=0;
     if ((1L<<actions[found].class)&plr->secret) {
          secretly=1;
     }
     if (globally && plr->flags&GSECRET) {
          secretly=1;
     }
     if (margc == 2 && sameas(margv[1],"?")) {
          action_help();
          rstmbk();
          return(1);
     }
     if (margc > 1) {
          if (sameas(margv[1],"/S")) {
               secretly=1;
               if (margc < 3) {
                    prfmsg(WHOSECR);
                    rstmbk();
                    return(1);
               }
               who=margv[2];
          }
          else if (sameas(margv[1],"/P")) {
               secretly=-1;
               if (margc < 3) {
                    who=nobody;
               }
               else {
                    who=margv[2];
               }
          }
          else {
               who=margv[1];
          }
          if (sameas(margv[margc-1],"SECRETLY")) {
               secretly=1;
               margc--;
               if (margc < 2) {
                    prfmsg(WHOSECR);
                    rstmbk();
                    return(1);
               }
          }
          else if (sameas(margv[margc-1],"PUBLICLY")) {
               secretly=-1;
               margc--;
               if (margc < 2) {
                    who=nobody;
               }
          }
     }
     else {
          who=nobody;
     }
     how=(globally ? 0 : 4);
     if (!globally && plr->flags&GLOBAL) {
          tryglobal=TRUE;
          how|=64;
     }
     if (*who == '\0' || rec->withtext >= 0) {
          how|=64;
     }
     else {
          needuser=TRUE;
     }
     rstrin();
     (*HotelSetFindMask)(NULL,NULL,globally ? 0 : 2);
     rest=(*HotelFindUsers)(who,how);
     if (needuser && rest == NULL && tryglobal) {
          prfmsg(CONVGLOB);        /* nobody here: try it globally         */
          outprf(usrnum);
          globally=TRUE;
          how&=~64;
          (*HotelSetFindMask)(NULL,NULL,globally ? 0 : 2);
          rest=(*HotelFindUsers)(who,how);
          if (secretly == 0 && plr->flags&GSECRET) {
               secretly=1;
          }
     }
     if (rest != NULL && globally && !global_users()) {
          rstmbk();
          return(1);
     }
     if (!class_users(rest != NULL)) {
          rstmbk();
          return(1);
     }
     if (rest == NULL) {
          rest=who;
     }
     n=(*HotelCountFound)();
     if (n && *rest != '\0' && rec->withboth >= 0) {
          template=rec->text+rec->withboth;
     }
     else if (n && rec->withuser >= 0) {
          template=rec->text+rec->withuser;
     }
     else if (*rest != '\0' && rec->withtext >= 0) {
          template=rec->text+rec->withtext;
          rest=who;
     }
     else if (rec->simple >= 0 && n == 0 && *rest == '\0') {
          template=rec->text+rec->simple;
          rest=who;
     }
     else if (rec->simple < 0 && rec->withtext < 0) {
          if (*who == '\0') {
               prfmsg(NEEDUSER);
          }
          rstmbk();
          return(1);
     }
     else if (rec->simple < 0 && rec->withuser < 0) {
          prfmsg(NEEDTEXT);
          rstmbk();
          return(1);
     }
     else {
          rstmbk();
          return(1);
     }
     if (secretly > 0 && who == rest) {
          prfmsg(WHOSECR);
          rstmbk();
          return(1);
     }
     if (n) {
          show_text(1,0);
          (*HotelOutput)((globally ? 2 : 0)|0x30);
     }
     show_text(2,0);
     if (globally) {
          other_users();
     }
     class_users(0);
     if (secretly <= 0) {
          failed=(*HotelOutput)((globally ? 2 : 0)|0x31);
     }
     else {
          failed=(*HotelOutput)((globally ? 2 : 0)|0xE1);
     }
     if (rec->self >= 0) {
          if (!failed) {
               template=rec->text+rec->self;
               if (globally) {
                    memcpy((*HotelGetOutputMask)(),all_users,USRMASKSIZ);
               }
               show_text(0,0);
               outmlt(usrnum);
               clrmlt();
               if (!globally) {
                    (*HotelPrintPrompt)();
               }
          }
     }
     else {
          prfmsg(ACTSENT);
          if (!globally) {
               (*HotelPrintPrompt)();
          }
     }
     rstmbk();
     return(1);
}

/* List actions available to the caller, optionally restricted to a
 * class. */
VOID
list_actions(
CHAR *class,                       /* only of this class, or NULL          */
CHAR *match,                       /* only those that begin so, or NULL    */
SHORT usable)                      /* only those the user can use          */
{
     static CHAR shown[MAXCLASS];  /*   0=no, 1=disabled, 2=yes            */
     static CHAR text[40];
     INT count=0;
     INT color;
     CHAR unused1[10];             /* Original: not used                   */
     CHAR unused2[8];
     CHAR nothing[]=""; /* Shared empty string. */
     INT i;
     INT n;
     INT c;
     LONG here;
     CHAR *cp;

     n=0;
     setmbk(acts_mb);
     for (i=0 ; i < nclasses ; i++) { /* Number of action classes currently loaded. */
          shown[i]=0;
          if (classes[i].color == 0) {
               continue;
          }
          here=players[usrnum].allowed&(globally ? global_classes : players[usrnum].here);
          if (usable && !((1L<<i)&here)) {
               continue;
          }
          if (usable && (1L<<i)&players[usrnum].unseen) {
               continue;
          }
          if (usable && (1L<<i)&players[usrnum].nouse) {
               shown[i]=1;
               continue;
          }
          if (class != NULL && !sameto(class,classes[i].name)) {
               continue;
          }
          shown[i]=2;
          count++;
     }
     if (count == 0) {
          prfmsg(ALSTNONE);
          rstmbk();
          return;
     }
     if (class != NULL) {
          prfmsg(globally ? GLSTHEAC : ALSTHEAC,class);
     }
     else {
          prfmsg(globally ? GLSTHEAD : ALSTHEAD);
     }
     for (i=0 ; i < nclasses ; i++) { /* Number of action classes currently loaded. */
          if (shown[i]) {
               prfmsg(shown[i] > 1 ? ALSTLGND : ALSTLGDS,HotelAnsiColor(classes[i].color),&classes[i].mark,classes[i].desc);
          }
     }
     if (match != NULL) {
          prfmsg(ALSTLGLA,match);
     }
     else {
          prfmsg(ALSTLGLS);
     }
     for (i=0 ; i < nactions ; i++) { /* Number of loaded actions. */
          if (btuoba(usrnum) < 256) {
               break;
          }
          c=actions[i].class;
          if (shown[c] < 2) {
               continue;
          }
          if (match != NULL && !sameto(match,actions[i].name)) {
               continue;
          }
          if (usable && actions[i].key[0] != '\0' && !haskey(actions[i].key)) {
               continue;
          }
          if (n%per_line == 0) {
               strcpy(vdatmp,getMsgBlk(ALSTLSTA));
               color=-1;
          }
          if (classes[c].color != color) {
               color=classes[c].color;
               cp=HotelAnsiColor(color);
          }
          else {
               cp=nothing;
          }
          sprintf(text,getMsgBlk(ALSTLACT),cp,actions[i].name);
          strcat(vdatmp,text);
          n++;
          if (n%per_line == 0) {
               strcat(vdatmp,getMsgBlk(ALSTLEND));
               prf("%s",vdatmp);
               outprf(usrnum);
          }
     }
     if (n%per_line != 0) {
          while (n%per_line != 0) {
               strcat(vdatmp,getMsgBlk(ALSTLPAD));
               n++;
          }
          strcat(vdatmp,getMsgBlk(ALSTLEND));
          prf("%s",vdatmp);
     }
     prfmsg(ALSTTAIL);
     rstmbk();
}

/***************************************************************************
 *   Settings of the users                                                 *
 ***************************************************************************/

VOID
room_classes(VOID)                 /* what works in the room of the user   */
{
     struct player *plr;
     INT i;

     plr=&players[usrnum];
     plr->here=0;
     for (i=0 ; i < nclasses ; i++) { /* Number of action classes currently loaded. */
          if (!(*HotelRoomHasType)(NULL,classes[i].nottype)
           && (*HotelRoomHasType)(NULL,classes[i].type)) {
               plr->here|=1L<<i;
          }
     }
}

/* The classes have changed. */
VOID
all_rooms(VOID)
{
     INT i;
     INT saved;

     saved=usrnum;
     for (i=0 ; i < nterms ; i++) {
          curusr(i);
          if (usrptr->usrcls >= ACTUSR) {
               get_settings();
               room_classes();
          }
     }
     curusr(saved);
}

/* Read the caller's action preferences from the Hotel environment. */
VOID
get_settings(VOID)
{
     struct player *plr;
     CHAR *cp;
     INT i;

     plr=&players[usrnum];
     cp=(*HotelGetEnv)(usaptr->userid,flags_entry,"0");
     plr->flags=atoi(cp);
     if (plr->flags == 0) {
          plr->flags=default_flags;
     }
     plr->nouse=0;
     cp=(*HotelGetEnv)(usaptr->userid,nouse_entry,default_nouse);
     for (i=0 ; i < nclasses ; i++) { /* Number of action classes currently loaded. */
          if ((*HotelTypeInList)(classes[i].name,cp)) {
               plr->nouse|=1L<<i;
          }
     }
     plr->secret=0;
     cp=(*HotelGetEnv)(usaptr->userid,secret_entry,default_secret);
     for (i=0 ; i < nclasses ; i++) { /* Number of action classes currently loaded. */
          if ((*HotelTypeInList)(classes[i].name,cp)) {
               plr->secret|=1L<<i;
          }
     }
     plr->allowed=0;
     plr->unseen=0;
     for (i=0 ; i < nclasses ; i++) { /* Number of action classes currently loaded. */
          if (haskey(classes[i].key)) {
               plr->allowed|=1L<<i;
          }
          if (!haskey(classes[i].seekey)) {
               plr->unseen|=1L<<i;
          }
     }
}

/* Persist the caller's action settings through the Hotel environment. */
VOID
put_settings(VOID)
{
     CHAR text[8];
     struct player *plr;
     INT i;

     plr=&players[usrnum];
     sprintf(text,"%d",plr->flags);
     (*HotelPutEnv)(usaptr->userid,flags_entry,text);
     setmem(vdatmp,vdasiz,0);
     for (i=0 ; i < nclasses ; i++) { /* Number of action classes currently loaded. */
          if ((1L<<i)&plr->nouse) {
               strcat(vdatmp,&classes[i].mark);
          }
     }
     (*HotelPutEnv)(usaptr->userid,nouse_entry,vdatmp+1);
     setmem(vdatmp,vdasiz,0);
     for (i=0 ; i < nclasses ; i++) { /* Number of action classes currently loaded. */
          if ((1L<<i)&plr->secret) {
               strcat(vdatmp,&classes[i].mark);
          }
     }
     (*HotelPutEnv)(usaptr->userid,secret_entry,vdatmp+1);
}

/* All, not used, secretly, publicly. */
VOID
show_classes(VOID)
{
     INT i;

     setmem(vdatmp,vdasiz,0);
     for (i=0 ; i < nclasses ; i++) { /* Number of action classes currently loaded. */
                                   /* Original: any class will do          */
          if (players[usrnum].allowed && !((1L<<i)&players[usrnum].unseen)) {
               strcat(vdatmp,HotelAnsiColor(classes[i].color));
               strcat(vdatmp,&classes[i].mark);
               if ((1L<<i)&players[usrnum].nouse) {
                    strcat(vdatmp+1000,HotelAnsiColor(classes[i].color));
                    strcat(vdatmp+1000,&classes[i].mark);
               }
               else if ((1L<<i)&players[usrnum].secret) {
                    strcat(vdatmp+2000,HotelAnsiColor(classes[i].color));
                    strcat(vdatmp+2000,&classes[i].mark);
               }
               else {
                    strcat(vdatmp+3000,HotelAnsiColor(classes[i].color));
                    strcat(vdatmp+3000,&classes[i].mark);
               }
          }
     }
     for (i=0 ; i <= 3000 ; i+=1000) {
          if (vdatmp[i] == '\0') {
               strcpy(vdatmp+i," (no classes in this setting)");
          }
     }
     prfmsg(SETTCLAS,vdatmp,vdatmp+1000,vdatmp+2000,vdatmp+3000);
     prfmsg(globally ? SETTGHSC : SETTLHSC);
     prfmsg(globally ? SETTGHLP : SETTLHLP);
}

/* Setting of the class margv[2]. */
VOID
set_class(
SHORT nouse,
SHORT secret)
{
     INT i;

     if (margc == 2) {
          show_classes();
          return;
     }
     for (i=0 ; i < nclasses ; i++) { /* Number of action classes currently loaded. */
          if (sameto(margv[2],classes[i].name)) {
               break;
          }
     }
     if (i < nclasses) {
          strcpy(margv[2],classes[i].name);
     }
     if (i == nclasses) { /* Number of action classes currently loaded. */
          prfmsg(AUCNOFND,margv[2]);
          prfmsg(globally ? SETTGHLP : SETTLHLP);
          return;
     }
     if (nouse) {
          players[usrnum].nouse|=1L<<i;
          players[usrnum].secret&=~(1L<<i);
     }
     else if (secret) {
          players[usrnum].nouse&=~(1L<<i);
          players[usrnum].secret|=1L<<i;
     }
     else {
          players[usrnum].nouse&=~(1L<<i);
          players[usrnum].secret&=~(1L<<i);
     }
     put_settings();
     prfmsg(AUCSUCC,margv[2],nouse ? "NOUSE" : secret ? "SECRET" : "PUBLIC");
     show_classes();
}

/* The class margv[2]. */
VOID
delete_class(VOID)
{
     INT i;
     INT n;

     for (i=0 ; i < nclasses ; i++) { /* Number of action classes currently loaded. */
          if (sameto(margv[2],classes[i].name)) {
               break;
          }
     }
     if (i == nclasses) { /* Number of action classes currently loaded. */
          prfmsg(DELCLNOC,margv[2]);
          return;
     }
     prfmsg(DELCLBEG,classes[i].name); /* Loaded action classes indexed by class number. */
     outprf(usrnum);
     clrprf();
     for (n=0 ; n < nactions ; n++) { /* Number of loaded actions. */
          if (i == actions[n].class) {
               delete_action(actions[n].name);
               n--;
          }
     }
     dfaSetBlk(acts_db);
     if (dfaAcqEQ(NULL,&classes[i],0)) {
          dfaDelete();
     }
     dfaRstBlk();
     classes[i].nottype[0]='\0'; /* Loaded action classes indexed by class number. */
     strcpy(classes[i].desc,"(deleted)"); /* Loaded action classes indexed by class number. */
     classes[i].color=0; /* Loaded action classes indexed by class number. */
     all_rooms();
     prfmsg(DELCLEND);
}

                                   /* change a setting, show what it is now*/
#define TOGGLE(flag,yes,no) \
     players[usrnum].flags^=flag; \
     prfmsg(players[usrnum].flags&flag ? yes : no); \
     prfmsg(globally ? SETTGHLP : SETTLHLP); \
     put_settings(); \
     return(1);

/* The ACTION command. */
INT
acts_command(VOID)
{
     INT flags;
     CHAR *cp;

     if (!(players[usrnum].flags&CHOSEN)) {
          players[usrnum].flags|=CHOSEN;
          put_settings();
     }
     if (margc == 1 && (sameas(margv[0],"?") || sameas(margv[0],"HELP"))) {
          prfmsg(HELPGACT);
          return(1);
     }
     if (margc == 1) {
          flags=players[usrnum].flags;
          prfmsg(SETTHEAD);
          prfmsg(flags&LOCAL ? SETTLOCY : SETTLOCN);
          prfmsg(flags&GLOBAL ? SETTGLOY : SETTGLON);
          prfmsg(flags&GSECRET ? SETTGSCY : SETTGSCN);
          prfmsg(flags&NOOTHERS ? SETTGR3N : SETTGR3Y);
          prfmsg(globally ? SETTGHST : SETTLHST);
          show_classes();
          return(1);
     }
     if (margc == 2) {
          if (sameas(margv[1],"on")) {
               if (globally) {
                    players[usrnum].flags|=GLOBAL;
                    prfmsg(SETTGLOY);
               }
               else {
                    players[usrnum].flags|=LOCAL;
                    prfmsg(SETTLOCY);
               }
               prfmsg(globally ? SETTGHLP : SETTLHLP);
               put_settings();
               return(1);
          }
          if (sameas(margv[1],"off")) {
               if (globally) {
                    players[usrnum].flags&=~GLOBAL;
                    prfmsg(SETTGLON);
               }
               else {
                    players[usrnum].flags&=~LOCAL;
                    prfmsg(SETTLOCN);
               }
               prfmsg(globally ? SETTGHLP : SETTLHLP);
               put_settings();
               return(1);
          }
          if (sameas(margv[1],"local")) {
               TOGGLE(LOCAL,SETTLOCY,SETTLOCN)
          }
          if (sameas(margv[1],"global")) {
               TOGGLE(GLOBAL,SETTGLOY,SETTGLON)
          }
          if (sameas(margv[1],"gsecret")) {
               TOGGLE(GSECRET,SETTGSCY,SETTGSCN)
          }
          if (sameas(margv[1],"others")) {
               TOGGLE(NOOTHERS,SETTGR3N,SETTGR3Y)
          }
          if (sameas(margv[1],"help")) {
               if (globally) {
                    prfmsg(HELPGACT);
               }
               else {
                    prfmsg(HELPACTS);
                    if (hasmkey(KEYEDITR)) {
                         prfmsg(HELPACED);
                    }
               }
               return(1);
          }
     }
     if (margc > 1) {
          if (sameas(margv[1],"list")) {
               list_actions(margc > 2 ? margv[2] : NULL,NULL,1);
               return(1);
          }
          if (sameas(margv[1],"match")) {
               list_actions(NULL,margc > 2 ? margv[2] : NULL,1);
               return(1);
          }
          if (sameas(margv[1],"mlist") && hasmkey(KEYEDITR)) {
               list_actions(margc > 2 ? margv[2] : NULL,NULL,0);
               return(1);
          }
          if (sameas(margv[1],"mmatch") && hasmkey(KEYEDITR)) {
               list_actions(NULL,margc > 2 ? margv[2] : NULL,0);
               return(1);
          }
          if (sameas(margv[1],"public")) {
               set_class(0,0);
               return(1);
          }
          if (sameas(margv[1],"secret")) {
               set_class(0,1);
               return(1);
          }
          if (sameas(margv[1],"nouse")) {
               set_class(1,1);
               return(1);
          }
          if (sameas(margv[1],"edit")) {
               edit_settings();
               return(1);
          }
     }
     if (margc > 2 && sameas(margv[1],"mtest") && hasmkey(KEYEDITR)) {
          if (!find_action(margv[2],0)) {
               setmbk(acts_mb);
               prfmsg(NOMTEST);
               rstmbk();
               return(1);
          }
          if (usrptr->flags&INVISB && !hasmkey(KEYINVIS)) {
               setmbk(acts_mb);
               prfmsg(YOUINVIS);
               rstmbk();
               return(1);
          }
          cp=margv[2];
          rstrin();
          strcpy(vdatmp,cp);
          stzcpy(input,vdatmp,INPSIZ);
          parsin();
          do_action();
          return(1);
     }
     if (hasmkey(KEYEDITR) && margc == 3 && !globally) {
          if (sameas(margv[1],"editact")) {
               edit_action(margv[2]);
               return(1);
          }
          if (sameas(margv[1],"del")) {
               delete_action(margv[2]);
               return(1);
          }
          if (sameas(margv[1],"editclass")) {
               edit_class(margv[2]);
               return(1);
          }
          if (sameas(margv[1],"delclass")) {
               delete_class();
               return(1);
          }
     }
     return(0);
}

/* The hotel asks for help. */
INT
acts_help(
USHORT what,                       /*   1=in general, 2=types of rooms     */
SHORT arg,
CHAR *topic)
{
     INT i;

     switch (what) {
     case 1:
          if (topic != NULL) {
               if (sameto(topic,"ACTIONS")) {
                    setmbk(acts_mb);
                    prfmsg(HELPACTS);
                    if (hasmkey(KEYEDITR)) {
                         prfmsg(HELPACED);
                    }
                    rstmbk();
                    return(1);
               }
          }
          else {
               prf("  ACTIONS");
          }
          return(0);
     case 2:
          for (i=0 ; i < nclasses ; i++) {
               sprintf(vdatmp,"enable class%s",&classes[i].mark);
               (*HotelReplyType)(acts_handle,classes[i].type,vdatmp);
               sprintf(vdatmp,"disable class%s",&classes[i].mark);
               (*HotelReplyType)(acts_handle,classes[i].nottype,vdatmp);
          }
          return(0);
     }
     return(0);
}

/* Called by the hotel. */
INT
acts_hook(
LONG event,
SHORT arg,
CHAR *text)
{
     INT rc;

     if (!(players[usrnum].access&CANLOCAL)) {
          return(0);
     }
     if (event&HOTHELP) {
          return(acts_help(event&0xFFFF,arg,text));
     }
     if (event&HOTINPUT) {
          globally=FALSE;
          if (sameas(margv[0],"action") || sameas(margv[0],"/a")) {
               setmbk(acts_mb);
               rc=acts_command();
               rstmbk();
               return(rc);
          }
          if (!(players[usrnum].flags&LOCAL)) {
               return(0);
          }
          if (!find_action(margv[0],1)) {
               return(0);
          }
          setmbk(acts_mb);
          if (!hasmkey(KEYINVIS)&usrptr->flags&INVISB) {
               prfmsg(YOUINVIS);
               rstmbk();
               return(1);
          }
          rstmbk();
          if (do_action()) {
               return(1);
          }
          return(0);
     }
     if (event&HOTEXIT) {
          room_classes();
          return(0);
     }
     return(0);
}

/* Mark the end of the module routines. */
VOID EXPORT
end_funcs(VOID)
{
}
