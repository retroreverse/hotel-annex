/***************************************************************************
 *                                                                         *
 *   ANXFED2.C                                                             *
 *                                                                         *
 *   Annex FEdit II 2.07 for Worldgroup NT, 12 June 1998, by               *
 *   annex.com, Inc. (Randall R. Spangler).                                *
 *                                                                         *
 *   Full-screen editor for the other Annex modules: they describe the     *
 *   fields of a screen (ANXFE2.H) and are told what the user does.        *
 *                                                                         *
 *   Rebuilt from ANXFED2.DLL: the names of the exported functions are     *
 *   the original ones, those of the messages come from ANXFED2.MSG, the   *
 *   others and the comments are ours.                                     *
 *                                                                         *
 ***************************************************************************/

#include "gcomm.h"
#include "majorbbs.h"
#include "gme.h"
#include "anxfed2.h"
#include "anxloalk.h"
#include "anxvers.h"
#include "anxfe2.h"
#include "anxkey.h"
#include "anxact.h"

#define CTL(letter) ((letter)-'@')

#define NKEYS     16               /* keys that wait                       */
#define TIPSIZ    256
#define LINSIZ    80

#define KEYIN     200              /* status: a key was pressed            */
#define MAXOUT    1000             /* wait until the output is shorter     */

struct editor {                    /* for every user                       */
     struct fe2session *session; /* Editor session supplied by the calling module. */
     INT nkeys;                    /*   keys that wait                     */
     INT keys[NKEYS]; /* Queue of pending terminal keystrokes. */
     INT lastkey; /* Most recently processed terminal key. */
     CHAR flags; /* Terminal editor state flags. */
     CHAR keystate[3];             /*   see ANXKEY.C                       */
};
#define INEDIT    1                /*   flags: we get the keys             */
#define NOINJOS   2                /*     had NOINJO before                */
#define BUSY      4                /*     output is not finished           */

#define EDITING   50               /* substates: waits for keys            */
#define REDRAWN   51               /*   a field was drawn again            */
#define PAUSED    52               /*   help: waits for any key            */
#define STARTED   99
#define DRAWBACK  100              /*   drew the background                */
#define DRAWALL   101              /*     and the fields                   */

                                   /* send something at once               */
#define SEND(what) prf what; outprf(usrnum); clrprf()
#define SENDOUT outprf(usrnum); clrprf()
#define COLOR(color) ibm2ans(color,colorbuf)

VOID EXPORT init__anxfed2(VOID);
INT EXPORT SessionShow(struct fe2session *session,INT field,SHORT help);
INT EXPORT SessionHide(struct fe2session *session,SHORT check);
INT EXPORT SessionExit(struct fe2session *session,SHORT save);
INT EXPORT SessionPadString(CHAR *text,INT field,SHORT pad);
VOID EXPORT draw_funcs(VOID);
VOID EXPORT char_funcs(VOID);
VOID EXPORT char_end(VOID);
SHORT EXPORT anxversion__me(struct anxversion *answer);
INT EXPORT anxrequest__me(INT what,VOID *answer);
VOID EXPORT reload__anxfed2(VOID);
SHORT EXPORT anxreload__me(SHORT again);
SHORT EXPORT anxunload__me(SHORT forgood);
VOID EXPORT session_funcs(VOID);
INT EXPORT CheckEditorVersion(INT version);
INT EXPORT SessionDrawField(INT field);
INT EXPORT SessionDrawError(CHAR *text);
INT EXPORT SessionActivateField(INT field);
SHORT EXPORT anxsentl__gpreport(FILE *fp);
VOID EXPORT end_funcs(VOID);
VOID draw_field(INT field);
INT goto_field(INT field);
GBOOL fed_input(VOID);
VOID fed_status(VOID);
VOID fed_hangup(VOID);
VOID fed_finish(VOID);

CHAR dllversion[]="[[[DLLVERSION=2.07]]]"; /* Embedded DLL version marker. */
ULONG anxproductid=0L;             /* what the activation is for: nothing  */
CHAR anxproduct[]=""; /* Product name exposed to the module loader. */

struct module fed_module={         /* module interface block               */
     "",                           /*   name used to refer to this module  */
     NULL,                         /*   user logon supplemental routine      */
     fed_input,                    /*   input routine if selected            */
     fed_status,                   /*   status-input routine if selected     */
     NULL,                         /*   "injoth" routine for this module     */
     NULL,                         /*   user logoff supplemental routine     */
     fed_hangup,                   /*   hangup (lost carrier) routine        */
     NULL,                         /*   midnight cleanup routine             */
     NULL,                         /*   delete-account routine               */
     fed_finish                    /*   finish-up (sys shutdown) routine     */
};

GBOOL pad_after_gpf=FALSE;         /* option GPDMPADD: not used            */
struct editor *editors=NULL;       /* every user                           */
CHAR clear_screen[]="\x1b[0m\x1b[2J"; /* Terminal sequence for clearing the display. */
CHAR save_cursor[]="\x1b[s"; /* Terminal sequence for saving the cursor position. */
CHAR restore_cursor[]="\x1b[u"; /* Terminal sequence for restoring the cursor position. */
CHAR goto_cursor[]="\x1b[%d;%dH"; /* Format string for positioning the terminal cursor. */
CHAR cursor_left[]="\x1b[D"; /* Terminal sequence for moving left. */
CHAR cursor_right[]="\x1b[C"; /* Terminal sequence for moving right. */
CHAR cursor_up[]="\x1b[A"; /* Terminal sequence for moving up. */
CHAR cursor_down[]="\x1b[B"; /* Terminal sequence for moving down. */
CHAR *yes_or_no[2]={"NO","YES"}; /* Labels for a two-choice boolean field. */
CHAR *menu_choices[3]={"EDIT","SAVE","QUIT"}; /* Labels for the editor's action menu. */
GBOOL refused=FALSE;               /* on the way back to a wrong field     */

GBOOL start_help;                  /* begin with the help                  */
HMCVFILE fed_mb;                   /* messages                             */
INT fed_state;                     /* number of the module                 */
struct editor *edptr;              /* the current user                     */
struct fe2session *sess;           /*   and his screen                     */
CHAR colorbuf[16];                 /* ANSI sequence of a color             */

/* No activation here: leaves the number. */
VOID
scramble(
ULONG *number)                     /*   as it is                           */
{
     *number=*number;
}

/* Call the module that uses the editor. */
INT
tell_module(
INT event,
INT field,
CHAR *data)
{
     INT rc;

     if (edptr->flags&INEDIT) {
          btuscr(usrnum,'\n');
     }
     rc=(*sess->callback)(event,field,data);
     if (edptr->flags&INEDIT) {
          btuscr(usrnum,'\0');
     }
     switch (event) {
     case 101:
     case FE2INFO:
     case FE2FINFO:
     case FE2GETTIP:
     case FE2GETHNT:
          return(rc);
     }
     if (event >= FE2LINE && event <= FE2LINE+9999) {
          return(rc);
     }
     switch (rc) {
     case FE2PAUSE:
          setmbk(fed_mb);
          prfmsg(EDPAUSE);
          SENDOUT;
          usrptr->substt=PAUSED;
          edptr->flags|=BUSY;
          btuoes(usrnum,1);
          break;
     case FE2HIDEIT:
          SessionHide(sess,0);
          break;
     case FE2QUITIT:
          SessionExit(sess,1);
          break;
     case FE2SAVEIT:
          SessionExit(sess,0);
          break;
     case FE2DRAW:
          sess->color^=0x7F;
          draw_field(sess->field);
          sess->color^=0x7F;
          edptr->flags|=BUSY;
          usrptr->substt=REDRAWN;
          btuoes(usrnum,1);
          break;
     }
     return(rc);
}

                                   /* where does this line have to end?    */
#define FINDBREAK(text,fld,end) \
     if (!((fld)->flags&FE2WORDS)) { \
          end=(fld)->width+1; \
     } \
     else if (strlen(text) <= (fld)->width) { \
          end=(fld)->width+1; \
     } \
     else { \
          for (end=(fld)->width ; end > 0 && !isspace(text[end]) ; end--) { \
          } \
          if (end == 0) { \
               end=(fld)->width+1; \
          } \
     }

                                   /* one line of the text to cp           */
#define COPYLINE(text,fld,end,i,cp) \
     for (i=0 ; i < (fld)->width && *text != '\0' ; i++) { \
          if (*text == '\r') { \
               text++; \
               end=i; \
          } \
          if (i < end) { \
               *cp++=*text++; \
          } \
          if (i == end-1 && *text != '\0') { \
               while (isspace(*text)) { \
                    text++; \
               } \
          } \
     } \
     *cp='\0';

/* Lines of the same length, for editing. */
VOID
pad_text(
CHAR *text,
struct fe2field *fld)
{
     CHAR *out;
     CHAR *cp;
     INT line;
     CHAR format[16];
     CHAR buffer[84];
     CHAR *from;
     INT end;
     INT i;

     from=text;
     out=vdatmp;
     sprintf(format,"%%-%ds",fld->width);
     for (line=0 ; line < fld->height ; line++) {
          cp=buffer;
          FINDBREAK(from,fld,end)
          SEND((goto_cursor,fld->locy+line,fld->locx));
          COPYLINE(from,fld,end,i,cp)
          sprintf(out,format,buffer);
          out+=fld->width;
     }
     *out='\0';
     stlcpy(from,vdatmp,fld->width*fld->height+1);
}

/* The opposite. */
VOID
unpad_text(
CHAR *text,
struct fe2field *fld)
{
     CHAR separator;
     INT line;
     CHAR *from;
     CHAR *out;
     INT end;
     INT i;

     from=text;
     out=vdatmp;
     separator=(fld->flags&FE2CRS ? '\r' : ' ');
     for (line=0 ; line < fld->height ; line++) {
          for (end=fld->width-1 ; end >= 0 && isspace(from[end]) ; end--) {
          }
          for (i=0 ; i <= end ; i++) {
               *out++=from[i];
          }
          *out++=separator;
          from+=fld->width;
     }
     *out='\0';
     for (i=strlen(vdatmp)-1 ; i >= 0 && vdatmp[i] == separator ; i--) {
          vdatmp[i]='\0';
     }
     stlcpy(text,vdatmp,fld->width*fld->height+1);
}

/* Get the lines of a list. */
GBOOL
scroll_list(
INT field,
INT direction)                     /*   1=next, -1=last, 0=around the choice*/
{
     CHAR *data;
     CHAR **lines;
     INT count;
     CHAR text[LINSIZ];
     struct fe2field *fld;
     INT i;
     INT step;

     fld=&sess->fields[field];
     data=fld->data;
     lines=fld->choices;
     count=0;
     if (direction > 0) {
          stlcpy(text,lines[fld->height-1],LINSIZ);
          if (text[0] == '\0') {
               return(0);
          }
          i=0;
          step=1;
     }
     else if (direction < 0) {
          stlcpy(text,lines[0],LINSIZ);
          step=-1;
          i=fld->height-1;
     }
     else {
          stlcpy(text,data,LINSIZ);
          step=1;
          i=0;
          if (tell_module(FE2FIRST,field,text) == 0) {
               count++;
               stlcpy(lines[i++],text,fld->width+1);
          }
          else {
               step=-1;
               i=fld->height-1;
          }
     }
     while (i >= 0 && i < fld->height) {
          if (tell_module(step > 0 ? FE2NEXT : FE2PREV,field,text) != 0) {
               break;
          }
          count++;
          stlcpy(lines[i],text,fld->width+1);
          i+=step;
     }
     if (count == 0) {
          return(0);
     }
     if (fld->height == count) {
          return(1);
     }
     if (step > 0) {
          for ( ; i < fld->height ; i++) {
               *lines[i]='\0';
          }
          return(1);
     }
     stlcpy(text,data,LINSIZ);     /* too few lines before: start with the */
     stlcpy(data,lines[i+1],fld->width+1);       /* first one              */
     scroll_list(field,0);
     stlcpy(data,text,LINSIZ);
     return(1);
}

/***************************************************************************
 *   Drawing                                                               *
 ***************************************************************************/

VOID EXPORT
draw_funcs(VOID)
{
}

/* Format text for the geometry and color of an editor field. */
VOID
draw_text(
INT field,
CHAR *text)
{
     struct fe2field *fld; /* Field supplying the output layout and colors. */
     CHAR *cp;
     INT line;
     CHAR format[16];
     CHAR buffer[84];
     INT color;
     INT end;
     INT i;

     fld=&sess->fields[field];
     color=fld->color;
     if (text == NULL) {
          return;
     }
     if (field == sess->field) {
          color=sess->color;
     }
     SEND((COLOR(color)));
     for (line=0 ; line < fld->height ; line++) {
          cp=buffer;
          FINDBREAK(text,fld,end)
          SEND((goto_cursor,fld->locy+line,fld->locx));
          COPYLINE(text,fld,end,i,cp)
          if (fld->flags&FE2CENTER) {
               i=(fld->width-strlen(buffer))/2;
               sprintf(format,"%%%ds",i);
               prf(format,"");
               sprintf(format,"%%-%ds",fld->width-i);
          }
          else if (fld->flags&FE2RIGHT) {
               sprintf(format,"%%%ds",fld->width);
          }
          else {
               sprintf(format,"%%-%ds",fld->width);
          }
          prf(format,buffer);
          outprf(usrnum);
     }
}

/* The help line of the current field. */
VOID
draw_tip(
CHAR *text)                        /*   or this text                       */
{
     CHAR buffer[TIPSIZ];
     INT field;

     field=sess->tipfield;
     if (field < 0 || field >= sess->nfields) {
          return;
     }
     if (text == NULL) {
          text=sess->fields[sess->field].tip;
     }
     if (text == OWNTIP) {
          setmem(buffer,TIPSIZ,0);
          tell_module(FE2GETTIP,sess->field,buffer);
          text=buffer;
     }
     SEND((save_cursor));
     draw_text(field,text);
     SEND((COLOR(sess->color)));
     SEND((restore_cursor));
}

/* Render an error in the configured editor field and restore the
 * cursor. */
VOID
draw_error(
CHAR *text)
{
     INT field;

     field=sess->errfield;
     if (field >= 0 && field < sess->nfields) {
          SEND((save_cursor));
          if (text == NULL) {
               text="";
          }
          draw_text(field,text);
          SEND((COLOR(sess->color)));
          SEND((restore_cursor));
     }
}

/* The keys for the current field. */
VOID
draw_hint(VOID)
{
     CHAR lowest[16];
     CHAR highest[16];
     struct fe2field *fld;
     INT field;

     field=sess->hintfield;
     if (field < 0 || field >= sess->nfields) {
          return;
     }
     fld=&sess->fields[field];
     if (sess->hintfor == sess->field) {
          return;
     }
     sess->hintfor=sess->field;
     SEND((save_cursor));
     SEND((goto_cursor,fld->locy,fld->locx));
     SEND((COLOR(fld->color)));
     clrprf();
     fld=&sess->fields[sess->field];
     if (fld->flags&FE2OWNHNT) {
          tell_module(FE2GETHNT,sess->field,NULL);
          outprf(usrnum);
          SEND((COLOR(sess->color)));
          SEND((restore_cursor));
          return;
     }
     setmbk(fed_mb);
     switch (fld->type) {
     case FE2BUTTON:
          prfmsg(HMSGBUTT);
          break;
     case FE2CHOICE:
          prfmsg(HMSGMULT);
          break;
     case FE2YESNO:
          prfmsg(HMSGYESN);
          break;
     case FE2MENU:
          prfmsg(HMSGSAVE);
          break;
     case FE2LIST:
          prfmsg(HMSGLIST);
          break;
     case FE2SHORT:
     case FE2LONG:
          prfmsg(HMSGINTG,l2as(fld->lowest),l2as(fld->highest));
          break;
     case FE2CASH:
          sprintf(lowest,"%ld.%02ld",fld->lowest/100,fld->lowest%100);
          sprintf(highest,"%ld.%02ld",fld->highest/100,fld->highest%100);
          prfmsg(HMSGCASH,lowest,highest);
          break;
     case FE2TEXT:
          prfmsg(HMSGSTRG);
          break;
     case FE2USER:
          prfmsg(HMSGUSER);
          break;
     case FE2MAIL:
          prfmsg(HMSGMAIL);
          break;
     case FE2DATE:
          prfmsg(HMSGDATE);
          break;
     case FE2TIME:
          prfmsg(HMSGTIME);
          break;
     }
     rstmbk();
     SENDOUT;
     SEND((COLOR(sess->color)));
     SEND((restore_cursor));
}

/* Some lines of a list. */
VOID
draw_list(
INT field,
INT first,
INT last)
{
     INT color;
     INT curcolor;
     INT top;
     INT chosen;
     CHAR *data;
     CHAR format[16];
     CHAR buffer[TIPSIZ];
     struct fe2field *fld;
     INT line;
     CHAR *text;
     SHORT marked;

     fld=&sess->fields[field];
     color=fld->color;
     curcolor=fld->color;
     top=(SHORT)fld->lowest;
     chosen=*(SHORT *)fld->data;
     data=fld->data;
     if (first < 0) {
          first=0;
     }
     if (last >= fld->height) {
          last=fld->height-1;
     }
     if (first > last) {
          return;
     }
     if (field == sess->field) {
          curcolor=sess->color;
     }
     if (fld->choices != OWNLINES && *fld->choices[0] == '\0') {
          scroll_list(field,0);
     }
     for (line=first ; line <= last ; line++) {
          SEND((COLOR(line == sess->line ? curcolor : color)));
          SEND((goto_cursor,fld->locy+line,fld->locx));
          if (fld->flags&FE2SCROLL) {
               text=fld->choices[line];
          }
          else if (top+line >= fld->highest) {
               buffer[0]='\0';
               text=buffer;
          }
          else if (fld->choices == OWNLINES) {
               setmem(buffer,LINSIZ,0);
               tell_module(FE2LINE+(top+line),sess->field,buffer);
               text=buffer;
          }
          else {
               text=fld->choices[top+line];
          }
          if (*text == '\0') {
               sprintf(format,"%%%ds",fld->width);
               prf(format,"");
               outprf(usrnum);
          }
          else {
               sprintf(format,"%%-%d.%ds",fld->width-3,fld->width-3);
               sprintf(vdatmp,format,text);
               marked=0;
               if (fld->flags&FE2NOMARK) {
                    marked=0;
               }
               else if (!(fld->flags&FE2SCROLL) && top+line == chosen) {
                    marked=1;
               }
               else if (fld->flags&FE2SCROLL && sameas(fld->choices[line],data)) {
                    marked=1;
               }
               if (marked) {
                    for (text=vdatmp ; *text != '\0' ; text++) {
                         if (*text == ' ') {
                              *text='_';
                         }
                    }
                    text[-1]='>';
                    prf("%c<_%s",line+'A',vdatmp);
               }
               else {
                    prf("%c. %s",line+'a',vdatmp);
               }
               outprf(usrnum);
          }
     }
}

/* Format and render the value of an editor field according to its type. */
VOID
draw_field(
INT field)
{
     CHAR buffer[TIPSIZ];
     struct fe2field *fld; /* Field describing the value and its display type. */
     SHORT *number;
     LONG *large;

     fld=&sess->fields[field];
     number=fld->data;
     large=fld->data;
     switch (fld->type) {
     case 0:
     case 32:
     case 96:
          break;
     case FE2LABEL:
          draw_text(field,fld->data);
          break;
     case FE2TIPS:
          draw_tip(NULL);
          break;
     case FE2HINT:
          sess->hintfor=-1;
          draw_hint();
          break;
     case FE2ERROR:
          draw_error(NULL);
          break;
     case FE2BUTTON:
          draw_text(field,fld->data);
          break;
     case FE2CHOICE:
          if (*number < 0) {
               *number=0;
          }
          if (*number >= fld->highest) {
               *number=fld->highest-1;
          }
          if (fld->choices == OWNLINES) {
               setmem(buffer,LINSIZ,0);
               tell_module(FE2LINE+*number,sess->field,buffer);
               draw_text(field,buffer);
          }
          else {
               draw_text(field,fld->choices[*number]);
          }
          break;
     case FE2YESNO:
          draw_text(field,yes_or_no[*(SHORT *)fld->data ? 1 : 0]);
          break;
     case FE2MENU:
          if (*number < 0) {
               *number=0;
          }
          if (*number > 2) {
               *number=2;
          }
          draw_text(field,menu_choices[*number]);
          break;
     case FE2LIST:
          draw_list(field,0,fld->height-1);
          break;
     case FE2SHORT:
          draw_text(field,l2as(*number));
          break;
     case FE2LONG:
          draw_text(field,l2as(*large));
          break;
     case FE2CASH:
          sprintf(buffer,"%ld.%02ld",*large/100,*large%100);
          draw_text(field,buffer);
          break;
     case FE2TEXT:
     case FE2USER:
     case FE2MAIL:
          draw_text(field,fld->data);
          break;
     case FE2DATE:
          draw_text(field,*number == -1 ? "  /  /  " : prndat(4,*number,'/'));
          break;
     case FE2TIME:
          if (fld->flags&FE2H24) {
               draw_text(field,*number == -1 ? "  :  " : prntim(0,*number));
          }
          else {
               draw_text(field,*number == -1 ? "  :   AM" : prntim(9,*number));
          }
          break;
     }
}

/* The current field was changed. */
VOID
show_change(
SHORT column,                      /*   where the cursor goes              */
SHORT line)
{
     struct fe2field *fld;

     fld=&sess->fields[sess->field];
     if (fld->flags&FE2TELL) {
          tell_module(FE2CHANGE,sess->field,fld->data);
     }
     draw_field(sess->field);
     SEND((goto_cursor,fld->locy+line,fld->locx+column));
}

                                   /* the field is wrong, go back to it    */
#define GOBACK \
     if (move) { \
          refused=TRUE; \
          goto_field(field); \
          refused=FALSE; \
     }

/* Validate the active field before accepting its new value. */
GBOOL
check_field(
INT field,
SHORT move)                        /*   if not, go to the field            */
{
     struct fe2field *fld=&sess->fields[field];
     SHORT *number=fld->data;
     LONG *large=fld->data;
     CHAR *string=fld->data;
     SHORT empty=FALSE;
     SHORT changed=FALSE;
     CHAR text[LINSIZ]="";
     CHAR date[16];
     INT i;

     if (refused) {
          return(0);
     }
     switch (fld->type) {
     case FE2CHOICE:
          if (*number < 0 || *number >= fld->highest) {
               *number=max(0,min(fld->highest-1,*number));
               changed=TRUE;
          }
          break;
     case FE2LIST:
          if ((*number < -1 || *number >= fld->highest) && !(fld->flags&FE2SCROLL)) {
               *number=max(-1,min(fld->highest-1,*number));
               changed=TRUE;
          }
          break;
     case FE2DATE:
     case FE2TIME:
          if (*number == -1) {
               empty=TRUE;
               break;
          }
     case FE2SHORT:
          if (*number < fld->lowest || *number > fld->highest) {
               changed=TRUE;
               *number=max(fld->lowest,min(fld->highest,*number));
          }
          break;
     case FE2LONG:
     case FE2CASH:
          if (*large < fld->lowest || *large > fld->highest) {
               changed=TRUE;
               *large=max(fld->lowest,min(fld->highest,*large));
          }
          break;
     case FE2TEXT:
     case FE2USER:
     case FE2MAIL:
          if (*string == '\0') {
               empty=TRUE;
          }
          break;
     }
     if (empty && fld->flags&FE2MUST) {
          GOBACK
          draw_error("You must fill in this field.");
          return(0);
     }
     switch (fld->type) {
     case FE2SHORT:
     case FE2LONG:
          if (changed) {
               sprintf(text,"Number must be between %ld and %ld.",fld->lowest,fld->highest);
          }
          break;
     case FE2CASH:
          if (changed) {
               sprintf(text,"Amount must be between %ld.%ld and %ld.%ld",fld->lowest/100,fld->lowest%100,fld->highest/100,fld->highest%100);
          }
          break;
     case FE2USER:
          if (!empty) {
               dfaSetBlk(accbb);
               if (dfaQueryEQ(string,0)) {
                    stzcpy(string,accbb->key,UIDSIZ);
               }
               else {
                    strcpy(text,"No such user exists.  Hit '?' for more info.");
               }
               dfaRstBlk();
          }
          break;
     case FE2MAIL:
          if (!empty) {
               if (!fixadr(usaptr->userid,string)) {
                    strcpy(text,"No such address exists.  Hit '?' for more info.");
               }
          }
          break;
     case FE2DATE:
          if (changed) {
               stlcpy(date,prndat(4,fld->lowest,'/'),16);
               sprintf(text,"Date must be between %s and %s.",date,prndat(4,fld->highest,'/'));
          }
          break;
     case FE2TIME:
          if (changed) {
               i=(fld->flags&FE2H24 ? 0 : 9);
               stlcpy(date,prntim(i,fld->lowest),16);
               sprintf(text,"Time must be between %s and %s.",date,prntim(i,fld->highest));
          }
          break;
     }
     if (text[0] != '\0') {
          GOBACK
          draw_error(text);
          return(0);
     }
     i=tell_module(FE2CHECK,field,fld->data);
     if (i == FE2WRONG || i == FE2WRONG2) {
          GOBACK
          return(0);
     }
     return(1);
}

/* May the user go to this field? */
GBOOL
can_go(
INT field)
{
     struct fe2field *fld;

     fld=&sess->fields[field];
     if (fld->type < 32) {
          return(0);
     }
     if (fld->flags&(FE2FIXED|FE2SKIP)) {
          return(0);
     }
     return(1);
}

/* Returns the field where the cursor is. */
INT
goto_field(
INT field)
{
     INT step;
     INT old;
     struct fe2field *fld;
     INT i;
     INT line;

     step=(field == PREVFLD ? -1 : 1);
     old=sess->field;
     fld=sess->fields;             /* Original: always the first field     */
     if (field == PREVFLD) {
          field=(sess->field+sess->nfields-1)%sess->nfields;
     }
     if (field == THISFLD) {
          field=sess->field;
     }
     if (field == NEXTFLD) {
          field=(sess->field+1)%sess->nfields;
     }
     if (field > sess->nfields-1) {
          field=sess->nfields-1;
     }
     if (field < 0) {
          field=0;
     }
     if (can_go(field)) {
          sess->field=field;
     }
     else {
          for (i=field+step ; i != field ; i=(step+i+sess->nfields)%sess->nfields) {
               if (can_go(i)) {
                    break;
               }
          }
          if (i == field) {
               return(0);
          }
          sess->field=i;
     }
     if (sess->field != old) {
          sess->column=sess->line=0;
     }
     if (old >= 0 && old < sess->nfields) {
          if (sess->fields[old].type == FE2MENU) {
               sess->chosen=0;
          }
          if (!check_field(old,0)) {
               sess->field=old;
          }
          else {
               draw_error(NULL);
          }
          if (sess->field != old) {
               draw_field(old);
          }
     }
     if (fld->type == FE2LIST && fld->flags&FE2SCROLL && fld->flags&FE2SHOW) {
          for (line=0 ; line < fld->height ; line++) {
               if (sameas(fld->choices[line],fld->data)) {
                    break;
               }
          }
          if (line >= fld->height) {
               scroll_list(sess->field,0);
          }
     }
     draw_field(sess->field);
     draw_tip(NULL);
     draw_hint();
     fld=&sess->fields[sess->field];
     switch (fld->type) {
     case FE2SHORT:
     case FE2LONG:
     case FE2CASH:
          SEND((goto_cursor,fld->locy,fld->locx+fld->width-1));
          break;
     default:
          SEND((goto_cursor,fld->locy+sess->line,fld->locx+sess->column));
          break;
     }
     return(sess->field);
}

/* All of them. */
VOID
draw_fields(VOID)
{
     INT i;

     for (i=0 ; i < sess->nfields ; i++) {
          draw_field(i);
     }
     usrptr->substt=DRAWALL;
     edptr->flags|=BUSY;
     btuoes(usrnum,1);
}

/* Help before the editor starts. */
VOID
first_help(
SHORT msgnum)                      /*   <0=ours                            */
{
     if (edptr->flags&INEDIT) {
          btuscr(usrnum,'\n');
     }
     if (msgnum < 0) {
          setmbk(fed_mb);
          prfmsg(STARTHLP);
     }
     else {
          setmbk(*sess->mcvfile);
          prfmsg(msgnum);
     }
     outprf(usrnum);
     rstmbk();
     if (edptr->flags&INEDIT) {
          btuscr(usrnum,'\0');
     }
     edptr->flags|=BUSY;
     usrptr->substt=PAUSED;
     btuoes(usrnum,1);
}

/* On the current field. */
VOID
field_help(VOID)
{
     CHAR lowest[16];
     CHAR highest[16];
     struct fe2field *fld;

     if (sess->field >= 0 && sess->field < sess->nfields) {
          fld=&sess->fields[sess->field];
          SEND((clear_screen));
          tell_module(FE2FINFO,sess->field,NULL);
          btuscr(usrnum,'\n');
          setmbk(fed_mb);
          switch (fld->type) {
          case FE2BUTTON:
               prfmsg(HELPBUTT);
               break;
          case FE2CHOICE:
               prfmsg(HELPMULT);
               break;
          case FE2YESNO:
               prfmsg(HELPYESN);
               break;
          case FE2MENU:
               prfmsg(HELPSAVE);
               break;
          case FE2LIST:
               prfmsg(HELPLIST);
               break;
          case FE2SHORT:
          case FE2LONG:
               prfmsg(HELPINTG,l2as(fld->lowest),l2as(fld->highest));
               break;
          case FE2CASH:
               sprintf(lowest,"%ld.%02ld",fld->lowest/100,fld->lowest%100);
               sprintf(highest,"%ld.%02ld",fld->highest/100,fld->highest%100);
               prfmsg(HELPCASH,lowest,highest);
               break;
          case FE2TEXT:
               prfmsg(HELPSTRG);
               break;
          case FE2USER:
               prfmsg(HELPUSER);
               break;
          case FE2MAIL:
               prfmsg(HELPMAIL);
               break;
          case FE2DATE:
               prfmsg(HELPDATE);
               break;
          case FE2TIME:
               prfmsg(HELPTIME);
               break;
          }
          prfmsg(HELPEND);
          SENDOUT;
          btuscr(usrnum,'\0');
          usrptr->substt=PAUSED;
          edptr->flags|=BUSY;
          btuoes(usrnum,1);
     }
}

/* Render the editor background from its message catalog. */
VOID
draw_screen(VOID)
{
     if (edptr->flags&INEDIT) {
          btuscr(usrnum,'\n');
     }
     setmbk(*sess->mcvfile);
     prfmsg(sess->backgnd);
     outprf(usrnum);
     rstmbk();
     if (edptr->flags&INEDIT) {
          btuscr(usrnum,'\0');
     }
     edptr->flags|=BUSY;
     usrptr->substt=DRAWBACK;
     btuoes(usrnum,1);
}

/* Everything was sent: what is next? */
VOID
output_done(VOID)
{
     edptr->flags&=~BUSY;
     btuoes(usrnum,0);
     switch (usrptr->substt) {
     case DRAWBACK:
          draw_fields();
          break;
     case DRAWALL:
          goto_field(THISFLD);
          usrptr->substt=EDITING;
          break;
     case REDRAWN:
          goto_field(THISFLD);
          usrptr->substt=EDITING;
          break;
     case PAUSED:
          break;
     }
}

/***************************************************************************
 *   Keys                                                                  *
 ***************************************************************************/

VOID EXPORT
char_funcs(VOID)
{
}

/* To the nearest field, 1=ok. */
GBOOL
move_sideways(
INT direction)
{
     INT x;
     INT nearest;
     INT best;
     struct fe2field *fld;
     struct fe2field *other;
     INT y;
     INT i;
     INT dx;
     INT dy;

     fld=&sess->fields[sess->field];
     x=fld->locx+sess->column+direction;
     y=fld->locy+sess->line;
     nearest=9999;
     best=-1;
     switch (fld->type) {
     case FE2TEXT:
     case FE2USER:
     case FE2MAIL:                 /* still in the text                    */
          if (fld->locx <= x && fld->locx+fld->width > x) {
               return(0);
          }
          break;
     }
     for (i=0,other=sess->fields ; i < sess->nfields ; i++,other++) {
          if (i == sess->field || !can_go(i)) {
               continue;
          }
          if (other->locy > y) {
               dy=other->locy-y;
          }
          else if (other->locy+other->height-1 < y) {
               dy=y-other->locy+other->height-1;
          }
          else {
               dy=0;
          }
          dx=(other->locx-x)*direction;
          if (dx < 0) {
               continue;
          }
          dx+=dy*100;
          if (dx < nearest) {
               nearest=dx;
               best=i;
          }
     }
     if (best < 0) {
          return(0);
     }
     goto_field(best);
     return(1);
}

/* Notify the client module when Space activates the editor button. */
VOID
button_key(
INT key)
{
     if (key == ' ') {
          tell_module(FE2PRESS,sess->field,NULL);
     }
}

/* Change the selected option and notify the editing session. */
VOID
choice_key(
INT key)
{
     CHAR **choices;
     INT n;
     CHAR buffer[TIPSIZ];
     struct fe2field *fld;
     INT old;
     INT i;

     fld=&sess->fields[sess->field];
     old=*(SHORT *)fld->data;
     switch (fld->type) {
     case FE2CHOICE:
          choices=fld->choices;
          n=fld->highest;
          break;
     case FE2YESNO:
          choices=yes_or_no;
          n=2;
          break;
     case FE2MENU:
          choices=menu_choices;
          n=3;
          break;
     }
     switch (key) {
     case '<':
          i=(n+old-1)%n;
          break;
     case '>':
     case ' ':
          i=(old+1)%n;
          break;
     case KEYHOME:
          i=0;
          break;
     case KEYEND:
          i=n-1;
          break;
     default:                      /* the next one with this letter        */
          if (key > 255 || !isalnum(key)) {
               return;
          }
          key=toupper(key);
          for (i=(old+1)%n ; i != old ; i=(i+1)%n) {
               if (choices == OWNLINES) {
                    setmem(buffer,LINSIZ,0);
                    tell_module(FE2LINE+i,sess->field,buffer);
                    if (toupper(buffer[0]) == key) {
                         break;
                    }
               }
               else if (toupper(*choices[i]) == key) {
                    break;
               }
          }
          break;
     }
     if (i >= 0 && i != old) {
          *(SHORT *)fld->data=i;
          show_change(sess->column,sess->line);
     }
}

                                   /* take the line where the cursor is    */
#define TAKELINE \
     if (fld->flags&FE2SCROLL) { \
          strcpy(string,fld->choices[line]); \
          if (fld->flags&FE2TELL) { \
               tell_module(FE2CHANGE,sess->field,fld->data); \
          } \
          if (!(fld->flags&FE2NOMARK)) { \
               draw_list(sess->field,0,fld->height-1); \
          } \
     }

/* Navigate or select a value in the editor's list field. */
VOID
list_key(
INT key)
{
     INT oldline;
     INT oldchosen;
     INT chosen;
     CHAR *string;
     struct fe2field *fld;
     INT line;
     INT n;

     fld=&sess->fields[sess->field];
     string=fld->data;
     if (fld->flags&FE2SCROLL) {
          for (n=0 ; n < fld->height && *fld->choices[n] != '\0' ; n++) {
          }
     }
     else {
          n=(SHORT)(fld->height < fld->highest-fld->lowest ? fld->height : fld->highest-fld->lowest);
     }
     if (n <= 0) {
          return;
     }
     line=sess->line;
     oldline=line;
     oldchosen=chosen=*(SHORT *)fld->data;
     switch (key) {
     case '<':
     case KEYUP:
          line=(line+n-1)%n;
          break;
     case '>':
     case KEYDOWN:
          line=(line+1)%n;
          if (line == 0) {
               goto_field(NEXTFLD);
               return;
          }
          break;
     case KEYHOME:
          line=0;
          break;
     case KEYEND:
          line=n-1;
          break;
     case ' ':
          chosen=(SHORT)fld->lowest+line;
          TAKELINE
          break;
     case CTL('P'):
          if (fld->flags&FE2SCROLL ? scroll_list(sess->field,-1) : (SHORT)(fld->lowest > 0)) {
               line=fld->height-1;
               sess->line=line;
               fld->lowest-=fld->height;
               draw_list(sess->field,0,fld->height-1);
               draw_error("");
          }
          else {
               draw_error("This is the top of the list.");
               line=0;
          }
          break;
     case CTL('N'):
          if (fld->flags&FE2SCROLL ? scroll_list(sess->field,1) : (SHORT)(fld->height+fld->lowest < fld->highest)) {
               fld->lowest+=fld->height;
               sess->line=line=0;
               draw_list(sess->field,0,fld->height-1);
               draw_error("");
          }
          else {
               draw_error("This is the bottom of the list.");
               line=n-1;
          }
          break;
     default:
          if (key > 255 || !isalpha(key)) {
               return;
          }
          line=toupper(key)-'A';
          if (line >= n) {
               return;
          }
     }
     if (fld->flags&FE2MOVE) {
          chosen=(SHORT)fld->lowest+line;
          *(SHORT *)fld->data=chosen;
          TAKELINE
     }
     if (line != oldline) {
          sess->line=line;
          draw_list(sess->field,oldline,oldline);
          draw_list(sess->field,line,line);
     }
     if (oldchosen != chosen && !(fld->flags&FE2SCROLL)) {
          *(SHORT *)fld->data=chosen;
          if (fld->flags&FE2TELL) {
               tell_module(FE2CHANGE,sess->field,fld->data);
          }
          chosen=*(SHORT *)fld->data;
          if (oldchosen >= fld->lowest && fld->height+fld->lowest > oldchosen) {
               draw_list(sess->field,oldchosen-fld->lowest,oldchosen-fld->lowest);
          }
          draw_list(sess->field,chosen-fld->lowest,chosen-fld->lowest);
     }
     SEND((goto_cursor,fld->locy+sess->line,fld->locx));
}

/* Edit the current short or long numeric field. */
VOID
number_key(
INT key)
{
     CHAR text[LINSIZ];
     struct fe2field *fld;
     LONG number;

     fld=&sess->fields[sess->field];
     if (fld->type == FE2SHORT) {
          number=*(SHORT *)fld->data;
     }
     else {
          number=*(LONG *)fld->data;
     }
     switch (key) {
     case '<':
          number--;
          break;
     case '>':
          number++;
          break;
     case '-':
          number=-number;
          break;
     case '\b':
     case KEYDEL:
          number/=10;
          break;
     default:
          if (key > 255 || !isdigit(key)) {
               return;
          }
          key-='0';
          number=number*10+(number >= 0 ? key : -key);
          break;
     }
     if ((number < 0 && number < fld->lowest) || (number > 0 && number > fld->highest)) {
          if (fld->type == FE2CASH) {
               sprintf(text,"Amount must be between %ld.%ld and %ld.%ld",fld->lowest/100,fld->lowest%100,fld->highest/100,fld->highest%100);
          }
          else {
               sprintf(text,"Number must be between %ld and %ld.",fld->lowest,fld->highest);
          }
          draw_error(text);
          return;
     }
     if (fld->type == FE2SHORT) {
          *(SHORT *)fld->data=number;
     }
     else {
          *(LONG *)fld->data=number;
     }
     show_change(fld->width-1,0);
}

/* Look for a user-id: < > ? */
VOID
user_key(
struct fe2field *fld,
INT key)
{
     CHAR *userid;
     SHORT found;

     found=0;
     userid=fld->data;
     if (key == '?' && fld->type == FE2MAIL && fixadr(usaptr->userid,userid)) {
          draw_error("Address verified.  Use '<' and '>' keys to scan for other users.");
          show_change(sess->column,sess->line);
          return;
     }
     dfaSetBlk(accbb);
     switch (key) {
     case '?':
          found=dfaQueryGE(userid,0);
          if (!found) {
               found=dfaQueryLE(userid,0);
          }
          break;
     case '>':
          found=dfaQueryGT(userid,0);
          if (!found) {
               draw_error("At last user.  Use the '<' key to list the previous user.");
          }
          break;
     case '<':
          found=dfaQueryLT(userid,0);
          if (!found) {
               draw_error("At first user.  Use the '>' key to list the next user.");
          }
          break;
     }
     if (found) {
          stzcpy(userid,accbb->key,UIDSIZ);
          draw_error("Found this username.  Use '<' and '>' keys to scan for other users.");
          show_change(sess->column,sess->line);
     }
     dfaRstBlk();
}

/* A text of several lines. */
VOID
lines_key(
INT key)
{
     INT length;
     struct fe2field *fld;
     CHAR *line;
     CHAR *next;
     INT i;

     fld=&sess->fields[sess->field];
     next=fld->data;
     line=next+fld->width*sess->line;
     length=(strlen(line) > fld->width ? fld->width : strlen(line));
     switch (key) {
     case '\r':
          if (sess->line < fld->height-1) {
               sess->line++;
          }
          sess->column=0;
          SEND((goto_cursor,fld->locy+sess->line,fld->locx));
          break;
     case CTL('Y'):               /* delete the line                      */
          movmem(line+fld->width,line,(fld->height-sess->line-1)*fld->width);
          setmem(next+fld->width*(fld->height-1),fld->width,' ');
          sess->column=0;
          show_change(sess->column,sess->line);
          break;
     case CTL('C'):               /* break the line                       */
          if (sess->line == fld->height-1) {
               lines_key(CTL('E'));
               break;
          }
          next=line+fld->width;
          movmem(line,next,(fld->height-sess->line-1)*fld->width);
          setmem(next,fld->width,' ');
          for (i=sess->column ; i < fld->width ; i++,next++) {
               *next=line[i];
          }
     case CTL('E'):               /* delete the rest of the line          */
          for (i=sess->column ; i < fld->width ; i++) {
               line[i]=' ';
          }
          show_change(sess->column,sess->line);
          break;
     case CTL('J'):               /* join it and the next one             */
          if (sess->line >= fld->height-1) {
               break;
          }
          for (i=sess->column ; i < fld->width ; i++) {
               if (line[i] != ' ') {
                    return;
               }
          }
          for (i=0 ; i < fld->width ; i++) {
               (line+sess->column)[i]=(line+fld->width)[i];
               (line+fld->width)[i]=' ';
          }
          line+=fld->width;
          for (i=0 ; i < fld->width && line[i] == ' ' ; i++) {
          }
          if (i == fld->width && sess->line < fld->height-2) {
               movmem(line+fld->width,line,(fld->height-sess->line-2)*fld->width);
               setmem(next+fld->width*(fld->height-1),fld->width,' ');
          }
          show_change(sess->column,sess->line);
          break;
     case '\b':
          if (sess->column == 0) {
               break;
          }
          sess->column--;
     case 127:
          for (i=sess->column ; i < length-1 ; i++) {
               line[i]=line[i+1];
          }
          line[i]=' ';
          show_change(sess->column,sess->line);
          break;
     case CTL('F'):               /* insert a space                       */
          for (i=length-1 ; i > sess->column ; i--) {
               line[i]=line[i-1];
          }
          line[sess->column]=' ';
          show_change(sess->column,sess->line);
          break;
     default:
          if (key < ' ' || key > '~') {
               break;
          }
          line[sess->column++]=key;
          prf("%c",key);
          outprf(usrnum);
          if (sess->column >= fld->width) {
               if (sess->line < fld->height-1) {
                    sess->column=0;
                    sess->line++;
                    SEND((goto_cursor,fld->locy+sess->line,fld->locx+sess->column));
               }
               else {
                    sess->column--;
                    SEND((cursor_left));
               }
          }
          if (fld->flags&FE2TELL) {
               show_change(sess->column,sess->line);
          }
          break;
     }
}

/* Apply a keystroke to the active line of a text field. */
VOID
text_key(
INT key)
{
     CHAR *line;
     INT length;
     struct fe2field *fld;
     CHAR *text;
     INT i;

     fld=&sess->fields[sess->field];
     text=fld->data;
     line=text+fld->width*sess->line;
     length=(strlen(line) > fld->width ? fld->width : strlen(line));
     if (fld->type == FE2USER || fld->type == FE2MAIL) {
          switch (key) {
          case '<':
          case '>':
          case '?':
               user_key(fld,key);
               return;
          }
     }
     switch (key) {
     case KEYLEFT:
          if (sess->column > 0) {
               sess->column--;
               SEND((cursor_left));
          }
          return;
     case KEYRIGHT:
          if (sess->column < fld->width-1) {
               sess->column++;
               SEND((cursor_right));
          }
          return;
     case KEYUP:
          if (sess->line > 0) {
               sess->line--;
               SEND((cursor_up));
          }
          return;
     case KEYDOWN:
          if (sess->line < fld->height-1) {
               sess->line++;
               SEND((cursor_down));
          }
          return;
     case KEYHOME:
          sess->column=0;
          SEND((goto_cursor,fld->locy+sess->line,fld->locx));
          return;
     case KEYEND:
          for (i=length-1 ; i >= 0 && isspace(line[i]) ; i--) {
          }
          sess->column=min(fld->width-1,i+1);
          SEND((goto_cursor,fld->locy+sess->line,fld->locx+sess->column));
          return;
     }
     if (key > 255) {
          return;
     }
     if (fld->flags&FE2NOSPC && key == ' ') {
          return;
     }
     if (fld->flags&FE2UPPER && islower(key)) {
          key=toupper(key);
     }
     if (fld->height > 1) {
          lines_key(key);
          return;
     }
     switch (key) {
     case CTL('Y'):               /* delete everything                    */
          sess->column=0;
     case CTL('E'):               /*   or the rest                        */
          text[sess->column]='\0';
          show_change(sess->column,sess->line);
          break;
     case '\b':
          if (sess->column == 0) {
               break;
          }
          sess->column--;
     case 127:
          for (i=sess->column ; i < length ; i++) {
               text[i]=text[i+1];
          }
          show_change(sess->column,sess->line);
          break;
     case CTL('F'):               /* insert a space                       */
          for (i=length ; i > sess->column ; i--) {
               text[i]=text[i-1];
          }
          text[sess->column]=' ';
          text[fld->width]='\0';
          show_change(sess->column,sess->line);
          break;
     default:
          if (key < ' ' || key > '~') {
               break;
          }
          for ( ; sess->column > length ; length++) {
               text[length]=' ';
          }
          text[sess->column++]=key;
          if (sess->column > length) {
               text[sess->column]='\0';
          }
          prf("%c",key);
          outprf(usrnum);
          if (sess->column >= fld->width) {
               sess->column--;
               SEND((cursor_left));
          }
          if (fld->flags&FE2TELL) {
               show_change(sess->column,sess->line);
          }
          break;
     }
}

/* Keep date fields unchanged when the user types into one. */
VOID
date_key(                          /* Original: dates can't be entered yet */
INT key)
{
}

/* Apply the editor's key hook and dispatch the key to the active field. */
VOID
handle_key(
INT key)
{
     INT pressed; /* Original key before the session's key hook runs. */
     struct fe2field *fld; /* Active field used to dispatch the key. */

     fld=&sess->fields[sess->field];
     pressed=key;
     if (edptr->flags&BUSY && key != CTL('O')) {
          return;
     }
     if (sess->keyrou != NULL) {
          key=(*sess->keyrou)(sess->field,key);
     }
     if (key == 0) {
          return;
     }
     if (usrptr->substt == PAUSED) {
          if (key == CTL('R')) {
               field_help();
          }
          else {
               draw_screen();
          }
          return;
     }
     switch (key) {
     case FE2OURKEY:
          tell_module(FE2KEY,sess->field,(CHAR *)&pressed);
          return;
     case CTL('G'):
          SessionExit(sess,1);
          return;
     case '\t':
          goto_field(NEXTFLD);
          return;
     case CTL('L'):
          draw_screen();
          return;
     case '\r':
          if (fld->type == FE2TEXT && sess->line < fld->height-1) {
               break;
          }
          if (fld->type == FE2MENU && sess->chosen > 0) {
               SessionExit(sess,sess->chosen == 1);
               return;
          }
          if (fld->type == FE2LIST) {
               list_key(' ');
          }
          sess->column=0;
          goto_field(sess->flags&FE2ENTER ? NEXTFLD : THISFLD);
          return;
     case CTL('O'):
          SessionExit(sess,0);
          return;
     case CTL('R'):
          SEND((clear_screen));
          tell_module(FE2INFO,sess->field,NULL);
          btuscr(usrnum,'\n');
          setmbk(fed_mb);
          prfmsg(GENHELP);
          SENDOUT;
          btuscr(usrnum,'\0');
          usrptr->substt=PAUSED;
          edptr->flags|=BUSY;
          btuoes(usrnum,1);
          return;
     case KEYLEFT:
          if (!move_sideways(-1)) {
               break;
          }
          return;
     case KEYRIGHT:
          if (!move_sideways(1)) {
               break;
          }
          return;
     case KEYUP:
          if ((fld->type == FE2TEXT || fld->type == FE2LIST) && sess->line > 0) {
               break;
          }
          goto_field(PREVFLD);
          return;
     case KEYDOWN:
          if ((fld->type == FE2TEXT || fld->type == FE2LIST) && sess->line < fld->height-1) {
               break;
          }
          goto_field(NEXTFLD);
          return;
     }
     switch (sess->fields[sess->field].type) {
     case 0:
     case FE2LABEL:
     case FE2TIPS:
     case FE2HINT:
     case FE2ERROR:
     case 32:
     case 96:
          break;
     case FE2BUTTON:
          button_key(key);
          break;
     case FE2CHOICE:
     case FE2YESNO:
     case FE2MENU:
          choice_key(key);
          break;
     case FE2LIST:
          list_key(key);
          break;
     case FE2SHORT:
     case FE2LONG:
     case FE2CASH:
          number_key(key);
          break;
     case FE2TEXT:
     case FE2USER:
     case FE2MAIL:
          text_key(key);
          break;
     case FE2DATE:
     case FE2TIME:
          date_key(key);
          break;
     }
}

/* Mark the end of the editor's character-input routines. */
VOID EXPORT
char_end(VOID)
{
}

/***************************************************************************
 *   The module                                                            *
 ***************************************************************************/

SHORT EXPORT
anxversion__me(                    /* what module is this?                 */
struct anxversion *answer)
{
     if (answer == NULL) {
          return(0);
     }
     stzcpy(answer->name,"Annex FEdit II",sizeof(answer->name));
     stzcpy(answer->version,"2.07",sizeof(answer->version));
     answer->registered=0;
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
               ((SHORT *)answer)[i]=(usroff(i)->state == fed_state ? 4 : 0);
          }
          return(ASKOK);
     case ASKBUSY:
          if (!anxreloader) {
               return(ASKNO);
          }
          for (i=0 ; i < nterms ; i++) {
               if (usroff(i)->state == fed_state) {
                    return(ASKNO);
               }
          }
          return(ASKOK);
     case ASKSTOP:
     case ASKGO:
     case ASKNOP:
          return(ASKOK);
     case ASKVERS:
          i=anxversion__me(answer);
          return(i ? ASKOK : ASKFAIL);
     default:
          return(ASKWHAT);
     }
}

/* Release the options allocated from the module's message catalog. */
VOID
free_options(VOID)
{
}

/* Read the options, at any time. */
VOID EXPORT
reload__anxfed2(VOID)
{
     static GBOOL loaded=FALSE;

     setmbk(fed_mb);
     if (loaded) {
          free_options();
     }
     else {
          loaded=TRUE;
     }
     pad_after_gpf=ynopt(GPDMPADD);
     start_help=ynopt(SHSTARTH);
     rstmbk();
}

INT link_modules(SHORT loaded);

/* Start, also when loaded again. */
SHORT EXPORT
anxreload__me(
SHORT again)
{
     if (!anxLoaderInit() && again) {
          return(0);
     }
     if (!(*anxDclvda)(1024)) {
          shocst("ANXFED2 RELOAD ERROR","(existing VDA is too small)");
          return(0);
     }
     stzcpy(fed_module.descrp,gmdnam("ANXFED2.MDF"),MNMSIZ);
     fed_state=(*anxRegisterModule)(&fed_module);
     fed_mb=opnmsg("ANXFED2.MCV");
     reload__anxfed2();
     editors=(struct editor *)alczer(nterms*sizeof(struct editor));
     shocst("Annex FEdit II 2.07","(init ok, linked to %d modules)",link_modules(1));
     return(1);
}

/* Run the module reload entry point for its initial load. */
VOID EXPORT
init__anxfed2(VOID)
{
     usrnum=-1;
     anxreload__me(0);
}

/* Finish. */
SHORT EXPORT
anxunload__me(
SHORT forgood)
{
     link_modules(0);
     free_options();
     free(editors);
     clsmsg(fed_mb);
     (*anxUnregisterModule)(&fed_module);
     return(1);
}

/* Unload the module from the host shutdown callback. */
VOID
fed_finish(VOID)
{
     anxunload__me(0);
}

/* Release character input and clear editor state for a dropped channel. */
VOID
fed_hangup(VOID)
{
     if (editors[usrnum].flags&INEDIT) {
          btuchi(usrnum,NULL);
     }
     setmem(&editors[usrnum],sizeof(struct editor),0);
}

/* Tell those that use the editor. */
INT
link_modules(
SHORT loaded)                      /*   Original: does nothing             */
{
     return(0);
}

/* Interrupt: a character has come in. */
CHAR
key_pressed(
INT chan,
INT c)
{
     struct editor *ed;
     INT key;

     ed=&editors[chan];
     if (c < 0) {
          return(0);
     }
     if (!(ed->flags&INEDIT)) {
          return(0);
     }
     key=decode_key(ed->keystate,c);
     if (key == 0) {
          return(0);
     }
     if (ed->nkeys >= NKEYS) {
          return(0);
     }
     dsairp();
     ed->keys[ed->nkeys++]=key;
     enairp();
     btuinj(chan,KEYIN);
     return(0);
}

/* From now on they come to us. */
VOID
take_keys(VOID)
{
     struct editor *ed;

     ed=&editors[usrnum];
     if (!(ed->flags&INEDIT)) {
          ed->flags|=INEDIT;
          if (usrptr->flags&NOINJO) {
               ed->flags|=NOINJOS;
          }
          else {
               ed->flags&=~NOINJOS;
          }
     }
     usrptr->flags|=NOINJO|NOGLOB;
     start_keys(ed->keystate);
     ed->lastkey=ed->nkeys=0;
     setmbk(fed_mb);
     prfmsg(EDSTART);
     outprf(usrnum);
     rstmbk();
     btuche(usrnum,1);
     btuscr(usrnum,'\0');
     btuchi(usrnum,key_pressed);
     btuech(usrnum,0);
     btucli(usrnum);
     btuxnf(usrnum,0,19);
     btupbc(usrnum,0);
     btutru(usrnum,0);
     btutsw(usrnum,0);
}

/* Restore the terminal mode after character-at-a-time editing. */
VOID
release_keys(VOID)
{
     struct editor *ed;

     ed=&editors[usrnum];
     btuchi(usrnum,NULL);
     echon();
     btuche(usrnum,0);
     btuscr(usrnum,'\n');
     btutru(usrnum,15);
     rstrxf();
     btutsw(usrnum,usaptr->scnwid);
     btuoes(usrnum,0);
     setmbk(fed_mb);
     prfmsg(EDFINISH);
     outprf(usrnum);
     rstmbk();
     if (ed->flags&INEDIT) {
          ed->flags&=~INEDIT;
          if (!(ed->flags&NOINJOS)) {
               usrptr->flags&=~NOINJO;
          }
     }
     usrptr->flags&=~NOGLOB;
}

/* Translate terminal status into editor events for the current session. */
VOID
fed_status(VOID)
{
     edptr=&editors[usrnum];
     sess=edptr->session;
     if (status == CYCLE && edptr->nkeys != 0) {
          status=KEYIN;
          btuinj(usrnum,CYCLE);
     }
     switch (status) {
     case KEYIN:
          if (!(edptr->flags&INEDIT) || edptr->nkeys == 0) {
               break;
          }
          while (edptr->nkeys > 0) {
               if (btuoba(usrnum) < MAXOUT) {
                    btuinj(usrnum,KEYIN);
                    return;
               }
               dsairp();
               edptr->lastkey=edptr->keys[0];
               if (--edptr->nkeys > 0) {
                    movmem(&edptr->keys[1],&edptr->keys[0],edptr->nkeys*sizeof(INT));
               }
               enairp();
               handle_key(edptr->lastkey);
               edptr->lastkey=0;
          }
          break;
     case 5:                       /* everything was sent                  */
          output_done();
          break;
     case CYCLE:
          if (btuoba(usrnum) < MAXOUT) {
               btuinj(usrnum,CYCLE);
          }
          break;
     default:
          dfsthn();
          break;
     }
}

/* Should not happen. */
GBOOL
fed_input(VOID)
{
     edptr=&editors[usrnum];
     sess=edptr->session;
     if (usrptr->flags&INJOIP) {
          return(1);
     }
     release_keys();
     setmbk(fed_mb);
     prfmsg(BUGINPUT,usrptr->substt,edptr->lastkey);
     outprf(usrnum);
     return(0);
}

/***************************************************************************
 *   Functions for the other modules                                       *
 ***************************************************************************/

VOID EXPORT
session_funcs(VOID)
{
}

/* Report whether the caller's editor API version is supported. */
INT EXPORT
CheckEditorVersion(
INT version)
{
     if (version < 256) {
          return(1);
     }
     if (version > 511) {
          return(-1);
     }
     return(0);
}

                                   /* results of these functions           */
#define NOSESSION 2                /*   what screen?                       */
#define NOANSI    3
#define REFUSED   4                /*   callback said no; not open         */
#define NOHIDE    5
#define NOEXIT    6
#define WRONGFLD  7                /*   a field is not filled in correctly */
#define NOSUCHF   8                /*   no such field                      */

/* Start the editor, 0=ok. */
INT EXPORT
SessionShow(
struct fe2session *session,
INT field,
SHORT help)
{
     INT chosen;
     struct fe2field *fld;
     INT i;

     if (session == NULL) {
          return(NOSESSION);
     }
     if (!(usaptr->ansifl&ANSON)) {
          return(NOANSI);
     }
     usrptr->state=fed_state;
     usrptr->substt=STARTED;
     edptr=&editors[usrnum];
     edptr->session=session;
     sess=session;
     if (!(session->flags&FE2OPEN)) {
          session->tipfield=session->errfield=session->hintfield=-1;
          for (i=0 ; i < session->nfields ; i++) {
               fld=&session->fields[i];
               switch (fld->type) {
               case FE2TIPS:
                    session->tipfield=i;
                    break;
               case FE2ERROR:
                    session->errfield=i;
                    break;
               case FE2HINT:
                    session->hintfield=i;
                    break;
               case FE2MENU:
                    fld->data=&session->chosen;
                    break;
               case FE2LIST:
                    if (fld->flags&FE2SCROLL) {
                         scroll_list(i,0);
                    }
                    else {         /* Original: width, not height          */
                         chosen=*(SHORT *)fld->data;
                         fld->lowest=chosen-chosen%fld->width;
                    }
                    break;
               case FE2SHORT:
               case FE2LONG:
               case FE2CASH:
                    if (!(fld->flags&(FE2CENTER|FE2LEFT))) {
                         fld->flags|=FE2RIGHT;
                    }
                    break;
               case FE2TEXT:
                    if (fld->height > 1 && !(fld->flags&FE2ASIS)) {
                         pad_text(fld->data,fld);
                    }
                    break;
               }
          }
          session->column=session->line=0;
          session->chosen=0;
          if (tell_module(FE2BEGIN,session->field,NULL) > 1) {
               return(REFUSED);
          }
          session->flags|=FE2OPEN;
     }
     if (field != THISFLD) {
          session->field=field;
     }
     if (help && start_help) {
          first_help(help);
     }
     else {
          draw_screen();
     }
     take_keys();
     return(0);
}

/* Leave the editor for a while. */
INT EXPORT
SessionHide(
struct fe2session *session,
SHORT check)
{
     if (!(session->flags&FE2OPEN)) {
          return(REFUSED);
     }
     edptr=&editors[usrnum];
     edptr->session=session;
     sess=session;
     if (check && !check_field(session->field,1)) {
          return(WRONGFLD);
     }
     release_keys();
     if (tell_module(FE2HIDE,session->field,NULL) > 1) {
          take_keys();
          return(NOHIDE);
     }
     SEND((clear_screen));
     return(0);
}

/* Finish, 0=ok. */
INT EXPORT
SessionExit(
struct fe2session *session,
SHORT save)
{
     struct fe2field *fld;
     INT i;

     edptr=&editors[usrnum];
     edptr->session=session;
     sess=session;
     session->chosen=0;
     if (save) {
          for (i=0 ; i < session->nfields ; i++) {
               if (!check_field(i,1)) {
                    return(WRONGFLD);
               }
          }
     }
     i=SessionHide(session,0);
     if (i) {
          return(i);
     }
     for (i=0 ; i < session->nfields ; i++) {
          fld=&session->fields[i];
          switch (fld->type) {
          case FE2TEXT:
               if (fld->height > 1 && !(fld->flags&FE2ASIS)) {
                    unpad_text(fld->data,fld);
               }
               break;
          }
     }
     if (tell_module(save ? FE2SAVE : FE2QUIT,session->field,NULL) > 1) {
          take_keys();
          return(NOEXIT);
     }
     session->flags&=~FE2OPEN;
     return(0);
}

/* The module has changed this field. */
INT EXPORT
SessionDrawField(
INT field)
{
     edptr=&editors[usrnum];
     sess=edptr->session;
     if (!(sess->flags&FE2OPEN)) {
          return(REFUSED);
     }
     if (field == THISFLD) {
          field=sess->field;
     }
     if (field >= sess->nfields || field < 0) {
          return(NOSUCHF);
     }
     SEND((save_cursor));
     draw_field(field);
     SEND((COLOR(sess->color)));
     SEND((restore_cursor));
     return(0);
}

/* Show an error message. */
INT EXPORT
SessionDrawError(
CHAR *text)
{
     edptr=&editors[usrnum];
     sess=edptr->session;
     if (!(sess->flags&FE2OPEN)) {
          return(REFUSED);
     }
     draw_error(text);
     return(0);
}

/* Go to a field. */
INT EXPORT
SessionActivateField(
INT field)
{
     edptr=&editors[usrnum];
     sess=edptr->session;
     if (!(sess->flags&FE2OPEN)) {
          return(REFUSED);
     }
     if (field == THISFLD) {
          field=sess->field;
     }
     if (field >= sess->nfields || field < 0) {
          return(NOSUCHF);
     }
     if (goto_field(field) < 0) {
          return(NOSUCHF);
     }
     return(0);
}

/* Text of several lines to the form for. */
INT EXPORT
SessionPadString(
CHAR *text,                        /*   the editor, or back; NULL=the one  */
INT field,                         /*   of the field                       */
SHORT pad)
{
     struct fe2field *fld;

     edptr=&editors[usrnum];
     sess=edptr->session;
     if (!(sess->flags&FE2OPEN)) {
          return(REFUSED);
     }
     if (field == THISFLD) {
          field=sess->field;
     }
     if (field >= sess->nfields || field < 0) {
          return(NOSUCHF);
     }
     fld=&sess->fields[field];
     if (text == NULL) {
          text=fld->data;
     }
     if (pad) {
          pad_text(text,fld);
     }
     else {
          unpad_text(text,fld);
     }
     return(0);
}

/* After a crash: were we to blame? */
SHORT EXPORT
anxsentl__gpreport(
FILE *fp)
{
     struct editor *ed;
     struct fe2session *session;

     if (usrnum < 0 || usrnum >= nterms) {
          fprintf(fp,"\tCurrent user is not an interactive channel - can't be us.\n");
          return(1);
     }
     if (goodptr(usrptr) && usrptr->state != fed_state) {
          fprintf(fp,"\tCurrent user is not in the editor.\n");
          return(1);
     }
     ed=&editors[usrnum];
     if (!goodptr(ed)) {
          fprintf(fp,"\tEditor data for this user hasn't been allocated.\n");
          return(1);
     }
     fprintf(fp,"\tIntercept mode     %s\n",ed->flags&INEDIT ? "ON" : "OFF");
     fprintf(fp,"\tLast character     %d\n",ed->lastkey);
     fflush(fp);
     session=ed->session;
     if (!goodptr(session)) {
          fprintf(fp,"\tSession pointer    Invalid!\n");
          return(1);
     }
     fprintf(fp,"\tCurrent field      %d of %d\n",session->field,session->nfields);
     fprintf(fp,"\tOffset in field    (%d,%d)\n",session->column,session->line);
     fflush(fp);
     return(1);
}

/* Mark the end of the module routines. */
VOID EXPORT
end_funcs(VOID)
{
}
