#ifndef BATTLE_SOFT_PUFF_H
#define BATTLE_SOFT_PUFF_H

#include "battle/eft_task.h"
#include "gfx/tex_set.h"
#include "sys/vu0.h"

/* SoftPuffParam.kind */
#define SOFT_PUFF_FLY 0    /* away from the place, slower and slower */
#define SOFT_PUFF_GATHER 1 /* towards it */
#define SOFT_PUFF_TURN 2   /* around it, upwards and outwards */

#define SOFT_PUFF_STOPPED 0x1

typedef struct {
    VuVec pos;
    VuVec dir;   /* 0x10 */
    VuVec accel; /* 0x20 */
    f32 speed;   /* 0x30 */
    f32 speedRange;
    f32 size;
    f32 rate;   /* 0x3C: new puffs in one picture */
    f32 time;   /* 0x40 */
    f32 spread; /* of the direction */
    f32 drag;
    f32 distMax;
    f32 distMin; /* 0x50 */
    f32 age;
    f32 rateSum;
    s32 texIdx;
    s32 flags; /* 0x60 */
    u32 kind;
    struct SoftPuff *puff;
    TexEntry *tex;
    EftTask *task; /* 0x70 */
    s32 num;
} SoftPuffParam; /* 0x80 */

s32 SoftPuff_IsActive(SoftPuffParam *param);
void SoftPuff_Start(SoftPuffParam *param);
void SoftPuff_Stop(SoftPuffParam *param);
void SoftPuff_Free(SoftPuffParam *param);

#endif
