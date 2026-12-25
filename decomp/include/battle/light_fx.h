#ifndef BATTLE_LIGHT_FX_H
#define BATTLE_LIGHT_FX_H

#include "battle/eft_task.h"
#include "sys/vu0.h"

/* Lights of effects (guess). */

typedef struct {
    VuVec pos;
    VuVec color; /* 0x10: 128.0f is the full value */
    f32 size;    /* 0x20 */
    s32 unk24;
    s32 time; /* in pictures */
    s32 side;
    s32 pauseKind; /* 0x30 */
} LightFxParam; /* 0x40 */

EftTask *LightFx_Create(LightFxParam *param);
void LightFx_SetPos(EftTask *task, f32 *pos);
void LightFx_Stop(EftTask *task);

#endif
