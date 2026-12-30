/***************************************************************************
 *                                                                         *
 *   ANXKEY.H                                                              *
 *                                                                         *
 *   Special keys of a terminal (ANXKEY.C), numbered as those of a PC.     *
 *                                                                         *
 ***************************************************************************/

#ifndef __ANXKEY_H
#define __ANXKEY_H

#define KEYF1     0x3B00
#define KEYHOME   0x4700
#define KEYUP     0x4800
#define KEYLEFT   0x4B00
#define KEYRIGHT  0x4D00
#define KEYEND    0x4F00
#define KEYDOWN   0x5000
#define KEYDEL    0x5300

VOID start_keys(CHAR *state);
INT decode_key(CHAR *state,CHAR c);

#endif
