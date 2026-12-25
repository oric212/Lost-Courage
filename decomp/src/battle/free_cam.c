#include "common.h"
#include "battle/battle_view.h"
#include "sys/file.h"
#include "sys/pad.h"

/* A camera that the pad turns around a point; the tests of single models use it (battle_state.c). */

#define PI 3.1415926f
#define TWO_PI 6.2831853f

/* Another view of Pad. */
typedef struct {
    u8 unk0[0x12C];
    s32 held;
    u8 unk130[0x50];
} FreeCamPad; /* 0x180 */

typedef struct {
    VuVec angle;
    VuVec target; /* 0x10: the point that it looks at */
    f32 dist;     /* 0x20 */
    f32 minDist;
    f32 maxDist;
    f32 unk2C;
    Camera camera; /* 0x30 */
    VuVec pos;     /* 0x280 */
} FreeCam; /* 0x290 */

extern VuVec gVecZeroPoint; /* 0, 0, 0, 1 */

FreeCam *gFreeCam = NULL;

f32 Pad_GetStickScaled(s32 port, s32 axis, s32 dead); /* how far a stick is moved, -1 to 1 (guess) */

#define PAD_AXIS_X 0x40000
#define PAD_AXIS_Y 0x80000
#define PAD_AXIS_DIST 0x20000
#define PAD_MOVE 0x400 /* the stick moves the target */

void FreeCam_InitCamera(Camera *camera) {
    VuVec size;

    camera->unk220 = 1.1666667f;
    size[0] = 2047.0f;
    size[1] = 2047.0f;
    size[2] = 0.1f;
    size[3] = 16777215.0f;
    Camera_SetProj(camera, size, 433.0f, 1.0f, camera->unk220, 2048.0f, 2048.0f, 1.0f, 10877000.0f, 0.3f, 65536.0f, 1.0f);
    camera->left = 0;
    camera->right = 511;
    camera->top = 0;
    camera->bottom = 447;
}

void FreeCam_Reset(void) {
    FreeCam_InitCamera(&gFreeCam->camera);
    sceVu0CopyVector(gFreeCam->target, gVecZeroPoint);
    sceVu0CopyVector(gFreeCam->angle, gVecZeroPoint);
    gFreeCam->dist = 10.0f;
    gFreeCam->minDist = 5.0f;
    gFreeCam->maxDist = 500.0f;
    gFreeCam->unk2C = 500.0f;
}

void FreeCam_Init(void) {
    gFreeCam = Mem_Alloc(sizeof(FreeCam));
    memset(gFreeCam, 0, sizeof(FreeCam));
    FreeCam_Reset();
}

void FreeCam_Term(void) {
    Mem_Free(gFreeCam);
    gFreeCam = NULL;
}

void FreeCam_Move(s32 port) {
    VuVec pos;
    VuMtx mtx;
    VuVec move;
    Camera *camera;
    f32 x;
    f32 y;
    f32 dist;

    if (gBattleView != NULL) {
        camera = &gBattleView->cur->camera;
    } else {
        camera = &gFreeCam->camera;
    }
    x = Pad_GetStickScaled(port, PAD_AXIS_X, 50);
    y = Pad_GetStickScaled(port, PAD_AXIS_Y, 50);
    dist = Pad_GetStickScaled(port, PAD_AXIS_DIST, 50);
    if (gBattleView != NULL) {
        if (((FreeCamPad *)gPad)[port].held & PAD_MOVE) {
            sceVu0InversMatrix(mtx, camera->view);
            sceVu0ScaleVector(move, mtx[0], x * 0.2f);
            sceVu0AddVector(gFreeCam->target, gFreeCam->target, move);
            sceVu0ScaleVector(move, mtx[1], y * 0.2f);
            sceVu0AddVector(gFreeCam->target, gFreeCam->target, move);
        } else {
            gFreeCam->angle[1] += x * 0.1f;
            if (gFreeCam->angle[1] < -PI) {
                gFreeCam->angle[1] += TWO_PI;
            }
            if (gFreeCam->angle[1] > PI) {
                gFreeCam->angle[1] -= TWO_PI;
            }
            gFreeCam->angle[0] -= y * 0.1f;
            if (gFreeCam->angle[0] < -0.39269908f) {
                gFreeCam->angle[0] = -0.39269908f;
            }
            if (gFreeCam->angle[0] > 0.39269908f) {
                gFreeCam->angle[0] = 0.39269908f;
            }
        }
    } else {
        gFreeCam->angle[1] += x * 0.05f;
        if (gFreeCam->angle[1] < -PI) {
            gFreeCam->angle[1] += TWO_PI;
        }
        if (gFreeCam->angle[1] > PI) {
            gFreeCam->angle[1] -= TWO_PI;
        }
        gFreeCam->angle[0] -= y * 0.01f;
        if (gFreeCam->angle[0] < -0.39269908f) {
            gFreeCam->angle[0] = -0.39269908f;
        }
        if (gFreeCam->angle[0] > 0.0f) {
            gFreeCam->angle[0] = 0.0f;
        }
        gFreeCam->target[0] = 0.0f;
        gFreeCam->target[2] = 0.0f;
    }
    gFreeCam->dist += dist * 0.5f;
    if (gFreeCam->dist < gFreeCam->minDist) {
        gFreeCam->dist = gFreeCam->minDist;
    }
    if (gFreeCam->dist > gFreeCam->maxDist) {
        gFreeCam->dist = gFreeCam->maxDist;
    }
    pos[0] = cosf(gFreeCam->angle[0]) * sinf(gFreeCam->angle[1]);
    pos[1] = -sinf(gFreeCam->angle[0]);
    pos[2] = cosf(gFreeCam->angle[0]) * cosf(gFreeCam->angle[1]);
    sceVu0ScaleVector(pos, pos, gFreeCam->dist);
    sceVu0SubVector(pos, gFreeCam->target, pos);
    Camera_SetView(camera, pos, gFreeCam->angle);
    if (gBattleView != NULL) {
        sceVu0CopyVector(gBattleView->cur->pos, pos);
    } else {
        sceVu0CopyVector(gFreeCam->pos, pos);
    }
}

void FreeCam_SetTarget(f32 x, f32 y, f32 z) {
    gFreeCam->target[0] = x;
    gFreeCam->target[1] = y;
    gFreeCam->target[2] = z;
}

void FreeCam_SetAngle(f32 x, f32 y, f32 z) {
    gFreeCam->angle[0] = x;
    gFreeCam->angle[1] = y;
    gFreeCam->angle[2] = z;
}

void FreeCam_SetDist(f32 dist) {
    gFreeCam->dist = dist;
}

void FreeCam_SetDistRange(f32 min, f32 max) {
    gFreeCam->minDist = min;
    gFreeCam->maxDist = max;
}

void FreeCam_SetUnk2C(f32 value) {
    gFreeCam->unk2C = value;
}

void FreeCam_Update(s32 port) {
    FreeCam_Move(port);
    Camera_Use(&gFreeCam->camera, gFreeCam->pos);
}

void FreeCam_GetTarget(f32 *target) {
    sceVu0CopyVector(target, gFreeCam->target);
}

void FreeCam_GetAngle(f32 *angle) {
    sceVu0CopyVector(angle, gFreeCam->angle);
}

f32 FreeCam_GetDist(void) {
    return gFreeCam->dist;
}

void FreeCam_GetDistRange(f32 *min, f32 *max) {
    *min = gFreeCam->minDist;
    *max = gFreeCam->maxDist;
}

f32 FreeCam_GetUnk2C(void) {
    return gFreeCam->unk2C;
}

void FreeCam_ResetAngle(void) {
    gFreeCam->angle[0] = 0.0f;
    gFreeCam->angle[1] = 0.0f;
}
