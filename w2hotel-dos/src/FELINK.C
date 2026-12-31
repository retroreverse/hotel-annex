/***************************************************************************
 *                                                                         *
 *   FELINK.C                                                              *
 *                                                                         *
 *   Link of an add-on module to Annex FEdit (ANXFEDIT.DLL), the full-     *
 *   screen editor.  While it is not there, all of its functions fail.     *
 *                                                                         *
 ***************************************************************************/

#include "gcomm.h"
#include "majorbbs.h"
#include "felink.h"
#include "phapi.h"

int no_start();
int no_editor();
int no_field();

int (*FeditStart)()=no_start;
int (*FeditFinish)()=no_editor;
int (*FeditGetField)()=no_editor;
int (*FeditSetField)()=no_editor;
int (*FeditUpdateField)()=no_editor;
int (*FeditHideField)()=no_editor;
int (*FeditRedrawScreen)()=no_editor;
int (*FeditActiveField)()=no_field;
int nofedit=1;                     /* FEdit is not there                   */

/* Look for FEdit. */
int
fedit_link(void)
{
     HMODULE fedit;
     int (*checkversion)(int version)=NULL;

     if (DosGetModHandle("ANXFEDIT",&fedit)
      || DosGetProcAddr(fedit,"_FEDITCHECKVERSION",(PFN *)&checkversion)
      || !(*checkversion)(FEDITVER)
      || DosGetProcAddr(fedit,"_FEDITSTART",(PFN *)&FeditStart)
      || DosGetProcAddr(fedit,"_FEDITFINISH",(PFN *)&FeditFinish)
      || DosGetProcAddr(fedit,"_FEDITGETFIELD",(PFN *)&FeditGetField)
      || DosGetProcAddr(fedit,"_FEDITSETFIELD",(PFN *)&FeditSetField)
      || DosGetProcAddr(fedit,"_FEDITUPDATEFIELD",(PFN *)&FeditUpdateField)
      || DosGetProcAddr(fedit,"_FEDITHIDEFIELD",(PFN *)&FeditHideField)
      || DosGetProcAddr(fedit,"_FEDITREDRAWSCREEN",(PFN *)&FeditRedrawScreen)
      || DosGetProcAddr(fedit,"_FEDITACTIVEFIELD",(PFN *)&FeditActiveField)) {
          return(0);
     }
     nofedit=0;
     return(1);
}

/* The reloader (un)loaded FEdit. */
int
anxdepend__anxfedit(
int loaded)
{
     if (loaded) {
          return(fedit_link());
     }
     FeditStart=no_start;
     FeditFinish=no_editor;
     FeditGetField=no_editor;
     FeditSetField=no_editor;
     FeditUpdateField=no_editor;
     FeditHideField=no_editor;
     FeditRedrawScreen=no_editor;
     FeditActiveField=no_field;
     nofedit=1;
     return(1);
}

/* Decline to start an edit session while FEdit is unlinked. */
int
no_start()
{
     return(4);
}

/* Return the unavailable result while the editor is unlinked. */
int
no_editor()
{
     return(1);
}

/* Return the unavailable field result while FEdit is unlinked. */
int
no_field()
{
     return(-1);
}
