/***************************************************************************
 *                                                                         *
 *   ANXKEY.H                                                              *
 *                                                                         *
 *   Cursor and function keys of a terminal.                               *
 *                                                                         *
 ***************************************************************************/

#ifndef __ANXKEY_H
#define __ANXKEY_H

#define KEYF1     0x3B00           /* the others follow, 0x100 apart       */
#define KEYHOME   0x4700
#define KEYUP     0x4800
#define KEYLEFT   0x4B00
#define KEYRIGHT  0x4D00
#define KEYEND    0x4F00
#define KEYDOWN   0x5000

void start_keys(char *state);
int decode_key(char *state,char c);

#endif
