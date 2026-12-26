#ifndef GFX_BUBBLE_H
#define GFX_BUBBLE_H

#include "battle/effect.h"

s32 Bubble_StartBurst(s32 side);
void Bubble_Stub(Effect *effect);
void Bubble_Init(EftTask *task, void *param);
void Bubble_Term(EftTask *task);
void Bubble_Update(EftTask *task);
void Bubble_LoadTexture(EftTask *task);
void Bubble_Draw(EftTask *task);

extern EftClass gBubbleClass;

#endif
