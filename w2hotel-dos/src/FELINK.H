/***************************************************************************
 *                                                                         *
 *   FELINK.H                                                              *
 *                                                                         *
 *   Link of an add-on module to Annex FEdit (ANXFEDIT.DLL), the full-     *
 *   screen editor.                                                        *
 *                                                                         *
 ***************************************************************************/

#ifndef __FELINK_H
#define __FELINK_H

#define FEDITVER  0x118            /* version of the interface             */

extern int (*FeditStart)();
extern int (*FeditFinish)();
extern int (*FeditGetField)();
extern int (*FeditSetField)();
extern int (*FeditUpdateField)();
extern int (*FeditHideField)();
extern int (*FeditRedrawScreen)();
extern int (*FeditActiveField)();
extern int nofedit;                /* FEdit is not there                   */

int fedit_link(void);
int anxdepend__anxfedit(int loaded);

#endif
