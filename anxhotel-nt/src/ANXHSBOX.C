/***************************************************************************
 *                                                                         *
 *   ANXHSBOX.C                                                            *
 *                                                                         *
 *   HOTELeconference SayBox 2.00 for Worldgroup NT, 12 June 1998, by      *
 *   annex.com, Inc. (Randall R. Spangler).                                *
 *                                                                         *
 *   Says something in a box; announces a topic with a host ("chat"), also for*
 *   the text variables CHATHOST, CHATTOPIC, CHATROOM, CHATRNAM and CHATMSG;*
 *   pages that host.                                                      *
 *                                                                         *
 *   Rebuilt from ANXHSBOX.DLL: the names of the exported functions are    *
 *   the original ones, those of the messages come from ANXHSBOX.MSG, the  *
 *   others and the comments are ours.                                     *
 *                                                                         *
 ***************************************************************************/

#include "gcomm.h"
#include "majorbbs.h"
#include "anxhsbox.h"
#include "anxaddon.h"

#define BOXWIDTH  72
#define ESC       27

VOID EXPORT init__anxhsbox(VOID);
SHORT EXPORT anxversion__me(struct anxversion *answer);
INT EXPORT anxrequest__me(INT what,VOID *answer);
VOID EXPORT reload__anxhsbox(VOID);
SHORT EXPORT anxreload__me(SHORT again);
SHORT EXPORT anxunload__me(SHORT forgood);
VOID EXPORT end_funcs(VOID);
GBOOL sbox_logon(VOID);
VOID sbox_finish(VOID);
VOID sbox_hangup(VOID);
INT sbox_hook(LONG event,SHORT arg,CHAR *text);

CHAR dllversion[]="[[[DLLVERSION=2.00]]]"; /* Embedded DLL version marker. */
ULONG anxproductid=0L;             /* what the activation is for: nothing  */
CHAR anxproduct[]=""; /* Product name exposed to the module loader. */

struct module sbox_module={        /* module interface block               */
     "",                           /*   name used to refer to this module  */
     sbox_logon,                   /*   user logon supplemental routine      */
     NULL,                         /*   input routine if selected            */
     NULL,                         /*   status-input routine if selected     */
     NULL,                         /*   "injoth" routine for this module     */
     NULL,                         /*   user logoff supplemental routine     */
     sbox_hangup,                  /*   hangup (lost carrier) routine        */
     NULL,                         /*   midnight cleanup routine             */
     NULL,                         /*   delete-account routine               */
     sbox_finish                   /*   finish-up (sys shutdown) routine     */
};

CHAR chat_host[UIDSIZ]="(none)";   /* the chat: who leads it,              */
CHAR chat_topic[256]="(none)";     /*   what about,                        */
CHAR chat_name[60]="";             /*   name of the room                   */
USHORT chat_room=0;                /*   and its number, 0=no chat          */
CHAR *chat_message=NULL;           /*   for the text variable CHATMSG      */

INT sbox_handle;                   /* our hook in the hotel                */
HMCVFILE sbox_mb;                  /* messages                             */
CHAR *use_key;                     /* key and command for the box,         */
CHAR *command;
CHAR *chat_key;                    /*   to announce a chat,                */
CHAR *chat_command;
CHAR *page_key;                    /*   to page the host                   */
CHAR *page_command;

/* The text variables. */
CHAR *
chathost_text(VOID)
{
     return(chat_host);
}

/* Return the chat topic for template expansion. */
CHAR *
chattopic_text(VOID)
{
     return(chat_topic);
}

/* Return the chat room name for template expansion. */
CHAR *
chatroom_text(VOID)
{
     return(chat_room ? l2as(chat_room) : "(none)");
}

/* Return the current guest name for template expansion. */
CHAR *
chatname_text(VOID)
{
     return(chat_name);
}

/* Return the current chat message for template expansion. */
CHAR *
chatmessage_text(VOID)
{
     return(chat_message != NULL ? chat_message : "");
}

ANXVERSION("HOTELeconference SayBox","2.00")

ANXREQUEST

/* Release the options allocated from the module's message catalog. */
VOID
free_options(VOID)
{
     free(use_key);
     free(command);
     free(chat_key);
     free(chat_command);
     free(page_key);
     free(page_command);
     free(chat_message);
}

/* Read the options, at any time. */
VOID EXPORT
reload__anxhsbox(VOID)
{
     static GBOOL loaded=FALSE;

     setmbk(sbox_mb);
     if (loaded) {
          free_options();
     }
     else {
          loaded=TRUE;
     }
     use_key=stgopt(KEYUSE);
     command=stgopt(CMDWORD);
     chat_key=stgopt(KEYCHATT);
     chat_command=stgopt(CMDCHATT);
     page_key=stgopt(KEYPHOST);
     page_command=stgopt(CMDPHOST);
     clrprf();
     prfmsg(CIPNONE);
     chat_message=strdup(prfbuf);
     clrprf();
     rstmbk();
}

/* Attach the add-on to the Hotel when loaded and forget its link on
 * unload. */
SHORT
anxdepend__anxhotel(
SHORT loaded)
{
     INT events=HOTINPUT|HOTENTER;

     if (!loaded) {
          return(hotel_forget());
     }
     if (HotelInitialize()) {
          setmbk(sbox_mb);
          sbox_handle=(*HotelAddHook)(anxstgopt(ROOMTYPE),events,sbox_hook,"SayBox 2.00");
          rstmbk();
          if (!sbox_handle) {
               catastro("SAYBOX COULDN'T HOOK HOTELECONFERENCE");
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
     stzcpy(sbox_module.descrp,gmdnam("anxhsbox.mdf"),MNMSIZ);
     (*anxRegisterModule)(&sbox_module);
     sbox_mb=opnmsg("anxhsbox.mcv");
     reload__anxhsbox();
     anxdepend__anxhotel(1);
     (*anxRegisterTextvar)("CHATHOST",chathost_text);
     (*anxRegisterTextvar)("CHATTOPIC",chattopic_text);
     (*anxRegisterTextvar)("CHATROOM",chatroom_text);
     (*anxRegisterTextvar)("CHATRNAM",chatname_text);
     (*anxRegisterTextvar)("CHATMSG",chatmessage_text);
     shocst("HOTELeconference SayBox 2.00","(cmd '%s', compiled w. Hotel2.00 & 3.00b)",command);
     return(1);
}

/* Run the module reload entry point for its initial load. */
VOID EXPORT
init__anxhsbox(VOID)
{
     usrnum=-1;
     anxreload__me(0);
}

/* Finish. */
SHORT EXPORT
anxunload__me(
SHORT forgood)
{
     free_options();
     clsmsg(sbox_mb);
     if (hotellinked) {
          (*HotelRemoveHook)(sbox_handle);
     }
     (*anxUnregisterTextvar)(chathost_text);
     (*anxUnregisterTextvar)(chattopic_text);
     (*anxUnregisterTextvar)(chatroom_text);
     (*anxUnregisterTextvar)(chatname_text);
     (*anxUnregisterTextvar)(chatmessage_text);
     (*anxUnregisterModule)(&sbox_module);
     return(1);
}

/* Release the chat-box resources at host shutdown. */
VOID
sbox_finish(VOID)
{
     anxunload__me(0);
}

/* Is there a chat? */
GBOOL
sbox_logon(VOID)
{
     setmbk(sbox_mb);
     if (hasmkey(KEYLOGON) && chat_room) {
          prfmsg(LOGONMSG);
          outprf(usrnum);
     }
     return(FALSE);
}

/* Clear the caller's chat-box state on disconnect. */
VOID
sbox_hangup(VOID)
{
}

/* Text with a box around it. */
VOID
say_box(
CHAR *text)
{
     CHAR saved;
     CHAR spaces[80];
     INT left;
     CHAR *ep;
     CHAR *space;

     prfmlt(BOXHDR,(*HotelUserPronoun)(usrnum,2,0,1));
     while (*text != '\0') {
          while (isspace(*text)) {
               text++;
          }
          if (*text == '\0') {
               break;
          }
          space=NULL;
          left=BOXWIDTH;
          for (ep=text ; *ep != '\0' ; ep++) {
               if (*ep == ESC) {   /*   ANSI codes have no width           */
                    while (*ep != '\0' && !isalpha(*ep)) {
                         ep++;
                    }
               }
               else {
                    if (*ep == ' ') {
                         space=ep;
                    }
                    if (left-- == 0) {
                         break;
                    }
               }
          }
          if (left == BOXWIDTH) {
               break;
          }
          if (*ep != '\0' && space != NULL) {
               ep=space;
          }
          saved=*ep;
          *ep='\0';
          left=BOXWIDTH-(*HotelAnsiLen)(text);
          setmem(spaces,left,' ');
          spaces[left]='\0';
          prfmlt(BOXTXT,text,spaces);
          *ep=saved;
          text=ep;
     }
     prfmlt(BOXFTR);
     (*HotelSetFindMask)(NULL,0,22);
     (*HotelOutput)(4);
}

/* The command for the box. */
INT
sbox_input(VOID)
{
     CHAR *cp;

     if (margc == 1) {
          prfmsg(HELPSBOX);
          return(1);
     }
     if (margc == 2 && (sameas(margv[1],"help") || sameas(margv[1],"?"))) {
          prfmsg(HELPSBOX);
          return(1);
     }
     cp=margv[1];
     rstrin();
     say_box(cp);
     return(1);
}

/* The command for a chat. */
INT
chat_input(
SHORT room)
{
     CHAR *cp;

     if (margc == 1) {
          prfmsg(HELPCHAT);
          return(1);
     }
     if (margc == 2 && (sameas(margv[1],"help") || sameas(margv[1],"?"))) {
          prfmsg(HELPCHAT);
          return(1);
     }
     cp=margv[1];
     rstrin();
     if (sameas(cp,"DONE")) {
          strcpy(chat_host,"(none)");
          strcpy(chat_topic,"(none)");
          chat_name[0]='\0';
          chat_room=0;
          free(chat_message);
          clrprf();
          prfmsg(CIPNONE);
          chat_message=strdup(prfbuf);
          clrprf();
          prfmsg(CHATDONE);
          return(1);
     }
     strcpy(chat_host,usaptr->userid);
     strcpy(chat_topic,cp);
     stlcpy(chat_name,anxevaltvar("HOTEL_USRROOM"),sizeof(chat_name));
     chat_room=room;
     free(chat_message);
     clrprf();
     prfmsg(CIPMSG);
     chat_message=strdup(prfbuf);
     clrprf();
     prfmsg(CHATTSET,page_command);
     return(1);
}

/* The command to page the host. */
INT
page_input(VOID)
{
     CHAR *cp;

     if (margc == 1) {
          prfmsg(HELPPHOS);
          return(1);
     }
     if (margc == 2 && (sameas(margv[1],"help") || sameas(margv[1],"?"))) {
          prfmsg(HELPPHOS);
          return(1);
     }
     if (!onsys(chat_host)) {
          prfmsg(NOPHOST);
          return(1);
     }
     cp=margv[1];
     rstrin();
     prfmlt(PHOSTPAG,cp);
     injoth();
     clrmlt();
     prfmlt(PHOSTOTH);
     (*HotelSetFindMask)(NULL,0,22);
     (*HotelOutput)(0);
     prfmsg(PHOSTOK);
     return(1);
}

/* Help about the commands. */
INT
sbox_help(
USHORT what,
SHORT arg,
CHAR *topic)
{
     CHAR *word;

     switch (what) {
     case 1:
          if (topic != NULL) {
               word=topic;
               if (haskey(use_key) && sameas(word,command)) {
                    setmbk(sbox_mb);
                    prfmsg(HELPSBOX);
                    rstmbk();
                    return(1);
               }
               if (haskey(chat_key) && sameas(word,chat_command)) {
                    setmbk(sbox_mb);
                    prfmsg(HELPCHAT);
                    rstmbk();
                    return(1);
               }
          }
          else {
               if (haskey(use_key)) {
                    prf("  %s",command);
               }
               if (haskey(chat_key)) {
                    prf("  %s",chat_command);
               }
          }
          return(0);
     }
     return(0);
}

/* The hotel calls this. */
INT
sbox_hook(
LONG event,
SHORT arg,
CHAR *text)
{
     INT rc;

     if (event&HOTHELP) {
          return(sbox_help(event&0xFFFF,arg,text));
     }
     if (event&HOTINPUT) {
          if (haskey(use_key) && sameas(margv[0],command)) {
               setmbk(sbox_mb);
               rc=sbox_input();
               rstmbk();
               return(rc);
          }
          if (haskey(chat_key) && sameas(margv[0],chat_command)) {
               setmbk(sbox_mb);
               rc=chat_input(arg);
               rstmbk();
               return(rc);
          }
          if (haskey(page_key) && sameas(margv[0],page_command)) {
               setmbk(sbox_mb);
               rc=page_input();
               rstmbk();
               return(rc);
          }
          return(0);
     }
     if (event&HOTENTER) {
          if (chat_room) {
               setmbk(sbox_mb);
               prfmsg(ENTERCHT);
               rstmbk();
          }
          else if (haskey(chat_key)) {
               setmbk(sbox_mb);
               prfmsg(CANCHATT);
               rstmbk();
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
