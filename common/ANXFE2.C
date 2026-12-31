/***************************************************************************
 *                                                                         *
 *   ANXFE2.C                                                              *
 *                                                                         *
 *   Link to FEdit II (ANXFED2.DLL), the full-screen editor.               *
 *                                                                         *
 ***************************************************************************/

#include "gcomm.h"
#include "majorbbs.h"
#include "anxfe2.h"
#include <windows.h>

VOID EXPORT fe2_funcs_begin(VOID);
VOID EXPORT anxdepend__anxfed2(SHORT loaded);
VOID EXPORT fe2_funcs_end(VOID);
INT no_editor();

typedef INT (*sessionrou)();

INT (*sessionshow)(struct fe2session *session,INT option,INT msgnum)=NULL;
sessionrou sessionhide=NULL;
sessionrou sessionexit=NULL;
sessionrou sessiondrawfield=NULL;
sessionrou sessionactivatefield=NULL;
sessionrou sessiondrawerror=NULL;
sessionrou sessionpadstring=NULL;
GBOOL fe2linked=FALSE;             /* is FEdit II there?                   */

/* Mark the start of the FEdit II link routines. */
VOID EXPORT
fe2_funcs_begin(VOID)
{
}

/* Load the FEdit II entry points and check compatibility. */
SHORT
find_editor(VOID)
{
     HMODULE editor;
     INT (*checkeditorversion)(INT version);
     INT rc;

     editor=LoadLibrary("ANXFED2.DLL");
     if (editor == NULL) {
          return(2);
     }
     checkeditorversion=(INT (*)(INT))GetProcAddress(editor,"_CheckEditorVersion");
     if (checkeditorversion == NULL) {
          return(1);
     }
     rc=(*checkeditorversion)(FE2VER);
     if (rc) {
          return(rc > 0 ? 4 : 3);
     }
     sessionshow=(INT (*)(struct fe2session *,INT,INT))GetProcAddress(editor,"_SessionShow");
     sessionhide=(sessionrou)GetProcAddress(editor,"_SessionHide");
     sessionexit=(sessionrou)GetProcAddress(editor,"_SessionExit");
     sessiondrawfield=(sessionrou)GetProcAddress(editor,"_SessionDrawField");
     sessiondrawerror=(sessionrou)GetProcAddress(editor,"_SessionDrawError");
     sessionactivatefield=(sessionrou)GetProcAddress(editor,"_SessionActivateField");
     sessionpadstring=(sessionrou)GetProcAddress(editor,"_SessionPadString");
     if (sessionshow == NULL || sessionhide == NULL || sessionexit == NULL
      || sessiondrawfield == NULL || sessiondrawerror == NULL
      || sessionactivatefield == NULL || sessionpadstring == NULL) {
          return(1);
     }
     fe2linked=TRUE;
     return(0);
}

/* Clear cached editor entry points when FEdit II unloads. */
VOID
forget_editor(VOID)
{
     fe2linked=FALSE;
     sessionshow=sessionhide=sessionexit=sessiondrawfield=no_editor;
                                   /* Original: one of these twice         */
     sessiondrawerror=sessionactivatefield=sessiondrawerror=sessionpadstring=no_editor;
}

/* Return the unavailable result while the editor is unlinked. */
INT
no_editor()
{
     return(1);
}

/* The reloader (un)loaded FEdit II. */
VOID EXPORT
anxdepend__anxfed2(
SHORT loaded)
{
     if (!loaded || find_editor()) {
          forget_editor();
     }
}

/* Look for FEdit II. */
INT
fe2link(VOID)
{
     INT rc;

     rc=find_editor();
     if (rc) {
          forget_editor();
     }
     return(rc);
}

/* Mark the end of the FEdit II link routines. */
VOID EXPORT
fe2_funcs_end(VOID)
{
}
