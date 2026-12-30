/***************************************************************************
 *                                                                         *
 *   HOTLINK.H                                                             *
 *                                                                         *
 *   Link of an add-on module to HOTELeconference (ANXHOTEL.DLL).          *
 *                                                                         *
 ***************************************************************************/

#ifndef __HOTLINK_H
#define __HOTLINK_H

#define USRMASKSIZ 32              /* users: one bit each                  */

typedef INT (*numrou)();
typedef SHORT (*shortrou)();
typedef SHORT (*moverou)(SHORT exit);
typedef SHORT (*outrou)(USHORT how);
typedef CHAR *(*textrou)();
typedef VOID (*actrou)();

extern numrou HotelAddHook;
extern numrou HotelRemoveHook;
extern numrou HotelPutEnv;
extern numrou HotelReplyExport;
extern outrou HotelOutput;
extern shortrou HotelRoomOutput;
extern shortrou HotelTypeInList;
extern numrou HotelCountFound;
extern numrou HotelCountMask;
extern shortrou HotelRoomHasType;
extern numrou HotelCaptureCycles;
extern numrou HotelNextMask;
extern moverou HotelMoveUser;
extern numrou HotelAnsiLen;
extern textrou HotelColorizeString;
extern textrou HotelUnColorizeString;
extern textrou HotelGetEnv;
extern textrou HotelFindUsers;
extern textrou HotelUserPronoun;
extern textrou HotelColorizeANSI;
extern actrou HotelSetFindMask;
extern actrou HotelReplyType;
extern actrou HotelReflowText;
extern actrou HotelPrintPrompt;
extern actrou HotelDontPrintPrompt;
extern textrou HotelGetFindMask;
extern textrou HotelGetOutputMask;
extern GBOOL hotellinked;          /* is HOTELeconference there?           */

#define HOTEXIT   32L              /*   event: user has left a room (arg)  */
                                   /* events that a hook is called for     */
#define HOTINPUT  2L               /*   input in a room: margc, margv      */
#define HOTENTER  64L              /*   user has entered a room            */
#define HOTDESCR  0x8000L          /*   the room is described                */
#define HOTHELP   0x10000L         /*   help: 0=list topics, 1=a topic     */
                                   /*     in the low word                  */

GBOOL EXPORT HotelInitialize(VOID);
GBOOL hotel_forget(VOID);
CHAR * EXPORT HotelAnsiColor(INT color);

#endif
