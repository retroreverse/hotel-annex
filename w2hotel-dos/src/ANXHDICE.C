/***************************************************************************
 *                                                                         *
 *   ANXHDICE.C                                                            *
 *                                                                         *
 *   HOTELeconference Dice 1.09 for Worldgroup DOS, 7 February 1997, by    *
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

void EXPORT init__anxhdice(void);
int EXPORT anxversion__me(struct anxversion *answer);
int EXPORT anxrequest__me(int what,void *answer);
void EXPORT reload__anxhdice(void);
int EXPORT anxreload__me(int again);
int EXPORT anxunload__me(int forgood);
void EXPORT dice_end_funcs(void);
void dice_finish(void);
void dice_hangup(void);
int dice_hook(long event,int arg,char *text);

char dllversion[]="[[[DLLVERSION=1.09]]]"; /* Embedded DLL version marker. */
unsigned long anxproductid=0L;             /* what the activation is for: nothing  */
char anxproduct[]=""; /* Product name exposed to the module loader. */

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

int dice_handle;                   /* our hook in the hotel                */
FILE *dice_mb;                     /* messages                             */
unsigned *flags;                   /* of every user                        */
char *use_key;                     /* key for the dice                     */
char *dice_command; /* Configured command word for rolling dice. */
char *roll_command; /* Alternate command word for rolling dice. */
char *help_topic; /* Configured help topic for the dice add-on. */
unsigned *flagptr;                 /* flags of the current user            */

ANXFREE

ANXVERSION("HOTELeconference Dice","1.09")

ANXREQUEST

/* Release the options allocated from the module's message catalog. */
void
free_options(void)
{
     free(use_key);
     free(dice_command);
     free(roll_command);
     free(help_topic);
}

/* Read the options, at any time. */
void EXPORT
reload__anxhdice(void)
{
     static int loaded=FALSE;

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
int
anxdepend__anxhotel(
int loaded)
{
     long events=HOTINPUT;

     if (!loaded) {
          return(hotel_forget());
     }
     if (HotelInitialize()) {
          setmbk(dice_mb);
          dice_handle=(*HotelAddHook)(anxstgopt(ROOMTYPE),events,dice_hook,"Dice 1.09");
          rstmbk();
          if (!dice_handle) {
               catastro("DICE COULDN'T HOOK HOTELECONFERENCE");
          }
     }
     return(1);
}

/* Start, also when loaded again. */
int EXPORT
anxreload__me(
int again)
{
     if (!anxLoaderInit() && again) {
          return(0);
     }
     checkbbs("ANXHDICE.DLL");
     stzcpy(dice_module.descrp,gmdnam("anxhdice.mdf"),MNMSIZ);
     (*anxRegisterModule)(&dice_module);
     flags=(unsigned *)alczer(nterms*sizeof(int));
     dice_mb=opnmsg("anxhdice.mcv");
     reload__anxhdice();
     anxdepend__anxhotel(1);
     shocst("HOTELeconference Dice 1.09","(cmd '%s', compiled w. Hotel1.09 & WG & BC4.5)",dice_command);
     return(1);
}

/* Run the module reload entry point for its initial load. */
void EXPORT
init__anxhdice(void)
{
     usrnum=-1;
     anxreload__me(0);
}

/* Finish. */
int EXPORT
anxunload__me(
int forgood)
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
void
dice_finish(void)
{
     anxunload__me(0);
}

/* Clear the per-channel dice state on disconnect. */
void
dice_hangup(void)
{
     setmem(&flags[usrnum],sizeof(int),0);
}

/* A random number, 0 to limit-1. */
int
random_below(
int limit)
{
     static unsigned range=RAND_MAX+1;
     static int first=TRUE;
     static int table[NRANDOM];
     static int last;
     int i;

     if (first) {
          first=FALSE;
          srand(time(NULL));
          for (i=0 ; i < 98 ; i++) {
               rand();
          }
          for (i=0 ; i < NRANDOM ; i++) {
               table[i]=rand();
          }
          last=rand();
     }
     i=last*(long)NRANDOM/range;
     last=table[i];
     table[i]=rand();
     return((long)limit*last/range);
}

/* Parse a dice expression, roll the requested dice, and report the
 * result. */
void
roll_dice(
char *text)
{
     int ndice=1; /* Number of dice to roll. */
     int sides=DEFSIDES; /* Number of sides on one die. */
     int total; /* Sum of all dice rolled for the request. */
     int roll;
     int i;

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
          sides=atoi(text+1);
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
          total=roll=random_below(sides)+1;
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
int
roll_input(void)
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
int
dice_input(void)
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
int
dice_help(
unsigned what,
int arg,
char *topic)
{
     char *word;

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
int
dice_hook(
long event,
int arg,
char *text)
{
     int rc;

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
void EXPORT
dice_end_funcs(void)
{
}
