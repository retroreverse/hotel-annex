/***************************************************************************
 *                                                                         *
 *   ANXHFOLO.C                                                            *
 *                                                                         *
 *   HOTELeconference Follow 2.00 for Worldgroup NT, 12 June 1998, by      *
 *   annex.com, Inc. (Randall R. Spangler).                                *
 *                                                                         *
 *   Lets a user follow another one from room to room: "FOLLOW ME" allows it,*
 *   "FOLLOW user" starts it.                                              *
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
     USHORT flags; /* Whether other users may follow this guest. */
     SHORT leader;                 /*   who he follows                     */
};

VOID EXPORT init__anxhfolo(VOID);
SHORT EXPORT anxversion__me(struct anxversion *answer);
INT EXPORT anxrequest__me(INT what,VOID *answer);
VOID EXPORT reload__anxhfolo(VOID);
SHORT EXPORT anxreload__me(SHORT again);
SHORT EXPORT anxunload__me(SHORT forgood);
VOID EXPORT end_funcs(VOID);
VOID folo_finish(VOID);
VOID folo_hangup(VOID);
INT folo_hook(LONG event,SHORT arg,CHAR *text);

CHAR dllversion[]="[[[DLLVERSION=2.00]]]"; /* Version marker stored in the DLL. */
ULONG anxproductid=0L;             /* what the activation is for: nothing  */
CHAR anxproduct[]=""; /* Product label supplied to the loader. */

struct module folo_module={        /* module interface block               */
     "",                           /*   name used to refer to this module  */
     NULL,                         /*   user logon supplemental routine      */
     NULL,                         /*   input routine if selected            */
     NULL,                         /*   status-input routine if selected     */
     NULL,                         /*   "injoth" routine for this module     */
     NULL,                         /*   user logoff supplemental routine     */
     folo_hangup,                  /*   hangup (lost carrier) routine        */
     NULL,                         /*   midnight cleanup routine             */
     NULL,                         /*   delete-account routine               */
     folo_finish                   /*   finish-up (sys shutdown) routine     */
};

INT hotel_state=-1;                /* state of the users in the hotel      */

INT folo_handle;                   /* our hook in the hotel                */
INT hotel_substate;                /* substate while in a room             */
HMCVFILE folo_mb;                  /* messages                             */
struct follow *follows;            /* of every user                        */
CHAR *command; /* Configured command word for following. */
CHAR *help_topic; /* Configured help topic for the follow command. */
struct follow *folptr;             /* of the current user                  */

ANXVERSION("HOTELeconference Follow","2.00")

ANXREQUEST

/* Release the options allocated from the module's message catalog. */
VOID
free_options(VOID)
{
     free(command);
     free(help_topic);
}

/* Read the options, at any time. */
VOID EXPORT
reload__anxhfolo(VOID)
{
     static GBOOL loaded=FALSE;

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
SHORT
anxdepend__anxhotel(
SHORT loaded)
{
     INT events=HOTINPUT|HOTEXIT; /* Hotel events needed to track follower movement. */

     if (!loaded) {
          return(hotel_forget());
     }
     if (HotelInitialize()) {
          setmbk(folo_mb);
          folo_handle=(*HotelAddHook)(anxstgopt(ROOMTYPE),events,folo_hook,"Follow 2.00");
          rstmbk();
          if (!folo_handle) {
               catastro("HOTELeconference Follow COULDN'T HOOK HOTELECONFERENCE");
          }
     }
     return(1);
}

/* Start, also when loaded again. */
SHORT EXPORT
anxreload__me(
SHORT again)
{
     INT i;

     if (!anxLoaderInit() && again) {
          return(0);
     }
     stzcpy(folo_module.descrp,gmdnam("ANXHFOLO.MDF"),MNMSIZ);
     (*anxRegisterModule)(&folo_module);
     follows=(struct follow *)alczer(nterms*sizeof(struct follow));
     for (i=0 ; i < nterms ; i++) {
          follows[i].leader=NOLEADER;
     }
     folo_mb=opnmsg("ANXHFOLO.MCV");
     reload__anxhfolo();
     anxdepend__anxhotel(1);
     shocst("HOTELeconference Follow 2.00","(compiled w. Hotel2.00 & 3.00b)");
     return(1);
}

/* Run the module reload entry point for its initial load. */
VOID EXPORT
init__anxhfolo(VOID)
{
     usrnum=-1;
     anxreload__me(0);
}

/* Finish. */
SHORT EXPORT
anxunload__me(
SHORT forgood)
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
VOID
folo_finish(VOID)
{
     anxunload__me(0);
}

/* Clear the caller's following state on disconnect. */
VOID
folo_hangup(VOID)
{
     setmem(&follows[usrnum],sizeof(struct follow),0);
     follows[usrnum].leader=NOLEADER;
}

/* FOLLOW user. */
VOID
start_following(
CHAR *name)
{
     (*HotelSetFindMask)(NULL,0,1);
     if ((*HotelFindUsers)(name,32)) {
          othusn=(*HotelNextMask)((*HotelGetOutputMask)(),-1);
          othusp=usroff((*HotelNextMask)((*HotelGetOutputMask)(),-1));
          othuap=uacoff((*HotelNextMask)((*HotelGetOutputMask)(),-1));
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
INT
folo_input(VOID)
{
     CHAR *name;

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
VOID
take_along(
SHORT exit)
{
     INT leader;
     INT moved;
     INT i;

     leader=usrnum;
     if (folptr->flags&CANFOLLOW) {
          prf("");
          outprf(usrnum);
          clrprf();
          for (i=0 ; i < nterms ; i++) {
               if (i != usrnum && usroff(i)->usrcls >= ACTUSR && usroff(i)->state == hotel_state
                && usroff(i)->substt == hotel_substate && follows[i].leader == usrnum) {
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
                    (*HotelPrintPrompt)();
                    curusr(leader);
               }
          }
     }
}

/* Help about FOLLOW. */
INT
folo_help(
USHORT what,
SHORT arg,
CHAR *topic)
{
     CHAR *word;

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
INT
folo_hook(
LONG event,
SHORT arg,
CHAR *text)
{
     INT rc;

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
VOID EXPORT
end_funcs(VOID)
{
}
