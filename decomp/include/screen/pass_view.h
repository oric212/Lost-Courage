#ifndef SCREEN_PASS_VIEW_H
#define SCREEN_PASS_VIEW_H

#include "types.h"

void PassView_Init(void *file);
void PassView_Term(void);
void PassView_Draw(void);
void PassView_SetChara(u32 idx, s32 chara);
void PassView_SetItem(s32 a, s32 b, s32 c, s32 d);
void PassView_Open(void);
void PassView_Close(void);
void PassView_Step(void);

#endif
