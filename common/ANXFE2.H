/***************************************************************************
 *                                                                         *
 *   ANXFE2.H                                                              *
 *                                                                         *
 *   Interface of FEdit II (ANXFED2.DLL), the full-screen editor.          *
 *                                                                         *
 ***************************************************************************/

#ifndef __ANXFE2_H
#define __ANXFE2_H

#define FE2VER    0x100            /* version of the interface             */

struct fe2field {                  /* one field on the screen              */
     SHORT locx;                   /*   column                             */
     SHORT locy;                   /*   line                               */
     SHORT width;                  /*   columns                            */
     SHORT height;                 /*   lines                              */
     SHORT color;                  /*   screen attribute                   */
     SHORT type;                   /*   one of the types below             */
     SHORT flags; /* Editing and display flags for this field. */
     VOID *data;                   /*   text, or number of the choice      */
     CHAR *tip;                    /*   help line                          */
     INT lowest;                   /*   numbers: limits                    */
     INT highest;                  /*     or number of choices             */
     CHAR **choices;               /*   list boxes: the lines              */
};

#define OWNLINES  ((CHAR **)2)     /*   choices: the callback has them     */
#define OWNTIP    ((CHAR *)1)      /*   tip: the callback has it           */

#define FE2LABEL  1                /* types: text only                     */
#define FE2TIPS   2                /*   help line                          */
#define FE2HINT   3                /*   line that tells which keys to use  */
#define FE2ERROR  4                /*   line for error messages            */
#define FE2BUTTON 33               /*   button                             */
#define FE2CHOICE 34               /*   one of the choices                 */
#define FE2YESNO  35               /*   yes or no                          */
#define FE2MENU   36               /*   edit, save, or quit                */
#define FE2LIST   37               /*   list box                           */
#define FE2SHORT  65               /*   number                             */
#define FE2LONG   66               /*   large number                       */
#define FE2CASH   67               /*   amount, in cents                   */
#define FE2TEXT   97               /*   text of one or more lines          */
#define FE2USER   98               /*   user-id                            */
#define FE2MAIL   99               /*   address                            */
#define FE2DATE   100
#define FE2TIME   101

#define FE2FIXED  0x0001           /* flags: not to be changed             */
#define FE2SKIP   0x0002           /*   the same                           */
#define FE2ASK    0x0004           /*   the callback checks it: FE2CHECK   */
#define FE2MUST   0x0008           /*   may not be empty                   */
#define FE2WORDS  0x0010           /*   lines are broken between words     */
#define FE2CENTER 0x0020
#define FE2RIGHT  0x0040           /*   on the right side (as the numbers) */
#define FE2LEFT   0x0080           /*   numbers: on the left side          */
#define FE2TELL   0x0100           /*   tell the callback of changes       */
#define FE2OWNHNT 0x0200           /*   the callback shows the hint        */
#define FE2NOSPC  0x1000           /*   text: no spaces                    */
#define FE2UPPER  0x2000           /*     capitals                         */
#define FE2CRS    0x4000           /*     lines end with CR, not space     */
#define FE2ASIS   0x8000           /*     not padded with spaces           */
#define FE2MOVE   0x1000           /*   list: choose by moving             */
#define FE2NOMARK 0x2000           /*     don't mark what is chosen        */
#define FE2SCROLL 0x4000           /*     the callback scrolls it          */
#define FE2SHOW   0x8000           /*     scroll to what is chosen         */
#define FE2H24    0x1000           /*   time: 24 hours                     */

struct fe2session {                /* one screen                           */
     struct fe2field *fields; /* Array of fields supplied by the calling module. */
     SHORT nfields; /* Number of fields in the session. */
     SHORT color;                  /*   of the current field               */
     HMCVFILE *mcvfile;            /*   where the messages are             */
     SHORT backgnd;                /*   message with the background        */
     SHORT flags; /* Flags controlling editor behavior. */
                                   /*   what happens; what a key does      */
     INT (*callback)(INT event,INT field,CHAR *data);
     INT (*keyrou)(INT field,INT key);
     SHORT field;                  /*   where the cursor is                */
     SHORT column;                 /*     in the field                     */
     SHORT line; /* Current line in the active field. */
     SHORT tipfield;               /*   the special fields                 */
     SHORT errfield; /* Field used for validation errors. */
     SHORT hintfield; /* Field used for contextual hints. */
     SHORT chosen;                 /*   for the FE2MENU field              */
     SHORT hintfor;                /*   field that the hint is for         */
};
#define FE2ENTER  0x0001           /*   Enter goes to the next field       */
#define FE2OPEN   0x1000           /*   is being used                      */

#define FE2BEGIN  100              /* events: starts, >1=no                */
#define FE2HIDE   102              /*   screen is given up, >1=no          */
#define FE2SAVE   103              /*   saved                                 */
#define FE2QUIT   104              /*   not saved                          */
#define FE2KEY    200              /*   a key that keyrou() let through    */
#define FE2INFO   201              /*   help                               */
#define FE2FINFO  300              /*   help for a field                   */
#define FE2PRESS  301              /*   button pressed                     */
#define FE2CHECK  302              /*   is the text ok?                    */
#define FE2GETTIP 303              /*   get the help line                  */
#define FE2GETHNT 304              /*   show the hint                      */
#define FE2CHANGE 305              /*   something new was chosen           */
#define FE2PREV   306              /*   list: line before, after this one, */
#define FE2NEXT   307              /*     or the first at or after it      */
#define FE2FIRST  308
#define FE2LINE   10000            /*   get the text of line 0-9999        */

#define FE2PAUSE  2                /* callback: wait for a key             */
#define FE2HIDEIT 3                /*   give up the screen                 */
#define FE2QUITIT 4                /*   finish, save or not                */
#define FE2SAVEIT 5
#define FE2DRAW   100              /*   draw the field again               */
#define FE2WRONG  201              /*   FE2CHECK: no                       */
#define FE2WRONG2 202

#define PREVFLD   1001             /* numbers of fields                    */
#define THISFLD   1002
#define NEXTFLD   1003

#define FE2OURKEY -1               /* keyrou(): the callback handles it    */

extern INT (*sessionshow)(struct fe2session *session,INT option,INT msgnum);
extern INT (*sessionhide)();
extern INT (*sessionexit)();
extern INT (*sessiondrawfield)();
extern INT (*sessionactivatefield)();
extern INT (*sessiondrawerror)();
extern INT (*sessionpadstring)();
extern GBOOL fe2linked;            /* is FEdit II there?                   */

INT fe2link(VOID);

#endif
