#ifndef GFX_WATER_H
#define GFX_WATER_H

#include "battle/effect.h"
#include "battle/eft_task.h"

s32 Water_GetHeight(f32 *height); /* of the surface */
s32 Water_SetWake(s32 side, u8 isOn);
s32 Water_AddTrail(s32 side, Effect *effect);
s32 Water_AddSplash(s32 side, f32 *pos, f32 speed, u8 kind); /* 0: a fighter, 1: a blast, 2: a technique */
s32 Water_AddPlainSplash(f32 *pos, f32 scale);
s32 Water_AddBurst(s32 side, s32 num, f32 delay);
void Water_CheckEffect(Effect *effect);

extern EftClass gWaterClass;

#endif
