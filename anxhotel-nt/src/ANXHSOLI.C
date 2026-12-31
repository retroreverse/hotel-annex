/***************************************************************************
 *                                                                         *
 *   ANXHSOLI.C                                                            *
 *                                                                         *
 *   HOTELeconference Solitaire 2.00 for Worldgroup NT, 12 June 1998, by   *
 *   annex.com, Inc. (Randall R. Spangler).                                *
 *                                                                         *
 *   Card games for one player in the rooms of the hotel: Klondike (drawing one*
 *   card or three), Cruel and Pyramid.                                    *
 *                                                                         *
 *   Rebuilt from ANXHSOLI.DLL: the names of the exported functions are    *
 *   the original ones, those of the messages come from ANXHSOLI.MSG, the  *
 *   others and the comments are ours.                                     *
 *                                                                         *
 ***************************************************************************/

#include "gcomm.h"
#include "majorbbs.h"
#include "anxhsoli.h"
#include "anxaddon.h"
#include "anxact.h"
#include "licsoli.h"

#define NCARDS    52
#define NVALUES   13               /* cards: 1=ace of clubs, 2, ... 13=king*/
#define SUIT(card)  (((card)-1)/NVALUES+1)   /* 14=ace of diamonds ...     */
#define VALUE(card) (((card)-1)%NVALUES+1)
#define ISRED(card) ((card) > NVALUES && (card) <= 3*NVALUES ? 1 : 0)
#define COVERED   53               /* show_card(): the back of a card      */

#define HANDSIZ   25               /* largest hand, with the 0 at the end  */

struct klondike {                  /* Klondike; all piles end with a 0     */
     CHAR table[7][NVALUES];       /*   columns, face up                   */
     CHAR hidden[7][7];            /*   below them, face down              */
     CHAR found[4];                /*   top of the foundations             */
     CHAR hand[HANDSIZ]; /* Stock cards still available to draw. */
     CHAR discard[HANDSIZ]; /* Face-up cards drawn from the stock. */
     SHORT redeals;                /*   times through the hand             */
};

struct cruel {                     /* Cruel                                */
     CHAR pile[12][NVALUES+1]; /* Twelve playing piles. */
     CHAR found[4]; /* Current cards on the four suit foundations. */
};

struct pyramid {                   /* Pyramid                              */
     CHAR row[7][7]; /* Cards laid out in the pyramid. */
     CHAR hand[HANDSIZ]; /* Stock cards still available to draw. */
     CHAR discard[HANDSIZ]; /* Cards turned over from the stock. */
     SHORT gone;                   /*   cards taken away                   */
};

struct player {                    /* for every user                       */
     USHORT flags; /* Current game and display flags. */
     SHORT game;                   /*   kind of game                       */
     SHORT moves; /* Number of moves in the active game. */
     CHAR area[200];               /*   the game itself                    */
};
#define PLAYING   1                /*   flags: there is a game,            */
#define WON       2                /*     won,                             */
#define PLAINCHR  0x100            /*     no IBM characters                */

#define NGAMES    5                /*   the games                          */
#define KLONDIKE  1
#define KLONDIKE3 2
#define CRUEL     3
#define PYRAMID   4

#define THEKLON   ((struct klondike *)plrptr->area)
#define THECRUEL  ((struct cruel *)plrptr->area)
#define THEPYRA   ((struct pyramid *)plrptr->area)

#define WIDTH     80               /* the picture of the table             */
#define HEIGHT    24
#define PUT(x,y,what) \
     if ((x) < WIDTH && (y) < HEIGHT) { \
          screen[(y)*WIDTH+(x)]=what; \
     }
#define PUTIN(dx,dy,what)      if (x+dx < WIDTH && y+dy < HEIGHT) {           screen[y*WIDTH+x+dy*WIDTH+dx]=what;      }
#define CHAROF(what) ((CHAR)((what)&0xFF))
#define NOTHING   1000             /* show_screen(): not in a gap          */

VOID EXPORT init__anxhsoli(VOID);
SHORT EXPORT anxversion__me(struct anxversion *answer);
INT EXPORT anxrequest__me(INT what,VOID *answer);
VOID EXPORT reload__anxhsoli(VOID);
SHORT EXPORT anxreload__me(SHORT again);
SHORT EXPORT anxunload__me(SHORT forgood);
VOID EXPORT card_funcs(VOID);
VOID EXPORT game_funcs(VOID);
VOID EXPORT command_funcs(VOID);
VOID EXPORT end_funcs(VOID);
GBOOL soli_logon(VOID);
VOID soli_finish(VOID);
VOID soli_hangup(VOID);
INT soli_hook(LONG event,SHORT arg,CHAR *text);

LONG lngrnd(LONG lowest,LONG highest);

CHAR dllversion[]="[[[DLLVERSION=2.00]]]"; /* Embedded DLL version marker. */
ULONG anxproductid=ACTPRODID;      /* what the activation is for           */
CHAR anxproduct[]=ACTPRODUCT; /* Product name exposed to the module loader. */

struct module soli_module={        /* module interface block               */
     "",                           /*   name used to refer to this module  */
     soli_logon,                   /*   user logon supplemental routine      */
     NULL,                         /*   input routine if selected            */
     NULL,                         /*   status-input routine if selected     */
     NULL,                         /*   "injoth" routine for this module     */
     NULL,                         /*   user logoff supplemental routine     */
     soli_hangup,                  /*   hangup (lost carrier) routine        */
     NULL,                         /*   midnight cleanup routine             */
     NULL,                         /*   delete-account routine               */
     soli_finish                   /*   finish-up (sys shutdown) routine     */
};

CHAR game_names[NGAMES][10]={ /* Names accepted when selecting a solitaire variant. */
     "(no game)","Klondike","3Klondike","Cruel","Pyramid"
};
CHAR environment[]="SOL:";         /* name of our entry, game and flags    */

INT soli_handle;                   /* our hook in the hotel                */
HMCVFILE soli_mb;                  /* messages                             */
struct player *players;            /* every user                           */
CHAR *use_key;                     /* key for the games                    */
CHAR *command; /* Configured command word for solitaire. */
CHAR *shortcut;                    /*   the same, for moves                */
CHAR *help_topic; /* Configured help topic for the solitaire add-on. */
struct player *plrptr;             /* the current user                     */
SHORT *screen;                     /* the picture: characters + 256*colors */
CHAR deck[NCARDS]; /* Working deck used while dealing a new game. */

/* Used by ANXACT.C. */
VOID
scramble(
ULONG *number)
{
     *number=ACTPLUS-*number;
}

ANXPRODVERSION("HOTELeconference Solitaire","2.00")

ANXPRODREQUEST

/* Release the options allocated from the module's message catalog. */
VOID
free_options(VOID)
{
     free(use_key);
     free(command);
     free(shortcut);
     free(help_topic);
}

/* Read the options, at any time. */
VOID EXPORT
reload__anxhsoli(VOID)
{
     static GBOOL loaded=FALSE;

     setmbk(soli_mb);
     if (loaded) {
          free_options();
     }
     else {
          loaded=TRUE;
     }
     use_key=stgopt(KEYPLAY);
     command=stgopt(COMMAND);
     shortcut=stgopt(SHORTCHR);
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
          setmbk(soli_mb);
          soli_handle=(*HotelAddHook)(anxstgopt(SOLTYPE),events,soli_hook,"Solitaire 2.00");
          rstmbk();
          if (!soli_handle) {
               catastro("SOLITAIRE COULDN'T HOOK HOTELECONFERENCE");
          }
     }
     return(1);
}

/* Start, also when loaded again. */
SHORT EXPORT
anxreload__me(
SHORT again)
{
     INT saved;
     INT i;

     saved=usrnum;
     if (!anxLoaderInit() && again) {
          return(0);
     }
     if (!(*anxDclvda)(1024)) {
          shocst("ANXHSOLI RELOAD ERROR","(existing VDA is too small)");
          return(0);
     }
     stzcpy(soli_module.descrp,gmdnam("anxhsoli.mdf"),MNMSIZ);
     (*anxRegisterModule)(&soli_module);
     players=(struct player *)alczer(nterms*sizeof(struct player));
     screen=(SHORT *)alczer(WIDTH*HEIGHT*sizeof(SHORT));
     soli_mb=opnmsg("anxhsoli.mcv");
     reload__anxhsoli();
     activated=actchecked=TRUE;    /* needs no code                        */
     anxdepend__anxhotel(1);
     shocst("HOTELeconference Solitaire 2.00","(cmd '%s', compiled w. Hotel2.00 & 3.00b)",command);
     if (again) {
          for (i=0 ; i < nterms ; i++) {
               if (usroff(i)->state >= SUPLON) {
                    curusr(i);
                    soli_logon();
               }
          }
          curusr(saved);
     }
     return(1);
}

/* Run the module reload entry point for its initial load. */
VOID EXPORT
init__anxhsoli(VOID)
{
     usrnum=-1;
     anxreload__me(0);
}

/* Finish. */
SHORT EXPORT
anxunload__me(
SHORT forgood)
{
     free(players);
     free(screen);
     free_options();
     clsmsg(soli_mb);
     if (hotellinked) {
          (*HotelRemoveHook)(soli_handle);
     }
     (*anxUnregisterModule)(&soli_module);
     return(1);
}

/* Unload the module from the host shutdown callback. */
VOID
soli_finish(VOID)
{
     anxunload__me(0);
}

/* What did he play last? */
GBOOL
soli_logon(VOID)
{
     INT last;

     last=atoi((*HotelGetEnv)(usaptr->userid,environment,"0"));
     players[usrnum].game=last&0xFF;
     players[usrnum].flags=last&0xFF00;
     return(FALSE);
}

/* Clear the caller's in-memory solitaire state on disconnect. */
VOID
soli_hangup(VOID)
{
     setmem(&players[usrnum],sizeof(struct player),0);
}

/* What he plays. */
VOID
remember(VOID)
{
     INT last;

     plrptr=&players[usrnum];
     last=plrptr->game;
     last|=plrptr->flags&0xFF00;
     (*HotelPutEnv)(usaptr->userid,environment,l2as(last));
}

/***************************************************************************
 *   The cards                                                             *
 ***************************************************************************/

VOID EXPORT
card_funcs(VOID)
{
}

CHAR front_ibm[4][6]={             /* pictures of a card: face up,         */
     "\xDD\xDA\xC4\xC4\xC4\xBF",
     "\xDD\xB3   \xB3",
     "\xDD\xB3   \xB3",
     "\xDD\xC0\xC4\xC4\xC4\xD9"
};
CHAR front_plain[4][6]={ /* Plain terminal pattern for a face-up card. */
     " +---+",
     " |   |",
     " |   |",
     " +---+"
};
CHAR back_ibm[4][6]={              /*   face down,                         */
     "\xDD\xDA\xC4\xC4\xC4\xBF",
     "\xDD\xB3H  \xB3",
     "\xDD\xB3  A\xB3",
     "\xDD\xC0\xC4\xC4\xC4\xD9"
};
CHAR back_plain[4][6]={ /* Plain terminal pattern for a face-down card. */
     " +---+",
     " |H  |",
     " |  A|",
     " +---+"
};
CHAR empty_ibm[4][6]={             /*   and the place for one              */
     " \xDA\xC4\xC4\xC4\xBF",
     " \xB3   \xB3",
     " \xB3   \xB3",
     " \xC0\xC4\xC4\xC4\xD9"
};
CHAR empty_plain[4][6]={ /* Plain terminal pattern for an empty slot. */
     " +---+",
     " |   |",
     " |   |",
     " +---+"
};
CHAR suits_ibm[]="\x05\x04\x03\x06"; /* clubs, diamonds, hearts, spades      */
CHAR suits_plain[]="CDHS"; /* Plain terminal letters for the four suits. */
SHORT suit_colors[4]={0x7000,0x7900,0x7900,0x7000}; /* Display color assigned to each card suit. */
CHAR value_letters[]="A23456789TJQK"; /* Printed rank labels indexed by card value. */

/* Initialize the deck and randomize it with repeated swaps. */
VOID
shuffle(
CHAR *cards)
{
     INT i;
     INT j;
     INT k;
     INT card; /* Card held while swapping two deck positions. */

     for (i=0 ; i < NCARDS ; i++) {
          cards[i]=i+1;
     }
     for (i=0 ; i < 10*NCARDS ; i++) {
          j=i%NCARDS;
          k=lngrnd(0L,NCARDS-1);
          card=cards[j];
          cards[j]=cards[k];
          cards[k]=card;
     }
}

/* Reset the solitaire display buffer before composing a board. */
VOID
clear_screen(VOID)
{
     setmem(screen,WIDTH*HEIGHT*sizeof(SHORT),0);
}

/* Send the picture. */
VOID
show_screen(VOID)
{
     GBOOL ibm;
     INT last;                     /*   last line that is used             */
     INT color;
     SHORT *place;
     INT row;
     INT start;
     SHORT *line;
     SHORT length;
     SHORT now;
     SHORT fill;
     CHAR *cp;
     INT width;
     INT i;

     ibm=!(plrptr->flags&PLAINCHR);
     last=-1;
     for (row=0,line=screen ; row < HEIGHT ; row++,line+=WIDTH) {
          line[WIDTH-1]=0;
          for (length=WIDTH-2 ; length >= 0 ; length--) {
               now=line[length];
               if (now != 0 && CHAROF(now) != ' ') {
                    break;
               }
          }
          length++;
          if (length != 0) {
               last=row;
               start=NOTHING;      /*   long gaps become ESC [ width C     */
               for (i=0 ; i < length ; i++) {
                    if (line[i] == 0) {
                         if (start == NOTHING) {
                              start=i;
                         }
                    }
                    else {
                         color=line[i]&0xFF00;
                         width=i-start;
                         if (width < 5) {
                              start=NOTHING;
                         }
                         else {
                              line[start]=color+'\x1b';
                              start++;
                              line[start]=color+'[';
                              start++;
                              if (width > 9) {
                                   line[start]=width/10+color+'0';
                                   start++;
                              }
                              line[start]=width%10+color+'0';
                              start++;
                              line[start]=color+'C';
                              start++;
                              width=start;
                              for ( ; i < length ; i++,start++) {
                                   line[start]=line[i];
                              }
                              length-=i-start;
                              i=width;
                              start=NOTHING;
                         }
                    }
               }
               line[length]=0;
               fill=' ';           /*   the other gaps are filled          */
               for (i=0 ; i < length ; i++) {
                    now=line[i];
                    if (now == 0) {
                         line[i]=fill;
                    }
                    else if ((SHORT)(now>>12) && ibm) {
                         fill=(now&0xF000)+0xDB;
                    }
                    else {
                         fill=(now&0x0F00)+' ';
                    }
               }
          }
     }
     cp=vdatmp;
     strcpy(vdatmp,(*HotelColorizeANSI)(-2,-2,-2,&start));
     cp+=start;
     for (row=0,line=screen ; row <= last ; row++,line+=WIDTH) {
          color=0;
          for (place=line ; *place != 0 ; place++) {
               now=CHAROF(*place>>8);
               if (now != color) {
                    strcpy(cp,(*HotelColorizeANSI)(now%16,now/16,0,&start));
                    cp+=start;
                    color=now;
               }
               *cp++=CHAROF(*place);
          }
          strcpy(cp,(*HotelColorizeANSI)(-2,-2,-2,&start));
          cp+=start;
          *cp++='\r';
          *cp='\0';
          prf("%s",vdatmp);
          outprf(usrnum);
          cp=vdatmp;
     }
}

/* Into the picture. */
VOID
show_card(
INT x,
INT y,
CHAR card,                         /*   0=the place for one, 53=face down  */
CHAR letter,                       /*   name of the place                  */
INT whole)                         /*   0=the next one covers most of it   */
{
     INT suit;
     INT value;
     SHORT plain;
     INT row;
     INT column;

     suit=(card-1)/NVALUES;
     value=(card-1)%NVALUES;
     plain=plrptr->flags&PLAINCHR;
     if (card == COVERED) {
          for (row=0 ; row < 4 ; row++) {
               if (plain) {
                    PUT(x,y+row,1824)
               }
               else {
                    PUT(x,y+row,back_ibm[row][0]+16384)
               }
               for (column=1 ; column < 6 ; column++) {
                    PUT(x+column,y+row,(plain ? back_plain : back_ibm)[row][column]+18176)
               }
          }
          if (letter) {
               PUTIN(3,2,letter+3584)
          }
     }
     else if (card == 0) {
          for (row=0 ; row < 4 ; row++) {
               for (column=0 ; column < 6 ; column++) {
                    PUT(x+column,y+row,(plain ? empty_plain : empty_ibm)[row][column]+512)
               }
          }
          if (letter) {
               PUTIN(3,2,letter+3584)
          }
     }
     else {
          for (row=0 ; row < 4 ; row++) {
               if (plain) {
                    PUT(x,y+row,1824)
               }
               else {
                    PUT(x,y+row,back_ibm[row][0]+28672)
               }
               for (column=1 ; column < 6 ; column++) {
                    PUT(x+column,y+row,(plain ? front_plain : front_ibm)[row][column]+28672)
               }
          }
          if (whole&1) {
               PUTIN(1,0,value_letters[value]+suit_colors[suit])
               PUTIN(2,0,(plain ? suits_plain[suit] : suits_ibm[suit])+suit_colors[suit])
               PUTIN(4,3,value_letters[value]+suit_colors[suit])
               PUTIN(5,3,(plain ? suits_plain[suit] : suits_ibm[suit])+suit_colors[suit])
          }
          else {
               PUTIN(1,0,value_letters[value]+suit_colors[suit])
               PUTIN(1,1,(plain ? suits_plain[suit] : suits_ibm[suit])+suit_colors[suit])
               PUTIN(5,3,value_letters[value]+suit_colors[suit])
               PUTIN(5,2,(plain ? suits_plain[suit] : suits_ibm[suit])+suit_colors[suit])
          }
          if (letter) {
               PUTIN(3,2,letter+3584)
          }
     }
}

/* Into the picture. */
VOID
show_text(
INT x,
INT y,
CHAR *text,
SHORT color,                       /*   color*256                          */
INT down)                          /*   1=downwards                        */
{
     INT xstep=1;
     INT ystep=0;

     if (down&1) {
          xstep=0;
          ystep=1;
     }
     for ( ; *text != '\0' && !iscntrl(*text) ; text++) {
          PUT(x,y,*text+color)
          x+=xstep;
          y+=ystep;
     }
}

/***************************************************************************
 *   The games                                                             *
 ***************************************************************************/

VOID EXPORT
game_funcs(VOID)
{
}

/* Render the Klondike tableau, foundations, and stock. */
VOID
show_klondike(
struct klondike *g)
{
     INT i;
     INT n;
     INT first;
     INT total;

     clear_screen();
     for (i=0 ; i < 7 ; i++) {
          if (g->table[i][0]) {
               for (n=0 ; g->table[i][n] ; n++) {
                    show_card(i*7,n,g->table[i][n],i+'1',1);
               }
          }
          else {
               show_card(i*7,0,0,i+'1',0);
          }
     }
     show_card(54,0,g->found[0],'A',1);
     show_card(63,0,g->found[1],'B',1);
     show_card(54,6,g->found[2],'C',1);
     show_card(63,6,g->found[3],'D',1);
     n=strlen(g->discard);
     n--;
     if (n < 0) {
          show_card(58,12,0,'0',0);
     }
     else if (plrptr->game == KLONDIKE3) {
          for (first=max(n-2,0),i=58 ; n >= first ; first++,i+=2) {
               show_card(i,12,g->discard[first],'0',0);
          }
     }
     else {
          show_card(58,12,g->discard[n],'0',1);
     }
     show_text(52,13,"Hand:",2560,0);
     for (n=0,total=0 ; n < 4 ; n++) {
          if (g->found[n]) {
               total+=VALUE(g->found[n]);
          }
     }
     prfmsg(plrptr->game == KLONDIKE ? KLONDTOP : KLON3TOP,plrptr->moves,total);
     outprf(usrnum);
     show_screen();
     if (g->redeals >= (plrptr->game == KLONDIKE ? 1 : 3)) {
          prfmsg(PRNOHAND);
     }
     else if (plrptr->game == KLONDIKE) {
          prfmsg(KLONDBOT,strlen(g->hand));
     }
     else {
          n=strlen(g->hand);
          prfmsg(KLON3BOT,n,g->redeals+(n ? 1 : 0));
     }
}

/* Deal the Klondike tableau and leave the remaining cards in stock. */
VOID
new_klondike(
struct klondike *g)
{
     CHAR *cp;
     INT i;
     INT j;

     cp=deck;
     setmem(g,sizeof(struct klondike),0);
     shuffle(deck);
     for (i=0 ; i < 7 ; i++) {
          for (j=0 ; j < i ; j++) {
               g->hidden[i][j]=*cp++;
          }
          g->table[i][0]=*cp++;
     }
     memcpy(g->hand,cp,24);
     plrptr->moves=1;
}

/* Apply a Klondike move from the tableau or discard pile. */
GBOOL
move_klondike(
VOID *area,
CHAR from,                         /*   1 to 7, 0=from the discards        */
CHAR to)                           /*   1 to 7, A to D=the foundations     */
{
     struct klondike *g=(struct klondike *)area;
     INT source;
     INT target;
     INT card;
     INT last;
     INT other;
     INT i;

     source=from-'1';
     if (source < -1 || source > 6) {
          prfmsg(KLONBADF);
          return(0);
     }
     if (source >= 0 && !g->table[source][0]) {
          prfmsg(FROMEMPT);
          return(0);
     }
     if (source < 0 && !g->discard[0]) {
          prfmsg(KLONFRED);
          return(0);
     }
     if (to >= 'A' && to <= 'D') {
          target=to-'A';
          if (source < 0) {
               i=strlen(g->discard);
               i--;
               card=g->discard[i];
          }
          else {
               i=strlen(g->table[source]);
               i--;
               card=g->table[source][i];
          }
          other=g->found[target];
          if (other) {
               if (SUIT(card) != SUIT(other)) {
                    prfmsg(KLONFNSS);
                    return(0);
               }
               if (VALUE(card) != VALUE(other)+1) {
                    prfmsg(FNDNNOTA);
                    return(0);
               }
          }
          else if (VALUE(card) != 1) {
               prfmsg(ACEMTFN);
               return(0);
          }
          g->found[target]=card;
          if (source < 0) {
               g->discard[i]=0;
          }
          else {
               g->table[source][i]=0;
          }
          if (i == 0 && source >= 0 && g->hidden[source][0]) {
               i=strlen(g->hidden[source]);
               i--;
               g->table[source][0]=g->hidden[source][i];
               g->hidden[source][i]=0;
          }
     }
     else if (to >= '1' && to <= '7') {
          target=to-'1';
          if (source < 0) {
               i=strlen(g->discard);
               i--;
               card=g->discard[i];
          }
          else {
               card=g->table[source][0];
          }
          if (g->table[target][0]) {
               last=strlen(g->table[target])-1;
               other=g->table[target][last];
          }
          else {
               last=-1;
               other=0;
          }
          if (other) {
               if (ISRED(card) == ISRED(other)) {
                    prfmsg(OPPCOLOR);
                    return(0);
               }
               if (VALUE(card) != VALUE(other)-1) {
                    prfmsg(PNEXTVAL);
                    return(0);
               }
          }
          else if (VALUE(card) != NVALUES) {
               prfmsg(KINGMTP);
               return(0);
          }
          if (source < 0) {
               g->table[target][last+1]=card;
               g->discard[i]=0;
          }
          else {
               strcat(g->table[target],g->table[source]);
               setmem(g->table[source],NVALUES,0);
          }
          if (source >= 0 && g->hidden[source]) {
               i=strlen(g->hidden[source]);
               i--;
               g->table[source][0]=g->hidden[source][i];
               g->hidden[source][i]=0;
          }
     }
     else {
          prfmsg(KLONBADT);
          return(0);
     }
     plrptr->moves++;
     for (i=0 ; i < 4 ; i++) {
          if (VALUE(g->found[i]) < NVALUES) {
               break;
          }
     }
     if (i == 4) {
          prfmsg(YOUWIN);
          plrptr->flags|=WON;
          return(1);
     }
     return(1);
}

/* Draw from the stock or redeal the discard pile when permitted. */
VOID
draw_klondike(
struct klondike *g)
{
     INT i;
     INT j;
     INT n;

     if (g->redeals >= (plrptr->game == KLONDIKE ? 1 : 3)) {
          prfmsg(NOHAND);
          return;
     }
     plrptr->moves++;
     if (!g->hand[0]) {
          i=0;
          for (j=strlen(g->discard)-1 ; j >= 0 ; j--) {
               g->hand[i]=g->discard[j];
               i++;
               g->discard[j]=0;
          }
     }
     i=strlen(g->hand);
     i--;
     j=strlen(g->discard);
     n=(plrptr->game == KLONDIKE ? 1 : 3);
     while (i >= 0 && n--) {
          g->discard[j++]=g->hand[i];
          g->hand[i--]=0;
     }
     if (!g->hand[0]) {
          g->redeals++;
     }
     prfmsg(plrptr->game == KLONDIKE ? DRAWCARD : DRAWCRDS);
     show_klondike(g);
}

/* Render the Cruel foundations and playing piles. */
VOID
show_cruel(
struct cruel *g)
{
     INT whole=1;
     INT i;
     INT n;
     INT total;

     clear_screen();
     show_card(0,0,g->found[0],'1',whole);
     show_card(8,0,g->found[1],'2',whole);
     show_card(16,0,g->found[2],'3',whole);
     show_card(24,0,g->found[3],'4',whole);
     for (n=0 ; n < 30 ; n++) {
          PUT(n,4,708)
     }
     for (i=0 ; i < 12 ; i++) {
          if (g->pile[i][0]) {
               n=strlen(g->pile[i])-1;
               show_card(i%4*8,i/4*5+5,g->pile[i][n],i+'A',whole);
          }
          else {
               show_card(i%4*8,i/4*5+5,0,0,0);
          }
     }
     for (n=0,total=-4 ; n < 4 ; n++) {
          total+=VALUE(g->found[n]);
     }
     prfmsg(CRUELTOP,plrptr->moves,total);
     outprf(usrnum);
     show_screen();
     prfmsg(CRUELBOT);
}

/* Deal the Cruel layout from a shuffled deck. */
VOID
new_cruel(
struct cruel *g)
{
     CHAR *cp;
     INT i;
     INT j;

     cp=deck;
     setmem(g,sizeof(struct cruel),0);
     shuffle(deck);
     for (i=0 ; i < 12 ; i++) {
          for (j=0 ; j < 4 ; j++) {
               while (VALUE(*cp) == 1) {
                    cp++;
               }
               g->pile[i][j]=*cp++;
          }
     }
     for (i=0 ; i < 4 ; i++) {     /*   the aces                           */
          g->found[i]=i*NVALUES+1;
     }
     plrptr->moves=1;
}

/* Apply a Cruel move from one of the lettered piles. */
GBOOL
move_cruel(
struct cruel *g,
CHAR from,                         /*   A to L                             */
CHAR to)                           /*   A to L, 1 to 4=the foundations     */
{
     INT source;
     INT target;
     INT card;
     INT last;
     INT other;
     INT i;

     source=from-'A';
     if (source < 0 || source > 11) {
          prfmsg(CRUEBADF);
          return(0);
     }
     if (!g->pile[source][0]) {
          prfmsg(FROMEMPT);
          return(0);
     }
     i=strlen(g->pile[source]);
     i--;
     card=g->pile[source][i];
     if (to >= '1' && to <= '4') {
          target=to-'1';
          other=g->found[target];
          if (SUIT(card) != SUIT(other)) {
               prfmsg(SAMESUIT);
               return(0);
          }
          if (VALUE(card) != VALUE(other)+1) {
               prfmsg(FNDNNOTA);
               return(0);
          }
          g->found[target]=card;
          g->pile[source][i]=0;
     }
     else if (to >= 'A' && to <= 'L') {
          target=to-'A';
          if (!g->pile[target][0]) {
               prfmsg(TOEMPTY);
               return(0);
          }
          last=strlen(g->pile[target])-1;
          other=g->pile[target][last];
          if (SUIT(card) != SUIT(other)) {
               prfmsg(SAMESUIT);
               return(0);
          }
          if (VALUE(card) != VALUE(other)-1) {
               prfmsg(NOTBELOW);
               return(0);
          }
          g->pile[target][last+1]=card;
          g->pile[source][i]=0;
     }
     else {
          prfmsg(CRUEBADT);
          return(0);
     }
     plrptr->moves++;
     for (i=0 ; i < 4 ; i++) {
          if (VALUE(g->found[i]) < NVALUES) {
               break;
          }
     }
     if (i == 4) {
          prfmsg(YOUWIN);
          plrptr->flags|=WON;
          return(1);
     }
     return(1);
}

/* Four cards in a pile again. */
VOID
redeal_cruel(
struct cruel *g)
{
     CHAR *cp;
     CHAR *pp;
     INT i;
     INT j;

     cp=deck;
     setmem(deck,NCARDS,0);
     for (i=0 ; i < 12 ; i++) {
          for (pp=g->pile[i] ; *pp ; pp++) {
               *cp++=*pp;
          }
          setmem(g->pile[i],NVALUES+1,0);
     }
     cp=deck;
     for (i=0 ; i < 12 ; i++) {
          for (j=0 ; j < 4 ; j++) {
               g->pile[i][j]=*cp++;
          }
     }
     prfmsg(REDEAL);
     show_cruel(g);
}

/* Render the pyramid, marking selectable cards. */
VOID
show_pyramid(
struct pyramid *g)
{
     INT i;
     INT j;
     INT letter;

     clear_screen();
     for (i=0 ; i < 7 ; i++) {
          for (j=0 ; j <= i ; j++) {
               if (g->row[i][j]) {
                    letter=((i == 6 || (!g->row[i][j+7] && !g->row[i][j+8])) ? j+'1' : 0);
                    show_card(24-i*4+j*8,i*2,g->row[i][j],letter,1);
               }
          }
     }
     letter=max(0,(INT)strlen(g->hand)-1);
     show_card(5,1,g->hand[letter],'8',1);
     show_text(6,5,"Hand",2560,0);
     letter=max(0,(INT)strlen(g->discard)-1);
     show_card(43,1,g->discard[letter],'9',1);
     show_text(43,5,"Discard",2560,0);
     prfmsg(PYRAMTOP,plrptr->moves,g->gone);
     outprf(usrnum);
     show_screen();
     prfmsg(PYRAMBOT,strlen(g->hand));
}

/* Deal the pyramid and put the remaining cards in stock. */
VOID
new_pyramid(
struct pyramid *g)
{
     CHAR *cp;
     INT i;
     INT j;

     cp=deck;
     setmem(g,sizeof(struct pyramid),0);
     shuffle(deck);
     for (i=0 ; i < 7 ; i++) {
          for (j=0 ; j <= i ; j++) {
               g->row[i][j]=*cp++;
          }
     }
     memcpy(g->hand,cp,24);
     plrptr->moves=1;
}

/* Take a king, or two that make 13. */
GBOOL
move_pyramid(
struct pyramid *g,
CHAR first,                        /*   1 to 7=free card of a column,      */
CHAR second)                       /*   8=of the hand, 9=of the discards   */
{
     INT place[2];
     INT last[2];
     INT value[2];
     INT i;
     INT j;

     place[0]=first-'1';
     place[1]=second-'1';
     for (i=0 ; i < 2 ; i++) {
          if (place[i] < 0 || place[i] > 8) {
               prfmsg(PYRABADP);
               return(0);
          }
          if (place[i] == 7) {
               if (!g->hand[0]) {
                    prfmsg(PYRANOHA);
                    return(0);
               }
               last[i]=strlen(g->hand)-1;
               value[i]=VALUE(g->hand[last[i]]);
          }
          else if (place[i] == 8) {
               if (!g->discard[0]) {
                    prfmsg(PYRANODS);
                    return(0);
               }
               last[i]=strlen(g->discard)-1;
               value[i]=VALUE(g->discard[last[i]]);
          }
          else {
               for (j=place[i] ; j < 7 ; j++) {
                    if (!g->row[j][place[i]]) {
                         break;
                    }
               }
               if (j == place[i]) {
                    prfmsg(PYRANOCO,place[i]+1);
                    return(0);
               }
               if (j < 7 && g->row[j][place[i]+1]) {
                    prfmsg(PYRALOCK);
                    return(0);
               }
               last[i]=j-1;
               value[i]=VALUE(g->row[last[i]][place[i]]);
          }
     }
     if (value[0] == NVALUES) {
          if (first != second) {
               prfmsg(PYRAKING);
               return(0);
          }
     }
     else if (value[0]+value[1] != NVALUES) {
          prfmsg(PYRANO13);
          return(0);
     }
     for (i=0 ; i < 2 ; i++) {
          if (place[i] == 7) {
               g->hand[last[i]]=0;
          }
          else if (place[i] == 8) {
               g->discard[last[i]]=0;
          }
          else {
               g->row[last[i]][place[i]]=0;
          }
     }
     plrptr->moves++;
     g->gone+=(first == second ? 1 : 2);
     if (g->gone == NCARDS) {
          prfmsg(YOUWIN);
          plrptr->flags|=WON;
          return(1);
     }
     return(1);
}

/* Turn over the next stock card and redraw the pyramid. */
VOID
draw_pyramid(
struct pyramid *g)
{
     INT i;

     i=strlen(g->hand);
     i--;
     if (i < 0) {
          prfmsg(NOHAND);
          return;
     }
     g->discard[strlen(g->discard)]=g->hand[i];
     g->hand[i]=0;
     plrptr->moves++;
     prfmsg(DRAWCARD);
     show_pyramid(g);
}

/***************************************************************************
 *   The commands                                                          *
 ***************************************************************************/

VOID EXPORT
command_funcs(VOID)
{
}

/* Dispatch a move to the active solitaire variant after checking game
 * state. */
GBOOL
move(
INT from,
INT to)
{
     if (!(plrptr->flags&PLAYING)) {
          prfmsg(NOGAME);
          return(0);
     }
     if (plrptr->flags&WON) {
          prfmsg(ALRDYWON);
          return(0);
     }
     switch (plrptr->game) {
     case KLONDIKE:
     case KLONDIKE3:
          return(move_klondike(plrptr->area,from,to));
     case CRUEL:
          return(move_cruel(THECRUEL,from,to));
     case PYRAMID:
          return(move_pyramid(THEPYRA,from,to));
     }
     return(0);
}

/* Display the board and status for the active solitaire variant. */
VOID
redraw(VOID)
{
     if (!(plrptr->flags&PLAYING)) {
          prfmsg(NOGAME);
          return;
     }
     if (plrptr->flags&WON) {
          prfmsg(YOUWIN);
     }
     switch (plrptr->game) {
     case KLONDIKE:
     case KLONDIKE3:
          show_klondike(THEKLON);
          break;
     case CRUEL:
          show_cruel(THECRUEL);
          break;
     case PYRAMID:
          show_pyramid(THEPYRA);
          break;
     }
}

/* Parse the requested solitaire moves and apply them in order. */
VOID
move_input(VOID)
{
     CHAR to;
     CHAR from;
     CHAR *cp;
     INT moved=0;

     if (sameas(margv[0],command)) {
          if (margc < 3) {
               prfmsg(BADCMD);
               return;
          }
          from=toupper(margv[1][0]);
          to=toupper(margv[2][0]);
          if (!isalnum(from) || !isalnum(to)) {
               prfmsg(BADCMD);
               return;
          }
     }
     else {
          cp=margv[0]+strlen(shortcut);
          while (cp[3] == ',') {
               from=toupper(cp[0]);
               to=toupper(cp[2]);
               moved|=move(from,to);
               cp+=4;
          }
          from=toupper(cp[0]);
          to=toupper(cp[2]);
     }
     moved|=move(from,to);
     if (moved) {
          redraw();
     }
}

/* Select a solitaire variant and initialize the caller's game. */
VOID
new_game(VOID)
{
     CHAR *cp;
     INT i;

     if (margc > 2) {
          cp=margv[2];
          rstrin();
          for (i=1 ; i < NGAMES ; i++) {
               if (sameto(cp,game_names[i])) {
                    break;
               }
          }
          if (i == NGAMES) {
               prfmsg(BADGAMET,cp);
               prfmsg(GAMELIST);
               return;
          }
          plrptr->game=i;
     }
     if (plrptr->game == 0) {
          plrptr->game=KLONDIKE;
          prfmsg(DEFGAMET);
     }
     remember();
     prfmsg(STARTGAM,game_names[plrptr->game]);
     switch (plrptr->game) {
     case KLONDIKE:
     case KLONDIKE3:
          new_klondike(THEKLON);
          break;
     case CRUEL:
          new_cruel(THECRUEL);
          break;
     case PYRAMID:
          new_pyramid(THEPYRA);
          break;
     }
     plrptr->flags|=PLAYING;
     plrptr->flags&=~WON;
     redraw();
}

/* Draw a card using the rules for the current solitaire variant. */
VOID
draw(VOID)
{
     if (!(plrptr->flags&PLAYING)) {
          prfmsg(NOGAME);
          return;
     }
     if (plrptr->flags&WON) {
          prfmsg(ALRDYWON);
          return;
     }
     switch (plrptr->game) {
     case KLONDIKE:
     case KLONDIKE3:
          draw_klondike(THEKLON);
          break;
     case CRUEL:
          redeal_cruel(THECRUEL);
          break;
     case PYRAMID:
          draw_pyramid(THEPYRA);
          break;
     }
}

/* Print the rules for the current solitaire variant. */
VOID
show_rules(VOID)
{
     switch (plrptr->game) {
     case KLONDIKE:
     case KLONDIKE3:
          prfmsg(KLONRULE);
          return;
     case CRUEL:
          prfmsg(CRUERULE);
          return;
     case PYRAMID:
          prfmsg(PYRARULE);
          return;
     }
     prfmsg(NOGAME);
}

CHAR nocode[]="Your users would love to play Solitaire too!  Contact Annex for a serial\r"
              "number so they can try it out!\r";

/* The command. */
VOID
soli_input(VOID)
{
     if (margc == 1) {
          prfmsg(HELPSOLI);
          if (!activated) {
               prf(nocode);
          }
          return;
     }
     if (sameas(margv[1],"help")) {
          prfmsg(HELPSOLI);
          if (!activated) {
               prf(nocode);
          }
          return;
     }
     if (sameas(margv[1],"new")) {
          if (!activated) {
               prf(nocode);
          }
          new_game();
          return;
     }
     if (sameas(margv[1],"rules")) {
          show_rules();
          return;
     }
     if (sameas(margv[1],"games")) {
          prfmsg(GAMELIST);
          return;
     }
     if (sameas(margv[1],"redraw")) {
          redraw();
          return;
     }
     if (sameas(margv[1],"draw")) {
          draw();
          return;
     }
     if (sameas(margv[1],"ibm")) {
          plrptr->flags^=PLAINCHR;
          remember();
          prfmsg(plrptr->flags&PLAINCHR ? IBMCHARN : IBMCHARY);
          return;
     }
     move_input();
}

/* The shortcut. */
VOID
short_input(VOID)
{
     if (sameas(margv[0]+strlen(shortcut),"/")) {
          redraw();
          return;
     }
     if (sameas(margv[0]+strlen(shortcut),".")) {
          draw();
          return;
     }
     move_input();
}

/* Help about the games. */
INT
soli_help(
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
                    setmbk(soli_mb);
                    prfmsg(HELPSOLI);
                    rstmbk();
                    return(1);
               }
          }
          else {
               prf("  %s",help_topic);
          }
          return(0);
     case 5:
          setmbk(soli_mb);
          prfmsg(GAMEITEM,command);
          rstmbk();
          return(0);
     }
     return(0);
}

/* The hotel calls this. */
INT
soli_hook(
LONG event,
SHORT arg,
CHAR *text)
{
     if (!activated && !(usrptr->flags&MASTER)) {
          return(0);
     }
     if (event&HOTHELP) {
          return(soli_help(event&0xFFFF,arg,text));
     }
     if (event&HOTINPUT) {
          plrptr=&players[usrnum];
          if (sameas(margv[0],command)) {
               setmbk(soli_mb);
               if (haskey(use_key)) {
                    soli_input();
               }
               else {
                    prfmsg(NOPERMIT);
               }
               rstmbk();
               return(1);
          }
          if (sameto(shortcut,margv[0])) {
               setmbk(soli_mb);
               if (haskey(use_key)) {
                    short_input();
               }
               else {
                    prfmsg(NOPERMIT);
               }
               rstmbk();
               return(1);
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
