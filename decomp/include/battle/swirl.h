#ifndef BATTLE_SWIRL_H
#define BATTLE_SWIRL_H

#include "battle/eft_task.h"
#include "battle/emitter.h"

/* Swirls, see src/battle/swirl.c. */

/* Three values are those at the start, in between and at the end. */
typedef struct {
    f32 life; /* in seconds */
    f32 lifeRange;
    f32 delay; /* 0x8 */
    f32 delayRange;
    f32 fadeInTo; /* 0x10: 0 to 1 */
    f32 fadeOutFrom;
    f32 middle; /* 0x18: 0 to 1 */
    f32 width[3];
    f32 widthRange[3]; /* 0x28 */
    f32 radius[3];
    f32 radiusRange[3]; /* 0x40 */
    f32 speed[3];
    f32 speedRange[3]; /* 0x58 */
    f32 turn[3];
    f32 turnRange[3]; /* 0x70 */
    f32 angle;
    f32 angleRange; /* 0x80 */
    f32 dist;
    f32 distRange;
    s32 num; /* 0x8C: of the points */
    s32 numRange;
    s32 layer;
    s32 flags; /* 0x98 */
    u8 unk9C[0x80];
    f32 ahead; /* 0x11C: of the place, for SwirlSet */
    s32 interval; /* 0x120 */
    s32 count;
} SwirlDesc;

typedef struct {
    SwirlDesc *desc;
    EmitColor *color;
    EmitTexSet *tex;
    EmitVec dir; /* 0x10 */
    EmitVec pos;
    f32 scale; /* 0x30 */
    s32 texIdx;
    s32 side;
    u8 kind;
} SwirlParam; /* 0x40 */

EftTask *Swirl_Create(SwirlParam *param);
void Swirl_End(EftTask *task);
void Swirl_Fade(EftTask *task);
void Swirl_SetPos(EftTask *task, EmitVec pos);
void Swirl_JumpTo(EftTask *task, EmitVec pos);
void Swirl_SetScale(EftTask *task, f32 scale);
void Swirl_SetOneView(EftTask *task);
void Swirl_SetTex(EftTask *task, EmitTexSet *tex, s32 texIdx);
void Swirl_SetDir(EftTask *task, EmitVec dir);
s32 Swirl_IsReady(EftTask *task);
void Swirl_SetGlow(EftTask *task, u8 isOn);

#endif
