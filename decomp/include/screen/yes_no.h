#ifndef SCREEN_YES_NO_H
#define SCREEN_YES_NO_H

#include "types.h"

/* The window with a message and, for a question, the answers yes and no. */

/* YesNo_Control */
#define YES_NO_OPEN 0 /* no answer yet */
#define YES_NO_YES 1
#define YES_NO_BACK (-1)
#define YES_NO_NO (-2)

void YesNo_Init(void *file, u32 *texts);
void YesNo_Term(void);
void YesNo_Draw(s32 isDim); /* the screen behind it gets darker */
void YesNo_Move(s32 isClosing); /* opens or closes */
s32 YesNo_Control(s32 canGoBack);
void YesNo_SetQuestion(s32 isQuestion);
void YesNo_SetPad(s32 pad);
void YesNo_SetSmall(s32 isSmall); /* 1: a title and the message below it */
void YesNo_SetTexts(u32 *texts);
void YesNo_SetMessage(s32 message);
void YesNo_SetTitle(s32 title);
void YesNo_SetChoice(s32 choice);
s32 YesNo_IsClosed(void);

#endif
