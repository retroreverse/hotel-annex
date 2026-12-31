/***************************************************************************
 *                                                                         *
 *   ANXH8BAL.C                                                            *
 *                                                                         *
 *   HOTELeconference 8Ball 2.00 for Worldgroup NT, 12 June 1998, by       *
 *   annex.com, Inc. (Randall R. Spangler).                                *
 *                                                                         *
 *   The magic eight ball: answers questions in the rooms of the hotel.    *
 *                                                                         *
 *   Rebuilt from ANXH8BAL.DLL: the names of the exported functions are    *
 *   the original ones, those of the messages come from ANXH8BAL.MSG, the  *
 *   others and the comments are ours.                                     *
 *                                                                         *
 ***************************************************************************/

#include "gcomm.h"
#include "majorbbs.h"
#include "anxh8bal.h"
#include "anxaddon.h"
#include <stdlib.h>
#include <time.h>

VOID EXPORT init__anxh8bal(VOID);
SHORT EXPORT anxversion__me(struct anxversion *answer);
INT EXPORT anxrequest__me(INT what,VOID *answer);
VOID EXPORT reload__anxh8bal(VOID);
SHORT EXPORT anxreload__me(SHORT again);
SHORT EXPORT anxunload__me(SHORT forgood);
VOID EXPORT end_funcs(VOID);
VOID ball_finish(VOID);
VOID ball_hangup(VOID);
INT ball_hook(LONG event,SHORT arg,CHAR *text);

CHAR dllversion[]="[[[DLLVERSION=2.00]]]"; /* Embedded DLL version marker. */
ULONG anxproductid=0L;             /* what the activation is for: nothing  */
CHAR anxproduct[]=""; /* Product name exposed to the module loader. */

struct module ball_module={        /* module interface block               */
     "",                           /*   name used to refer to this module  */
     NULL,                         /*   user logon supplemental routine      */
     NULL,                         /*   input routine if selected            */
     NULL,                         /*   status-input routine if selected     */
     NULL,                         /*   "injoth" routine for this module     */
     NULL,                         /*   user logoff supplemental routine     */
     ball_hangup,                  /*   hangup (lost carrier) routine        */
     NULL,                         /*   midnight cleanup routine             */
     NULL,                         /*   delete-account routine               */
     ball_finish                   /*   finish-up (sys shutdown) routine     */
};

INT ball_handle;                   /* our hook in the hotel                */
HMCVFILE ball_mb;                  /* messages                             */
LONG *lasttime;                    /* when each user asked last            */
CHAR *use_key;                     /* key for the ball                     */
CHAR *force_key;                   /* key to choose the answer, no delay   */
CHAR *command; /* Configured command word for the 8-Ball. */
INT nreplies;                      /* number of answers                    */
INT delay;                         /* seconds between two questions        */

ANXVERSION("HOTELeconference 8Ball","2.00")

ANXREQUEST

/* Release the options allocated from the module's message catalog. */
VOID
free_options(VOID)
{
     free(use_key);
     free(force_key);
     free(command);
}

/* Read the options, at any time. */
VOID EXPORT
reload__anxh8bal(VOID)
{
     static GBOOL loaded=FALSE;

     setmbk(ball_mb);
     if (loaded) {
          free_options();
     }
     else {
          loaded=TRUE;
     }
     use_key=stgopt(KEYUSE);
     force_key=stgopt(KEYFORCE);
     command=stgopt(CMDWORD);
     nreplies=numopt(RPCOUNT,1,1000);
     delay=numopt(DELAY,1,3600);
     rstmbk();
}

/* Attach the add-on to the Hotel when loaded and forget its link on
 * unload. */
SHORT
anxdepend__anxhotel(
SHORT loaded)
{
     INT events=HOTINPUT;

     if (!loaded) {
          return(hotel_forget());
     }
     if (HotelInitialize()) {
          setmbk(ball_mb);
          ball_handle=(*HotelAddHook)(anxstgopt(ROOMTYPE),events,ball_hook,"8Ball 2.00");
          rstmbk();
          if (!ball_handle) {
               catastro("8BALL COULDN'T HOOK HOTELECONFERENCE");
          }
     }
     return(1);
}

/* Start, also when loaded again. */
SHORT EXPORT
anxreload__me(
SHORT again)
{
     if (!anxLoaderInit() && again) {
          return(0);
     }
     stzcpy(ball_module.descrp,gmdnam("anxh8bal.mdf"),MNMSIZ);
     (*anxRegisterModule)(&ball_module);
     lasttime=(LONG *)alczer(nterms*sizeof(LONG));
     ball_mb=opnmsg("anxh8bal.mcv");
     reload__anxh8bal();
     anxdepend__anxhotel(1);
     shocst("HOTELeconference 8Ball 2.00","(cmd '%s', compiled w. Hotel2.00 & 3.00b)",command);
     return(1);
}

/* Run the module reload entry point for its initial load. */
VOID EXPORT
init__anxh8bal(VOID)
{
     usrnum=-1;
     anxreload__me(0);
}

/* Finish. */
SHORT EXPORT
anxunload__me(
SHORT forgood)
{
     free(lasttime);
     free_options();
     clsmsg(ball_mb);
     if (hotellinked) {
          (*HotelRemoveHook)(ball_handle);
     }
     (*anxUnregisterModule)(&ball_module);
     return(1);
}

/* Unload the module from the host shutdown callback. */
VOID
ball_finish(VOID)
{
     anxunload__me(0);
}

/* Clear the per-channel 8-Ball state on disconnect. */
VOID
ball_hangup(VOID)
{
     lasttime[usrnum]=0L;
}

/* Answer a question. */
VOID
consult(
CHAR *question)
{
     GBOOL forced=FALSE;
     INT reply;

     if (sameto("/REPLY",question) && haskey(force_key)) {
          reply=atoi(question+6);
          reply--;
          while (*question != '\0' && *question != ' ') {
               question++;
          }
          while (*question != '\0' && *question == ' ') {
               question++;
          }
          if (reply >= 0 && reply < nreplies) {
               forced=TRUE;
          }
     }
     if (*question != '\0') {
          prfmlt(CONSULTO,(*HotelUserPronoun)(usrnum,2,0,1),question);
     }
     else {
          prfmlt(CONSULT,(*HotelUserPronoun)(usrnum,2,0,1));
     }
     if (!forced) {
          reply=(LONG)rand()*nreplies/((LONG)RAND_MAX+1L);
     }
     prfmsg(REPLY01+reply);
     (*HotelSetFindMask)(NULL,0,22);
     (*HotelOutput)(4);
}

/* Answer an 8-Ball question or display command help. */
INT
ball_input(VOID)
{
     CHAR *question;
     LONG now;

     now=time(NULL);
     if (margc == 2 && (sameas(margv[1],"help") || sameas(margv[1],"?"))) {
          prfmsg(HELPADDO);
          return(1);
     }
     if (now < lasttime[usrnum]+delay && !haskey(force_key)) {
          prfmsg(NODELAY);
          return(1);
     }
     question=margv[1];
     rstrin();
     if (margc <= 1) {
          question="";
     }
     consult(question);
     lasttime[usrnum]=now;
     return(1);
}

/* Help about the ball. */
INT
ball_help(
USHORT what,
SHORT arg,
CHAR *topic)
{
     CHAR *word;

     switch (what) {
     case 1:
          if (topic != NULL) {
               word=topic;
               if (sameas(word,command)) {
                    setmbk(ball_mb);
                    prfmsg(HELPADDO);
                    rstmbk();
                    return(1);
               }
          }
          else {
               prf("  %s",command);
          }
          return(0);
     }
     return(0);
}

/* The hotel calls this. */
INT
ball_hook(
LONG event,
SHORT arg,
CHAR *text)
{
     INT rc;

     if (!haskey(use_key)) {
          return(0);
     }
     if (event&HOTHELP) {
          return(ball_help(event&0xFFFF,arg,text));
     }
     if (event&HOTINPUT) {
          if (!sameas(margv[0],command)) {
               return(0);
          }
          setmbk(ball_mb);
          rc=ball_input();
          rstmbk();
          return(rc);
     }
     return(0);
}

/* Mark the end of the module routines. */
VOID EXPORT
end_funcs(VOID)
{
}
