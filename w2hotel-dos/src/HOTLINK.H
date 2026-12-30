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

typedef int (*numrou)();
typedef char *(*textrou)();
typedef void (*actrou)();

extern numrou HotelAddHook;
extern numrou HotelRemoveHook;
extern numrou HotelPutEnv;
extern numrou HotelReplyExport;
extern numrou HotelOutput;
extern numrou HotelRoomOutput;
extern numrou HotelTypeInList;
extern numrou HotelCountFound;
extern numrou HotelCountMask;
extern numrou HotelRoomHasType;
extern numrou HotelCaptureCycles;
extern numrou HotelNextMask;
extern numrou HotelMoveUser;
extern textrou HotelColorizeString;
extern textrou HotelUnColorizeString;
extern textrou HotelGetEnv;
extern textrou HotelFindUsers;
extern textrou HotelUserPronoun;
extern textrou HotelColorizeANSI;
extern actrou HotelSetFindMask;
extern actrou HotelReplyType;
extern numrou HotelPrintPrompt;
extern numrou HotelDontPrintPrompt;
extern textrou HotelGetFindMask;
extern textrou HotelGetOutputMask;
extern int hotellinked;            /* is HOTELeconference there?           */

#define HOTEXIT   32L              /*   event: user has left a room (arg)  */
                                   /* events that a hook is called for     */
#define HOTINPUT  2L               /*   input in a room: margc, margv      */
#define HOTENTER  64L              /*   user has entered a room            */
#define HOTDESCR  0x8000L          /*   the room is described              */
#define HOTHELP   0x10000L         /*   help: 0=list topics, 1=a topic     */
                                   /*     in the low word                  */

int EXPORT HotelInitialize(void);
int hotel_forget(void);
char * EXPORT HotelAnsiColor(int color);

#endif
