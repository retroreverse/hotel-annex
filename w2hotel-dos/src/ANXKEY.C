/***************************************************************************
 *                                                                         *
 *   ANXKEY.C                                                              *
 *                                                                         *
 *   Puts together the ANSI sequences that the cursor and function keys    *
 *   of a terminal send.  Used by ANXFEDIT.C.                              *
 *                                                                         *
 ***************************************************************************/

#include "gcomm.h"
#include "anxkey.h"

#define PLAIN     0                /* states: nothing special              */
#define ESCAPE    1                /*   after ESC                          */
#define BRACKET   2                /*   after ESC [                        */
#define LETTERO   3                /*   after ESC O                        */

void
start_keys(
char *state)
{
     *state=PLAIN;
}

int
decode_key(                        /* 0=not yet, >255=a special key        */
char *state,
char c)
{
     int key;

     switch (*state) {
     default:
          *state=PLAIN;
     case PLAIN:
          if (c != 27) {
               return(c);
          }
          *state=ESCAPE;
          return(0);
     case ESCAPE:
          switch (c) {
          case '[':
               *state=BRACKET;
               return(0);
          case 'O':
               *state=LETTERO;
               key=0;
               break;
          default:
               *state=PLAIN;
               key=c;
               break;
          }
          break;
     case BRACKET:
          switch (c) {
          case 'A':
               *state=PLAIN;
               return(KEYUP);
          case 'B':
               *state=PLAIN;
               return(KEYDOWN);
          case 'C':
               *state=PLAIN;
               return(KEYRIGHT);
          case 'D':
               *state=PLAIN;
               return(KEYLEFT);
          case 'H':
          case 'f':
               key=KEYHOME;
               break;
          case 'K':
               key=KEYEND;
               break;
          default:
               if (isdigit(c) || c == ';') {
                    return(0);
               }
               key=0;
               break;
          }
          *state=PLAIN;
          break;
     case LETTERO:
          switch (c) {
          case 'P':
               key=KEYF1;
               break;
          case 'Q':
               key=KEYF1+0x100;
               break;
          case 'W':                /* Original: not 'w'                    */
               key=KEYF1+0x200;
               break;
          case 'x':
               key=KEYF1+0x300;
               break;
          case 't':
               key=KEYF1+0x400;
               break;
          case 'u':
               key=KEYF1+0x500;
               break;
          case 'q':
               key=KEYF1+0x600;
               break;
          case 'r':
               key=KEYF1+0x700;
               break;
          default:
               key=0;
               break;
          }
          *state=PLAIN;
          break;
     }
     return(key);
}
