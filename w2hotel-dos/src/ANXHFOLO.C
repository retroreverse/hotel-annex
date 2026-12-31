/***************************************************************************
 *                                                                         *
 *   ANXHFOLO.C                                                            *
 *                                                                         *
 *   HOTELeconference Follow 1.09 for Worldgroup DOS, 7 February 1997, by  *
 *   annex.com, Inc. (Randall R. Spangler).                                *
 *                                                                         *
 *   Lets a user follow another one from room to room: "FOLLOW ME"         *
 *   allows it, "FOLLOW user" starts it.                                   *
 *                                                                         *
 *   Rebuilt from ANXHFOLO.DLL: the names of the exported functions are    *
 *   the original ones, those of the messages come from ANXHFOLO.MSG, the  *
 *   others and the comments are ours.                                     *
 *                                                                         *
 ***************************************************************************/

#include "gcomm.h"
#include "majorbbs.h"
#include "anxhfolo.h"
#include "anxaddon.h"

#define CANFOLLOW 1                /* user flag: others may follow him     */
#define NOLEADER  -1

struct follow {                    /* for every user                       */
     unsigned flags; /* Whether other users may follow this guest. */
     int leader;                   /*   who he follows                     */
};

void EXPORT init__anxhfolo(void);
int EXPORT anxversion__me(struct anxversion *answer);
int EXPORT anxrequest__me(int what,void *answer);
void EXPORT reload__anxhfolo(void);
int EXPORT anxreload__me(int again);
int EXPORT anxunload__me(int forgood);
void EXPORT end_funcs(void);
void folo_finish(void);
void folo_hangup(void);
int folo_hook(long event,int arg,char *text);

char dllversion[]="[[[DLLVERSION=1.09]]]"; /* Version marker stored in the DLL. */
unsigned long anxproductid=0L;             /* what the activation is for: nothing  */
char anxproduct[]=""; /* Product label supplied to the loader. */

struct module folo_module={        /* module interface block               */
     "",                           /*   name used to refer to this module  */
     NULL,                         /*   user logon supplemental routine    */
     NULL,                         /*   input routine if selected          */
     NULL,                         /*   status-input routine if selected   */
     NULL,                         /*   "injoth" routine for this module     */
     NULL,                         /*   user logoff supplemental routine   */
     folo_hangup,                  /*   hangup (lost carrier) routine      */
     NULL,                         /*   midnight cleanup routine           */
     NULL,                         /*   delete-account routine             */
     folo_finish                   /*   finish-up (sys shutdown) routine   */
};

int hotel_state=-1;                /* state of the users in the hotel      */

int folo_handle;                   /* our hook in the hotel                */
int hotel_substate;                /* substate while in a room             */
FILE *folo_mb;                     /* messages                             */
struct follow *follows;            /* of every user                        */
char *command; /* Configured command word for following. */
char *help_topic; /* Configured help topic for the follow command. */
struct follow *folptr;             /* of the current user                  */

ANXFREE

ANXVERSION("HOTELeconference Follow","1.09")

ANXREQUEST

/* Release the options allocated from the module's message catalog. */
void
free_options(void)
{
     free(command);
     free(help_topic);
}

/* Read the options, at any time. */
void EXPORT
reload__anxhfolo(void)
{
     static int loaded=FALSE;

     setmbk(folo_mb);
     if (loaded) {
          free_options();
     }
     else {
          loaded=TRUE;
     }
     command=stgopt(CMDWORD);
     help_topic=stgopt(HLPTOPIC);
     rstmbk();
}

/* Attach the add-on to the Hotel when loaded and forget its link on
 * unload. */
int
anxdepend__anxhotel(
int loaded)
{
     long events=HOTINPUT|HOTEXIT; /* Hotel events needed to track follower movement. */

     if (!loaded) {
          return(hotel_forget());
     }
     if (HotelInitialize()) {
          setmbk(folo_mb);
          folo_handle=(*HotelAddHook)(anxstgopt(ROOMTYPE),events,folo_hook,"Follow 1.09");
          rstmbk();
          if (!folo_handle) {
               catastro("HOTELeconference Follow COULDN'T HOOK HOTELECONFERENCE");
          }
     }
     return(1);
}

/* Start, also when loaded again. */
int EXPORT
anxreload__me(
int again)
{
     int i;

     if (!anxLoaderInit() && again) {
          return(0);
     }
     checkbbs("ANXHFOLO.DLL");
     stzcpy(folo_module.descrp,gmdnam("ANXHFOLO.MDF"),MNMSIZ);
     (*anxRegisterModule)(&folo_module);
     follows=(struct follow *)alczer(nterms*sizeof(struct follow));
     for (i=0 ; i < nterms ; i++) {
          follows[i].leader=NOLEADER;
     }
     folo_mb=opnmsg("ANXHFOLO.MCV");
     reload__anxhfolo();
     anxdepend__anxhotel(1);
     shocst("HOTELeconference Follow 1.09","(compiled w. Hotel1.09 & WG & BC4.5)");
     return(1);
}

/* Run the module reload entry point for its initial load. */
void EXPORT
init__anxhfolo(void)
{
     usrnum=-1;
     anxreload__me(0);
}

/* Finish. */
int EXPORT
anxunload__me(
int forgood)
{
     free(follows);
     free_options();
     clsmsg(folo_mb);
     if (hotellinked) {
          (*HotelRemoveHook)(folo_handle);
     }
     (*anxUnregisterModule)(&folo_module);
     return(1);
}

/* Unload the module from the host shutdown callback. */
void
folo_finish(void)
{
     anxunload__me(0);
}

/* Clear the caller's following state on disconnect. */
void
folo_hangup(void)
{
     setmem(&follows[usrnum],sizeof(struct follow),0);
     follows[usrnum].leader=NOLEADER;
}

/* FOLLOW user. */
void
start_following(
char *name)
{
     (*HotelSetFindMask)(NULL,0,1);
     if ((*HotelFindUsers)(name,32)) {
          othusn=(*HotelNextMask)((*HotelGetOutputMask)(),-1);
          othusp=&user[(*HotelNextMask)((*HotelGetOutputMask)(),-1)];
          othuap=uacoff((*HotelNextMask)((*HotelGetOutputMask)(),-1));
          othexp=extoff((*HotelNextMask)((*HotelGetOutputMask)(),-1));
          if (othusn == usrnum) {
               prfmsg(FOLSELF);
               return;
          }
          if (!(follows[othusn].flags&CANFOLLOW)) {
               prfmsg(NOLEAD,othuap->userid);
               return;
          }
          folptr->leader=othusn;
          prfmlt(GOTTAIL,command);
          (*HotelOutput)(0);
          clrmlt();
          prfmsg(FOLLOWNG,uacoff(folptr->leader)->userid,command);
     }
}

/* FOLLOW ... */
int
folo_input(void)
{
     char *name;

     if (margc == 1) {
          prfmsg(HELPFOLO,command,command,command,command,command);
          return(1);
     }
     if (margc == 2 && (sameas(margv[1],"help") || sameas(margv[1],"?"))) {
          prfmsg(HELPFOLO,command,command,command,command,command);
          return(1);
     }
     if (margc == 2 && sameas(margv[1],"off")) {
          folptr->flags&=~CANFOLLOW;
          folptr->leader=NOLEADER;
          prfmsg(FOLOFF,command,command);
          return(1);
     }
     if (margc == 2 && sameas(margv[1],"me")) {
          folptr->flags|=CANFOLLOW;
          prfmsg(FOLME,command,command);
          return(1);
     }
     name=margv[1];
     rstrin();
     start_following(name);
     return(1);
}

/* A leader left: move his followers. */
void
take_along(
int exit)
{
     int leader;
     int i;
     int moved;

     leader=usrnum;
     if (folptr->flags&CANFOLLOW) {
          prf("");
          outprf(usrnum);
          clrprf();
          for (i=0 ; i < nterms ; i++) {
               if (i != usrnum && user[i].class >= ACTUSR && user[i].state == hotel_state
                && user[i].substt == hotel_substate && follows[i].leader == usrnum) {
                    setmbk(folo_mb);
                    prfmsg(FOLLOWED,command);
                    rstmbk();
                    outprf(i);
                    clrprf();
                    curusr(i);
                    moved=(*HotelMoveUser)(exit);
                    prf("");
                    outprf(usrnum);
                    setmbk(folo_mb);
                    prfmsg(moved ? FOLLOWER : NOFOHERE,command);
                    rstmbk();
                    (*HotelPrintPrompt)(0);
                    curusr(leader);
               }
          }
     }
}

/* Help about FOLLOW. */
int
folo_help(
unsigned what,
int arg,
char *topic)
{
     char *word;

     switch (what) {
     case 1:
          if (topic != NULL) {
               word=topic;
               if (sameas(word,command) || sameto(word,help_topic)) {
                    setmbk(folo_mb);
                    prfmsg(HELPFOLO,command,command,command,command,command);
                    rstmbk();
                    return(1);
               }
          }
          else {
               prf("  %s",help_topic);
          }
          return(0);
     }
     return(0);
}

/* The hotel calls this. */
int
folo_hook(
long event,
int arg,
char *text)
{
     int rc;

     folptr=&follows[usrnum];
     if (event&HOTHELP) {
          return(folo_help(event&0xFFFF,arg,text));
     }
     if (event&HOTINPUT) {
          if (hotel_state < 0) {
               hotel_state=usrptr->state;
               hotel_substate=usrptr->substt;
          }
          if (sameas(margv[0],command)) {
               setmbk(folo_mb);
               if (hasmkey(KEYUSE)) {
                    rc=folo_input();
               }
               (*HotelPrintPrompt)();
               rstmbk();
               return(rc);
          }
          return(0);
     }
     if (event&HOTEXIT) {
          take_along(arg);
          return(0);
     }
     return(0);
}

/* Mark the end of the module routines. */
void EXPORT
end_funcs(void)
{
}
