/***************************************************************************
 *                                                                         *
 *   ANXKEY.C                                                              *
 *                                                                         *
 *   Puts together the ANSI sequences that the cursor and function keys    *
 *   of a terminal send.  Used by ANXFED2.C.                               *
 *                                                                         *
 ***************************************************************************/

#include "gcomm.h"
#include "anxkey.h"

#define PLAIN     0                /* states: nothing special              */
#define ESCAPE    1                /*   after ESC                          */
#define BRACKET   2                /*   after ESC [                        */
#define LETTERO   3                /*   after ESC O                        */

/* Initialize the key decoder for a new input session. */
VOID
start_keys(
CHAR *state)
{
     *state=PLAIN;
}

/* Decode a terminal byte, retaining partial escape sequences between
 * calls. */
INT
decode_key(
CHAR *state,
CHAR c)
{
     INT key;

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
               key=KEYF1+256;
               break;
          case 'W':                /* Original: not 'w'                    */
               key=KEYF1+512;
               break;
          case 'x':
               key=KEYF1+768;
               break;
          case 't':
               key=KEYF1+1024;
               break;
          case 'u':
               key=KEYF1+1280;
               break;
          case 'q':
               key=KEYF1+1536;
               break;
          case 'r':
               key=KEYF1+1792;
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
