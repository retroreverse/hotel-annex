/***************************************************************************
 *                                                                         *
 *   ANXHDICE.C                                                            *
 *                                                                         *
 *   HOTELeconference Dice 2.00 for Worldgroup NT, 12 June 1998, by        *
 *   annex.com, Inc. (Randall R. Spangler).                                *
 *                                                                         *
 *   Lets the users roll dice in the rooms of the hotel.                   *
 *                                                                         *
 *   Rebuilt from ANXHDICE.DLL: the names of the exported functions are    *
 *   the original ones, those of the messages come from ANXHDICE.MSG, the  *
 *   others and the comments are ours.                                     *
 *                                                                         *
 ***************************************************************************/

#include "gcomm.h"
#include "majorbbs.h"
#include "anxhdice.h"
#include "anxaddon.h"
#include <time.h>

#define MAXDICE   50               /* most dice at a time                  */
#define DEFSIDES  6
#define MAXSIDES  100
#define NRANDOM   49               /* size of the table of random numbers  */

#define DICEON_FL 1                /* user flag: dice rolling is on        */

VOID EXPORT init__anxhdice(VOID);
SHORT EXPORT anxversion__me(struct anxversion *answer);
INT EXPORT anxrequest__me(INT what,VOID *answer);
VOID EXPORT reload__anxhdice(VOID);
SHORT EXPORT anxreload__me(SHORT again);
SHORT EXPORT anxunload__me(SHORT forgood);
VOID EXPORT end_funcs(VOID);
VOID dice_finish(VOID);
VOID dice_hangup(VOID);
INT dice_hook(LONG event,SHORT arg,CHAR *text);

CHAR dllversion[]="[[[DLLVERSION=2.00]]]"; /* Embedded DLL version marker. */
ULONG anxproductid=0L;             /* what the activation is for: nothing  */
CHAR anxproduct[]=""; /* Product name exposed to the module loader. */

struct module dice_module={        /* module interface block               */
     "",                           /*   name used to refer to this module  */
     NULL,                         /*   user logon supplemental routine    */
     NULL,                         /*   input routine if selected          */
     NULL,                         /*   status-input routine if selected   */
     NULL,                         /*   "injoth" routine for this module   */
     NULL,                         /*   user logoff supplemental routine   */
     dice_hangup,                  /*   hangup (lost carrier) routine      */
     NULL,                         /*   midnight cleanup routine           */
     NULL,                         /*   delete-account routine             */
     dice_finish                   /*   finish-up (sys shutdown) routine   */
};

INT dice_handle;                   /* our hook in the hotel                */
HMCVFILE dice_mb;                  /* messages                             */
USHORT *flags;                     /* of every user                        */
CHAR *use_key;                     /* key for the dice                     */
CHAR *dice_command; /* Configured command word for rolling dice. */
CHAR *roll_command; /* Alternate command word for rolling dice. */
CHAR *help_topic; /* Configured help topic for the dice add-on. */
USHORT *flagptr;                   /* flags of the current user            */

ANXVERSION("HOTELeconference Dice","2.00")

ANXREQUEST

/* Release the options allocated from the module's message catalog. */
VOID
free_options(VOID)
{
     free(use_key);
     free(dice_command);
     free(roll_command);
     free(help_topic);
}

/* Read the options, at any time. */
VOID EXPORT
reload__anxhdice(VOID)
{
     static GBOOL loaded=FALSE;

     setmbk(dice_mb);
     if (loaded) {
          free_options();
     }
     else {
          loaded=TRUE;
     }
     use_key=stgopt(KEYUSE);
     dice_command=stgopt(CMDDICE);
     roll_command=stgopt(CMDROLL);
     help_topic=stgopt(HLPTOPIC);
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
          setmbk(dice_mb);
          dice_handle=(*HotelAddHook)(anxstgopt(ROOMTYPE),events,dice_hook,"Dice 2.00");
          rstmbk();
          if (!dice_handle) {
               catastro("DICE COULDN'T HOOK HOTELECONFERENCE");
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
     stzcpy(dice_module.descrp,gmdnam("anxhdice.mdf"),MNMSIZ);
     (*anxRegisterModule)(&dice_module);
     flags=(USHORT *)alczer(nterms*sizeof(SHORT));
     dice_mb=opnmsg("anxhdice.mcv");
     reload__anxhdice();
     anxdepend__anxhotel(1);
     shocst("HOTELeconference Dice 2.00","(cmd '%s', compiled w. Hotel2.00 & 3.00b)",dice_command);
     return(1);
}

/* Run the module reload entry point for its initial load. */
VOID EXPORT
init__anxhdice(VOID)
{
     usrnum=-1;
     anxreload__me(0);
}

/* Finish. */
SHORT EXPORT
anxunload__me(
SHORT forgood)
{
     free(flags);
     free_options();
     clsmsg(dice_mb);
     if (hotellinked) {
          (*HotelRemoveHook)(dice_handle);
     }
     (*anxUnregisterModule)(&dice_module);
     return(1);
}

/* Unload the module from the host shutdown callback. */
VOID
dice_finish(VOID)
{
     anxunload__me(0);
}

/* Clear the per-channel dice state on disconnect. */
VOID
dice_hangup(VOID)
{
     setmem(&flags[usrnum],sizeof(SHORT),0);
}

/* A random number, 0 to limit-1. */
INT
random_below(
INT limit)
{
     static INT table[NRANDOM];
     static INT last;
     static ULONG range=RAND_MAX+1UL;
     static GBOOL first=TRUE;
     INT i;

     if (first) {
          first=FALSE;
          srand(time(NULL)&0xFFFF);
          for (i=0 ; i < 98 ; i++) {
               rand();
          }
          for (i=0 ; i < NRANDOM ; i++) {
               table[i]=rand();
          }
          last=rand();
     }
     i=last*NRANDOM/range;
     last=table[i];
     table[i]=rand();
     return(limit*last/range);
}

/* Parse a dice expression, roll the requested dice, and report the
 * result. */
VOID
roll_dice(
CHAR *text)
{
     INT ndice=1; /* Number of dice to roll. */
     INT sides=DEFSIDES; /* Number of sides on one die. */
     INT total; /* Sum of all dice rolled for the request. */
     INT roll;
     INT i;

     if (isdigit(*text)) {
          ndice=atoi(text);
          if (ndice < 1 || ndice > MAXDICE) {
               prfmsg(BADNDICE,MAXDICE);
               return;
          }
          while (*text != '\0' && isdigit(*text)) {
               text++;
          }
     }
     if (toupper(*text) == 'D' && isdigit(text[1])) {
          text++;
          sides=atoi(text);
          if (sides < 2 || sides > MAXSIDES) {
               prfmsg(BADDTYPE,MAXSIDES);
               return;
          }
     }
     if (ndice == 1) {
          roll=random_below(sides)+1;
          prfmlt(ROLLADIE,(*HotelUserPronoun)(usrnum,2,0,1),sides,roll);
     }
     else {
          roll=random_below(sides)+1;
          total=roll;
          prfmlt(ROLLDIEH,(*HotelUserPronoun)(usrnum,2,0,1),ndice,sides,roll);
          for (i=2 ; i < ndice ; i++) {
               roll=random_below(sides)+1;
               total+=roll;
               prfmlt(ROLLDIEM,roll);
          }
          roll=random_below(sides)+1;
          total+=roll;
          prfmlt(ROLLDIEL,roll,total);
     }
     (*HotelSetFindMask)(NULL,0,22);
     (*HotelOutput)(4);
}

/* ROLL ... */
INT
roll_input(VOID)
{
     if (margc == 1) {
          prfmsg(HELPDICE);
          return(1);
     }
     if (margc == 2 && (sameas(margv[1],"help") || sameas(margv[1],"?"))) {
          prfmsg(HELPDICE);
          return(1);
     }
     if (margc == 2 && sameas(margv[1],"off")) {
          *flagptr&=~DICEON_FL;
          prfmsg(DICEOFF);
          return(1);
     }
     if (margc == 2) {
          roll_dice(margv[1]);
          return(1);
     }
     return(0);
}

/* DICE ... */
INT
dice_input(VOID)
{
     if (margc == 1) {
          prfmsg(HELPDICE);
          return(1);
     }
     if (margc == 2 && sameas(margv[1],"help")) {
          prfmsg(HELPDICE);
          return(1);
     }
     if (margc == 2 && sameas(margv[1],"on")) {
          *flagptr|=DICEON_FL;
          prfmsg(DICEON);
          return(1);
     }
     if (margc == 2 && sameas(margv[1],"off")) {
          *flagptr&=~DICEON_FL;
          prfmsg(DICEOFF);
          return(1);
     }
     return(0);
}

/* Help about dice. */
INT
dice_help(
USHORT what,
SHORT arg,
CHAR *topic)
{
     CHAR *word;

     switch (what) {
     case 1:
          if (topic != NULL) {
               word=topic;
               if (sameas(word,dice_command) || sameas(word,roll_command) || sameto(word,help_topic)) {
                    setmbk(dice_mb);
                    prfmsg(HELPDICE);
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
dice_hook(
LONG event,
SHORT arg,
CHAR *text)
{
     INT rc;

     if (event&HOTHELP) {
          return(dice_help(event&0xFFFF,arg,text));
     }
     if (event&HOTINPUT) {
          flagptr=&flags[usrnum];
          if (sameas(margv[0],dice_command)) {
               setmbk(dice_mb);
               if (haskey(use_key)) {
                    rc=dice_input();
               }
               rstmbk();
               return(rc);
          }
          if ((*flagptr&DICEON_FL) && sameas(margv[0],roll_command)) {
               setmbk(dice_mb);
               if (haskey(use_key)) {
                    rc=roll_input();
               }
               rstmbk();
               return(rc);
          }
          return(0);
     }
     return(0);
}

/* Mark the end of the module routines. */
VOID EXPORT
end_funcs(VOID)
{
}
