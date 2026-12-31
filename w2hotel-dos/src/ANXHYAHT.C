/***************************************************************************
 *                                                                         *
 *   ANXHYAHT.C                                                            *
 *                                                                         *
 *   HOTELeconference Yahtzee 1.09 for Worldgroup DOS, 7 February 1997, by *
 *   annex.com, Inc. (Randall R. Spangler).                                *
 *                                                                         *
 *   Yahtzee, a game with dice, in the rooms of the hotel: everybody plays *
 *   alone, the ten best scores are kept in the hotel's "environment".     *
 *                                                                         *
 *   Rebuilt from ANXHYAHT.DLL: the names of the exported functions are    *
 *   the original ones, those of the messages come from ANXHYAHT.MSG, the  *
 *   others and the comments are ours.                                     *
 *                                                                         *
 ***************************************************************************/

#include "gcomm.h"
#include "majorbbs.h"
#include "anxhyaht.h"
#include "anxaddon.h"
#include "anxact.h"
#include "licyaht.h"
#include <time.h>

#define NRANDOM   49               /* size of the table of random numbers  */
#define NSLOTS    13               /* lines of the score sheet             */
#define NUPPER    6                /*   of them in the upper section       */
#define YAHTZEE   11               /*   the line for five of a kind        */
#define NDICE     5
#define NTOP      10               /* number of best scores                */
#define BONUSMIN  63               /* upper section: points for the bonus  */
#define BONUS     35
#define LASTTURN  3                /* rolls in a turn                      */
#define NOTTAKEN  -1               /* score of a line that is still free   */

#define PLAYING   1                /* user flag: may leave out the command */

struct game {                      /* a game                               */
     int score[NSLOTS]; /* Recorded scores by category. */
     int die[NDICE]; /* Current dice values. */
     int roll;                     /*   0=over, 1 to 3, 4=show the scores  */
};

struct player {                    /* for every user                       */
     int flags; /* Per-channel Yahtzee state flags. */
     struct game *game; /* Active Yahtzee score card and dice state. */
};

void EXPORT init__anxhyaht(void);
int EXPORT anxversion__me(struct anxversion *answer);
int EXPORT anxrequest__me(int what,void *answer);
void EXPORT reload__anxhyaht(void);
int EXPORT anxreload__me(int again);
int EXPORT anxunload__me(int forgood);
void EXPORT yaht_end_funcs(void);
void yaht_finish(void);
void yaht_hangup(void);
int yaht_hook(long event,int arg,char *text);

char dllversion[]="[[[DLLVERSION=1.09]]]"; /* Embedded DLL version marker. */
unsigned long anxproductid=ACTPRODID;      /* what the activation is for           */
char anxproduct[]=ACTPRODUCT; /* Product name exposed to the module loader. */

struct module yaht_module={        /* module interface block               */
     "",                           /*   name used to refer to this module  */
     NULL,                         /*   user logon supplemental routine    */
     NULL,                         /*   input routine if selected          */
     NULL,                         /*   status-input routine if selected   */
     NULL,                         /*   "injoth" routine for this module     */
     NULL,                         /*   user logoff supplemental routine   */
     yaht_hangup,                  /*   hangup (lost carrier) routine      */
     NULL,                         /*   midnight cleanup routine           */
     NULL,                         /*   delete-account routine             */
     yaht_finish                   /*   finish-up (sys shutdown) routine   */
};

char own_best[]="YTZHI:";          /* names in the environment: of a user, */
char top_section[]="~~ANXHYAHT~~"; /*   of the game,                       */
char top_name[]="TN%d:";           /*   user with a top score              */
char top_score[]="TS%d:";          /*   and the score                      */
char slot_names[NSLOTS][15]={ /* Labels shown for the scoring categories. */
     "Ones","Twos","Threes","Fours","Fives","Sixes","3 of a Kind","4 of a Kind",
     "Full House","Small Straight","Large Straight","YAHTZEE!","Chance"
};
char slot_letters[]="123456GHIJKLM"; /* Input letters assigned to scoring categories. */

int yaht_handle;                   /* our hook in the hotel                */
FILE *yaht_mb;                     /* messages                             */
struct player *players;            /* every user                           */
char *use_key;                     /* key for the game                     */
char *command; /* Configured command word for Yahtzee. */
char *help_topic; /* Configured help topic for the Yahtzee add-on. */
struct player *plrptr;             /* the current user                     */
struct game *game;                 /*   and the user's game                */

/* Used by ANXACT.C. */
void
scramble(
unsigned long *number)
{
     *number=*number*ACTSTEP;
}

ANXPRODVERSION("HOTELeconference Yahtzee","1.09")

ANXPRODREQUEST

/* Release the options allocated from the module's message catalog. */
void
free_options(void)
{
     free(use_key);
     free(command);
     free(help_topic);
}

/* Read the options, at any time. */
void EXPORT
reload__anxhyaht(void)
{
     static int loaded=FALSE;

     setmbk(yaht_mb);
     if (loaded) {
          free_options();
     }
     else {
          loaded=TRUE;
     }
     use_key=stgopt(KEYUSE);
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
     long events=HOTINPUT;

     if (!loaded) {
          return(hotel_forget());
     }
     if (HotelInitialize()) {
          setmbk(yaht_mb);
          yaht_handle=(*HotelAddHook)(anxstgopt(ROOMTYPE),events,yaht_hook,"Yahtzee 1.09");
          rstmbk();
          if (!yaht_handle) {
               catastro("YAHTZEE COULDN'T HOOK HOTELECONFERENCE");
          }
     }
     return(1);
}

/* Start, also when loaded again. */
int EXPORT
anxreload__me(
int again)
{
     static char no_code[]="(only users with MASTER key can play)";   /* (not used) */

     if (!anxLoaderInit() && again) {
          return(0);
     }
     checkbbs("ANXHYAHT.DLL");
     stzcpy(yaht_module.descrp,gmdnam("anxhyaht.mdf"),MNMSIZ);
     (*anxRegisterModule)(&yaht_module);
     players=(struct player *)alczer(nterms*sizeof(struct player));
     yaht_mb=opnmsg("anxhyaht.mcv");
     reload__anxhyaht();
     activated=actchecked=TRUE;    /* needs no code                        */
     anxdepend__anxhotel(1);
     shocst("HOTELeconference Yahtzee 1.09","(cmd '%s', compiled w. Hotel1.09 & WG & BC4.5)",command);
     return(1);
}

/* Run the module reload entry point for its initial load. */
void EXPORT
init__anxhyaht(void)
{
     usrnum=-1;
     anxreload__me(0);
}

/* Finish. */
int EXPORT
anxunload__me(
int forgood)
{
     free(players);
     free_options();
     clsmsg(yaht_mb);
     if (hotellinked) {
          (*HotelRemoveHook)(yaht_handle);
     }
     (*anxUnregisterModule)(&yaht_module);
     return(1);
}

/* Unload the module from the host shutdown callback. */
void
yaht_finish(void)
{
     anxunload__me(0);
}

/* Release the caller's Yahtzee score card and clear their session. */
void
yaht_hangup(void)
{
     plrptr=&players[usrnum];
     if (plrptr->game != NULL) {
          free(plrptr->game);
     }
     setmem(plrptr,sizeof(struct player),0);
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

/* Draw the dice. */
void
show_dice(void)
{
     static int pieces[3][6]={     /*   messages: 3 rows of the 6 faces    */
          {DIEPCN,DIEPCR,DIEPCR,DIEPC2,DIEPC2,DIEPC2},
          {DIEPC1,DIEPCN,DIEPC1,DIEPCN,DIEPC1,DIEPC2},
          {DIEPCN,DIEPCL,DIEPCL,DIEPC2,DIEPC2,DIEPC2}
     };
     int row;
     int i;

     prfmsg(DIETOPS);
     for (row=0 ; row < 3 ; row++) {
          for (i=0 ; i < NDICE ; i++) {
               prfmsg(pieces[row][game->die[i]-1]);
          }
          prf("\r");
     }
     switch (game->roll) {
     case 0:
          prfmsg(GAMEOVER);
          break;
     case 1:
          prfmsg(ROLLONE);
          break;
     case 2:
          prfmsg(ROLLTWO);
          break;
     case 3:
          prfmsg(ROLLTHRE);
          break;
     }
}

/* Roll all of the dice. */
void
new_turn(void)
{
     int i;

     prfmsg(ROLLING);
     for (i=0 ; i < NDICE ; i++) {
          game->die[i]=random_below(6)+1;
     }
     game->roll=1;
     show_dice();
}

/* Initialize the Yahtzee score card and start the first turn. */
void
new_game(void)
{
     int i;

     if (plrptr->game == NULL) {
          plrptr->game=(struct game *)alcmem(sizeof(struct game));
     }
     game=plrptr->game;
     setmem(game,sizeof(struct game),0);
     for (i=0 ; i < NSLOTS ; i++) {
          game->score[i]=NOTTAKEN;
     }
     prfmsg(NEWGAME);
     new_turn();
}

/* Sum the scores on the active Yahtzee card. */
int
total_score(void)
{
     int total=0;
     int i;

     for (i=0 ; i < NSLOTS ; i++) {
          if (game->score[i] >= 0) {
               total+=game->score[i];
          }
          if (i == NUPPER-1 && total >= BONUSMIN) {
               total+=BONUS;
          }
     }
     return(total);
}

/* Is it one of the best scores? */
void
enter_top(
int score)
{
     char name[30];
     char key[16];
     int other;
     int place;
     int i;

     for (place=0 ; place < NTOP ; place++) {
          sprintf(key,top_score,place);
          other=atoi((*HotelGetEnv)(top_section,key,"0"));
          if (other < score) {
               break;
          }
          sprintf(key,top_name,place);
          if (sameas(usaptr->userid,(*HotelGetEnv)(top_section,key,""))) {
               place=NTOP;
          }
     }
     if (place >= NTOP) {
          prfmsg(NONEWHI,other);
          return;
     }
     for (i=place ; i < NTOP ; i++) {
          sprintf(key,top_name,i);
          if (sameas(usaptr->userid,(*HotelGetEnv)(top_section,key,""))) {
               break;
          }
     }
     if (i >= NTOP) {
          i=NTOP-1;
     }
     for ( ; i > place ; i--) {
          sprintf(key,top_name,i-1);
          stzcpy(name,(*HotelGetEnv)(top_section,key,""),sizeof(name));
          sprintf(key,top_name,i);
          (*HotelPutEnv)(top_section,key,name);
          sprintf(key,top_score,i-1);
          other=atoi((*HotelGetEnv)(top_section,key,"0"));
          sprintf(key,top_score,i);
          (*HotelPutEnv)(top_section,key,l2as(other));
     }
     sprintf(key,top_score,place);
     (*HotelPutEnv)(top_section,key,l2as(score));
     sprintf(key,top_name,place);
     (*HotelPutEnv)(top_section,key,usaptr->userid);
     if (place != 0) {
          prfmsg(NEWTTEN,place+1);
     }
     else {
          prfmsg(NEWHIGHS);
     }
}

/* The score sheet. */
void
show_score(void)
{
     int upper=0;
     int bonus=0;
     char bonustext[5]="";
     char slot[NSLOTS][5];
     int lower=0;
     int points;
     int total;
     int i;

     for (i=0 ; i < NSLOTS ; i++) {
          points=game->score[i];
          if (points < 0) {
               stzcpy(slot[i],"___",sizeof(slot[i]));
          }
          else {
               sprintf(slot[i],"%d",game->score[i]);
               if (i <= NUPPER-1) {
                    upper+=points;
               }
               else {
                    lower+=points;
               }
          }
     }
     if (upper >= BONUSMIN) {
          bonus=BONUS;
          stzcpy(bonustext,"35",sizeof(bonustext));
     }
     total=upper+bonus;
     prfmsg(PRSCORE,slot[0],slot[6],slot[1],slot[7],slot[2],slot[8],slot[3],slot[9],
            slot[4],slot[10],slot[5],slot[11],slot[12],upper,bonustext,lower,
            total,total,total+lower);
     if (game->roll < 1) {
          prfmsg(GAMEOVER);
     }
     else if (game->roll < LASTTURN+1) {
          show_dice();
     }
}

/* Take a line for the dice. */
void
enter_score(
int letter)
{
     int line;
     int score=0;
     int same=TRUE;
     int value;
     int count;
     int i;

     letter=toupper(letter);
     for (line=0 ; line < NSLOTS ; line++) {
          if (letter == slot_letters[line]) {
               break;
          }
     }
     if (line >= NSLOTS) {
          prfmsg(BADSSLOT,letter);
          return;
     }
     if (game->score[line] >= 0) {
          prfmsg(SLOTFULL,letter);
          return;
     }
     for (i=1 ; i < NDICE ; i++) {
          if (game->die[i] != game->die[0]) {
               same=FALSE;
          }
     }
     if (same && game->score[YAHTZEE] > 0) {
          prfmsg(ANOTHYTZ);
          game->score[YAHTZEE]+=100;
     }
     switch (line) {
     case 0:                       /* ones to sixes                        */
     case 1:
     case 2:
     case 3:
     case 4:
     case 5:
          for (i=0 ; i < NDICE ; i++) {
               if (game->die[i] == line+1) {
                    score+=line+1;
               }
          }
          break;
     case 6:                       /* three of a kind                      */
     case 7:                       /* four of a kind                       */
          for (value=1 ; value <= 6 ; value++) {
               for (i=0,count=0 ; i < NDICE ; i++) {
                    if (value == game->die[i]) {
                         count++;
                    }
               }
               if (count >= (line == 6 ? 3 : 4)) {
                    for (i=0 ; i < NDICE ; i++) {
                         score+=game->die[i];
                    }
                    break;
               }
          }
          break;
     case 8:                       /* full house                           */
          for (value=0 ; value < NDICE ; value++) {
               for (i=0,count=0 ; i < NDICE ; i++) {
                    if (game->die[i] == game->die[value]) {
                         count++;
                    }
               }
               if (count < 2) {
                    break;
               }
          }
          score=(value == NDICE ? 25 : 0);
          break;
     case 9:                       /* small straight                       */
     case 10:                      /* large straight                       */
          value=6;
          for (i=0 ; i < NDICE ; i++) {
               if (value > game->die[i]) {
                    value=game->die[i];
               }
          }
          count=0;
          for ( ; value <= 6 ; value++) {
               for (i=0 ; i < NDICE ; i++) {
                    if (value == game->die[i]) {
                         break;
                    }
               }
               if (i == NDICE) {
                    break;
               }
               count++;
          }
          if (count >= (line == 9 ? 4 : 5)) {
               score=(line == 9 ? 30 : 40);
          }
          break;
     case YAHTZEE:
          if (same) {
               score=50;
          }
          break;
     case 12:                      /* chance                               */
          for (i=0 ; i < NDICE ; i++) {
               score+=game->die[i];
          }
          break;
     }
     game->score[line]=score;
     for (i=0 ; i < NSLOTS ; i++) {
          if (game->score[i] < 0) {
               game->roll=LASTTURN+1;
               show_score();
               prfmsg(ADDSCORE,score,slot_letters[line],slot_names[line]);
               new_turn();
               return;
          }
     }
     game->roll=0;                 /* that was the last line               */
     prfmsg(ADDSCORE,score,slot_letters[line],slot_names[line]);
     prf("\r");
     show_score();
     score=total_score();
     value=atoi((*HotelGetEnv)(usaptr->userid,own_best,"0"));
     if (score <= value) {
          prfmsg(NBEATSLF,value);
     }
     else {
          prfmsg(BEATSELF,value);
          (*HotelPutEnv)(usaptr->userid,own_best,l2as(score));
     }
     enter_top(score);
}

/* Roll some of the dice. */
void
roll_again(
char *which)
{
     char *cp;

     if (game->roll < 1) {
          prfmsg(NOGAME);
          return;
     }
     if (game->roll > LASTTURN-1) {
          prfmsg(NOROLLS);
          show_score();
          return;
     }
     for (cp=which ; *cp != '\0' ; cp++) {
          if (isspace(*cp) || *cp == ',') {
               continue;
          }
          if (*cp < '1' || *cp > '5') {
               prfmsg(BADROLL);
               return;
          }
     }
     prfmsg(ROLLING);
     for (cp=which ; *cp != '\0' ; cp++) {
          if (*cp >= '1' && *cp <= '5') {
               game->die[*cp-'1']=random_below(6)+1;
          }
     }
     game->roll++;
     if (game->roll == LASTTURN) {
          show_score();
     }
     else {
          show_dice();
     }
}

/* The best scores. */
void
show_top(void)
{
     char key[16];
     int score;
     int i;

     prfmsg(TTENHDR);
     for (i=0 ; i < NTOP ; i++) {
          sprintf(key,top_score,i);
          score=atoi((*HotelGetEnv)(top_section,key,"0"));
          if (score != 0) {
               sprintf(key,top_name,i);
               if (i != 0) {
                    prfmsg(TTENITEM,i+1,(*HotelGetEnv)(top_section,key,""),score);
               }
               else {
                    prfmsg(TTENHIGH,(*HotelGetEnv)(top_section,key,""),score);
               }
          }
          else {
               prfmsg(TTENOPEN,i+1);
          }
     }
     score=atoi((*HotelGetEnv)(usaptr->userid,own_best,"0"));
     prfmsg(score ? YOURBEST : NEVRPLAY,score);
}

/* RESET, RESET n. */
void
reset_top(void)
{
     int place;
     char name[30];
     char key[16];
     int score;
     int i;

     if (margc == 2) {
          for (i=0 ; i < NTOP ; i++) {
               sprintf(key,top_score,i);
               (*HotelPutEnv)(top_section,key,NULL);
          }
          prfmsg(RESETTEN);
          return;
     }
     place=atoi(margv[2]);
     if (place < 1 || place > NTOP) {
          prfmsg(RESETBAD);
          return;
     }
     for (i=place-1 ; i < NTOP-1 ; i++) {
          sprintf(key,top_name,i+1);
          stzcpy(name,(*HotelGetEnv)(top_section,key,""),sizeof(name));
          sprintf(key,top_name,i);
          (*HotelPutEnv)(top_section,key,name);
          sprintf(key,top_score,i+1);
          score=atoi((*HotelGetEnv)(top_section,key,"0"));
          sprintf(key,top_score,i);
          (*HotelPutEnv)(top_section,key,l2as(score));
     }
     sprintf(key,top_score,NTOP-1);
     (*HotelPutEnv)(top_section,key,NULL);
     prfmsg(RESETONE,place);
}

/* A move, without the command. */
int
play_input(void)
{
     char *cp;
     char *ep;
     int letter;
     int i;

     if (margc == 1 && sameas(margv[0],"SCORE")) {
          show_score();
          return(1);
     }
     if (margc == 2 && sameas(margv[0],"SCORE")) {
          enter_score(*margv[1]);
          return(1);
     }
     if (margc == 1 && toupper(*margv[0]) == 'S' && strlen(margv[0]) == 2) {
          letter=toupper(margv[0][1]);
          for (i=0 ; i < NSLOTS ; i++) {
               if (letter == slot_letters[i]) {
                    enter_score(letter);
                    return(1);
               }
          }
     }
     if (sameas(margv[0],"ROLL")) {
          if (margc < 2) {
               prfmsg(LASTROLL);
               show_dice();
          }
          else {
               cp=margv[1];
               rstrin();
               roll_again(cp);
          }
          return(1);
     }
     if (margc == 1 && toupper(*margv[0]) == 'R') {
          cp=margv[0]+1;
          for (ep=cp ; *ep != '\0' ; ep++) {
               if (!isdigit(*ep)) {
                    return(0);
               }
          }
          roll_again(cp);
          return(1);
     }
     return(0);
}

/* YAHTZEE ... */
int
yaht_input(void)
{
     if (margc == 1 || (margc == 2 && sameas(margv[1],"HELP"))) {
          prfmsg(HELPYAHT);
          if (hasmkey(KEYRESET)) {
               prfmsg(HELPRSET);
          }
          return(1);
     }
     if (margc == 2 && sameas(margv[1],"RULES")) {
          prfmsg(RULES1);
          prfmsg(RULES2);
          prfmsg(RULES3);
          prfmsg(RULES4);
          return(1);
     }
     if (margc == 2 && sameas(margv[1],"ON")) {
          if (plrptr->flags&PLAYING) {
               prfmsg(ALRDYON);
               return(1);
          }
          plrptr->flags|=PLAYING;
          prfmsg(YAHTON);
          new_game();
          return(1);
     }
     if (margc == 2 && sameas(margv[1],"OFF")) {
          if (plrptr->game != NULL) {
               free(plrptr->game);
               plrptr->game=NULL;
          }
          plrptr->flags&=~PLAYING;
          prfmsg(YAHTOFF);
          return(1);
     }
     if (margc == 2 && sameas(margv[1],"NEW")) {
          plrptr->flags|=PLAYING;
          new_game();
          return(1);
     }
     if (margc == 2 && sameto(margv[1],"TOPTEN")) {
          show_top();
          return(1);
     }
     if (margc >= 2 && sameto(margv[1],"RESET") && hasmkey(KEYRESET)) {
          reset_top();
          return(1);
     }
     return(0);
}

/* Help about the game. */
int
yaht_help(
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
                    setmbk(yaht_mb);
                    prfmsg(HELPYAHT);
                    rstmbk();
                    return(1);
               }
          }
          else {
               prf("  %s",help_topic);
          }
          return(0);
     case 5:
          setmbk(yaht_mb);
          prfmsg(GAMEITEM,command);
          rstmbk();
          return(0);
     }
     return(0);
}

/* The hotel calls this. */
int
yaht_hook(
long event,
int arg,
char *text)
{
     int rc;

     if (!activated && !(usrptr->flags&MASTER)) {
          return(0);
     }
     if (event&HOTHELP) {
          return(yaht_help(event&0xFFFF,arg,text));
     }
     if (event&HOTINPUT) {
          if (!haskey(use_key)) {
               return(0);
          }
          plrptr=&players[usrnum];
          game=plrptr->game;
          if (sameas(margv[0],command)) {
               setmbk(yaht_mb);
               rc=yaht_input();
               rstmbk();
               return(rc);
          }
          if (!(plrptr->flags&PLAYING)) {
               return(0);
          }
          setmbk(yaht_mb);
          rc=play_input();
          rstmbk();
          return(rc);
     }
     return(0);
}

/* Mark the end of the module routines. */
void EXPORT
yaht_end_funcs(void)
{
}
