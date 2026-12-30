/***************************************************************************
 *                                                                         *
 *   ANXHAPI.C                                                             *
 *                                                                         *
 *   HOTELeconference 2.00: the functions for add-on modules (anxhacts,    *
 *   anxhdice ...).  They find these functions by name, see HOTLINK.C.     *
 *                                                                         *
 ***************************************************************************/

#include "gcomm.h"
#include "majorbbs.h"
#include "anxhotel.h"
#include "anxloalk.h"
#include "hotel.h"

VOID EXPORT phook_funcs(VOID);

                                   /* for every user in outmask            */
#define FOROUTPUT for (othusn=HotelNextMask(outmask,-1) ; othusn >= 0 ; \
                       othusn=HotelNextMask(outmask,othusn))

#define JOESIZ    12
#define ANSISIZ   16
#define PAGESIZ   32
#define NCOLOR    16               /* letters for colors                   */
#define NOCOLOR   16               /*   leave this color as it is          */
#define RESET     -2               /*   back to normal                     */
#define ESC       27

#define RANDOM(n) (rand()*(n)/(INT)(RAND_MAX+1))
#define ENVREC ((struct envrec *)env_db->data)

INT nhooks=0;                      /* add-ons                              */
LONG hook_events=0;                /*   what any of them wants to know     */

struct hook hooks[MAXHOOKS];

INT EXPORT
HotelAddHook(                      /* an add-on wants to be told things    */
CHAR *type,                        /*   in rooms of this type              */
LONG events,
INT (*rou)(LONG,SHORT,CHAR *),
CHAR *desc)
{
     struct hook *hook;

     if (nhooks >= MAXHOOKS) {
          catastro("HOTEL TOO MANY HOOKS:\n(%s)",desc);
          return(0);
     }
     hook=&hooks[nhooks];
     stzcpy(hook->type,type,sizeof(hook->type));
     stzcpy(hook->desc,desc,sizeof(hook->desc));
     hook->rou=rou;
     hook->events=events|HOTHELP;
     hook->mask=1L<<nhooks;
     hook_events|=hook->events;
     nhooks++;
     if (infos != NULL) {
          init_room(-1);
     }
     return(nhooks);
}

SHORT EXPORT
HotelRemoveHook(                   /* the add-on goes away                 */
INT number)
{
     INT i;

     nhooks--;
     for (i=number-1 ; i < nhooks ; i++) {
          memcpy(&hooks[i],&hooks[i+1],sizeof(struct hook));
          hooks[i].mask=1L<<i;
     }
     init_room(-1);
     return(1);
}

VOID EXPORT
HotelReplyType(                    /* answer to HOTTYPES                   */
INT number,
CHAR *type,
CHAR *text)
{
     setmbk(hotel_mb);
     prfmsg(TYPELIST,type,hooks[number-1].desc,text);
     rstmbk();
}

VOID EXPORT
HotelReplyExport(                  /* answer to HOTEXPORT                  */
CHAR *text)
{
     fprintf(export_file,"    Add-On %s\n",text);
}

VOID *EXPORT
HotelCaptureRoomInput(             /* what the user types goes to rou()    */
SHORT (*rou)(VOID))
{
     return(guests[usrnum].input=rou);
}

VOID EXPORT
HotelCaptureCycles(                /* call rou() all the time              */
SHORT (*rou)(SHORT))
{
     guests[usrnum].cycle=rou;
     if (rou != NULL) {
          btuinj(usrnum,CYCLE);
     }
     else {
          btuclo(usrnum);
     }
}

CHAR *EXPORT
HotelGetEnv(                       /* value of a variable                  */
CHAR *page,
CHAR *name,
CHAR *deflt)
{
     static CHAR value[256];
     CHAR *start,*next;

     dfaSetBlk(env_db);
     if (!dfaAcqEQ(NULL,page,0)) {
          dfaRstBlk();
          return(deflt);
     }
     next=ENVREC->text;
     while (*next != '\0') {
          start=next;
          next=start+1;
          while (*next != '\0' && *next != ENVSEP) {
               next++;
          }
          if (*next != '\0') {
               *next='\0';
               next++;
          }
          if (sameto(name,start)) {
               stzcpy(value,start+strlen(name),sizeof(value));
               dfaRstBlk();
               return(value);
          }
     }
     dfaRstBlk();
     return(deflt);
}

SHORT EXPORT
HotelPutEnv(                       /* set a variable                       */
CHAR *page,
CHAR *name,                        /*   with the "="                       */
CHAR *value)                       /*   NULL=delete it                     */
{
     CHAR *start,*next,*to;
     INT length;
     SHORT fresh;
     CHAR unused1[10],unused2[10],unused3[10];    /* Original: not used    */
     CHAR unused4[10],unused5[10],unused6[10];
     CHAR unused7[10],unused8[10],unused9[10],unused10[10];
     CHAR sep[]="\2";

     next=ENVREC->text;
     fresh=FALSE;
     dfaSetBlk(env_db);
     if (!dfaAcqEQ(NULL,page,0)) {
          setmem(env_db->data,sizeof(struct envrec),0);
          stzcpy(ENVREC->key,page,USERSIZ);
          fresh=TRUE;
     }
     while (*next != '\0') {
          start=next;
          next=start+1;
          while (*next != '\0' && *next != ENVSEP) {
               next++;
          }
          if (*next != '\0') {
               next++;
          }
          if (sameto(name,start)) {
               to=start;
               do {
                    *to++=*next;
               } while (*next++ != '\0');
               next=start;
          }
     }
     if (value == NULL) {
          ENVREC->start=OFFSET(envrec,text);
          if (fresh) {
               dfaInsertV(NULL,strlen(ENVREC->text)+OFFSET(envrec,text)+1);
          }
          else {
               dfaUpdateV(NULL,strlen(ENVREC->text)+OFFSET(envrec,text)+1);
          }
          dfaRstBlk();
          return(1);
     }
     length=strlen(ENVREC->text)+strlen(name)+strlen(value);
     if (length+1 >= TEXTSIZ) {
          dfaRstBlk();
          shocst("HOTEL environment overflow","%s: var '%s'",page,name);
          return(0);
     }
     strcat(ENVREC->text,name);
     strcat(ENVREC->text,value);
     strcat(ENVREC->text,sep);
     ENVREC->start=OFFSET(envrec,text);
     if (fresh) {
          dfaInsertV(NULL,strlen(ENVREC->text)+OFFSET(envrec,text)+1);
     }
     else {
          dfaUpdateV(NULL,strlen(ENVREC->text)+OFFSET(envrec,text)+1);
     }
     dfaRstBlk();
     return(1);
}

CHAR *EXPORT
HotelUserPronoun(                  /* "you", "his", the name ...           */
INT user,                          /*   -1=those that were found           */
INT person,                        /*   0=for the user, 1=for the others   */
INT what,                          /*   0=he, 1=him, 2=his ...             */
INT how)                           /*   1=name, -1=short name              */
{
     static CHAR he[4][5]={"you","they","he","she"};
     static CHAR him[4][5]={"you","them","him","her"};
     static CHAR his[4][6]={"your","their","his","her"};
     static CHAR hisown[4][7]={"yours","theirs","his","hers"};
     static CHAR himself[4][11]={"yourself","themselves","himself","herself"};
     static CHAR joeuser[]="Joe User",bad[]="[PRONOUN]";
     static CHAR joe[JOESIZ];
     CHAR *name;
     INT who,which;

     if (user >= nterms) {
          who=4;
          which=2;
     }
     else if (user >= 0) {
          who=0;
          which=(usaptr->sex == 'F' ? 3 : 2);
     }
     else if (find_all&EVERYONE) {
          who=2;
          which=1;
     }
     else if (find_all&ALLBUT) {
          who=3;
          which=1;
     }
     else {
          who=1;
          if (HotelCountFound() != 1) {
               which=1;
          }
          else if (uacoff(LASTFOUND)->sex == 'F') {
               which=3;
          }
          else {
               which=2;
          }
     }
     if ((who == 1 && person == 1) || (who == 0 && person == 0)) {
          which=0;
          how=0;
     }
     if (how != 0) {
          switch_user(usrnum);
          switch (who) {
          case 0:
               name=guest_name(user,how > 0 ? 1 : 0);
               break;
          case 1:
          case 2:
          case 3:
               name=guest_name(-1,how > 0 ? 1 : 0);
               break;
          case 4:
               strcpy(joe,joeuser);
               name=joe;
               break;
          }
          if (what == 2 || what == 3) {
               strcat(name,"'s");
          }
          return(name);
     }
     switch (what) {
     case 0:
          return(he[which]);
     case 1:
          return(him[which]);
     case 2:
          return(his[which]);
     case 3:
          return(hisown[which]);
     case 4:
          return(himself[which]);
     default:
          return(bad);
     }
}

CHAR *EXPORT
HotelFindUsers(                    /* whom does the user mean?             */
CHAR *names,
INT how)
{
     CHAR *rest;

     switch_user(usrnum);
     setmbk(hotel_mb);
     rest=find_users(names,how);
     rstmbk();
     return(rest);
}

INT EXPORT
HotelCountFound(VOID)              /*   0, 1, or how many                  */
{
     if (find_all&(EVERYONE|ALLBUT)) {
          return(3);
     }
     return(HotelCountMask(found));
}

CHAR *EXPORT
HotelAnsiColor(
INT color)
{
     return(color_code(color));
}

CHAR *EXPORT
HotelColorizeANSI(                 /* sequence for these colors, as short  */
INT fore,                          /*   as possible                        */
INT back,
INT blink,
INT *length)
{
     static CHAR ansi[ANSISIZ];
     static INT curfore,curback,curblink;
     INT n;

     if (fore < 0 || back < 0 || blink < 0 || fore > NOCOLOR
      || back > NOCOLOR || blink > 1) {
          curfore=curback=curblink=RESET;
          strcpy(ansi,"\x1b[0m");
          *length=4;
          return(ansi);
     }
     strcpy(ansi,"\x1b[");
     n=2;
     if (curblink == RESET || (blink == 0 && curblink == 1)
      || (fore <= 7 && curfore >= 8)) {
          strcat(ansi,"0;");
          n+=2;
          curfore=7;
          curback=0;
          curblink=0;
     }
     if (blink != curblink && blink == 1) {
          strcat(ansi,"5;");
          n+=2;
          curblink=blink;
     }
     if (fore != curfore && fore != NOCOLOR) {
          if (fore >= 8 && curfore <= 7) {
               strcat(ansi,"1;");
               n+=2;
          }
          strcat(ansi,"37;");
          n+=3;
          ansi[n-2]=fore%8+'0';
          curfore=fore;
     }
     if (back != curback && back != NOCOLOR) {
          strcat(ansi,"40;");
          n+=3;
          ansi[n-2]=back+'0';
          curback=back;
     }
     ansi[n-1]='m';
     if (n < 4) {
          ansi[0]='\0';
          n=0;
     }
     *length=n;
     return(ansi);
}

SHORT EXPORT
HotelColorizeString(               /* [R] = red, [Y/B] = yellow on blue ...*/
CHAR *text,
INT size)                          /*   -1=result only in vdatmp           */
{
     static CHAR letters[NCOLOR]={
          'k','r','g','y','b','m','c','w','K','R','G','Y','B','M','C','W'
     };
     INT fore=NOCOLOR,back=NOCOLOR,blink;
     SHORT any=0,own=0,on=1,join=0;
     INT n=0;
     SHORT cut=0;
     CHAR *from,*to,*last;
     INT length;
     CHAR *cp;

     if (text == NULL) {
          return(0);
     }
     if (*text == '\0') {
          *vdatmp='\0';
          return(1);
     }
     if (size < 0) {
          size=vdasiz-16;
          own=1;
     }
     HotelColorizeANSI(RESET,RESET,RESET,&length);
     last=to=vdatmp;
     for (from=text ; *from != '\0' ; from++) {
          if (n >= size-5) {
               cut=1;
               to=last;
               break;
          }
          last=to;
          if (*from == ESC) {
               stzcpy(vdatmp,text,size);
               return(1);
          }
          if (*from == '\r' && join) {
               join=0;
               continue;
          }
          if (*from != '[') {
               *to++=*from;
               n++;
               continue;
          }
          cp=from;
          cp++;
          if (*cp == '-' && cp[1] == ']') {
               any=1;
               on=0;
               from=cp+1;
               continue;
          }
          if (*cp == '+' && cp[1] == ']') {
               any=1;
               on=1;
               from=cp+1;
               continue;
          }
          if (!on) {
               *to++=*from;
               n++;
               continue;
          }
          if (*cp == '[' && cp[1] == ']') {
               any=1;
               *to++='[';
               n++;
               from=cp+1;
               continue;
          }
          if (*cp == 'J' && cp[1] == ']') {
               any=1;
               join=1;
               from=cp+1;
               continue;
          }
          if (isdigit(*cp)) {
               length=0;
               while (isdigit(*cp)) {
                    length=*cp-'0'+length*10;
                    cp++;
               }
               if (*cp != ']' || length > 255 || length < 0) {
                    *to++='[';
                    n++;
                    continue;
               }
               from=cp;
               any=1;
               if (!ISUSER(ascii_ok,length)) {
                    continue;
               }
               *to++=length;
               n++;
               continue;
          }
          for (fore=0 ; fore < NCOLOR ; fore++) {
               if (*cp == letters[fore]) {
                    break;
               }
          }
          if (*cp == 'n') {
               fore=RANDOM(7)+1;
          }
          else if (*cp == 'N') {
               fore=RANDOM(7)+9;
          }
          if (fore < NCOLOR) {
               cp++;
          }
          if (*cp == ']' && fore < NCOLOR) {
               blink=0;
               strcpy(to,HotelColorizeANSI(fore,back,blink,&length));
               any=1;
               to+=length;
               n+=length;
               from=cp;
               continue;
          }
          if (*cp != '/') {
               *to++=*from;
               n++;
               continue;
          }
          cp++;
          if (*cp == ']') {
               if (fore < NCOLOR) {
                    blink=0;
                    strcpy(to,HotelColorizeANSI(fore,back,blink,&length));
               }
               else {
                    back=blink=0;
                    strcpy(to,HotelColorizeANSI(RESET,RESET,RESET,&length));
               }
               any=1;
               to+=length;
               n+=length;
               from=cp;
               continue;
          }
          if (*cp == '/') {
               blink=1;
               cp++;
               if (*cp == ']') {
                    strcpy(to,HotelColorizeANSI(fore,back,blink,&length));
                    any=1;
                    to+=length;
                    n+=length;
                    from=cp;
                    continue;
               }
          }
          else {
               blink=0;
          }
          for (back=0 ; back < NCOLOR ; back++) {
               if (*cp == letters[back]) {
                    break;
               }
          }
          if (toupper(*cp) == 'N') {
               back=RANDOM(7)+1;
          }
          cp++;
          if (back < NCOLOR) {
               back%=8;
          }
          if (back == NOCOLOR || *cp != ']') {
               *to++=*from;
               n++;
               continue;
          }
          strcpy(to,HotelColorizeANSI(fore,back,blink,&length));
          any=1;
          to+=length;
          n+=length;
          from=cp;
     }
     *to='\0';
     if (!any) {
          return(1);
     }
     strcpy(to,HotelColorizeANSI(RESET,RESET,RESET,&length));
     if (!own) {
          stzcpy(text,vdatmp,size);
     }
     return(!cut);
}

SHORT EXPORT
HotelUnColorizeString(             /* and back: sequences to [R]           */
CHAR *text)                        /*   0=there are others                 */
{
     static CHAR letters[NCOLOR]={
          'k','r','g','y','b','m','c','w','K','R','G','Y','B','M','C','W'
     };
     CHAR *from,*to,*clear=NULL;
     INT bold=0,blink=0,fore=7,back=0;
     INT oldfore,oldback;

     for (from=text,to=vdatmp ; *from != '\0' ; from++) {
          if (*from != ESC) {
               *to++=*from;
               clear=NULL;
               continue;
          }
          from++;
          if (*from != '[') {
               return(0);
          }
          from++;
          oldfore=fore;
          oldback=back;
          clear=to;
          while (*from != 'm') {
               switch (*from) {
               case '\0':
                    return(0);
               case '0':
                    bold=blink=0;
                    fore=7;
                    back=0;
                    break;
               case '1':
                    bold=1;
                    break;
               case '3':
                    from++;
                    fore=*from-'0';
                    if (fore < 0 || fore > 7) {
                         return(0);
                    }
                    break;
               case '4':
                    from++;
                    back=*from-'0';
                    if (back < 0 || back > 7) {
                         return(0);
                    }
                    break;
               case '5':
                    blink=1;
                    break;
               case ';':
                    break;
               default:
                    return(0);
               }
               from++;
          }
          if (bold) {
               fore|=8;
          }
          *to++='[';
          if (fore != oldfore) {
               *to++=letters[fore];
          }
          if (blink) {
               *to++='/';
               *to++='/';
          }
          if (back != oldback) {
               if (!blink) {
                    *to++='/';
               }
               *to++=letters[back];
          }
          *to++=']';
     }
     *to='\0';
     if (clear != NULL) {
          *clear='\0';
     }
     strcpy(text,vdatmp);
     return(1);
}

SHORT EXPORT
HotelTransTextVars(                /* [*NAME], [*L20*NAME] = 20 wide ...   */
CHAR *text,
INT size)                          /*   -1=result only in vdatmp           */
{
     SHORT any=0,own=0;
     INT n=0;
     SHORT cut=0;
     CHAR *from,*to,*last,*value;
     CHAR just;
     INT visible,length,width,i;
     CHAR *cp;
     CHAR name[17];

     if (text == NULL) {
          return(0);
     }
     if (*text == '\0') {
          *vdatmp='\0';
          return(1);
     }
     if (size < 0) {
          size=vdasiz-80;
          own=1;
     }
     last=to=vdatmp;
     for (from=text ; *from != '\0' ; from++) {
          if (n >= size-2) {
               cut=1;
               to=last;
               break;
          }
          last=to;
          if (*from != '[') {
               *to++=*from;
               n++;
               continue;
          }
          cp=from;
          cp++;
          if (*cp != '*') {
               *to++=*from;
               n++;
               continue;
          }
          just=toupper(*++cp);
          cp++;
          if (isdigit(*cp)) {
               width=atoi(cp);
          }
          else {
               just='N';
               width=0;
          }
          while (*cp != '\0' && *cp != '*') {
               cp++;
          }
          setmem(name,sizeof(name),0);
          cp++;
          for (i=0 ; *cp != '\0' && *cp != ']' ; cp++,i++) {
               if (i < sizeof(name)-1) {
                    name[i]=*cp;
               }
          }
          from=cp;
          value=anxevaltvar(name);
          length=strlen(value);
          visible=HotelAnsiLen(value);
          any=1;
          switch (just) {
          case 'L':
               stzcpy(to,value,length+width-visible+1);
               i=visible;
               cp=to;
               cp+=length;
               while (i < width) {
                    *cp++=' ';
                    i++;
               }
               to+=length+width-visible;
               n+=width;
               break;
          case 'R':
               i=visible;
               cp=to;
               while (i < width) {
                    *cp++=' ';
                    i++;
               }
               stzcpy(cp,value,length+width-visible+1);
               to+=length+width-visible;
               n+=width;
               break;
          case 'C':
               i=visible;
               cp=to;
               while (i < (visible+width)/2) {
                    *cp++=' ';
                    i++;
               }
               stzcpy(cp,value,length+width-visible+1);
               cp+=length;
               while (i < width) {
                    *cp++=' ';
                    i++;
               }
               to+=length+width-visible;
               n+=width;
               break;
          default:
               strcpy(to,value);
               n+=visible;
               to+=length;
               break;
          }
     }
     *to='\0';
     if (!any) {
          return(1);
     }
     if (!own) {
          stzcpy(text,vdatmp,size);
     }
     return(cut);
}

VOID EXPORT
HotelReflowText(                   /* other line breaks                    */
CHAR *text,
INT column)                        /*   0=as the sysop wants it            */
{
     CHAR *cp;
     CHAR *space=NULL;
     INT n;

     if (column == 0) {
          column=reflow_column;
     }
     if (reflow_column == 0) {
          return;
     }
     for (cp=text,n=0 ; *cp != '\0' ; cp++) {
          if (!isspace(*cp)) {
               n++;
          }
          else if (*cp == '\r') {
               if (n != 0 && !isspace(cp[1])) {
                    *cp=' ';
                    n=0;
                    continue;
               }
               n=0;
          }
     }
     for (cp=text,n=0 ; *cp != '\0' ; cp++) {
          if (*cp == '\r') {
               n=0;
               space=NULL;
               continue;
          }
          if (*cp == ESC) {
               while (*cp != '\0' && !isalpha(*cp)) {
                    cp++;
               }
          }
          if (*cp == ' ') {
               space=cp;
               n++;
          }
          else {
               n++;
               if (n > column && space != NULL) {
                    *space='\r';
                    cp=space;
                    space=NULL;
                    n=0;
               }
          }
     }
}

SHORT EXPORT
HotelInsertTextFiles(              /* [#file]                              */
CHAR *text,
INT size)                          /*   -1=result only in vdatmp           */
{
     SHORT any=0,own=0;
     INT n=0;
     SHORT cut=0;
     CHAR *from,*to,*last;
     INT i;
     CHAR *cp;
     FILE *fp;
     CHAR name[80];

     if (text == NULL) {
          return(0);
     }
     if (*text == '\0') {
          *vdatmp='\0';
          return(1);
     }
     if (size < 0) {
          size=vdasiz-80;
          own=1;
     }
     last=to=vdatmp;
     for (from=text ; *from != '\0' ; from++) {
          if (n >= size-2) {
               cut=1;
               to=last;
               break;
          }
          last=to;
          if (*from != '[') {
               *to++=*from;
               n++;
               continue;
          }
          cp=from;
          cp++;
          if (*cp != '#') {
               *to++=*from;
               n++;
               continue;
          }
          setmem(name,sizeof(name),0);
          cp++;
          for (i=0 ; *cp != '\0' && *cp != ']' ; cp++,i++) {
               if (i < sizeof(name)-1) {
                    name[i]=*cp;
               }
          }
          from=cp;
          fp=fopen(name,"rt");
          if (fp != NULL) {
               while (size-n > 0 && fgets(to,size-n,fp) != NULL) {
                    i=strlen(to)-1;
                    if (to[i] == '\n') {
                         if (i != 0 && to[i-1] == '\r') {
                              to[i]='\0';
                              i--;
                         }
                         else {
                              to[i]='\r';
                         }
                    }
                    to+=i+1;
                    n+=i+1;
               }
               fclose(fp);
               any=1;
          }
     }
     *to='\0';
     if (!any) {
          return(1);
     }
     if (!own) {
          stzcpy(text,vdatmp,size);
     }
     return(cut);
}

SHORT EXPORT
HotelRoomHasType(                  /* is it a room of this type?           */
USHORT number,                     /*   0=the user's room                  */
CHAR *type)
{
     INT i;

     switch_user(usrnum);
     if (*type == '\0') {
          return(1);
     }
     if (HotelTypeInList(type,global_types)) {
          return(1);
     }
     if (number != 0) {
          i=load_room(NULL,number);
          if (i < 0) {
               return(0);
          }
          if (HotelTypeInList(type,regions[infos[i].region].types)) {
               return(1);
          }
          return(HotelTypeInList(type,ROOM(i)->types));
     }
     if (guest->room == 0) {
          return(0);
     }
     if (HotelTypeInList(type,regions[guest->inf->region].types)) {
          return(1);
     }
     return(HotelTypeInList(type,guest->rm->types));
}

SHORT EXPORT
HotelTypeInList(
CHAR *type,
CHAR *list)
{
     return(findkey(type,list,0));
}

VOID EXPORT
HotelSetFindMask(                  /* whom may HotelFindUsers() find?      */
LONG *mask,                        /*   NULL=all users, and:               */
USHORT number,
INT who)                           /*   2=in this room, 4=that want to     */
{                                  /*   hear the user, 8=in this region,   */
     INT user;                     /*   16=invisible users too             */

     if (who&2 && number == 0) {
          number=guest->room;
     }
     if (mask == NULL) {
          findmask=findusers;
          setmem(findmask,USRMASKSIZ,255);
     }
     find_all=0;
     HotelANDMask(findmask,all_users);
     if (who&4) {
          HotelANDMask(findmask,guest->knows);
     }
     for (user=0 ; user < nterms ; user++) {
          othusp=usroff(user);
          if (othusp->usrcls < SUPLON) {
               DELUSER(findmask,user);
          }
          if (!(who&16) && othusp->flags&INVISB && !haskey(key_seeinv)) {
               DELUSER(findmask,user);
               continue;
          }
          if (who&(1|2|8) && !ISIN(user)) {
               DELUSER(findmask,user);
               continue;
          }
          if (who&8 && guests[user].inf->region != info->region) {
               DELUSER(findmask,user);
               continue;
          }
          if (who&2 && number != guests[user].room) {
               DELUSER(findmask,user);
          }
     }
     memcpy(found,findmask,USRMASKSIZ);
}

LONG *EXPORT
HotelGetFindMask(VOID)
{
     return(findmask);
}

LONG *EXPORT
HotelGetOutputMask(VOID)           /*   those that were found              */
{
     return(found);
}

SHORT EXPORT
HotelOutput(                       /* prfmlt() text to those found         */
USHORT how)                        /*   1=to the others, 2=page them, ...  */
{
     SHORT self=(!(how&4) && !(OPTIONS(usrnum)->flags&SEEOWN));
     SHORT told=0;

     if (how&1) {
          memcpy(outmask,findmask,USRMASKSIZ);
          if (find_all&EVERYONE) {
               if (!how&32) {        /* (never true)                         */
                    clrmlt();
                    return(0);
               }
          }
          else if (!(find_all&ALLBUT && how&16)) {
               HotelXORMask(outmask,found);
          }
          if (find_all&ALLBUT && how&64) {
               memcpy(outmask,found,USRMASKSIZ);
          }
          if (self) {
               DELUSER(outmask,usrnum);
          }
     }
     else {
          if (find_all&EVERYONE && how&32) {
               clrmlt();
               return(0);
          }
          if (find_all&ALLBUT && how&16) {
               clrmlt();
               return(0);
          }
          memcpy(outmask,find_all&EVERYONE ? findmask : found,USRMASKSIZ);
          if (self && find_all&(EVERYONE|ALLBUT)) {
               DELUSER(outmask,usrnum);
          }
     }
     if (how&128 && !(find_all&EVERYONE)
      && (!(find_all&ALLBUT) || !(how&(16|64)))) {
          clrmlt();
          return(0);
     }
     if (!(how&8)) {
          HotelANDMask(outmask,guests[usrnum].knows);
     }
     if (ISUSER(outmask,usrnum)) {
          prompt=FALSE;
          told=1;
     }
     FOROUTPUT {
          OTHER(othusn);
          if (othusp->flags&ISGCSU) {
               continue;
          }
          if (how&2) {
               injoth();
          }
          else {
               btuxmt(othusn,"\x1b[3D");
               outmlt(othusn);
          }
     }
     FOROUTPUT {
          OTHER(othusn);
          if (!(othusp->flags&ISGCSU)) {
               continue;
          }
          if (how&2) {
               page_user(1);
          }
          else {
               outmlt(othusn);
          }
     }
     clrmlt();
     if (how&2) {
          return(told);
     }
     setmbk(hotel_mb);
     prfmlt(RMPROMPT);
     FOROUTPUT {
          OTHER(othusn);
          if (!(guests[othusn].flags&MANAGER)) {
               outmlt(othusn);
               DELUSER(outmask,othusn);
          }
     }
     clrmlt();
     prfmlt(MGPROMPT);
     FOROUTPUT {
          OTHER(othusn);
          outmlt(othusn);
     }
     clrmlt();
     rstmbk();
     return(told);
}

VOID EXPORT
HotelPrintPrompt(VOID)
{
     setmbk(hotel_mb);
     prfmsg(ISMANAGER ? MGPROMPT : RMPROMPT);
     outprf(usrnum);
     clrprf();
     rstmbk();
     prompt=FALSE;
}

VOID EXPORT
HotelDontPrintPrompt(VOID)
{
     prf("");
     outprf(usrnum);
     prf("");
     rstmbk();
     prompt=FALSE;
}

SHORT EXPORT
HotelRoomOutput(                   /* prfmlt() text to a room, as if this  */
USHORT number,                     /*   user had said it                   */
INT user)
{
     INT oldusr=usrnum;
     INT oldoth=othusn;
     INT told;

     switch_user(user);
     if (number == 0) {
          number=guest->room;
     }
     HotelSetFindMask(NULL,number,2|4|16);
     find_all|=EVERYONE;
     memcpy(found,findmask,USRMASKSIZ);
     told=HotelOutput(0);
     switch_user(oldusr);
     OTHER(oldoth);
     return(told);
}

SHORT EXPORT
HotelRoomOutputAll(                /*   to everyone there                  */
USHORT number)
{
     HotelSetFindMask(NULL,number,2|16);
     find_all|=EVERYONE;
     memcpy(found,findmask,USRMASKSIZ);
     return(HotelOutput(4|8));
}

INT EXPORT
HotelNextMask(                     /* the next user after this one         */
LONG *mask,
INT user)                          /*   -1=first                           */
{
     INT i;

     for (i=user+1 ; i < nterms ; i++) {
          if (ISUSER(mask,i)) {
               return(i);
          }
     }
     return(-1);
}

VOID EXPORT
HotelANDMask(
LONG *mask,
LONG *mask2)
{
     INT i;

     if (mask != NULL && mask2 != NULL) {
          for (i=0 ; i < nmask ; i++) {
               mask[i]&=mask2[i];
          }
     }
}

VOID EXPORT
HotelXORMask(                      /*   takes the users of mask2 away      */
LONG *mask,
LONG *mask2)
{
     INT i;

     if (mask != NULL && mask2 != NULL) {
          for (i=0 ; i < nmask ; i++) {
               mask[i]&=~mask2[i];
          }
     }
}

INT EXPORT
HotelCountMask(
LONG *mask)
{
     INT i,n=0;
     LONG bit;

     for (i=0 ; i < nmask ; i++) {
          for (bit=1 ; bit != 0 ; bit<<=1) {
               if (mask[i]&bit) {
                    n++;
               }
          }
     }
     return(n);
}

GBOOL EXPORT
HotelMoveUser(
USHORT number)                     /*   0=out of the hotel                 */
{
     if (number > 0) {
          return(move_user(usrnum,number,guests[usrnum].room));
     }
     guests[usrnum].flags|=KICKED;
     return(leave_hotel());
}

VOID EXPORT
HotelRegisterExit(                 /* an add-on handles this exit          */
USHORT number,
INT exit,
USHORT flags)                      /*   0x4000=no longer                   */
{
     INT i;

     i=load_room(NULL,number);
     if (i < 0) {
          shocst("HOTELREGISTEREXIT","BAD ROOM NUMBER %d",number);
          return;
     }
     if (flags&0x4000) {
          infos[i].exits[exit]=0;
     }
     else {
          infos[i].exits[exit]=flags|HOOKEXIT;
     }
}

INT EXPORT
HotelParseDirection(
CHAR *text)
{
     INT i;

     if (text == NULL) {
          return(-1);
     }
     for (i=0 ; i < NEXIT ; i++) {
          if (sameas(dirnames[i],text) || sameas(dirshort[i],text)) {
               return(i);
          }
     }
     return(-1);
}

SHORT EXPORT
HotelCopyAnsi(                     /* stzcpy(), doesn't cut a sequence     */
CHAR *to,
CHAR *from,
INT size)
{
     INT n;
     INT escape=-1;
     CHAR *cp=to;
     SHORT ok=1;

     for (n=0 ; n < size ; n++,cp++) {
          *cp=*from++;
          if (*cp == ESC && *from == '[') {
               escape=n;
          }
          else if (isalpha(*cp)) {
               escape=-1;
          }
          else if (*cp == '\0') {
               break;
          }
     }
     if (n == size) {
          ok=0;
          if (escape >= 0) {
               n=escape;
          }
          else {
               n--;
          }
     }
     for (cp=to+n ; n < size ; n++) {
          *cp++='\0';
     }
     return(ok);
}

INT EXPORT
HotelAnsiLen(                      /* strlen(), without the sequences      */
CHAR *text)
{
     CHAR *cp;
     INT length=0;
     INT n;

     for (cp=text ; *cp != '\0' ; cp++) {
          if (*cp == ESC) {
               n=atoi(cp+2);
               cp++;
               while (*cp != '\0' && !isalpha(*cp)) {
                    cp++;
               }
               if (*cp == 'D') {
                    length-=n;
               }
               else if (*cp == 'C') {
                    length+=n;
               }
          }
          else if (*cp > 1) {
               length++;
          }
     }
     return(length);
}

VOID EXPORT
phook_funcs(VOID)
{
}

INT
call_hooks(                        /* tell the add-ons, until one is busy  */
INT user,                          /*   with it                            */
LONG event,
LONG mask,
USHORT number,
INT arg)
{
     INT i;
     struct hook *hook;
     INT rc;
     INT old=usrnum;

     if (!(hook_events&event)) {
          return(0);
     }
     for (i=0,hook=hooks ; i < nhooks ; i++,hook++) {
          if (!(mask&hook->mask) || !(hook->events&event)) {
               continue;
          }
          if (usrnum != user && user >= 0) {
               switch_user(user);
          }
          rc=(*hook->rou)(event,number,(CHAR *)arg);
          if (rc != 0) {
               if (usrnum != old) {
                    switch_user(old);
               }
               return(rc);
          }
     }
     if (usrnum != old) {
          switch_user(old);
     }
     return(0);
}

VOID
show_types(VOID)                   /* types of the add-ons                 */
{
     INT i;
     struct hook *hook;

     prfmsg(TYPEHEAD);
     for (i=0,hook=hooks ; i < nhooks ; i++,hook++) {
          prfmsg(TYPEHOOK,hook->type,hook->desc);
          (*hook->rou)(HOTTYPES,0,NULL);
     }
     prfmsg(TYPETAIL);
}

LONG
type_hooks(                        /* add-ons for these types              */
CHAR *types)
{
     INT i;
     LONG mask=0;

     for (i=0 ; i < nhooks ; i++) {
          if (findkey(hooks[i].type,types,0)) {
               mask|=hooks[i].mask;
          }
     }
     return(mask);
}

VOID
show_page(                         /* for tests: a page of the environment */
CHAR *name)
{
     static CHAR page[PAGESIZ];

     dfaSetBlk(env_db);
     setmem(page,sizeof(page),0);
     stzcpy(page,name,sizeof(page));
     name=page;
     if (!dfaAcqEQ(NULL,name,0)) {
          dfaRstBlk();
          prf("No page %s in environment!\r",name);
          dfaRstBlk();
          return;
     }
     prf("Environment strings for page %s: %s\r",name,ENVREC->text);
     dfaRstBlk();
}
