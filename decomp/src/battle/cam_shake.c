#include "common.h"
#include "battle/battle_work.h"
#include "battle/cam_shake.h"
#include "battle/stg_col.h"

/* Shaking of a camera, and the stage between a camera and what it looks at. */

extern VuVec gVecZeroPoint; /* 0, 0, 0, 1 */

/* A slot is free, or its shaking weaker and shorter. Nothing is done where a stronger one is found first. */
void CamShake_Add(CamShake *shake, f32 power, f32 time) {
    s32 i;

    for (i = 0; i < CAM_SHAKES; i++) {
        if (shake->time[i] <= time && shake->power[i] <= power) {
            shake->time[i] = time;
            shake->power[i] = power;
            return;
        }
        if (shake->time[i] >= time && shake->power[i] >= power) {
            return;
        }
    }
}

void CamShake_Step(CamShake *shake) {
    s32 i;

    for (i = 0; i < CAM_SHAKES; i++) {
        shake->time[i] -= 0.033333335f;
        if (shake->time[i] < 0.0f) {
            shake->time[i] = 0.0f;
            shake->power[i] = 0.0f;
        }
    }
}

void CamShake_GetOffset(CamShake *shake, f32 *pos, f32 *angle) {
    f32 power = 0.0f;
    f32 time = 0.0f;
    s32 i;

    for (i = 0; i < CAM_SHAKES; i++) {
        if (shake->power[i] > power) {
            time = shake->time[i];
            power = shake->power[i];
        }
    }
    sceVu0CopyVector(pos, gVecZeroPoint);
    sceVu0CopyVector(angle, gVecZeroPoint);
    if (power > 0.0f) {
        f32 size = time * 0.05f * power;

        if (size > 0.1f) {
            size = 0.1f;
        }
        angle[0] = ((rand() & 0xFF) - 127) * 0.0078125f * size;
        angle[1] = ((rand() & 0xFF) - 127) * 0.0078125f * size;
        pos[0] = ((rand() & 0xFF) - 127) * 0.5f * size;
        pos[1] = ((rand() & 0xFF) - 127) * 0.5f * size;
        pos[2] = ((rand() & 0xFF) - 127) * 0.5f * size;
    }
}

/* Moves a sphere from `to` to `from`; `out` becomes the place where it stops, `from` if nothing is in the way. */
s32 Camera_TraceStage(f32 *out, f32 *from, f32 *to, f32 *time, s32 *zone) {
    VuVec start;
    VuVec end;
    ColCapsule path;
    VuVec pos;
    ColTri tri;
    f32 t;
    f32 rate;
    s32 startZone;
    s32 endZone;
    s32 hitZone;
    s32 isHit;

    sceVu0CopyVector(out, from);
    if (gBattle->flags & 0x2000) {
        if (time != NULL) {
            *time = 1.0f;
        }
        return 0;
    }
    sceVu0CopyVector(start, to);
    sceVu0CopyVector(end, from);
    startZone = StageZone_FindNear(-1, start);
    endZone = StageZone_FindNear(-1, end);
    sceVu0CopyVector(path.from, start);
    sceVu0CopyVector(path.to, end);
    path.radius = 2.0f;
    if (startZone != endZone) {
        hitZone = startZone;
        if (StgCol_TraceSphere(hitZone, &path, pos, &t, &tri)) {
            sceVu0CopyVector(out, pos);
            isHit = 1;
            rate = t;
        } else {
            hitZone = endZone;
            if (StgCol_TraceSphere(hitZone, &path, pos, &t, &tri)) {
                sceVu0CopyVector(out, pos);
                isHit = 1;
            rate = t;
            } else {
                isHit = 0;
                rate = 1.0f;
            }
        }
    } else {
        hitZone = startZone;
        if (StgCol_TraceSphere(hitZone, &path, pos, &t, &tri)) {
            sceVu0CopyVector(out, pos);
            isHit = 1;
            rate = t;
        } else {
            isHit = 0;
            rate = 1.0f;
        }
    }
    if (time != NULL) {
        *time = rate;
    }
    if (zone != NULL) {
        *zone = hitZone;
    }
    return isHit;
}
