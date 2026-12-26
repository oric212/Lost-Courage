#ifndef GFX_SMOKE_H
#define GFX_SMOKE_H

#include "battle/eft_task.h"
#include "gfx/spray.h"

typedef struct {
    EftVec pos;
    EftVec colorA; /* of the side away from the light */
    EftVec colorB; /* added where the light falls */
    f32 size; /* 0x30 */
    f32 alpha;
    f32 speed;
    f32 damping;
    s32 life; /* 0x40: of one puff, in pictures */
    s32 lifeRange;
    s32 interval; /* mean time between two puffs */
} SmokeParam; /* 0x50 */

extern EftClass gSmokeSetClass;

EftTask *Smoke_Create(SmokeParam *param);
void Smoke_Stop(EftTask *task);
f32 *Smoke_GetPos(EftTask *task);
void Smoke_SetPos(EftTask *task, f32 *pos);

#endif
