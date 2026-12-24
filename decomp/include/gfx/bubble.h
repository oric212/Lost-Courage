#ifndef GFX_BUBBLE_H
#define GFX_BUBBLE_H

#include "sys/vu0.h"

struct Effect;

s32 Bubble_StartBurst(s32 side);
void Bubble_Stub(struct Effect *effect);
void Bubble_Init(void);
void Bubble_Term(void);
void Bubble_Update(void);
void Bubble_LoadTexture(void);
void Bubble_Draw(void);

#endif
