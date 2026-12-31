/***************************************************************************
 *                                                                         *
 *   ANXHACTS.C                                                            *
 *                                                                         *
 *   HOTELeconference Actions 1.09 for Worldgroup DOS, 7 February 1997, by *
 *   annex.com, Inc. (Randall R. Spangler).                                *
 *                                                                         *
 *   Actions ("smile", "hug sysop") in the rooms of the hotel and, after a *
 *   prefix, anywhere on the BBS.  An action belongs to a class; users     *
 *   choose for each class whether they use it, and whether in public.     *
 *   Sysops change actions and classes with the FEdit full-screen editor.  *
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
#include "fedit.h"
#include "felink.h"
#include "licacts.h"

#define NAMESIZ   16               /* actions, classes, types of rooms     */
#define MAXCLASS  32
#define NSETTING  14               /* classes in the settings editor       */
#define DESCSIZ   40
#define NAMEROOM  57               /* class and description in the editor  */

struct class {                     /* a class; also in ANXHACTS.DAT        */
     char mark;                    /*   space: a class, not an action      */
     char name[NAMESIZ-1]; /* Name that identifies the action class. */
     char key[KEYSIZ];             /*   to use its actions                 */
     char type[NAMESIZ];           /*   rooms where it works               */
     char nottype[NAMESIZ];        /*     and where it does not            */
     int color;                    /*   in lists; 0=class was deleted      */
     char desc[DESCSIZ]; /* Description displayed in the class list. */
     char seekey[KEYSIZ];          /*   to see its actions                 */
};

struct record {                    /* an action in ANXHACTS.DAT            */
     char name[NAMESIZ]; /* Stored action name used for lookup. */
     char class[NAMESIZ]; /* Name of the class containing the action. */
     char key[KEYSIZ]; /* Key required to use the action. */
     int spare; /* Reserved record space. */
     int self;                     /*   where the texts are, -1=none: what */
     int simple;                   /*   the user sees, others see if there */
     int withtext;                 /*   is nothing behind the action, with */
     int withuser;                 /*   a text, a user, and both           */
     int withboth; /* Response text when actor and target are both named. */
     char text[942]; /* Storage for the action's response strings. */
};

struct action {                    /* an action in memory                  */
     char name[NAMESIZ]; /* Name entered for the action being edited. */
     int class; /* Index of the action's selected class. */
     char key[KEYSIZ]; /* Access key entered for the action. */
};

struct settings {                  /* a user in the settings editor        */
     struct fefield fields[2*NSETTING+6]; /* Field descriptors used by the settings editor. */
     struct fesession session; /* FEdit II session for the caller's settings. */
     int local; /* Whether room actions are enabled. */
     int global; /* Whether global actions are enabled. */
     int gsecret; /* Whether global actions are private by default. */
     int others; /* Whether to receive actions involving other users. */
     int class[NSETTING];          /*   shown in this line, -1=none        */
     char name[NSETTING][NAMEROOM]; /* User-visible names of the available settings. */
     int setting[NSETTING]; /* Editable values for the action class settings. */
     int key;                      /*   control key that was pressed       */
     int state;                    /*   where the user was before          */
     int substt; /* Host input substate to restore after editing. */
};
#define DONTUSE   0                /*   settings of a class                */
#define SECRETLY  1
#define PUBLICLY  2

struct player {                    /* for every user                       */
     unsigned flags; /* Preferences and state flags for the channel. */
     unsigned access; /* Action permissions available to the channel. */
     long allowed;                 /*   classes the user has the key for   */
     long here;                    /*     that work in this room           */
     long nouse;                   /*     the user doesn't want            */
     long secret;                  /*     are done secretly                */
     long unseen;                  /*     the user may not even see        */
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
#define RANDOM(n) (rand()*(long)(n)/(RAND_MAX+1L))
#define TAKEOUT(mask,n) ((mask)[(n)/32]&=~(1L<<((n)%32)))

void EXPORT init__anxhacts(void);
int EXPORT anxversion__anxhacts(struct anxversion *answer);
void EXPORT reload__anxhacts(void);
void EXPORT hacts_end_funcs(void);
void acts_access(void);
char *var_prefix(void);
char *var_action(void);
int acts_logon(void);
void acts_hangup(void);
void acts_finish(void);
void class_done(int save);
void action_done(int save);
void settings_done(int save);
int class_event(int field,int why);
int action_event(int field,int why);
int action_key(int chan,int field,char key);
int settings_event(int field,int why);
int settings_key(int chan,int field,char key);
int insert_action(void);
int update_action(void);
int put_class(int number);
int acts_global(void);
void load_actions(void);
int find_action(char *name,int check);
void action_help(void);
int do_action(void);
void list_actions(char *class,char *match,int usable);
void all_rooms(void);
void get_settings(void);
void put_settings(void);
int acts_command(void);
int acts_hook(long event,int arg,char *text);

char dllversion[]="[[[DLLVERSION=1.09]]]"; /* Embedded DLL version marker. */
unsigned long anxproductid=ACTPRODID;      /* what the activation is for           */
char anxproduct[]=ACTPRODUCT; /* Product name exposed to the module loader. */

struct module acts_module={        /* module interface block               */
     "",                           /*   name used to refer to this module  */
     acts_logon,                   /*   user logon supplemental routine    */
     NULL,                         /*   input routine if selected          */
     NULL,                         /*   status-input routine if selected   */
     NULL,                         /*   "injoth" routine for this module     */
     NULL,                         /*   user logoff supplemental routine   */
     acts_hangup,                  /*   hangup (lost carrier) routine      */
     NULL,                         /*   midnight cleanup routine           */
     NULL,                         /*   delete-account routine             */
     acts_finish                   /*   finish-up (sys shutdown) routine   */
};

int hotel_there=FALSE; /* Whether the Hotel module is available. */
unsigned default_flags=0;          /* settings of new users                */
struct class *classes=NULL; /* Loaded action classes indexed by class number. */
int nclasses=0; /* Number of action classes currently loaded. */
int default_class=0;               /* the one called DEFAULT               */
struct action *actions=NULL;       /* in alphabetical order                */
struct player *players=NULL;       /* every user                           */
char flags_entry[]="ACTU:";        /* in the hotel's "environment"         */
char nouse_entry[]="ACTN:"; /* Hotel environment entry for disabled action classes. */
char secret_entry[]="ACTS:"; /* Hotel environment entry for private action preferences. */
long global_classes=0L;            /* classes that work globally           */

int acts_handle;                   /* our hook in the hotel                */
int per_line;                      /* actions in a line of the list        */
char prefix;                       /* of global actions, 0=none            */
int max_actions; /* Configured upper limit on loaded actions. */
char *global_types;                /* types of rooms that count globally   */
char *default_nouse;               /* classes of new users                 */
char *default_secret;
FILE *acts_mb;                     /* messages                             */
BTVFILE *acts_db;                  /* data base                            */
struct record *rec;                /*   a record                           */
int nactions; /* Number of loaded actions. */
int found;                         /* number of the action                 */
char *template;                    /* the text to be shown                 */
char *rest;                        /* what is behind the action and user   */
int secretly;                      /* 1=yes, -1=publicly wanted            */
int said_secretly;                 /* the text has told that               */
int outroom;                       /* room left in vdatmp                  */
char *outptr;                      /*   and where the text goes on         */
int globally;                      /* the action is a global one           */
long all_users[USRMASKSIZ/4];      /* users: with those who want only their */
long old_users[USRMASKSIZ/4];      /*   own; before some were taken out    */
struct {                           /* action editor                        */
     char class_names[MAXCLASS][NAMESIZ-1];
     char name[NAMESIZ];           /*   the action                         */
     int class;
     char key[KEYSIZ];
     char self[80];
     char simple[160];
     char withtext[160];
     char withuser[160];
     char withboth[160];
     int state;                    /*   where the user was before          */
     int substt;
     int user;                     /*   Original: never set                */
     int edited;                   /*   -1=editor is free                  */
     int ctrlkey;                  /*   control key that was pressed       */
} acted;
char cl_name[NAMESIZ]; /* Editable name of the selected class. */
char cl_key[KEYSIZ]; /* Editable access key for the selected class. */
char cl_type[NAMESIZ]; /* Editable room type that allows the class. */
char cl_nottype[NAMESIZ]; /* Editable room type that excludes the class. */
int cl_color; /* Editable display color for the selected class. */
char cl_desc[DESCSIZ]; /* Editable description of the selected class. */
char cl_seekey[KEYSIZ]; /* Editable key required to see the class. */
int class_user;                    /* class editor: who, where             */
int class_state; /* Host module state to restore after the class edit. */
int class_substt; /* Host input substate to restore after the class edit. */
int class_edited;                  /*   -1=editor is free                  */

int action_help_msgs[14]={         /* help for the fields below            */
     -1,AEDHCLAS,AEDHKEY,AEDHSELF,AEDHSIMP,AEDHSIMP,AEDHSTXT,AEDHSTXT,
     AEDHCPLX,AEDHCPLX,AEDHCTXT,AEDHCTXT,-1,-1
};

char action_tips[14][79]={         /*   (each fills its place)             */
     "Name of the action currently being edited.\0....................................",
     "What class is the action part of?\0.............................................",
     "What key is required to perform the action?\0...................................",
     "What should the person doing the action see?\0..................................",
     "What should others see if the action is typed by itself?\0......................",
     "What should others see if the action is typed by itself?\0......................",
     "What should others see if the action is typed with text?\0......................",
     "What should others see if the action is typed with text?\0......................",
     "What should others see if the action is typed with a username?\0................",
     "What should others see if the action is typed with a username?\0................",
     "What should others see if the action is typed with a username and text?\0.......",
     "What should others see if the action is typed with a username and text?\0.......",
     "\0..............................................................................",
     "\0.............................................................................."
};

struct fefield action_fields[14]={ /* Field layout for the action editor. */
     {10,2,15,3,FETEXT,acted.name,NULL,NULL,FEFIXED,NAMESIZ},
     {34,2,14,3,FECHOICE,&acted.class,NULL,acted.class_names[0],0,NAMESIZ-1},
     {64,2,15,3,FETEXT,acted.key,NULL,NULL,FEUPPER|FENOSPC,KEYSIZ},
     {2,5,78,3,FETEXT,acted.self,NULL,NULL,0,79},
     {2,7,78,3,FETEXT,acted.simple,NULL,NULL,0,157},
     {2,8,78,3,FEMORE,NULL,NULL,NULL,0,79},
     {2,10,78,3,FETEXT,acted.withtext,NULL,NULL,0,157},
     {2,11,78,3,FEMORE,NULL,NULL,NULL,0,79},
     {2,13,78,3,FETEXT,acted.withuser,NULL,NULL,0,157},
     {2,14,78,3,FEMORE,NULL,NULL,NULL,0,79},
     {2,16,78,3,FETEXT,acted.withboth,NULL,NULL,0,157},
     {2,17,78,3,FEMORE,NULL,NULL,NULL,0,79},
     {2,22,78,63,FETIPS,NULL,NULL,action_tips[0],0,79},
     {1,24,78,140,FEERROR}
};

struct fesession action_session={  /* the action editor                    */
     0,action_fields,14,1,0L,15,&acts_mb,AEFEDITB,
     action_event,action_done,action_key,-1,-1
};

int class_help_msgs[9]={
     -1,CEDHKEY,CEDHKEY,CEDHTYPE,CEDHNTYP,CEDHLCOL,CEDHDESC,-1,-1
};

char class_tips[9][79]={ /* Contextual help for fields in the class editor. */
     "Name of the class currently being edited.\0.....................................",
     "Users without this key won't even be able to see others doing these actions.\0..",
     "What key is required to perform actions in this class?\0........................",
     "Actions in this class will only work in a room with this type.\0................",
     "Actions in this class will only work in a room which is NOT this type.\0........",
     "What color should actions in this class show up in an ACTION LIST? (1-15)\0.....",
     "What type of actions are in this class?  Give a brief description.\0............",
     "\0..............................................................................",
     "\0.............................................................................."
};

struct fefield class_fields[9]={ /* Field layout for the class editor. */
     {9,3,15,3,FETEXT,cl_name,NULL,NULL,FEFIXED,NAMESIZ},
     {45,5,15,3,FETEXT,cl_seekey,NULL,NULL,FEUPPER|FENOSPC,KEYSIZ},
     {45,6,15,3,FETEXT,cl_key,NULL,NULL,FEUPPER|FENOSPC,KEYSIZ},
     {45,7,15,3,FETEXT,cl_type,NULL,NULL,FEUPPER|FENOSPC,NAMESIZ},
     {45,8,15,3,FETEXT,cl_nottype,NULL,NULL,FEUPPER|FENOSPC,NAMESIZ},
     {29,10,2,3,FEINT,&cl_color,NULL,NULL,FEMUST,1,15},
     {29,13,39,3,FETEXT,cl_desc,NULL,NULL,0,DESCSIZ},
     {2,15,78,63,FETIPS,NULL,NULL,class_tips[0],0,79},
     {1,17,78,140,FEERROR}
};

struct fesession class_session={   /* the class editor                     */
     0,class_fields,9,2,0L,15,&acts_mb,CEFEDITB,
     class_event,class_done,NULL,-1,-1
};

char setting_names[3][17]={ /* Labels displayed in the player settings editor. */
     "NO/DON'T RECEIVE","SECRETLY\0........","PUBLICLY"
};

                                   /* tip for the setting of a class       */
#define SETTIP(n) "Set to NO if you don't want to receive actions in this class at all.\0" n

char settings_tips[2*NSETTING+6][79]={
     "Do you want to be able to send actions to other users in the same room?\0.......",
     "Do you want to be able to send and receive actions anywhere on the BBS?\0.......",
     "If YES, you will always send globals secretly (overrides the settings below).\0.",
     "If NO, you will only see global actions done specifically to you.\0.............",
     SETTIP(".........1"),
     SETTIP(".........2"),
     SETTIP(".........3"),
     SETTIP(".........4"),
     SETTIP(".........5"),
     SETTIP(".........6"),
     SETTIP(".........7"),
     SETTIP(".........8"),
     SETTIP(".........9"),
     SETTIP("........10"),
     SETTIP("........11"),
     SETTIP("........12"),
     SETTIP("........13"),
     SETTIP("........14"),
     "\0YOU HAVE FOUND THE SECRET SUBLIMINAL MESSAGE.  YOU FEEL STRANGELY COMPELLED TO",
     "\0BUY EVERY OTHER MODULE WRITTEN BY RANDALL R. SPANGLER AND SOLD BY ANNEX!!!...."
};

                                   /* a line for one class: setting, name  */
#define SETLINE(line) {62,line,16,10,FECHOICE,NULL,NULL,setting_names[0],0,sizeof(setting_names[0]),3}
#define NAMLINE(line) {3,line,56,10,FETEXT,NULL,NULL,NULL,FEFIXED,NAMEROOM}

struct fefield settings_fields[2*NSETTING+6]={
     {26,3,3,10,FEYESNO},
     {26,4,3,10,FEYESNO},
     {76,3,3,10,FEYESNO},
     {76,4,3,10,FEYESNO},
     SETLINE(7),SETLINE(8),SETLINE(9),SETLINE(10),SETLINE(11),SETLINE(12),SETLINE(13),
     SETLINE(14),SETLINE(15),SETLINE(16),SETLINE(17),SETLINE(18),SETLINE(19),SETLINE(20),
     NAMLINE(7),NAMLINE(8),NAMLINE(9),NAMLINE(10),NAMLINE(11),NAMLINE(12),NAMLINE(13),
     NAMLINE(14),NAMLINE(15),NAMLINE(16),NAMLINE(17),NAMLINE(18),NAMLINE(19),NAMLINE(20),
     {2,22,78,63,FETIPS,NULL,NULL,settings_tips[0],0,79},
     {1,24,78,140,FEERROR}
};

struct fesession settings_session={          /* the settings editor        */
     0,settings_fields,2*NSETTING+6,0,0L,47,&acts_mb,UEDBACKG,
     settings_event,settings_done,settings_key,-1,-1
};

int pc_colors[16]={                /* ANSI colors as screen attributes     */
     0,8,12,10,14,9,13,11,15,4,2,6,1,5,3,7
};

/* Used by ANXACT.C. */
void
scramble(
unsigned long *number)
{
     *number=*number/ACTSTEP;
}

/***************************************************************************
 *   The class editor                                                      *
 ***************************************************************************/

int
edit_class(                        /* 1=started                            */
char *name)
{
     struct class *cls;
     int i;

     if (nofedit) {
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
     i=(*FeditStart)(&class_session);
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
void
class_done(
int save)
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

/* Called by FEdit. */
int
class_event(
int field,
int why)
{
     if (why == FEHELP) {
          setmbk(acts_mb);
          prfmsg(CEFEDHLP);
          if (class_help_msgs[field] >= 0) {
               prfmsg(class_help_msgs[field]);
          }
          outprf(usrnum);
          rstmbk();
          return(FEPAUSE);
     }
     return(FEOK);
}

/***************************************************************************
 *   The action editor                                                     *
 ***************************************************************************/

int
edit_action(                       /* 1=started                            */
char *name)
{
     int i;

     if (nofedit) {
          prfmsg(AEDDISAB);
          return(0);
     }
     if (acted.edited >= 0) {
          prfmsg(AEDINUSE);
          return(0);
     }
     if (find_action(name,0)) {
          setbtv(acts_db);
          geqbtv(rec,actions[found].name,0);
          rstbtv();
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
          stzcpy(acted.class_names[i],classes[i].name,NAMESIZ-1);
     }
     acted.class=actions[found].class;
     action_fields[1].highest=nclasses;
     if (rec->self >= 0) {
          stzcpy(acted.self,rec->text+rec->self,80);
     }
     else {
          acted.self[0]='\0';
     }
     if (rec->simple >= 0) {
          stzcpy(acted.simple,rec->text+rec->simple,160);
     }
     else {
          acted.simple[0]='\0';
     }
     if (rec->withtext >= 0) {
          stzcpy(acted.withtext,rec->text+rec->withtext,160);
     }
     else {
          acted.withtext[0]='\0';
     }
     if (rec->withuser >= 0) {
          stzcpy(acted.withuser,rec->text+rec->withuser,160);
     }
     else {
          acted.withuser[0]='\0';
     }
     if (rec->withboth >= 0) {
          stzcpy(acted.withboth,rec->text+rec->withboth,160);
     }
     else {
          acted.withboth[0]='\0';
     }
     i=(*FeditStart)(&action_session);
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
void
action_done(
int save)
{
     int length;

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

/* Called by FEdit. */
int
action_event(
int field,
int why)
{
     if (why == FEHELP) {
          setmbk(acts_mb);
          prfmsg(AEFEDHLP);
          if (action_help_msgs[field] >= 0) {
               prfmsg(action_help_msgs[field]);
          }
          outprf(usrnum);
          rstmbk();
          return(FEPAUSE);
     }
     if (why == FEKEY) {
          setmbk(acts_mb);
          switch (acted.ctrlkey) {
          case CTRLD:
               prfmsg(AEHACODE);
               break;
          case CTRLK:
               prfmsg(AEHCCODE);
               break;
          case CTRLP:              /* show what it looks like              */
               prfmsg(AEPRVSTA);
               outprf(usrnum);
               (*FeditGetField)(usrnum,0,rec->name);
               (*FeditGetField)(usrnum,4,rec->text);
               rec->simple=(rec->text[0] != '\0' ? 0 : -1);
               (*FeditGetField)(usrnum,6,rec->text+160);
               rec->withtext=(rec->text[160] != '\0' ? 160 : -1);
               (*FeditGetField)(usrnum,8,rec->text+320);
               rec->withuser=(rec->text[320] != '\0' ? 320 : -1);
               (*FeditGetField)(usrnum,10,rec->text+480);
               rec->withboth=(rec->text[480] != '\0' ? 480 : -1);
               globally=FALSE;
               action_help();
               break;
          }
          outprf(usrnum);
          rstmbk();
          return(FEPAUSE);
     }
     return(FEOK);
}

/* Control keys. */
int
action_key(
int chan,
int field,
char key)
{
     switch (key) {
     case CTRLD:
     case CTRLK:
     case CTRLP:
          acted.ctrlkey=key;
          return(-1);
     }
     return(key);
}

/***************************************************************************
 *   Changes of the data base                                              *
 ***************************************************************************/

int
delete_action(
char *name)
{
     int i;

     if (!find_action(name,0)) {
          prfmsg(DELNOFND,name);
          return(0);
     }
     prfmsg(DELACTN,name);
     setbtv(acts_db);
     if (acqbtv(NULL,name,0)) {
          delbtv();
     }
     rstbtv();
     for (i=found+1 ; i < nactions ; i++) {
          movmem(&actions[i],&actions[i]-1,sizeof(struct action));
     }
     nactions--;
     return(1);
}

/* The one in rec. */
int
insert_action(void)
{
     int i;
     int n;
     int j;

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
     setbtv(acts_db);
     if (acqbtv(NULL,rec->name,0)) {
          updbtv(rec);
     }
     else {
          insbtv(rec);
     }
     rstbtv();
     return(1);
}

/* The one in rec. */
int
update_action(void)
{
     int i;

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
     setbtv(acts_db);
     if (!acqbtv(NULL,rec->name,0)) {
          prfmsg(UPDNOBTV,rec->name);
          rstbtv();
          return(0);
     }
     updbtv(rec);
     rstbtv();
     return(1);
}

/* Insert or update an action class in the database. */
int
put_class(
int number)
{
     if (number == nclasses) {
          nclasses++;
     }
     setmem(rec,sizeof(struct record),0);
     memcpy(rec,&classes[number],sizeof(struct class));
     setbtv(acts_db);
     if (acqbtv(NULL,rec,0)) {
          updbtv(rec);
     }
     else {
          insbtv(rec);
     }
     rstbtv();
     return(1);
}

/***************************************************************************
 *   The settings editor                                                   *
 ***************************************************************************/

int
edit_settings(void)                /* 1=started                            */
{
     struct settings *set;
     struct player *plr;
     int i;
     int n;

     plr=&players[usrnum];
     if (nofedit) {
          prfmsg(UEDDISAB);
          outprf(usrnum);
          return(0);
     }
     set=players[usrnum].editor=(struct settings *)alczer(sizeof(struct settings));
     memcpy(set->fields,settings_fields,sizeof(settings_fields));
     memcpy(&set->session,&settings_session,sizeof(struct fesession));
     set->session.fields=set->fields;
     set->fields[0].dest=&set->local;
     set->fields[1].dest=&set->global;
     set->fields[2].dest=&set->gsecret;
     set->fields[3].dest=&set->others;
     for (i=0 ; i < NSETTING ; i++) {
          set->fields[4+i].dest=&set->setting[i];
          set->fields[4+NSETTING+i].dest=set->name[i];
     }
     set->local=ISSET(LOCAL);
     set->global=ISSET(GLOBAL);
     set->gsecret=ISSET(GSECRET);
     set->others=1-ISSET(NOOTHERS);
     for (i=0,n=0 ; i < nclasses && n < NSETTING ; i++) {
          if (plr->allowed&(1L<<i) && !(plr->unseen&(1L<<i))) {
               sprintf(set->name[n],"%-15s  %s",classes[i].name,classes[i].desc);
               set->class[n]=i;
               if (plr->nouse&(1<<i)) {
                    set->setting[n]=DONTUSE;
               }
               else if (plr->secret&(1<<i)) {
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
          set->fields[4+n].flags|=FEFIXED|FEHIDDEN;
          set->fields[4+NSETTING+n].flags|=FEFIXED|FEHIDDEN;
          set->class[n]=-1;
     }
     set->state=usrptr->state;
     set->substt=usrptr->substt;
     i=(*FeditStart)(&set->session);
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
void
settings_done(
int save)
{
     struct settings *set;
     struct player *plr;
     int i;
     long bit;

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
          if (1-set->others) {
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

/* Called by FEdit. */
int
settings_event(
int field,
int why)
{
     struct settings *set;
     int class;

     set=players[usrnum].editor;
     if (why == FEHELP) {
          setmbk(acts_mb);
          prfmsg(UEDHELP);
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
          outprf(usrnum);
          rstmbk();
          return(FEPAUSE);
     }
     if (why == FEKEY) {
          switch (set->key) {
          case CTRLA+'@':          /* the actions of this class            */
               if (field >= 4 && field <= 3+NSETTING) {
                    class=set->class[field-4];
                    prf("\x1b[0m\x1b[2J");
                    list_actions(classes[class].name,NULL,0);
                    return(FEPAUSE);
               }
               break;
          }
     }
     return(FEOK);
}

/* Control keys. */
int
settings_key(
int chan,
int field,
char key)
{
     switch (key) {
     case CTRLA:
          players[chan].editor->key=key+'@';
          return(-1);
     }
     return(key);
}

/***************************************************************************
 *   The module                                                            *
 ***************************************************************************/

#define anxversion__me anxversion__anxhacts

ANXPRODVERSION("HOTELeconference Actions","1.09")

/* Read the options, at any time. */
void EXPORT
reload__anxhacts(void)
{
     static int loaded=FALSE;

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
void EXPORT
init__anxhacts(void)
{
     long events=HOTINPUT|HOTEXIT;
     int i;

     anxLoaderInit();
     checkbbs("ANXHACTS.DLL");
     stzcpy(acts_module.descrp,gmdnam("ANXHACTS.MDF"),MNMSIZ);
     register_module(&acts_module);
     dclvda(sizeof(struct record));
     dclvda(4096);
     rec=(struct record *)alczer(sizeof(struct record));
     acts_mb=opnmsg("anxhacts.mcv");
     acts_db=opnbtv("anxhacts.dat",sizeof(struct record));
     actchecked=activated=TRUE;    /* needs no code                        */
     reload__anxhacts();
     max_actions=numopt(MAXACTNS,1,1927);
     hotel_there=HotelInitialize();
     if (hotel_there) {
          acts_handle=(*HotelAddHook)(stgopt(ACTRTYPE),events,acts_hook,"Actions 1.09");
          if (!acts_handle) {
               catastro("ACTIONS COULDN'T HOOK HOTELECONFERENCE");
          }
     }
     classes=(struct class *)alczer(MAXCLASS*sizeof(struct class));
     actions=(struct action *)alczer(max_actions*sizeof(struct action));
     players=(struct player *)alczer(nterms*sizeof(struct player));
     load_actions();
     acted.edited=-1;
     class_edited=-1;
     (*anxRegisterTextvar)(anxstgopt(TVARPRFX),var_prefix);
     (*anxRegisterTextvar)(anxstgopt(TVARACMD),var_action);
     (*anxHookVoid)(conhdl,acts_access);
     (*anxHookVoid)(dschdl,acts_hangup);
     if (!fedit_link()) {
          shocst("WARNING: actions editor","(FEdit may be missing or the wrong version)");
     }
     if (prefix != '\0') {
          (*anxRegisterGlobalFix)(acts_global,numopt(GLOBPRIO,1,1000));
          shocst("HOTELeconference actions 1.09","(%d actions, prefix '%c', compiled w. Hotel1.09 & WG & BC4.5)",nactions,prefix);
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
          shocst("HOTELeconference actions 1.09","(%d actions, no globals, compiled w. Hotel1.09 & WG & BC4.5)",nactions);
     }
}

/* What may the current user do? */
void
acts_access(void)
{
                                   /* Original: not used                   */
     static char demo[]="(only works for users with MASTER key)";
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
int
acts_logon(void)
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
void
acts_hangup(void)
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
void
acts_finish(void)
{
     clsmsg(acts_mb);
     clsbtv(acts_db);
}

/* Text variable: prefix of the globals. */
char *
var_prefix(void)
{
     static char disabled[]="(disabled)";
     static char text[]="?";

     text[0]=prefix;
     return(prefix != '\0' ? text : disabled);
}

/* The global ACTION command. */
char *
var_action(void)
{
     static char disabled[]="(disabled)";
     static char text[]="?ACTION";

     text[0]=prefix;
     return(prefix != '\0' ? text : disabled);
}

/* Commands typed anywhere on the BBS. */
int
acts_global(void)
{
     char *cp;

     if (margc == 0 || *margv[0] != prefix) {
          return(0);
     }
     globally=TRUE;
     if (usrptr->class < ACTUSR) {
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

char *
text_color(                        /* "R", "R/b", "R//b": ANSI sequence    */
char *code)
{
     int fore;
     int back;
     int blink;
     char *cp;
     int saved;
     char letters[16]="krgybmcwKRGYBMCW";

     blink=0;
     cp=code;
     for (fore=0 ; fore < 16 ; fore++) {
          if (letters[fore] == *cp) {
               break;
          }
     }
     if (*cp == 'n') {             /* any color                            */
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
void
load_actions(void)
{
     int n=0;
     int i;

     setbtv(acts_db);
     if (!qlobtv(0)) {
          n=usrnum;
          usrnum=-1;
          shocst("No actions in anxhacts.dat!","(hope that's ok)");
          usrnum=n;
          nactions=0;
          return;
     }
     do {
          gcrbtvl(rec,0,0);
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
     } while (qnxbtv());
     nactions=n;
}

/* Sets found. */
int
find_action(
char *name,
int check)                         /*   only those the user may use        */
{
     int low;
     int high;
     long usable;
     int middle;
     int rc;

     low=0;
     high=nactions;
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
               usable=players[usrnum].allowed;
               usable&=(globally ? global_classes : players[usrnum].here);
               usable&=~players[usrnum].nouse;
               usable&=~players[usrnum].unseen;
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
void
text_variable(
char *name,
int view,                          /*   0=for the user, 1=target, 2=others */
int help)                          /*   in a help text                     */
{
     static char nothing[]="";
     static char newline[]="\r";
     static char ansi[]="\x1b[";
     static char letter[]="A";
     static char yourtext[]="your text";
     static char error[]="[ERROR]";
     static char fileerror[]="[FILE ERROR]";
     FILE *fp;
     char *cp;
     int n;                        /*   who is meant; also a length        */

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
     if (cp == NULL && isdigit(*name)) {
          n=atol(name);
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
void
show_text(
int view,
int help)
{
     char *cp;
     char *name;
     int inside=FALSE;
     int who;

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
void
action_help(void)
{
     char name[NAMESIZ+2];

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

int
global_users(void)                 /* take out those who can't be reached  */
{
     long *targets;
     long *users;
     int i;

     targets=(long *)(*HotelGetFindMask)();
     users=(long *)(*HotelGetOutputMask)();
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
          if (user[i].flags&NOINJO) {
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
void
other_users(void)
{
     long *targets;
     long *users;
     int i;

     targets=(long *)(*HotelGetFindMask)();
     users=(long *)(*HotelGetOutputMask)();
     memcpy(all_users,users,USRMASKSIZ);
     for (i=0 ; i < nterms ; i++) {
          if (players[i].flags&NOOTHERS) {
               TAKEOUT(targets,i);
               TAKEOUT(users,i);
          }
     }
}

/* Those who don't want this class. */
int
class_users(
int complain)                      /*   is anybody left?                   */
{
     long *targets;
     long *users;
     long bit;
     int i;

     targets=(long *)(*HotelGetFindMask)();
     users=(long *)(*HotelGetOutputMask)();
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
int
do_action(void)
{
     struct player *plr=&players[usrnum];
     char nobody[]="";
     char *who;
     int needuser=FALSE;
     int tryglobal=FALSE;
     int how;
     int n;
     int failed;

     setmbk(acts_mb);
     setbtv(acts_db);
     geqbtv(rec,actions[found].name,0);
     rstbtv();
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
               who=(margc < 3 ? nobody : margv[2]);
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
     (*HotelSetFindMask)(0,NULL,globally ? 0 : 2);
     rest=(*HotelFindUsers)(who,how);
     if (needuser && rest == NULL && tryglobal) {
          prfmsg(CONVGLOB);        /* nobody here: try it globally         */
          outprf(usrnum);
          globally=TRUE;
          how&=~64;
          (*HotelSetFindMask)(0,NULL,globally ? 0 : 2);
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
     if (secretly > 0 && rest == who) {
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
void
list_actions(
char *class,                       /* only of this class, or NULL          */
char *match,                       /* only those that begin so, or NULL    */
int usable)                        /* only those the user can use          */
{
     static char shown[MAXCLASS];  /*   0=no, 1=disabled, 2=yes            */
     static char text[40];
     int count=0;
     long here;
     int color;
     char nothing[]="";
     char *cp;
     int i;
     int c;
     int n=0;

     setmbk(acts_mb);
     for (i=0 ; i < nclasses ; i++) {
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
     for (i=0 ; i < nclasses ; i++) {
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
     for (i=0 ; i < nactions ; i++) {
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
               strcpy(vdatmp,getmsg(ALSTLSTA));
               color=-1;
          }
          if (classes[c].color != color) {
               color=classes[c].color;
               cp=HotelAnsiColor(color);
          }
          else {
               cp=nothing;
          }
          sprintf(text,getmsg(ALSTLACT),cp,actions[i].name);
          strcat(vdatmp,text);
          n++;
          if (n%per_line == 0) {
               strcat(vdatmp,getmsg(ALSTLEND));
               prf("%s",vdatmp);
               outprf(usrnum);
          }
     }
     if (n%per_line != 0) {
          while (n%per_line != 0) {
               strcat(vdatmp,getmsg(ALSTLPAD));
               n++;
          }
          strcat(vdatmp,getmsg(ALSTLEND));
          prf("%s",vdatmp);
     }
     prfmsg(ALSTTAIL);
     rstmbk();
}

/***************************************************************************
 *   Settings of the users                                                 *
 ***************************************************************************/

void
room_classes(void)                 /* what works in the room of the user   */
{
     struct player *plr;
     int i;

     plr=&players[usrnum];
     plr->here=0;
     for (i=0 ; i < nclasses ; i++) {
          if (!(*HotelRoomHasType)(0,classes[i].nottype)
           && (*HotelRoomHasType)(0,classes[i].type)) {
               plr->here|=1L<<i;
          }
     }
}

/* The classes have changed. */
void
all_rooms(void)
{
     int saved;
     int i;

     saved=usrnum;
     for (i=0 ; i < nterms ; i++) {
          curusr(i);
          if (usrptr->class >= ACTUSR) {
               get_settings();
               room_classes();
          }
     }
     curusr(saved);
}

/* Read the caller's action preferences from the Hotel environment. */
void
get_settings(void)
{
     struct player *plr;
     char *cp;
     int i;

     plr=&players[usrnum];
     cp=(*HotelGetEnv)(usaptr->userid,flags_entry,"0");
     plr->flags=atol(cp);
     if (plr->flags == 0) {
          plr->flags=default_flags;
     }
     plr->nouse=0;
     cp=(*HotelGetEnv)(usaptr->userid,nouse_entry,default_nouse);
     for (i=0 ; i < nclasses ; i++) {
          if ((*HotelTypeInList)(classes[i].name,cp)) {
               plr->nouse|=1L<<i;
          }
     }
     plr->secret=0;
     cp=(*HotelGetEnv)(usaptr->userid,secret_entry,default_secret);
     for (i=0 ; i < nclasses ; i++) {
          if ((*HotelTypeInList)(classes[i].name,cp)) {
               plr->secret|=1L<<i;
          }
     }
     plr->allowed=0;
     plr->unseen=0;
     for (i=0 ; i < nclasses ; i++) {
          if (haskey(classes[i].key)) {
               plr->allowed|=1L<<i;
          }
          if (!haskey(classes[i].seekey)) {
               plr->unseen|=1L<<i;
          }
     }
}

/* Persist the caller's action settings through the Hotel environment. */
void
put_settings(void)
{
     struct player *plr;
     char text[8];
     int i;

     plr=&players[usrnum];
     sprintf(text,"%d",plr->flags);
     (*HotelPutEnv)(usaptr->userid,flags_entry,text);
     setmem(vdatmp,vdasiz,0);
     for (i=0 ; i < nclasses ; i++) {
          if ((1L<<i)&plr->nouse) {
               strcat(vdatmp,&classes[i].mark);
          }
     }
     (*HotelPutEnv)(usaptr->userid,nouse_entry,vdatmp+1);
     setmem(vdatmp,vdasiz,0);
     for (i=0 ; i < nclasses ; i++) {
          if ((1L<<i)&plr->secret) {
               strcat(vdatmp,&classes[i].mark);
          }
     }
     (*HotelPutEnv)(usaptr->userid,secret_entry,vdatmp+1);
}

/* All, not used, secretly, publicly. */
void
show_classes(void)
{
     int i;

     setmem(vdatmp,vdasiz,0);
     for (i=0 ; i < nclasses ; i++) {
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
void
set_class(
int nouse,
int secret)
{
     int i;

     if (margc == 2) {
          show_classes();
          return;
     }
     for (i=0 ; i < nclasses ; i++) {
          if (sameto(margv[2],classes[i].name)) {
               break;
          }
     }
     if (i < nclasses) {
          strcpy(margv[2],classes[i].name);
     }
     if (i == nclasses) {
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
void
delete_class(void)
{
     int i;
     int n;

     for (i=0 ; i < nclasses ; i++) {
          if (sameto(margv[2],classes[i].name)) {
               break;
          }
     }
     if (i == nclasses) {
          prfmsg(DELCLNOC,margv[2]);
          return;
     }
     prfmsg(DELCLBEG,classes[i].name);
     outprf(usrnum);
     clrprf();
     for (n=0 ; n < nactions ; n++) {
          if (i == actions[n].class) {
               delete_action(actions[n].name);
               n--;
          }
     }
     setbtv(acts_db);
     if (acqbtv(NULL,&classes[i],0)) {
          delbtv();
     }
     rstbtv();
     classes[i].nottype[0]='\0';
     strcpy(classes[i].desc,"(deleted)");
     classes[i].color=0;
     all_rooms();
     prfmsg(DELCLEND);
}

                                   /* change a setting, show what it is now */
#define TOGGLE(flag,yes,no) \
     players[usrnum].flags^=flag; \
     prfmsg(players[usrnum].flags&flag ? yes : no); \
     prfmsg(globally ? SETTGHLP : SETTLHLP); \
     put_settings(); \
     return(1);

/* The ACTION command. */
int
acts_command(void)
{
     char *cp;
     int flags;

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
int
acts_help(
unsigned what,                     /*   1=in general, 2=types of rooms     */
int arg,
char *topic)
{
     int i;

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
int
acts_hook(
long event,
int arg,
char *text)
{
     int rc;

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
void EXPORT
hacts_end_funcs(void)
{
}
