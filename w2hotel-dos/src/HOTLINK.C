/***************************************************************************
 *                                                                         *
 *   HOTLINK.C                                                             *
 *                                                                         *
 *   Link of an add-on module to HOTELeconference (ANXHOTEL.DLL).  While   *
 *   it is not there, all of its functions do nothing.                     *
 *                                                                         *
 ***************************************************************************/

#include "gcomm.h"
#include "majorbbs.h"
#include "hotlink.h"
#include "phapi.h"

int no_number();
int no_result();
char *no_pointer();
char *no_text();
void no_action();
char *no_mask();

numrou HotelAddHook=no_number;
numrou HotelRemoveHook=no_number;
numrou HotelPutEnv=no_number;
numrou HotelCaptureCycles=no_number;
numrou HotelPrintPrompt=no_number;
numrou HotelDontPrintPrompt=no_number;
numrou HotelReplyExport=no_number;
numrou HotelOutput=no_number;
numrou HotelRoomOutput=no_number;
numrou HotelTypeInList=no_number;
numrou HotelCountFound=no_number;
numrou HotelCountMask=no_number;
numrou HotelRoomHasType=no_number;
textrou HotelColorizeString=(textrou)no_result;
textrou HotelUnColorizeString=(textrou)no_result;
textrou HotelGetEnv=no_pointer;
textrou HotelFindUsers=no_pointer;
textrou HotelUserPronoun=no_text;
textrou HotelColorizeANSI=no_text;
actrou HotelSetFindMask=no_action;
actrou HotelReplyType=no_action;
textrou HotelGetFindMask=no_mask;
textrou HotelGetOutputMask=no_mask;
int hotellinked=0;                 /* is HOTELeconference there?           */
char hotelnothing[2]="";
numrou HotelNextMask;              /* Original: these two point nowhere    */
numrou HotelMoveUser;              /*   until hotel_forget()               */

                                   /* get the address of a function        */
#define HOOK(pointer,name) \
     if (DosGetProcAddr(hotel,name,(PFN *)&pointer)) { \
          return(0); \
     }

/* Look for HOTELeconference. */
int EXPORT
HotelInitialize(void)
{
     HMODULE hotel;

     if (DosGetModHandle("ANXHOTEL",&hotel)) {
          return(0);
     }
     HOOK(HotelAddHook,"_HOTELADDHOOK")
     HOOK(HotelRemoveHook,"_HOTELREMOVEHOOK")
     HOOK(HotelPutEnv,"_HOTELPUTENV")
     HOOK(HotelCaptureCycles,"_HOTELCAPTURECYCLES")
     HOOK(HotelPrintPrompt,"_HOTELPRINTPROMPT")
     HOOK(HotelDontPrintPrompt,"_HOTELDONTPRINTPROMPT")
     HOOK(HotelReplyExport,"_HOTELREPLYEXPORT")
     HOOK(HotelOutput,"_HOTELOUTPUT")
     HOOK(HotelRoomOutput,"_HOTELROOMOUTPUT")
     HOOK(HotelTypeInList,"_HOTELTYPEINLIST")
     HOOK(HotelCountFound,"_HOTELCOUNTFOUND")
     HOOK(HotelCountMask,"_HOTELCOUNTMASK")
     HOOK(HotelNextMask,"_HOTELNEXTMASK")
     HOOK(HotelMoveUser,"_HOTELMOVEUSER")
     HOOK(HotelRoomHasType,"_HOTELROOMHASTYPE")
     HOOK(HotelColorizeString,"_HOTELCOLORIZESTRING")
     HOOK(HotelUnColorizeString,"_HOTELUNCOLORIZESTRING")
     HOOK(HotelGetEnv,"_HOTELGETENV")
     HOOK(HotelFindUsers,"_HOTELFINDUSERS")
     HOOK(HotelUserPronoun,"_HOTELUSERPRONOUN")
     HOOK(HotelColorizeANSI,"_HOTELCOLORIZEANSI")
     HOOK(HotelSetFindMask,"_HOTELSETFINDMASK")
     HOOK(HotelReplyType,"_HOTELREPLYTYPE")
     HOOK(HotelGetFindMask,"_HOTELGETFINDMASK")
     HOOK(HotelGetOutputMask,"_HOTELGETOUTPUTMASK")
     hotellinked=TRUE;
     return(1);
}

/* HOTELeconference has gone. */
int
hotel_forget(void)
{
     HotelAddHook=no_number;
     HotelRemoveHook=no_number;
     HotelPutEnv=no_number;
     HotelCaptureCycles=no_number;
     HotelPrintPrompt=no_number;
     HotelDontPrintPrompt=no_number;
     HotelReplyExport=no_number;
     HotelOutput=no_number;
     HotelRoomOutput=no_number;
     HotelTypeInList=no_number;
     HotelCountFound=no_number;
     HotelCountMask=no_number;
     HotelNextMask=no_number;
     HotelMoveUser=no_number;
     HotelRoomHasType=no_number;
     HotelColorizeString=(textrou)no_result;
     HotelUnColorizeString=(textrou)no_result;
     HotelGetEnv=no_pointer;
     HotelFindUsers=no_pointer;
     HotelUserPronoun=no_text;
     HotelColorizeANSI=no_text;
     HotelSetFindMask=no_action;
     HotelReplyType=no_action;
     HotelGetFindMask=no_mask;
     HotelGetOutputMask=no_mask;
     hotellinked=FALSE;
     return(1);
}

/* Return the fallback numeric result until the Hotel API is linked. */
int
no_number()
{
     return(0);
}

/* Return the fallback pointer until the Hotel API is linked. */
char *
no_pointer()
{
     return(NULL);
}

/* Return fallback text until the Hotel API is linked. */
char *
no_text()
{
     return(hotelnothing);
}

/* Ignore a Hotel API call while the module is unavailable. */
void
no_action()
{
}

/* Return the fallback status until the Hotel API is linked. */
int
no_result()
{
     *vdatmp='\0';
     return(0);
}

/* Return the fallback channel mask until the Hotel API is linked. */
char *
no_mask()
{
     static char mask[USRMASKSIZ]={0};

     return(mask);
}

/* Return the ANSI escape sequence for a Hotel color code. */
char * EXPORT
HotelAnsiColor(
int color)
{
     static char brightcolor[]="\x1b[0;1;37m";
     static char darkcolor[]="\x1b[0;37m";
     static char nocolor[2]="";

     if (color < 1 || color > 15) {
          return(nocolor);
     }
     if (color < 9) {
          brightcolor[7]=color+'0'-1;
          return(brightcolor);
     }
     darkcolor[5]=color+'0'-8;
     return(darkcolor);
}
