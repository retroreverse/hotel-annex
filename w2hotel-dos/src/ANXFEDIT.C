/***************************************************************************
 *                                                                         *
 *   ANXFEDIT.C                                                            *
 *                                                                         *
 *   Annex FEdit! 1.18 for Worldgroup DOS, 5 August 1996, by               *
 *   annex.com, Inc. (Randall R. Spangler).                                *
 *                                                                         *
 *   Full-screen editor that other modules use: one screen with fields.    *
 *                                                                         *
 *   Rebuilt from ANXFEDIT.DLL: the names of the exported functions are    *
 *   the original ones, those of the messages come from ANXFEDIT.MSG, the  *
 *   others and the comments are ours.                                     *
 *                                                                         *
 ***************************************************************************/

#include "gcomm.h"
#include "majorbbs.h"
#include "fedit.h"
#include "anxaddon.h"
#include "anxkey.h"
#include "anxfedit.h"

#define FEDITVER  0x118            /* version of the interface             */

struct feuser {                    /* for every user                       */
     struct fesession *session;    /*   NULL=not in the editor             */
     char *buffer;                 /*   old text, and those of the fields  */
     int curx;
     int cury;
     int field;                    /*   where the cursor is                */
     int next;                     /*     and where it shall go, -1=stays  */
     int pos;                      /*   in the field; or number of choice  */
     int key;                      /*   that is to be handled              */
     long shown[2];                /*   fields that must be shown again    */
     int flags;
     char keystate;
};
#define OLDINJO   0x0001           /*   flags: other user's flags before   */
#define OLDGLOB   0x0002
#define LOCKED    0x0010           /*     keyboard is locked               */
#define BUSY      0x0020           /*     one field per buffer is shown    */
#define CHANGED   0x0040           /*     the text has been changed        */
#define MOVED     0x0080           /*     the field is a new one           */

#define TEMPLATE  1                /* states: showing the template         */
#define REDRAW    3                /*   to do in the next cycle: show all  */
#define CHECKIT   4                /*     check the field, then the key    */
#define FINDUSER  5                /*     look for a user                  */
#define HELP      6
#define ANYKEY    7                /*   waits for a key after the help     */
#define EDITING   8
#define SAVE      9                /*   to do in the next cycle            */
#define QUIT      10
#define CTRLKEY   11

#define CTRL(c)   ((c)-'@')
#define LASTCOL   80

                                   /* bits of a user's fields              */
#define SHOWIT(usr,n) (usr)->shown[(n)/32]|=1L<<((n)%32)
#define SHOWN(usr,n) (usr)->shown[(n)/32]&=~(1L<<((n)%32))
#define MUSTSHOW(usr,n) ((usr)->shown[(n)/32]&(1L<<((n)%32)))

#define LOCK(chan) \
     if (!(users[chan].flags&LOCKED)) { \
          btulok(chan,1); \
          users[chan].flags|=LOCKED; \
     }
#define UNLOCK(chan) \
     if (users[chan].flags&LOCKED) { \
          btulok(chan,0); \
          users[chan].flags&=~LOCKED; \
     }
                                   /* do this in the next cycle            */
#define LATER(chan,state) \
     user[chan].substt=(state); \
     LOCK(chan) \
     chiinj(chan,CYCLE);

                                   /* text of a choice                     */
#define CHOICE(fld,n) ((fld)->choices+((n) >= 0 && (n) < (fld)->highest ? (n) : 0)*(int)(fld)->lowest)
                                   /* so many of them (none is all)        */
#define SPACES(n) (blanks+((n) > 0 ? LASTCOL-(n) : LASTCOL))
                                   /* color of the error message           */
#define ERRCOLOR(usr,c) \
     if ((usr)->session->errfield >= 0) { \
          (usr)->session->fields[(usr)->session->errfield].color=((usr)->session->fields[(usr)->session->errfield].color&0x70)|(c); \
     }

void EXPORT init__anxfedit(void);
int EXPORT feditstart(struct fesession *session);
int EXPORT feditfinish(int save);
int EXPORT feditgetfield(int chan,int field,void *dest);
int EXPORT feditsetfield(int chan,int field,void *source,int moveto);
int EXPORT feditupdatefield(int chan,int field,int moveto);
int EXPORT fedithidefield(int chan,int field,int hide);
int EXPORT feditredrawscreen(int chan);
int EXPORT feditactivefield(int chan);
int EXPORT anxversion__me(struct anxversion *answer);
int EXPORT anxrequest__me(int what,void *answer);
int EXPORT feditcheckversion(int version);
void EXPORT reload__anxfedit(void);
int EXPORT anxreload__me(int again);
int EXPORT anxunload__me(int forgood);
int fedit_input(void);
void fedit_status(void);
void fedit_hangup(void);
char fedit_key(int chan,int c);
void fedit_finish(void);
void show_template(char *text);
int mix_colors(int active,int color);
void fill_field(struct fefield *fld,void *source);
int check_field(void);
void find_user(void);

char dllversion[]="[[[DLLVERSION=1.18]]]";

struct module fedit_module={       /* module interface block               */
     "",                           /*   name used to refer to this module  */
     NULL,                         /*   user logon supplemental routine    */
     fedit_input,                  /*   input routine if selected          */
     fedit_status,                 /*   status-input routine if selected   */
     NULL,                         /*   "injoth" routine for this module   */
     NULL,                         /*   user logoff supplemental routine   */
     fedit_hangup,                 /*   hangup (lost carrier) routine      */
     NULL,                         /*   midnight cleanup routine           */
     NULL,                         /*   delete-account routine             */
     fedit_finish                  /*   finish-up (sys shutdown) routine   */
};

int blocked=FALSE;                 /* let nobody in                        */
int reloadable=TRUE;               /* no old modules use us                */
char nothing[]="";
char gotoxy[]="\x1b[%d;%dH";       /* ANSI: cursor to                      */
char keepcur[]="\x1b[s";           /*   remember where it is               */
char backcur[]="\x1b[u";           /*   and go back there                  */
char clrscr[]="\x1b[0m\x1b[2J\x1b[0m";
char curleft[]="\x1b[D";
char yesno[2][4]={"NO","YES"};
char userhint[]="Hit '?' to complete a partial username.";
unsigned long anxproductid=0L;     /* what the activation is for: nothing  */

int fedit_state;                   /* number of the module                 */
char blanks[LASTCOL+1];
FILE *fedit_mb;                    /* messages                             */
struct feuser *users;              /* every user                           */

void
scramble(                          /* used by ANXACT.C                     */
unsigned long *number)
{
}

int EXPORT
anxversion__me(                    /* what module is this?                 */
struct anxversion *answer)
{
     if (answer == NULL) {
          return(0);
     }
     stzcpy(answer->name,"Annex Field Editor",sizeof(answer->name));
     stzcpy(answer->version,"1.18",sizeof(answer->version));
     stzcpy(answer->date,__DATE__,sizeof(answer->date));
     stzcpy(answer->time,__TIME__,sizeof(answer->time));
     answer->bbs=WGVERSION;
     answer->compiler=__BORLANDC__;
     return(1);
}

int EXPORT
anxrequest__me(                    /* another module wants something       */
int what,
void *answer)
{
     int i;

     switch (what) {
     case ASKUSERS:
          setmem(answer,nterms*sizeof(int),0);
          for (i=0 ; i < nterms ; i++) {
               if (user[i].class >= SUPLON && user[i].state == fedit_state) {
                    ((int *)answer)[i]=4;
               }
          }
          return(ASKOK);
     case ASKBUSY:
          if (!reloadable) {
               return(ASKFAIL);
          }
          for (i=0 ; i < nterms ; i++) {
               if (user[i].class >= SUPLON && user[i].state == fedit_state) {
                    return(ASKNO);
               }
          }
          return(ASKOK);
     case ASKSTOP:
          blocked=TRUE;
          return(ASKOK);
     case ASKGO:
          blocked=FALSE;
     case ASKNOP:
          return(ASKOK);
     case ASKVERS:
          i=anxversion__me(answer);
          return(i ? ASKOK : ASKFAIL);
     default:
          return(ASKWHAT);
     }
}

int EXPORT
feditcheckversion(                 /* can we work for this version?  0=no  */
int version)
{
     if (version >= 0x110 && version <= 0x112) {
          reloadable=FALSE;
          return(FEDITVER);
     }
     if (version >= 0x113 && version <= 0x11F) {
          return(FEDITVER);
     }
     return(0);
}

void
free_options(void)                 /* (there are none)                     */
{
}

void EXPORT
reload__anxfedit(void)             /* read the options, at any time        */
{
     static int loaded=FALSE;

     setmbk(fedit_mb);
     if (loaded) {
          free_options();
     }
     else {
          loaded=TRUE;
     }
     rstmbk();
}

int EXPORT
anxreload__me(                     /* start, also when loaded again        */
int again)
{
     anxLoaderInit();
     checkbbs("ANXFEDIT.DLL");
     stzcpy(fedit_module.descrp,gmdnam("ANXFEDIT.MDF"),MNMSIZ);
     fedit_state=(*anxRegisterModule)(&fedit_module);
     fedit_mb=opnmsg("ANXFEDIT.MCV");
     reload__anxfedit();
     users=(struct feuser *)alczer(nterms*sizeof(struct feuser));
     setmem(blanks,LASTCOL,' ');
     blanks[LASTCOL]='\0';
     shocst("Annex FEdit! 1.18","(initialization successful, compiled with WG & BC4.5)");
     return(1);
}

void EXPORT
init__anxfedit(void)
{
     usrnum=-1;
     anxreload__me(0);
}

int EXPORT
anxunload__me(                     /* finish                               */
int forgood)
{
     free_options();
     free(users);
     clsmsg(fedit_mb);
     (*anxUnregisterModule)(&fedit_module);
     return(1);
}

void
fedit_finish(void)
{
     anxunload__me(0);
}

void
fedit_hangup(void)
{
     struct feuser *usr;

     usr=&users[usrnum];
     if (usr->buffer != NULL) {
          btuchi(usrnum,NULL);
          free(usr->buffer);
     }
     setmem(usr,sizeof(struct feuser),0);
}

int
fedit_input(void)
{
     return(1);
}

void
fedit_status(void)                 /* work that a key can't do by itself   */
{
     struct feuser *usr;
     char where[10];
     int i;

     usr=&users[usrnum];
     if (status == OUTMT) {
          switch (usrptr->substt) {
          case TEMPLATE:
               sprintf(where,gotoxy,usr->cury,usr->curx);
               chious(usrnum,where);
               for (i=0 ; i < usr->session->nfields ; i++) {
                    SHOWIT(usr,i);
               }
               usr->flags|=MOVED;
               usrptr->substt=EDITING;
               chious(usrnum,keepcur);
               break;
          case HELP:
          case CTRLKEY:
               btuxnf(usrnum,0,19);
               btupbc(usrnum,0);
               btulfd(usrnum,0);
               btuscr(usrnum,0);
               btutsw(usrnum,0);
               usrptr->substt=ANYKEY;
               UNLOCK(usrnum);
               break;
          }
          btuoes(usrnum,0);
     }
     else if (status == CYCLE) {
          switch (usrptr->substt) {
          case SAVE:
               if (feditfinish(1)) {
                    usrptr->substt=EDITING;
                    chious(usrnum,keepcur);
               }
               break;
          case QUIT:
               if (feditfinish(0)) {
                    usrptr->substt=EDITING;
                    chious(usrnum,keepcur);
               }
               break;
          case REDRAW:
               i=usr->session->msgnum;
               if (i >= 0) {
                    setmbk(*usr->session->template.mb);
                    show_template(getasc(i));
                    rstmbk();
               }
               else {
                    show_template(usr->session->template.text);
               }
               break;
          case HELP:
               i=FEOK;
               btulfd(usrnum,10);
               btuscr(usrnum,10);
               btutsw(usrnum,uacoff(usrnum)->scnwid);
               rstrxf();
               if (usr->session->fieldswitch != NULL) {
                    i=(*usr->session->fieldswitch)(usr->field,FEHELP);
               }
               if (usr->session == NULL) {
                    return;
               }
               if (i == FEPAUSE) {
                    btuoes(usrnum,1);
                    setmbk(fedit_mb);
                    prfmsg(ENDHELP);
                    outprf(usrnum);
                    rstmbk();
                    break;
               }
               btulfd(usrnum,0);
               btuscr(usrnum,0);
               btutsw(usrnum,0);
               btuxnf(usrnum,0,19);
               btupbc(usrnum,0);
               usrptr->substt=EDITING;
               chious(usrnum,keepcur);
               break;
          case CHECKIT:
               i=check_field();
               if (usr->session == NULL) {
                    return;
               }
               if (i) {
                    if (usr->flags&OLDINJO) {
                         chiout(usrnum,7);
                    }
                    usrptr->substt=EDITING;
               }
               else {
                    strcpy(usr->buffer,usr->session->fields[usr->field].text);
                    usr->flags&=~CHANGED;
                    usrptr->substt=EDITING;
                    fedit_key(usrnum,usr->key);
               }
               chious(usrnum,keepcur);
               break;
          case FINDUSER:
               find_user();
               usrptr->substt=EDITING;
               chious(usrnum,keepcur);
               break;
          case CTRLKEY:
               i=FEOK;
               btulfd(usrnum,10);
               btuscr(usrnum,10);
               btutsw(usrnum,uacoff(usrnum)->scnwid);
               if (usr->session->fieldswitch != NULL) {
                    i=(*usr->session->fieldswitch)(usr->field,FEKEY);
               }
               if (usr->session == NULL) {
                    return;
               }
               if (i == FEPAUSE) {
                    btuoes(usrnum,1);
                    setmbk(fedit_mb);
                    prfmsg(ENDHELP);
                    outprf(usrnum);
                    rstmbk();
               }
               else {
                    btulfd(usrnum,0);
                    btuscr(usrnum,0);
                    btutsw(usrnum,0);
                    if (usrptr->substt != REDRAW) {
                         usrptr->substt=EDITING;
                    }
                    chious(usrnum,keepcur);
               }
               break;
          default:
               dfsthn();
               break;
          }
     }
     else {
          dfsthn();
     }
}

void
show_stars(                        /* a password                           */
int chan,
char *text)
{
     while (*text++) {
          chiout(chan,'*');
     }
}

char
fedit_key(                         /* the GSBL calls this for every key    */
int chan,                          /*   and when nothing is left to send   */
int c)                             /*   (c=-1)                             */
{
     char where[10];
     struct feuser *usr;
     struct fefield *fld;
     int i;
     int j;

     usr=&users[chan];
     if (usr == NULL || usr->session == NULL || usr->session->fields == NULL) {
          return(0);
     }
     fld=&usr->session->fields[usr->field];
     if (c < 0) {
          if (user[chan].substt != EDITING) {
               return(0);
          }
          usr->flags&=~BUSY;
          if (usr->shown[0] || usr->shown[1]) {
               for (i=0 ; i < usr->session->nfields ; i++) {
                    if (MUSTSHOW(usr,i)) {
                         if (!feditupdatefield(chan,i,0)) {
                              return(0);
                         }
                    }
               }
          }
          else {
               UNLOCK(chan);
          }
          return(0);
     }
     if (user[chan].substt == ANYKEY) {
          c=CTRL('L');
     }
     if (c < 256) {
          c=decode_key(&usr->keystate,c);
          if (c == 0) {
               return(0);
          }
          if ((c&0xFF00) == 0x100) {
               c&=0xFF;
               fedit_key(chan,0x100);
          }
     }
     switch (c) {
     case CTRL('R'):
          LATER(chan,HELP);
          return(0);
     case CTRL('G'):
          LATER(chan,SAVE);
          return(0);
     case CTRL('O'):
          LATER(chan,QUIT);
          return(0);
     case CTRL('M'):
          if (!(usr->flags&LOCKED)) {
               if (!(usr->flags&CHANGED)) {
                    break;
               }
               usr->key=c;
               LATER(chan,CHECKIT);
               return(0);
          }
     case CTRL('I'):
     case KEYDOWN:
          if (usr->flags&CHANGED) {
               usr->key=c;
               LATER(chan,CHECKIT);
               return(0);
          }
          for (i=usr->field+1 ; i != usr->field ; i++) {
               if (i >= usr->session->nfields) {
                    if (usr->session->flags&FENOWRAP) {
                         return(0);
                    }
                    i=0;
               }
               if (!(usr->session->fields[i].flags&(FEFIXED|FEHIDDEN))) {
                    break;
               }
          }
          feditupdatefield(chan,i,1);
          return(0);
     case KEYUP:
          if (usr->flags&CHANGED) {
               usr->key=c;
               LATER(chan,CHECKIT);
               return(0);
          }
          for (i=usr->field-1 ; i != usr->field ; i--) {
               if (i < 0) {
                    if (usr->session->flags&FENOWRAP) {
                         return(0);
                    }
                    i=usr->session->nfields-1;
               }
               if (!(usr->session->fields[i].flags&(FEFIXED|FEHIDDEN))) {
                    break;
               }
          }
          feditupdatefield(chan,i,1);
          return(0);
     case CTRL('L'):
          feditredrawscreen(chan);
          return(0);
     }
     if (c > 0 && c <= CTRL('Z') && usr->session->keyhandler != NULL) {
          i=(*usr->session->keyhandler)(chan,usr->field,c);
          if (i == -1) {
               LATER(chan,CTRLKEY);
               return(0);
          }
          if (!i) {
               return(0);
          }
     }
     if (fld->type == FEYESNO || fld->type == FECHOICE) {
          for (i=0 ; i < fld->highest ; i++) {
               if (*CHOICE(fld,i) == toupper(c)) {
                    break;
               }
          }
          switch (c) {
          case ' ':
          case KEYRIGHT:
               i=(usr->pos+1)%fld->highest;
               break;
          case KEYLEFT:
               i=(usr->pos+fld->highest-1)%fld->highest;
               break;
          case KEYHOME:
               i=0;
               break;
          case KEYEND:
               i=fld->highest-1;
               break;
          }
          if (i < fld->highest) {
               usr->pos=i;
               stzcpy(fld->text,CHOICE(fld,i),fld->width+1);
               SHOWIT(usr,usr->field);
               usr->flags|=CHANGED;
               LOCK(chan);
               chious(chan,keepcur);
          }
          return(0);
     }
     if (fld->type == FELABEL) {
          return(0);
     }
     switch (c) {
     case KEYHOME:
          usr->pos=0;
          usr->curx=fld->locx;
          sprintf(where,gotoxy,usr->cury,usr->curx);
          chious(chan,where);
          break;
     case KEYEND:
          usr->pos=min(strlen(fld->text),fld->width-1);
          usr->curx=usr->pos+fld->locx;
          sprintf(where,gotoxy,usr->cury,usr->curx);
          chious(chan,where);
          break;
     case KEYRIGHT:
          i=min(usr->pos+1,min(strlen(fld->text),fld->width-1));
          if (usr->pos == i) {
               if (fld->flags&FEGOESON) {
                    usr->pos=0;
                    return(fedit_key(chan,KEYDOWN));
               }
          }
          else {
               usr->pos=i;
          }
          usr->curx=usr->pos+fld->locx;
          sprintf(where,gotoxy,usr->cury,usr->curx);
          chious(chan,where);
          break;
     case KEYLEFT:
          i=max(usr->pos-1,0);
          if (usr->pos == i) {
               if (fld->type == FEMORE) {
                    fedit_key(chan,KEYUP);
                    return(fedit_key(chan,KEYEND));
               }
          }
          else {
               usr->pos=i;
          }
          usr->curx=usr->pos+fld->locx;
          sprintf(where,gotoxy,usr->cury,usr->curx);
          chious(chan,where);
          break;
     case CTRL('H'):
          if (usr->pos == 0) {
               if (fld->type == FEMORE) {
                    fedit_key(chan,KEYUP);
                    return(fedit_key(chan,KEYEND));
               }
               return(0);
          }
          for (i=usr->pos-1 ; fld->text[i] != '\0' ; i++) {
               fld->text[i]=fld->text[i+1];
          }
          usr->pos--;
          usr->curx--;
          LOCK(chan);
          chiout(chan,8);
          chious(chan,keepcur);
          if (fld->flags&FESTARS) {
               show_stars(chan,fld->text+usr->pos);
          }
          else {
               chious(chan,fld->text+usr->pos);
          }
          chiout(chan,' ');
          chious(chan,backcur);
          usr->flags|=CHANGED;
          break;
     case 0x7F:
          for (i=usr->pos ; fld->text[i] != '\0' ; i++) {
               fld->text[i]=fld->text[i+1];
          }
          LOCK(chan);
          chious(chan,keepcur);
          if (fld->flags&FESTARS) {
               show_stars(chan,fld->text+usr->pos);
          }
          else {
               chious(chan,fld->text+usr->pos);
          }
          chiout(chan,' ');
          chious(chan,backcur);
          usr->flags|=CHANGED;
          break;
     case CTRL('F'):               /* insert a space                       */
          for (i=fld->width-1 ; i > usr->pos ; i--) {
               fld->text[i]=fld->text[i-1];
          }
          fld->text[fld->width]='\0';
          fld->text[usr->pos]=' ';
          LOCK(chan);
          chious(chan,keepcur);
          if (fld->flags&FESTARS) {
               show_stars(chan,fld->text+usr->pos);
          }
          else {
               chious(chan,fld->text+usr->pos);
          }
          chious(chan,backcur);
          usr->flags|=CHANGED;
          break;
     case CTRL('E'):               /* delete what is behind the cursor     */
          fld->text[usr->pos]='\0';
          LOCK(chan);
          chious(chan,keepcur);
          chious(chan,SPACES(fld->width-usr->pos));
          chious(chan,backcur);
          usr->flags|=CHANGED;
          break;
     case CTRL('Y'):               /* delete the line                      */
          i=usr->field;
          while (fld->flags&FEGOESON) {
               stzcpy(fld->text,fld[1].text,fld->width);
               i++;
               SHOWIT(usr,i);
               fld++;
          }
          usr->pos=0;
          *fld->text='\0';
          usr->flags|=CHANGED;
          feditupdatefield(chan,usr->field,1);
          break;
     case CTRL('J'):               /* join the next line to this one       */
          if (!fld->flags&FEGOESON) {        /* Original: never true       */
               return(0);
          }
          j=0;
          i=strlen(fld->text);
          while (fld[1].text[j] != '\0' && i < fld->width) {
               fld->text[i]=fld[1].text[j];
               j++;
               i++;
          }
          fld->text[i]='\0';
          chious(chan,keepcur);
          if (fld->flags&FESTARS) {
               show_stars(chan,fld->text+usr->pos);
          }
          else {
               chious(chan,fld->text+usr->pos);
          }
          chious(chan,backcur);
          fld++;
          for (i=0 ; fld->text[i+j] != '\0' ; i++) {
               fld->text[i]=fld->text[i+j];
          }
          fld->text[i]='\0';
          SHOWIT(usr,usr->field+1);
          if (i == 0) {
               i=usr->field+1;
               while (fld->flags&FEGOESON) {
                    stzcpy(fld->text,fld[1].text,fld->width);
                    i++;
                    SHOWIT(usr,i);
                    fld++;
               }
               *fld->text='\0';
          }
          usr->flags|=CHANGED;
          break;
     case CTRL('C'):               /* cut the line in two                  */
          if (!fld->flags&FEGOESON) {        /* Original: never true       */
               return(0);
          }
          for (i=usr->field+1 ; usr->session->fields[i].type == FEMORE ; i++) {
          }
          for (i-- ; i > usr->field+1 ; i--) {
               stzcpy(usr->session->fields[i].text,usr->session->fields[i-1].text,fld->width);
               SHOWIT(usr,i);
          }
          stzcpy(fld[1].text,fld->text+usr->pos,fld->width);
          SHOWIT(usr,i);
          return(fedit_key(chan,CTRL('E')));
     default:
          if (c < ' ' || c > '~') {
               return(0);
          }
          switch (fld->type) {
          case FETEXT:
          case FEMORE:
               if (fld->choices != NULL) {
                    c=fld->choices[c];
               }
               if (c == 0) {
                    return(0);
               }
               if (fld->flags&FEUPPER) {
                    c=toupper(c);
               }
               if (c == ' ' && fld->flags&FENOSPC) {
                    return(0);
               }
               break;
          case FEINT:
          case FELONG:
               if (c == '-' && usr->pos == 0 && fld->lowest < 0) {
                    break;
               }
               if (!isdigit(c)) {
                    return(0);
               }
               break;
          case FEUSER:
               if (!isuidc(c)) {
                    if (c == '<' || c == '?' || c == '>') {
                         usr->key=c;
                         LATER(chan,FINDUSER);
                    }
                    return(0);
               }
               break;
          }
          if (fld->text[usr->pos] == '\0') {
               fld->text[usr->pos+1]='\0';
          }
          fld->text[usr->pos++]=c;
          chiout(chan,fld->flags&FESTARS ? '*' : c);
          if (usr->pos == fld->width) {
               if (fld->flags&FEGOESON) {
                    usr->pos=0;
                    return(fedit_key(chan,KEYDOWN));
               }
               usr->pos--;
               chious(chan,curleft);
          }
          usr->flags|=CHANGED;
          break;
     }
     return(0);
}

void
show_template(                     /* start the screen                     */
char *text)
{
     LOCK(usrnum);
     prf(clrscr);
     usrptr->substt=TEMPLATE;
     btuoes(usrnum,1);
     btutsw(usrnum,0);
     prf(text);
     outprf(usrnum);
}

int EXPORT
feditstart(                        /* 0=ok, others=reason of the failure   */
struct fesession *session)
{
     struct feuser *usr;
     struct fefield *fld;
     int widest;
     int i;
     int first;
     int total;

     usr=&users[usrnum];
     widest=0;
     first=-1;
     if (blocked) {
          return(4);
     }
     if (session->nfields == 0) {
          shocst("FEdit couldn't start","(no fields)");
          return(1);
     }
     for (i=0 ; i < session->nfields ; i++) {
          fld=&session->fields[i];
          if (fld->type == FEERROR || fld->type == FETIPS || fld->type == FEMORE) {
               continue;
          }
          if (!goodptr(fld->dest)) {
               shocst("FEdit couldn't start","(missing/bad destination for field %d)",i);
               return(2);
          }
          if (first < 0 && !(fld->flags&(FEFIXED|FEHIDDEN))) {
               first=i;
          }
     }
     if (first < 0) {
          shocst("FEdit couldn't start","(no editable fields)");
          return(1);
     }
     for (i=session->start ; i < session->nfields ; i++) {
          fld=&session->fields[i];
          if (!(fld->flags&(FEFIXED|FEHIDDEN))) {
               continue;           /* Original: not break, so the loop     */
          }                        /*   always goes to the end             */
     }
     session->start=(session->nfields <= i ? first : i);
     if (!(usaptr->ansifl&ANSON)) {
          session->flags|=FENOANSI;
          if (!(session->flags&FEANYWAY)) {
               return(3);
          }
     }
     else {
          session->flags&=FENOANSI;          /* Original: not ~FENOANSI    */
     }
     usr->session=session;
     usr->field=usr->next=session->start;
     usr->flags=0;
     if (usrptr->flags&NOINJO) {
          usr->flags|=OLDINJO;
     }
     if (usrptr->flags&NOGLOB) {
          usr->flags|=OLDGLOB;
     }
     i=0;
     total=0;
     while (i < session->nfields) {
          widest=max(widest,session->fields[i].width+1);
          total+=session->fields[i].width+1;
          i++;
     }
     total+=widest;
     usr->buffer=alczer(total);
     i=0;
     total=widest;
     while (i < session->nfields) {
          session->fields[i].text=usr->buffer+total;
          total+=session->fields[i].width+1;
          i++;
     }
     for (i=0 ; i < session->nfields-1 ; i++) {
          fld=&session->fields[i];
          if (fld[1].type == FEMORE) {
               fld->flags|=FEGOESON;
          }
     }
     for (i=0 ; i < session->nfields ; i++) {
          fld=&session->fields[i];
          if (fld->type == FEMORE) {
               continue;
          }
          fill_field(fld,session->flags&FESOURCE ? fld->source : fld->dest);
          if (fld->type == FEERROR) {
               fld->flags|=FEFIXED;
               if (session->errfield < 0) {
                    session->errfield=i;
               }
          }
          if (fld->type == FETIPS) {
               fld->flags|=FEFIXED;
               if (session->tipfield < 0) {
                    session->tipfield=i;
               }
          }
     }
     setmbk(fedit_mb);
     prfmsg(EDSTART);
     outprf(usrnum);
     rstmbk();
     btuche(usrnum,1);
     btulfd(usrnum,0);
     btuscr(usrnum,0);
     btuech(usrnum,0);
     btucli(usrnum);
     btuxnf(usrnum,0,19);
     btupbc(usrnum,0);
     usrptr->flags|=NOINJO|NOGLOB;
     start_keys(&usr->keystate);
     usrptr->substt=REDRAW;
     btuinj(usrnum,CYCLE);
     usrptr->state=fedit_state;
     btuchi(usrnum,fedit_key);
     return(0);
}

int EXPORT
feditfinish(                       /* leave the editor; 0=done             */
int save)                          /*   and keep the new values?           */
{
     struct feuser *usr;
     int old;
     int i;

     usr=&users[usrnum];
     old=usr->field;
     if (usr->buffer == NULL) {
          return(1);
     }
     if (save) {
          for (i=0 ; i < usr->session->nfields ; i++) {
               if (usr->session->fields[i].flags&(FEFIXED|FEHIDDEN)) {
                    continue;
               }
               usr->field=i;
               if (check_field()) {
                    usr->field=old;
                    feditupdatefield(usrnum,i,1);
                    return(1);
               }
          }
          for (i=0 ; i < usr->session->nfields ; i++) {
               feditgetfield(usrnum,i,usr->session->fields[i].dest);
          }
     }
     usr->field=old;
     btuchi(usrnum,NULL);
     echon();
     btuche(usrnum,0);
     btulfd(usrnum,10);
     btuscr(usrnum,10);
     rstrxf();
     btutsw(usrnum,usaptr->scnwid);
     UNLOCK(usrnum);
     if (!(usr->flags&OLDINJO)) {
          usrptr->flags&=~NOINJO;
     }
     if (!(usr->flags&OLDGLOB)) {
          usrptr->flags&=~NOGLOB;
     }
     prf(clrscr);
     outprf(usrnum);
     setmbk(fedit_mb);
     prfmsg(EDFINISH);
     outprf(usrnum);
     rstmbk();
     (*usr->session->whendone)(save);
     free(usr->buffer);
     setmem(usr,sizeof(struct feuser),0);
     return(0);
}

int
mix_colors(                        /* color of the active field            */
int active,
int color)
{
     if (active&0x80) {
          color|=0x80;
     }
     if (active&0x08) {
          color|=0x08;
     }
     if (active&0x70) {
          color=(color&0x4F)|(active&0x70);
     }
     if (active&0x07) {
          color=(color&0xF8)|(active&0x07);
     }
     return(color);
}

int EXPORT
feditgetfield(                     /* get the value of a field; 0=ok       */
int chan,
int field,
void *dest)
{
     struct feuser *usr;
     struct fefield *fld;
     int room;
     int i;

     usr=&users[chan];
     fld=&usr->session->fields[field];
     if (dest != NULL && field >= 0 && field < usr->session->nfields && usr->buffer != NULL) {
          switch (fld->type) {
          case FEYESNO:
          case FECHOICE:
               for (i=0 ; i < fld->highest ; i++) {
                    if (*CHOICE(fld,i) == *fld->text) {
                         break;
                    }
               }
               *(int *)dest=(i < fld->highest ? i : -1);
               return(0);
          case FEINT:
               *(int *)dest=atol(fld->text);
               return(0);
          case FELONG:
               *(long *)dest=atol(fld->text);
               return(0);
          case FETEXT:
          case FEMORE:
          case FEUSER:
               stzcpy(dest,fld->text,fld->lowest);
               room=fld->lowest-strlen(dest)-1;
               while (fld->flags&FEGOESON && room > 0) {
                    fld++;
                    i=strlen(fld->text);
                    strncat(dest,fld->text,room);
                    room-=i;
               }
               return(0);
          }
     }
     return(1);
}

void
fill_field(                        /* the text for a value                 */
struct fefield *fld,
void *source)
{
     int left;

     if (source == NULL) {
          *fld->text='\0';
          return;
     }
     switch (fld->type) {
     case FEYESNO:
          fld->choices=yesno[0];
          fld->lowest=sizeof(yesno[0]);
          fld->highest=2;
          if (*(int *)source) {
               *(int *)source=1;
          }
     case FECHOICE:
          stzcpy(fld->text,CHOICE(fld,*(int *)source),fld->width+1);
          break;
     case FEINT:
          stzcpy(fld->text,l2as(*(int *)source),fld->width+1);
          break;
     case FELONG:
          stzcpy(fld->text,l2as(*(long *)source),fld->width+1);
          break;
     case FETEXT:
     case FEMORE:
     case FEUSER:
     case FEERROR:
     case FELABEL:
          left=strlen(source);
          do {
               stzcpy(fld->text,source,fld->width+1);
               if (fld->flags&FEUPPER) {
                    strupr(fld->text);
               }
               if (!(fld->flags&FEGOESON)) {
                    break;
               }
               source=(char *)source+fld->width;
               left-=fld->width;
               if (left < 0) {
                    source=nothing;
               }
               fld++;
          } while (fld->type == FEMORE);
          break;
     default:
          *fld->text='\0';
          break;
     }
}

int EXPORT
feditupdatefield(                  /* show a field again; 0=ok             */
int chan,
int field,
int moveto)                        /*   and make it the active one?        */
{
     struct feuser *usr;
     struct fefield *fld;
     struct fefield *line;
     int length;
     int i;
     char where[16];

     usr=&users[chan];
     fld=&usr->session->fields[field];
     if (fld->flags&FEHIDDEN) {
          SHOWN(usr,field);
          return(1);
     }
     if (field < 0 || field >= usr->session->nfields || usr->buffer == NULL) {
          return(1);
     }
     length=strlen(fld->text);
     if (length > fld->width) {
          return(1);
     }
     if (moveto) {
          usr->next=field;
     }
     if (usr->flags&BUSY) {
          SHOWIT(usr,field);
          return(0);
     }
     if (usr->next == field) {
          moveto=1;
          usr->next=-1;
     }
     if (moveto) {
          switch (fld->type) {
          case FEYESNO:
               usr->pos=(*fld->text == 'Y' ? 1 : 0);
               break;
          case FECHOICE:
               for (i=0 ; i < fld->highest ; i++) {
                    if (*CHOICE(fld,i) == *fld->text) {
                         break;
                    }
               }
               usr->pos=i;
               break;
          default:
               usr->pos=0;
               break;
          }
          if (usr->field != field) {
               SHOWIT(usr,usr->field);
               usr->flags|=MOVED;
               strcpy(usr->buffer,fld->text);
               usr->field=field;
          }
          if (usr->flags&MOVED) {
               i=usr->session->tipfield;
               if (i >= 0) {
                    line=&usr->session->fields[i];
                    stzcpy(line->text,line->choices+(int)line->lowest*field,line->width+1);
                    SHOWIT(usr,i);
               }
               i=usr->session->errfield;
               line=&usr->session->fields[i];
               if (i >= 0) {
                    if (fld->type == FEUSER) {
                         stzcpy(line->text,userhint,line->width+1);
                         ERRCOLOR(usr,0x0A);
                    }
                    else {
                         *line->text='\0';
                    }
                    SHOWIT(usr,i);
               }
               usr->flags&=~MOVED;
          }
     }
     else {
          chious(chan,keepcur);
     }
     sprintf(where,gotoxy,fld->locy,fld->locx);
     chious(chan,where);
     if (usr->field == field) {
          chious(chan,ibm2ans(mix_colors(usr->session->color,fld->color),where));
     }
     else {
          chious(chan,ibm2ans(fld->color,where));
     }
     if (fld->flags&FESTARS) {
          show_stars(chan,fld->text);
     }
     else {
          chious(chan,fld->text);
     }
     chious(chan,SPACES(fld->width-length));
     if (moveto) {
          usr->field=field;
          usr->curx=fld->locx;
          usr->cury=fld->locy;
          sprintf(where,gotoxy,usr->cury,usr->curx);
          chious(chan,where);
     }
     else {
          chious(chan,backcur);
          chious(chan,ibm2ans(mix_colors(usr->session->color,usr->session->fields[usr->field].color),where));
     }
     SHOWN(usr,field);
     usr->flags|=BUSY;
     return(0);
}

int EXPORT
feditsetfield(                     /* give a field a new value; 0=ok       */
int chan,
int field,
void *source,                      /*   NULL=its "source"                  */
int moveto)                        /*   -1=don't show it now               */
{
     struct feuser *usr;
     struct fefield *fld;
     int i;

     usr=&users[chan];
     fld=&usr->session->fields[field];
     if (field < 0 || field >= usr->session->nfields || usr->buffer == NULL) {
          return(1);
     }
     fill_field(fld,source != NULL ? source : fld->source);
     if (moveto < 0) {
          return(0);
     }
     for (i=field ; i < usr->session->nfields ; i++, fld++) {
          if (!fld->flags&FEGOESON) {        /* Original: never true       */
               break;
          }
          SHOWIT(usr,i);
     }
     return(feditupdatefield(chan,field,moveto));
}

int EXPORT
fedithidefield(                    /* hide a field, or show it; 0=ok       */
int chan,
int field,
int hide)
{
     struct feuser *usr;
     struct fefield *fld;

     usr=&users[chan];
     fld=&usr->session->fields[field];
     if (field < 0 || field >= usr->session->nfields || usr->buffer == NULL) {
          return(1);
     }
     if (hide && !(fld->flags&FEHIDDEN)) {
          fld->flags|=FEHIDDEN;
          feditredrawscreen(chan);
     }
     else if (!hide && fld->flags&FEHIDDEN) {
          fld->flags&=~FEHIDDEN;
          feditredrawscreen(chan);
     }
     return(0);
}

int EXPORT
feditredrawscreen(
int chan)
{
     LATER(chan,REDRAW);
     return(0);
}

int EXPORT
feditactivefield(
int chan)
{
     return(users[chan].field);
}

int
check_field(void)                  /* 0=the new value is good              */
{
     struct feuser *usr;
     struct fefield *fld;
     long value;
     int rc;

     usr=&users[usrnum];
     fld=&usr->session->fields[usr->field];
     if (fld->flags&FEMUST && *fld->text == '\0') {
          ERRCOLOR(usr,0x8C);
          feditsetfield(usrnum,usr->session->errfield,"You must fill in a value for this field.",0);
          return(1);
     }
     ERRCOLOR(usr,0x8C);
     feditsetfield(usrnum,usr->session->errfield,"",0);
     switch (fld->type) {
     case FEINT:
     case FELONG:
          value=atol(fld->text);
          if (value < fld->lowest || value > fld->highest) {
               sprintf(vdatmp,"Number must be between %ld and %ld.",fld->lowest,fld->highest);
               feditsetfield(usrnum,usr->session->errfield,vdatmp,0);
               return(1);
          }
          break;
     case FEUSER:
          if (*fld->text == '\0') {
               return(0);
          }
          setbtv(accbb);
          rc=qeqbtv(fld->text,0);
          if (rc) {
               strcpy(fld->text,accbb->key);
               rstbtv();
          }
          else {
               feditsetfield(usrnum,usr->session->errfield,"No such user exists.  Hit '?' for more info.",0);
               rstbtv();
               return(1);
          }
          break;
     }
     if (!(fld->flags&FECALL) || usr->session->fieldswitch == NULL) {
          return(0);
     }
     rc=(*usr->session->fieldswitch)(usr->field,FENEW);
     switch (rc) {
     case FEOK:
          return(0);
     case FEBAD:
          return(1);
     case FEDEFAULT:
          if (fld->source != NULL) {
               feditsetfield(usrnum,usr->field,fld->source,1);
               return(1);
          }
     case FECLEAR:
          *fld->text='\0';
          feditupdatefield(usrnum,usr->field,1);
          return(1);
     case FEUNDO:
          strcpy(fld->text,usr->buffer);
          feditupdatefield(usrnum,usr->field,1);
          return(1);
     case FERELOAD:
          feditsetfield(usrnum,usr->field,fld->dest,1);
          return(1);
     default:
          sprintf(vdatmp,"Error - fieldswitch() returned %d",rc);
          feditsetfield(usrnum,usr->session->errfield,vdatmp,0);
          return(1);
     }
}

void
find_user(void)                    /* complete a name, or go through them  */
{
     struct feuser *usr;
     struct fefield *fld;
     int rc;

     usr=&users[usrnum];
     fld=&usr->session->fields[usr->field];
     setbtv(accbb);
     if (usr->key == '<') {
          rc=qltbtv(fld->text,0);
          if (!rc) {
               ERRCOLOR(usr,0x0A);
               feditsetfield(usrnum,usr->session->errfield,"At first user.  Use the '>' key to list the next user.",0);
          }
     }
     else if (usr->key == '>') {
          rc=qgtbtv(fld->text,0);
          if (!rc) {
               ERRCOLOR(usr,0x0A);
               feditsetfield(usrnum,usr->session->errfield,"At last user.  Use the '<' key to list the previous user.",0);
          }
     }
     else {
          rc=qgebtv(fld->text,0);
          if (!rc) {
               rc=qlebtv(fld->text,0);
          }
     }
     if (rc) {
          strcpy(fld->text,accbb->key);
          SHOWIT(usr,usr->field);
          ERRCOLOR(usr,0x0A);
          feditsetfield(usrnum,usr->session->errfield,"Use the '<' or '>' keys to list the previous or next user.",0);
     }
     rstbtv();
}
