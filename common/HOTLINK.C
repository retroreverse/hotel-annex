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
#include <windows.h>

INT no_number();
CHAR *no_result();
CHAR *no_pointer();
CHAR *no_text();
VOID no_action();
CHAR *no_mask();

numrou HotelAddHook=no_number;
numrou HotelRemoveHook=no_number;
numrou HotelPutEnv=no_number;
numrou HotelReplyExport=no_number;
outrou HotelOutput=(outrou)no_number;
shortrou HotelRoomOutput=(shortrou)no_number;
shortrou HotelTypeInList=(shortrou)no_number;
numrou HotelCountFound=no_number;
numrou HotelCountMask=no_number;
shortrou HotelRoomHasType=(shortrou)no_number;
numrou HotelCaptureCycles=no_number;
numrou HotelNextMask=no_number;
moverou HotelMoveUser=(moverou)no_number;
numrou HotelAnsiLen=no_number;
textrou HotelColorizeString=no_result;
textrou HotelUnColorizeString=no_result;
textrou HotelGetEnv=no_pointer;
textrou HotelFindUsers=no_pointer;
textrou HotelUserPronoun=no_text;
textrou HotelColorizeANSI=no_text;
actrou HotelSetFindMask=no_action;
actrou HotelReplyType=no_action;
actrou HotelReflowText=no_action;
actrou HotelPrintPrompt=no_action;
actrou HotelDontPrintPrompt=no_action;
textrou HotelGetFindMask=no_mask;
textrou HotelGetOutputMask=no_mask;
GBOOL hotellinked=FALSE;           /* is HOTELeconference there?           */
CHAR hotelnothing[]="";
CHAR brightcolor[]="\x1b[0;1;37m";  /* HotelAnsiColor()                     */
CHAR darkcolor[]="\x1b[0;37m";
CHAR nocolor[]="";

                                   /* get the address of a function        */
#define HOOK(pointer,type,name) \
     pointer=(type)GetProcAddress(hotel,name); \
     if (pointer == NULL) { \
          shocst("HotelLink error","can't hook %s",name); \
          return(0); \
     }

/* Look for HOTELeconference. */
GBOOL EXPORT
HotelInitialize(VOID)
{
     HMODULE hotel;

     hotel=LoadLibrary("ANXHOTEL.DLL");
     if (hotel == NULL) {
          return(0);
     }
     HOOK(HotelAddHook,numrou,"_HotelAddHook")
     HOOK(HotelRemoveHook,numrou,"_HotelRemoveHook")
     HOOK(HotelPutEnv,numrou,"_HotelPutEnv")
     HOOK(HotelCaptureCycles,numrou,"_HotelCaptureCycles")
     HOOK(HotelPrintPrompt,actrou,"_HotelPrintPrompt")
     HOOK(HotelDontPrintPrompt,actrou,"_HotelDontPrintPrompt")
     HOOK(HotelReplyExport,numrou,"_HotelReplyExport")
     HOOK(HotelOutput,outrou,"_HotelOutput")
     HOOK(HotelRoomOutput,shortrou,"_HotelRoomOutput")
     HOOK(HotelTypeInList,shortrou,"_HotelTypeInList")
     HOOK(HotelCountFound,numrou,"_HotelCountFound")
     HOOK(HotelCountMask,numrou,"_HotelCountMask")
     HOOK(HotelNextMask,numrou,"_HotelNextMask")
     HOOK(HotelMoveUser,moverou,"_HotelMoveUser")
     HOOK(HotelRoomHasType,shortrou,"_HotelRoomHasType")
     HOOK(HotelAnsiLen,numrou,"_HotelAnsiLen")
     HOOK(HotelColorizeString,textrou,"_HotelColorizeString")
     HOOK(HotelUnColorizeString,textrou,"_HotelUnColorizeString")
     HOOK(HotelGetEnv,textrou,"_HotelGetEnv")
     HOOK(HotelFindUsers,textrou,"_HotelFindUsers")
     HOOK(HotelUserPronoun,textrou,"_HotelUserPronoun")
     HOOK(HotelColorizeANSI,textrou,"_HotelColorizeANSI")
     HOOK(HotelSetFindMask,actrou,"_HotelSetFindMask")
     HOOK(HotelReplyType,actrou,"_HotelReplyType")
     HOOK(HotelReflowText,actrou,"_HotelReflowText")
     HOOK(HotelGetFindMask,textrou,"_HotelGetFindMask")
     HOOK(HotelGetOutputMask,textrou,"_HotelGetOutputMask")
     hotellinked=TRUE;
     return(1);
}

/* HOTELeconference has gone. */
GBOOL
hotel_forget(VOID)
{
     HotelAddHook=no_number;
     HotelRemoveHook=no_number;
     HotelPutEnv=no_number;
     HotelReplyExport=no_number;
     HotelOutput=(outrou)no_number;
     HotelRoomOutput=(shortrou)no_number;
     HotelTypeInList=(shortrou)no_number;
     HotelCountFound=no_number;
     HotelCountMask=no_number;
     HotelNextMask=no_number;
     HotelMoveUser=(moverou)no_number;
     HotelRoomHasType=(shortrou)no_number;
     HotelAnsiLen=no_number;
     HotelCaptureCycles=no_number;
     HotelColorizeString=no_result;
     HotelUnColorizeString=no_result;
     HotelGetEnv=no_pointer;
     HotelFindUsers=no_pointer;
     HotelUserPronoun=no_text;
     HotelColorizeANSI=no_text;
     HotelSetFindMask=no_action;
     HotelReplyType=no_action;
     HotelReflowText=no_action;
     HotelPrintPrompt=no_action;
     HotelDontPrintPrompt=no_action;
     HotelGetFindMask=no_mask;
     HotelGetOutputMask=no_mask;
     hotellinked=FALSE;
     return(1);
}

/* Return the fallback numeric result until the Hotel API is linked. */
INT
no_number()
{
     return(0);
}

/* Return the fallback pointer until the Hotel API is linked. */
CHAR *
no_pointer()
{
     return(NULL);
}

/* Return fallback text until the Hotel API is linked. */
CHAR *
no_text()
{
     return(hotelnothing);
}

/* Ignore a Hotel API call while the module is unavailable. */
VOID
no_action()
{
}

/* Return the fallback status until the Hotel API is linked. */
CHAR *
no_result()
{
     *vdatmp='\0';
     return(0);
}

/* Return the fallback channel mask until the Hotel API is linked. */
CHAR *
no_mask()
{
     static CHAR mask[USRMASKSIZ];

     return(mask);
}

/* Return the ANSI escape sequence for a Hotel color code. */
CHAR * EXPORT
HotelAnsiColor(
INT color)
{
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
