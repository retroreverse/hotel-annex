/***************************************************************************
 *                                                                         *
 *   FEDIT.H                                                               *
 *                                                                         *
 *   Interface of Annex FEdit (ANXFEDIT.DLL), the full-screen editor.      *
 *                                                                         *
 ***************************************************************************/

#ifndef __FEDIT_H
#define __FEDIT_H

struct fefield {                   /* one field on the screen              */
     int locx;                     /*   column                             */
     int locy;                     /*   line                               */
     int width;                    /*   columns                            */
     int color;                    /*   screen attribute                   */
     int type;                     /*   one of the types below             */
     void *dest;                   /*   where the value is and goes        */
     void *source;                 /*   where it comes from, with FESOURCE */
     char *choices;                /*   the choices, or tips of all fields */
     int flags;
     long lowest;                  /*   limit; size of a choice or text    */
     long highest;                 /*   limit; number of choices           */
     char *text;                   /*   what is on the screen              */
     char spare[16];
};

#define FEYESNO   0                /* types: YES or NO                     */
#define FECHOICE  1                /*   one of the choices                 */
#define FEINT     2                /*   number                             */
#define FELONG    3
#define FETEXT    4                /*   text                               */
#define FEMORE    5                /*   next line of the text above        */
#define FEUSER    6                /*   User-ID                            */
#define FEERROR   7                /*   line for error messages            */
#define FETIPS    8                /*   line with the tip of the field     */
#define FELABEL   9                /*   text only                          */

#define FEMUST    0x0001           /* flags: must not be empty             */
#define FEFIXED   0x0010           /*   the user can't get there           */
#define FESTARS   0x0020           /*   password                           */
#define FEUPPER   0x0040           /*   upper case                         */
#define FENOSPC   0x0080           /*   no spaces                          */
#define FEHIDDEN  0x0100           /*   not shown                          */
#define FECALL    0x0200           /*   call fieldswitch() for a new value */
#define FEGOESON  0x4000           /*   goes on in the next field          */

struct fesession {                 /* a screen                             */
     int flags;
     struct fefield *fields;
     int nfields;
     int start;                    /*   where the cursor is first          */
     long spare;
     int color;                    /*   of the active field                */
     union {
          FILE **mb;               /*   message file of the template       */
          char *text;              /*     or, without a number, its text   */
     } template;
     int msgnum;
     int (*fieldswitch)();         /*   (field,why): new value, or help    */
     void (*whendone)();           /*   (saved)                            */
     int (*keyhandler)();          /*   (chan,field,key): control keys;    */
                                   /*     0=done, 1=go on, -1=call         */
                                   /*     fieldswitch() with FEKEY         */
     int errfield;                 /*   -1=find it                         */
     int tipfield;
};

#define FESOURCE  0x0004           /* flags: values come from "source"     */
#define FENOWRAP  0x0008           /*   stop at the last field             */
#define FENOANSI  0x0020           /*   set here: user has no ANSI         */
#define FEANYWAY  0x0040           /*   start even so                      */

#define FENEW     0                /* fieldswitch(): new value             */
#define FEHELP    1                /*   user wants help                    */
#define FEKEY     2                /*   keyhandler() has returned -1       */

#define FEOK      0                /*   answers: fine                      */
#define FEBAD     1                /*     stay in the field                */
#define FECLEAR   2                /*     and make it empty                */
#define FEUNDO    3                /*     and put the old text back        */
#define FERELOAD  4                /*     and take the value of "dest"     */
#define FEDEFAULT 5                /*     and take that of "source"        */
#define FEPAUSE   6                /*   after help: wait for a key         */

#endif
