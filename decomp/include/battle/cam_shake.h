#ifndef BATTLE_CAM_SHAKE_H
#define BATTLE_CAM_SHAKE_H

#include "types.h"

#define CAM_SHAKES 4

/* Up to four shakings of a camera at once. */
typedef struct {
    f32 time[CAM_SHAKES]; /* seconds that are left */
    f32 power[CAM_SHAKES];
} CamShake; /* 0x20 */

void CamShake_Add(CamShake *shake, f32 power, f32 time); /* adds one */
void CamShake_Step(CamShake *shake);                      /* one picture passes */
void CamShake_GetOffset(CamShake *shake, f32 *pos, f32 *angle); /* a random offset */

/* Whether the stage stands between two points; `out` gets where. */
s32 Camera_TraceStage(f32 *out, f32 *from, f32 *to, f32 *time, s32 *zone);

#endif
