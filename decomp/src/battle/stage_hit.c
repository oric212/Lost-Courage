#include "common.h"
#include "battle/battle_scene.h"
#include "battle/stage_fx.h"
#include "battle/stg_break.h"
#include "sys/lib.h"
#include "sys/math3d.h"

/* What blows and landings stir up, and the drawing that all lists of the ground's effects share (stage_fx.c). */

#define RAND_RANGE 2147483600.0f
#define RAND() (rand() / RAND_RANGE)
#define TEX_CLOUD 11
#define TEX_RING 9
#define NODE_NUM 10
#define USED_TEX_NUM 7
#define SORT_MIN 7 /* listE is sorted from so many parts on */

/* A strip of triangles with a picture, blended; the second one with a colour and a perspective for each corner. */
#define PRIM_SPRITE 0x54
#define PRIM_QUAD 0x5C
#define PACKET_GIF_QUAD 0xE400000000008001
#define PACKET_QUAD_REGS 0x42142142142160
#define PROJECT_POINT ((s32 (*)(s32 *, VuMtx, f32 *, s32))Mtx_ProjectPoint)

#define ABS(x) ((x) < 0.0f ? -(x) : (x))

/* A limb of a fighter. */
typedef struct {
    s32 node;
    s32 to;        /* -1: only the one place */
    u8 isOnlyLong; /* nothing when it is short */
} StageFxLimb;

/* A place on the screen, 12.4 fixed. */
typedef union {
    s32 i[4];
    struct {
        s32 x;
        s32 y;
        s32 z;
        s32 w;
    } v;
} __attribute__((aligned(16))) ScreenPos;

typedef struct {
    f32 at[3];
    f32 w;
} ScreenCorner;

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag;
    u64 gifRegs;
    u64 prim;
    u64 tex0;
    PacketVtx vtx[4];
} PacketQuad; /* 0x90 */

extern VuVec gStageFxColorTo[];
extern VuVec gStageFxColorFrom[];

f32 func_00207EE8(s32 side); /* guess: height of the fighter's head */
void func_00208DE8(s32 side, f32 *pos, s32 node);

void StageFx_AddB(s32 side, VuPoint pos, VuPoint dir, VuPoint colorFrom, VuPoint colorTo, f32 speed, f32 drag, f32 size,
                  f32 sizeStep, f32 sizeMax, f32 angle, f32 turn, f32 rise, u8 follows, u8 tex, u8 layer, f32 fadeIn,
                  f32 time, f32 delay, f32 light);
void StageFx_AddC(s32 side, VuPoint pos, VuPoint dir, VuPoint up, f32 speed, f32 drag, f32 size, f32 sizeStep,
                  f32 sizeMax, f32 arg9, u8 arg10, u8 arg11, u8 arg12, f32 alpha, f32 rise, u8 follows, f32 fadeIn,
                  f32 time, f32 delay, u8 tex, u8 layer, f32 light);
void StageFx_AddE(VuPoint pos, VuPoint dir, VuPoint up, VuPoint colorFrom, VuPoint colorTo, f32 speed, f32 drag,
                  f32 size, f32 sizeStep, f32 sizeMax, f32 angle, f32 turn, f32 rise, u8 arg13, s8 arg14, u8 arg15,
                  f32 fadeIn, f32 time, f32 delay);

s32 StageFx_ProjectPoint(s32 *out, EmitMtx mtx, VuPoint pos);
s32 StageFx_IsOnScreen(ScreenPos pos, s32 border);
f32 StageFx_GetLength(VuPoint v);
void StageFx_MarkUsedTex(u8 *isUsed);
f32 StageFx_GetDepth(f32 *axis, f32 *a, f32 *b);

/* Clouds along the limbs of a fighter that fly in one direction. */
void StageFx_AddLimbClouds(s32 side, VuPoint dir, f32 scale, f32 light) {
    StageFxLimb limb[NODE_NUM] = {
        { 3, -1, 0 },  { 11, 8, 0 },  { 15, 12, 0 }, { 21, -1, 0 }, { 35, -1, 0 },
        { 18, 21, 1 }, { 32, 35, 1 }, { 8, 18, 1 },  { 12, 32, 1 }, { 48, -1, 0 },
    };
    VuPoint pos;
    VuVec from;
    VuVec step;
    VuPoint to;
    VuPoint colorFrom;
    VuPoint colorTo;
    s32 i;
    s32 j;
    s32 num;
    f32 dist = func_00207EE8(side) * 0.25f;

    if (dist < 6.0f) {
        dist = 6.0f;
    }
    for (i = 0; i < NODE_NUM; i++) {
        func_00208DE8(side, pos.f, limb[i].node);
        Vec4_Copy(from, pos.f);
        if (limb[i].to >= 0) {
            f32 len;

            func_00208DE8(side, to.f, limb[i].to);
            Vec4_Sub(to.f, to.f, pos.f);
            len = StageFx_GetLength(to);
            if (len > dist) {
                num = len / dist + 1.0f;
                Vec3_Scale(step, to.f, 1.0f / num);
            } else {
                Vec4_Set(step, 0.0f, 0.0f, 0.0f, 1.0f);
                num = 1;
                if (limb[i].isOnlyLong) {
                    num = 0;
                }
            }
        } else {
            Vec4_Set(step, 0.0f, 0.0f, 0.0f, 1.0f);
            num = 1;
        }
        for (j = 0; j < num; j++) {
            f32 speed;
            f32 size;
            f32 sizeStep;
            f32 time;
            f32 angle;
            f32 turn;

            speed = RAND() * 1.5f + 2.0f;
            size = RAND() * 1.5f + dist;
            speed *= scale;
            sizeStep = RAND() + 1.5f;
            size *= scale;
            time = RAND() * 0.5f + 1.0f;
            sizeStep *= scale;
            pos.f[0] = from[0] + j * step[0];
            pos.f[1] = from[1] + j * step[1];
            pos.f[2] = from[2] + j * step[2];
            pos.f[1] += scale * 6.0f;
            Vec4_Set(colorFrom.f, 128.0f, 128.0f, 128.0f, 0.0f);
            Vec4_Set(colorTo.f, 128.0f, 128.0f, 128.0f, 128 - rand() % 32);
            pos.f[3] = dir.f[3] = 1.0f;
            angle = RAND() * 360.0f;
            turn = rand() % 2 ? 2.0f : -2.0f;
            StageFx_AddB(side, pos, dir, colorFrom, colorTo, speed, -3.0f, size, sizeStep, size * 4.0f, angle, turn,
                         -0.02f, 0, TEX_CLOUD, 0, 0.0f, time, 0.0f, light);
        }
    }
}

#define SCALE (height * 0.05f)

/* Two rings and two clouds at a place, the way a fighter leaves them; the angles in degrees. */
void StageFx_AddWakeAt(VuPoint pos, VuPoint dir, f32 angle, f32 angle2, f32 height, f32 light) {
    VuPoint at;
    VuPoint way;
    VuPoint up;
    VuVec across;
    VuVec along;
    VuPoint colorFrom;
    VuPoint colorTo;
    VuVec down;
    VuVec right;
    f32 rate;
    f32 rate2;
    f32 speed;
    f32 size;
    f32 sizeStep;
    f32 sizeMax;
    f32 time;
    f32 rise;

    Vec4_Set(down, 0.0f, -1.0f, 0.0f, 1.0f);
    Vec3_Cross(right, dir.f, down);
    Vec3_Normalize(right, right);
    rate = angle != 0.0f ? angle / 90.0f : 0.0f;
    rate2 = angle2 != 0.0f ? angle2 / 90.0f : 0.0f;
    Vec4_Scale(across, right, rate < 0.0f ? -1.0f : 1.0f);
    Vec4_Scale(along, dir.f, rate2 < 0.0f ? -1.0f : 1.0f);
    Vec3_Lerp(across, across, down, ABS(rate));
    Vec3_Lerp(along, along, down, ABS(rate2));
    Vec4_Add(up.f, across, along);
    Vec3_Normalize(up.f, up.f);

    speed = RAND() + 2.2f;
    size = RAND() + 1.0f;
    sizeStep = RAND() + 2.5f;
    sizeMax = RAND() * 3.0f + 9.0f;
    time = RAND() * 0.2f + 0.4f;
    rise = -0.02f;
    speed *= SCALE;
    size *= SCALE;
    sizeStep *= SCALE;
    sizeMax *= SCALE;
    rise *= SCALE;
    Vec4_Copy(at.f, pos.f);
    at.f[0] += dir.f[0] * 4.0f * height * 0.05f;
    at.f[1] -= height * 0.05f;
    at.f[2] += dir.f[2] * 4.0f * height * 0.05f;
    Vec3_Lerp(way.f, dir.f, up.f, 0.7f);
    Vec3_Normalize(way.f, way.f);
    StageFx_AddC(0, at, way, up, speed, -2.5f, size, sizeStep, sizeMax, 0.0f, 128, 128, 128, 96 - rand() % 16, rise, 0,
                 0.2f, time, 0.0f, TEX_RING, 0, light);

    speed = RAND() * 0.7f + 1.5f;
    size = RAND() + 1.0f;
    sizeStep = RAND() * 0.7f + 1.5f;
    sizeMax = RAND() * 2.0f + 6.5f;
    time = RAND() * 0.2f + 0.4f;
    rise = -0.02f;
    speed *= SCALE;
    size *= SCALE;
    sizeStep *= SCALE;
    sizeMax *= SCALE;
    rise *= SCALE;
    Vec4_Copy(at.f, pos.f);
    at.f[0] += dir.f[0] * 2.0f * height * 0.05f;
    at.f[1] -= height * 0.05f;
    at.f[2] += dir.f[2] * 2.0f * height * 0.05f;
    Vec3_Lerp(way.f, dir.f, up.f, 0.5f);
    Vec3_Normalize(way.f, way.f);
    StageFx_AddC(0, at, way, up, speed, -3.5f, size, sizeStep, sizeMax, 0.0f, 128, 128, 128, 96 - rand() % 16, rise, 0,
                 0.2f, time, 0.0f, TEX_RING, 0, light);

    {
        f32 roll;
        f32 turn;

        speed = RAND() * 1.5f + 2.0f;
        size = RAND() + 1.0f;
        sizeStep = RAND() + 1.2f;
        sizeMax = RAND() * 5.0f + 9.0f;
        time = RAND() * 0.6f + 1.1f;
        rise = -0.07f;
        speed *= SCALE;
        size *= SCALE;
        sizeStep *= SCALE;
        sizeMax *= SCALE;
        rise *= SCALE;
        Vec4_Copy(at.f, pos.f);
        at.f[0] += dir.f[0] * 3.0f * height * 0.05f;
        at.f[1] -= height * 3.0f * 0.05f;
        at.f[2] += dir.f[2] * 3.0f * height * 0.05f;
        Vec4_Set(colorFrom.f, 128.0f, 128.0f, 128.0f, 0.0f);
        Vec4_Set(colorTo.f, 128.0f, 128.0f, 128.0f, 96 - rand() % 16);
        roll = RAND() * 360.0f;
        turn = rand() % 2 ? 1.5f : -1.5f;
        StageFx_AddB(0, at, dir, colorFrom, colorTo, speed, -6.0f, size, sizeStep, sizeMax, roll, turn, rise, 0, TEX_CLOUD,
                     0, 0.2f, time, 0.0f, light);
    }

    {
        f32 roll;
        f32 turn;

        speed = RAND() + 1.5f;
        size = RAND() * 0.5f + 0.5f;
        sizeStep = RAND() * 0.4f + 0.7f;
        sizeMax = RAND() * 3.5f + 6.5f;
        time = RAND() * 0.5f + 0.9f;
        rise = -0.05f;
        speed *= SCALE;
        size *= SCALE;
        sizeStep *= SCALE;
        sizeMax *= SCALE;
        rise *= SCALE;
        Vec4_Copy(at.f, pos.f);
        at.f[0] += dir.f[0] * 1.5f * height * 0.05f;
        at.f[1] -= height * 3.0f * 0.05f;
        at.f[2] += dir.f[2] * 1.5f * height * 0.05f;
        Vec4_Set(colorFrom.f, 128.0f, 128.0f, 128.0f, 0.0f);
        Vec4_Set(colorTo.f, 128.0f, 128.0f, 128.0f, 96 - rand() % 16);
        roll = RAND() * 360.0f;
        turn = rand() % 2 ? 1.5f : -1.5f;
        StageFx_AddB(0, at, dir, colorFrom, colorTo, speed, -5.0f, size, sizeStep, sizeMax, roll, turn, rise, 0, TEX_CLOUD,
                     0, 0.2f, time, 0.0f, light);
    }
}

#define SIDE_SCALE(side) (func_00207EE8(side) * 0.06f)

/* Two dark clouds to both sides on the screen and four in a colour of the first list, sized after the fighter. */
void StageFx_AddColorClouds(VuPoint pos, s32 side, s8 colorIdx, f32 unused) {
    f32 spread = 1.3f;
    f32 start;
    f32 start2;
    f32 step;
    f32 step2;
    s32 i;

    step = PI;
    start = RAND() * TWO_PI;
    for (i = 0; i < 2; i++) {
        VuPoint dir;
        VuPoint up;
        VuPoint colorFrom;
        VuPoint colorTo;
        f32 rise = -0.044f;
        f32 angle = Mathf_WrapAngle(start + step * i);
        f32 speed;
        f32 size;
        f32 sizeStep;
        f32 sizeMax;
        f32 dist;
        f32 time;
        f32 roll;
        f32 turn;

        up.f[0] = Mathf_SinFast(angle);
        up.f[1] = Mathf_CosFast(angle);
        up.f[2] = 0.0f;
        up.f[3] = 1.0f;
        speed = RAND() * 0.55f + 0.88f;
        size = RAND() * 3.3f + 6.6f;
        sizeStep = RAND() * 0.33f + 0.55f;
        sizeMax = RAND() * 5.5f + 9.0f;
        dist = RAND() * 1.1f + 2.2f;
        time = RAND() * 0.22f + 0.33f;
        speed *= SIDE_SCALE(side);
        size *= SIDE_SCALE(side) * spread;
        sizeStep *= SIDE_SCALE(side) * spread;
        sizeMax *= SIDE_SCALE(side) * spread;
        rise *= SIDE_SCALE(side) * spread;
        Vec4_Scale(dir.f, up.f, dist * (SIDE_SCALE(side) * spread));
        Vec4_Set(colorFrom.f, 128.0f, 128.0f, 128.0f, 0.0f);
        Vec4_Set(colorTo.f, 128.0f, 128.0f, 128.0f, 70.0f);
        roll = RAND() * 360.0f;
        turn = rand() % 2 ? 1.5f : -1.5f;
        StageFx_AddE(pos, dir, up, colorFrom, colorTo, speed, -2.0f, size, sizeStep, sizeMax, roll, turn, rise, 1,
                     colorIdx, 1, 0.0f, time, 0.0f);
    }
    step2 = PI / 2.0f;
    start2 = RAND() * TWO_PI;
    for (i = 0; i < 4; i++) {
        VuPoint dir;
        VuPoint up;
        VuPoint colorFrom;
        VuPoint colorTo;
        f32 rise = -0.04f;
        f32 angle = Mathf_WrapAngle(start2 + step2 * i);
        f32 speed;
        f32 size;
        f32 sizeStep;
        f32 sizeMax;
        f32 dist;
        f32 time;
        f32 roll;
        f32 turn;

        up.f[0] = Mathf_SinFast(angle);
        up.f[1] = Mathf_CosFast(angle);
        up.f[2] = 0.0f;
        up.f[3] = 1.0f;
        speed = RAND() * 0.55f + 0.88f;
        size = RAND() * 3.3f + 6.6f;
        sizeStep = RAND() * 0.33f + 0.55f;
        sizeMax = RAND() * 5.5f + 9.0f;
        dist = RAND() * 1.1f + 2.2f;
        time = RAND() * 0.3f + 0.6f;
        speed *= SIDE_SCALE(side);
        size *= SIDE_SCALE(side) * spread;
        sizeStep *= SIDE_SCALE(side) * spread;
        sizeMax *= SIDE_SCALE(side) * spread;
        rise *= SIDE_SCALE(side) * spread;
        Vec4_Scale(dir.f, up.f, dist * (SIDE_SCALE(side) * spread));
        Vec4_Copy(colorFrom.f, gStageFxColorTo[colorIdx]);
        Vec4_Copy(colorTo.f, gStageFxColorFrom[colorIdx]);
        roll = RAND() * 360.0f;
        turn = rand() % 2 ? 1.5f : -1.5f;
        StageFx_AddE(pos, dir, up, colorFrom, colorTo, speed, -2.0f, size, sizeStep, sizeMax, roll, turn, rise, 0, -1,
                     0, 0.0f, time, 0.0f);
    }
}

s32 StageFx_ProjectPoint(s32 *out, EmitMtx mtx, VuPoint pos) {
    return PROJECT_POINT(out, mtx.m, pos.f, 0);
}

/* The higher `border` is, the more of the surroundings counts; 4: all that the graphics chip can draw. */
s32 StageFx_IsOnScreen(ScreenPos pos, s32 border) {
    switch (border) {
        case 0:
            if (pos.i[2] <= 0) {
                return 0;
            }
            if (pos.i[0] >= 0x9000) {
                return 0;
            }
            if (pos.i[0] <= 0x7000) {
                return 0;
            }
            if (pos.i[1] >= 0x8E00) {
                return 0;
            }
            if (pos.i[1] <= 0x7200) {
                return 0;
            }
            break;
        case 1:
            if (pos.i[2] <= 0) {
                return 0;
            }
            if (pos.i[0] >= 0x9400) {
                return 0;
            }
            if (pos.i[0] <= 0x6C00) {
                return 0;
            }
            if (pos.i[1] >= 0x9180) {
                return 0;
            }
            if (pos.i[1] <= 0x6E80) {
                return 0;
            }
            break;
        case 2:
            if (pos.i[2] <= 0) {
                return 0;
            }
            if (pos.i[0] >= 0x9800) {
                return 0;
            }
            if (pos.i[0] <= 0x6800) {
                return 0;
            }
            if (pos.i[1] >= 0x9500) {
                return 0;
            }
            if (pos.i[1] <= 0x6B00) {
                return 0;
            }
            break;
        case 3:
            if (pos.i[2] <= 0) {
                return 0;
            }
            if (pos.i[0] >= 0xA000) {
                return 0;
            }
            if (pos.i[0] <= 0x6000) {
                return 0;
            }
            if (pos.i[1] >= 0x9C00) {
                return 0;
            }
            if (pos.i[1] <= 0x6400) {
                return 0;
            }
            break;
        default:
            if (pos.i[2] <= 0) {
                return 0;
            }
            if (pos.i[0] >= 0xFFF0) {
                return 0;
            }
            if (pos.i[0] <= 0) {
                return 0;
            }
            if (pos.i[1] >= 0xFFF0) {
                return 0;
            }
            if (pos.i[1] <= 0) {
                return 0;
            }
            break;
    }
    return 1;
}

/* Puts the axes of a turn into a matrix. */
#define SET_AXES(out, x, y, z) \
    out[0][0] = x[0]; \
    out[1][0] = y[0]; \
    out[2][0] = z[0]; \
    out[0][1] = x[1]; \
    out[1][1] = y[1]; \
    out[2][1] = z[1]; \
    out[0][2] = x[2]; \
    out[1][2] = y[2]; \
    out[2][2] = z[2];

/* The turn of something flat that lies across `dir`, leaned towards the camera, and its place. */
s32 StageFx_MakeLeanMtx(VuMtx out, VuPoint dir, VuPoint pos) {
    VuVec lean;
    VuVec x;
    VuVec y;
    VuVec z;
    VuVec view;
    f32 dot;
    f32 half = 0.0f;

    view[0] = ((VuVec *)D_00387A34)[0][2];
    view[1] = ((VuVec *)D_00387A34)[1][2];
    view[2] = ((VuVec *)D_00387A34)[2][2];
    view[3] = 1.0f;
    dot = Vec3_Dot(view, dir.f);
    if (dot < 0.0f) {
        dot = -dot;
        lean[0] = -view[0];
        lean[1] = -view[1];
        lean[2] = -view[2];
        lean[3] = 1.0f;
        half = dot * 0.5f;
    } else {
        lean[0] = view[0];
        lean[1] = view[1];
        lean[2] = view[2];
        lean[3] = 1.0f;
        half = dot * 0.5f;
    }
    Vec4_Sub(lean, dir.f, lean);
    Vec3_Normalize(lean, lean);
    Vec4_Scale(lean, lean, half);
    z[0] = dir.f[0] + lean[0];
    z[1] = dir.f[1] + lean[1];
    z[2] = dir.f[2] + lean[2];
    z[3] = 1.0f;
    Vec3_Normalize(z, z);
    Vec3_Cross(x, view, z);
    Vec3_Normalize(x, x);
    Vec3_Cross(y, x, z);
    Vec3_Normalize(y, y);
    Mtx_StoreIdentity(out);
    SET_AXES(out, x, y, z)
    out[3][0] = pos.f[0];
    out[3][1] = pos.f[1];
    out[3][2] = pos.f[2];
}

f32 StageFx_GetLength(VuPoint v) {
    return Vec3_Length(v.f);
}

/* The turn from one direction to another. */
void StageFx_MakeQuat(f32 *quat, VuPoint from, VuPoint to) {
    VuVec axis;
    VuVec a;
    VuVec b;
    f32 root;
    f32 inv;

    Vec3_Normalize(a, from.f);
    Vec3_Normalize(b, to.f);
    Vec3_Cross(axis, a, to.f);
    root = sqrtf((Vec3_Dot(a, b) + 1.0f) * 2.0f);
    inv = 1.0f / root;
    Vec4_Set(quat, axis[0] * inv, axis[1] * inv, axis[2] * inv, root * 0.5f);
}

void StageFx_QuatToMtx(VuMtx out, VuPoint quat) {
    f32 xx = quat.f[0] * quat.f[0];
    f32 yy = quat.f[1] * quat.f[1];
    f32 zz = quat.f[2] * quat.f[2];
    f32 xy = quat.f[0] * quat.f[1];
    f32 xz = quat.f[0] * quat.f[2];
    f32 yz = quat.f[1] * quat.f[2];
    f32 wx = quat.f[3] * quat.f[0];
    f32 wy = quat.f[3] * quat.f[1];
    f32 wz = quat.f[3] * quat.f[2];

    Mtx_StoreIdentity(out);
    out[0][0] = 1.0f - 2.0f * (yy + zz);
    out[1][0] = 2.0f * (xy - wz);
    out[2][0] = 2.0f * (wy + xz);
    out[0][1] = 2.0f * (xy + wz);
    out[1][1] = 1.0f - 2.0f * (xx + zz);
    out[2][1] = 2.0f * (yz - wx);
    out[0][2] = 2.0f * (xz - wy);
    out[1][2] = 2.0f * (yz + wx);
    out[2][2] = 1.0f - 2.0f * (xx + yy);
}

/* Like StageFx_MakeLeanMtx, but leaned to the camera's upper side and without a place. */
s32 StageFx_MakeUpMtx(VuMtx out, VuPoint dir) {
    VuVec view;
    VuVec x;
    VuVec y;
    VuVec z;
    VuVec lean;
    f32 dot;

    view[0] = ((VuVec *)D_00387A34)[0][2];
    view[1] = ((VuVec *)D_00387A34)[1][2];
    view[2] = ((VuVec *)D_00387A34)[2][2];
    view[3] = 1.0f;
    dot = fabsf(Vec3_Dot(view, dir.f));
    lean[0] = -((VuVec *)D_00387A34)[0][1] * dot * 0.6f;
    lean[1] = -((VuVec *)D_00387A34)[1][1] * dot * 0.6f;
    lean[2] = -((VuVec *)D_00387A34)[2][1] * dot * 0.6f;
    z[0] = dir.f[0] + lean[0];
    z[1] = dir.f[1] + lean[1];
    z[2] = dir.f[2] + lean[2];
    z[3] = 1.0f;
    Vec3_Normalize(z, z);
    Vec3_Cross(x, view, z);
    Vec3_Normalize(x, x);
    Vec3_Cross(y, x, z);
    Vec3_Normalize(y, y);
    Mtx_StoreIdentity(out);
    SET_AXES(out, x, y, z)
    out[3][0] = 0.0f;
    out[3][1] = 0.0f;
    out[3][2] = 0.0f;
}

/* The corners' places and the end of both sprite packets. */
#define FINISH_PACKET(packet, screen, tex, layer) \
    { \
        s32 z; \
        packet->vtx[0].x = screen[0].i[0]; \
        packet->vtx[0].y = screen[0].i[1]; \
        packet->vtx[0].z = screen[0].i[2]; \
        packet->vtx[0].f = 0xFF; \
        packet->vtx[1].x = screen[1].i[0]; \
        packet->vtx[1].y = screen[1].i[1]; \
        packet->vtx[1].z = screen[1].i[2]; \
        packet->vtx[1].f = 0xFF; \
        packet->vtx[2].x = screen[2].i[0]; \
        packet->vtx[2].y = screen[2].i[1]; \
        packet->vtx[2].z = screen[2].i[2]; \
        packet->vtx[2].f = 0xFF; \
        packet->vtx[3].x = screen[3].i[0]; \
        packet->vtx[3].y = screen[3].i[1]; \
        packet->vtx[3].z = screen[3].i[2]; \
        packet->vtx[3].f = 0xFF; \
        z = (screen[0].i[2] + screen[1].i[2] + screen[2].i[2] + screen[3].i[2]) >> 10; \
        packet->tex0 = tex->tex0; \
        Packet_Add(packet, z, layer); \
    }

/* The camera's directions, turned by `angle` degrees, at a place. */
#define SET_FACING(m, pos, angle) \
    Mtx_Copy(m, gStageFx->toView); \
    if (angle != 0.0f) { \
        VuMtx rot; \
\
        Mtx_StoreIdentity(rot); \
        Mtx_RotateZ(rot, rot, Mathf_WrapAngle(angle / 180.0f * PI)); \
        Mtx_Mul(m, m, rot); \
    } \
    Vec4_Copy(m[3], pos.f);

/* A picture that faces the camera. */
void StageFx_DrawSprite(VuPoint pos, EmitMtx mtx, f32 size, f32 angle, u8 r, u8 g, u8 b, u8 a, f32 u0, f32 v0,
                        f32 u1, f32 v1, TexEntry *tex, u8 layer) {
    VuMtx m;
    ScreenCorner corner[4] __attribute__((aligned(16)));
    ScreenPos screen[4];
    PacketSprite *packet;
    f32 half;
    s32 i;

    if (StgBreak_IsRunning()) {
        return;
    }
    SET_FACING(m, pos, angle)
    half = size * 0.5f;
    Vec4_Set(corner[0].at, -half, -half, 0.0f, 1.0f);
    Vec4_Set(corner[1].at, half, -half, 0.0f, 1.0f);
    Vec4_Set(corner[2].at, -half, half, 0.0f, 1.0f);
    Vec4_Set(corner[3].at, half, half, 0.0f, 1.0f);
    for (i = 0; i < 4; i++) {
        VuPoint *at = (VuPoint *)&corner[i];

        Mtx_MulVec4(at->f, m, at->f);
        corner[i].w = 1.0f;
        StageFx_ProjectPoint(screen[i].i, mtx, *at);
        if (!StageFx_IsOnScreen(screen[i], 4)) {
            return;
        }
    }
    packet = (PacketSprite *)gPacketCur;
    gPacketCur += sizeof(PacketSprite);
    if (packet == NULL) {
        return;
    }
    packet->prim = PRIM_SPRITE;
    packet->tag = PACKET_TAG(7);
    packet->gifTag = PACKET_GIF_TRI;
    packet->gifRegs = PACKET_SPRITE_REGS;
    packet->r = r;
    packet->g = g;
    packet->b = b;
    packet->a = a;
    packet->q = 1.0f;
    packet->vtx[0].s = u0;
    packet->vtx[0].t = v0;
    packet->vtx[1].s = u1;
    packet->vtx[1].t = v0;
    packet->vtx[2].s = u0;
    packet->vtx[2].t = v1;
    packet->vtx[3].s = u1;
    packet->vtx[3].t = v1;
    FINISH_PACKET(packet, screen, tex, layer)
}

/* A picture that stands in the scene as `turn` says; `top` and `bottom` in parts of its size. */
void StageFx_DrawTurned(VuPoint pos, EmitMtx turn, EmitMtx mtx, f32 size, f32 top, f32 bottom, f32 width, u8 r, u8 g,
                        u8 b, u8 a, TexEntry *tex, u8 layer, f32 u0, f32 v0, f32 u1, f32 v1) {
    VuPoint corner[4];
    VuVec stq[4];
    VuVec st[4];
    ScreenPos screen[4];
    PacketQuad *packet;
    f32 half;
    f32 above;
    f32 below;
    s32 i;

    if (StgBreak_IsRunning()) {
        return;
    }
    if (a < 5) {
        return;
    }
    half = size * width * 0.5f;
    above = size * top;
    below = size * bottom;
    Vec4_Set(corner[0].f, -half, 0.0f, above, 1.0f);
    Vec4_Set(corner[1].f, half, 0.0f, above, 1.0f);
    Vec4_Set(corner[2].f, -half, 0.0f, below, 1.0f);
    Vec4_Set(corner[3].f, half, 0.0f, below, 1.0f);
    Vec4_Set(st[0], u0, v0, 1.0f, 0.0f);
    Vec4_Set(st[1], u1, v0, 1.0f, 0.0f);
    Vec4_Set(st[2], u0, v1, 1.0f, 0.0f);
    Vec4_Set(st[3], u1, v1, 1.0f, 0.0f);
    for (i = 0; i < 4; i++) {
        Mtx_MulVec4(corner[i].f, turn.m, corner[i].f);
        Vec4_Add(corner[i].f, corner[i].f, pos.f);
        corner[i].f[3] = 1.0f;
    }
    Mtx_ProjectPointsStq(screen[0].i, stq, mtx.m, (VuVec *)corner, st, 4);
    for (i = 0; i < 4; i++) {
        if (!StageFx_IsOnScreen(screen[i], 4)) {
            return;
        }
    }
    packet = (PacketQuad *)gPacketCur;
    gPacketCur += sizeof(PacketQuad);
    if (packet == NULL) {
        return;
    }
    packet->prim = PRIM_QUAD;
    packet->tag = PACKET_TAG(8);
    packet->gifTag = PACKET_GIF_QUAD;
    packet->gifRegs = PACKET_QUAD_REGS;
    packet->vtx[0].r = r;
    packet->vtx[0].g = g;
    packet->vtx[0].b = b;
    packet->vtx[0].a = a;
    packet->vtx[0].q = stq[0][2];
    packet->vtx[1].r = r;
    packet->vtx[1].g = g;
    packet->vtx[1].b = b;
    packet->vtx[1].a = a;
    packet->vtx[1].q = stq[1][2];
    packet->vtx[2].r = r;
    packet->vtx[2].g = g;
    packet->vtx[2].b = b;
    packet->vtx[2].a = a;
    packet->vtx[2].q = stq[2][2];
    packet->vtx[3].r = r;
    packet->vtx[3].g = g;
    packet->vtx[3].b = b;
    packet->vtx[3].a = a;
    packet->vtx[3].q = stq[3][2];
    packet->vtx[0].s = stq[0][0];
    packet->vtx[0].t = stq[0][1];
    packet->vtx[1].s = stq[1][0];
    packet->vtx[1].t = stq[1][1];
    packet->vtx[2].s = stq[2][0];
    packet->vtx[2].t = stq[2][1];
    packet->vtx[3].s = stq[3][0];
    packet->vtx[3].t = stq[3][1];
    FINISH_PACKET(packet, screen, tex, layer)
}

/* A picture that faces the camera and stands on its place with its lower part, narrower than high. */
void StageFx_DrawStanding(VuPoint pos, EmitMtx mtx, f32 size, f32 angle, u8 r, u8 g, u8 b, u8 a, TexEntry *tex,
                          u8 layer) {
    VuMtx m;
    VuPoint corner[4];
    ScreenPos screen[4];
    PacketSprite *packet;
    f32 half;
    f32 top;
    f32 bottom;
    s32 i;

    if (StgBreak_IsRunning()) {
        return;
    }
    SET_FACING(m, pos, angle)
    top = size * 0.8f;
    bottom = size * 0.2f;
    half = size * 0.5f * 0.7f;
    Vec4_Set(corner[0].f, -half, -top, 0.0f, 1.0f);
    Vec4_Set(corner[1].f, half, -top, 0.0f, 1.0f);
    Vec4_Set(corner[2].f, -half, bottom, 0.0f, 1.0f);
    Vec4_Set(corner[3].f, half, bottom, 0.0f, 1.0f);
    for (i = 0; i < 4; i++) {
        Mtx_MulVec4(corner[i].f, m, corner[i].f);
        StageFx_ProjectPoint(screen[i].i, mtx, corner[i]);
        if (!StageFx_IsOnScreen(screen[i], 4)) {
            return;
        }
    }
    packet = (PacketSprite *)gPacketCur;
    gPacketCur += sizeof(PacketSprite);
    if (packet == NULL) {
        return;
    }
    packet->prim = PRIM_SPRITE;
    packet->tag = PACKET_TAG(7);
    packet->gifTag = PACKET_GIF_TRI;
    packet->gifRegs = PACKET_SPRITE_REGS;
    packet->r = r;
    packet->g = g;
    packet->b = b;
    packet->a = a;
    packet->q = 1.0f;
    packet->vtx[0].s = 0.0f;
    packet->vtx[0].t = 0.0f;
    packet->vtx[1].s = 1.0f;
    packet->vtx[1].t = 0.0f;
    packet->vtx[2].s = 0.0f;
    packet->vtx[2].t = 1.0f;
    packet->vtx[3].s = 1.0f;
    packet->vtx[3].t = 1.0f;
    FINISH_PACKET(packet, screen, tex, layer)
}

/* Gets the pictures ready when any part is used. */
void StageFx_SendTex(s32 arg0, s32 arg1) {
    u8 isUsed[USED_TEX_NUM];
    StageFx *fx;
    TexSet *tex;
    u64 tex0;
    s32 i;

    if (gStageFx->numA + gStageFx->numB + gStageFx->numC + gStageFx->numD + gStageFx->numE + gStageFx->numF +
            gStageFx->numG + gStageFx->numH + gStageFx->numI ==
        0) {
        gStageFx->isShown = 0;
        return;
    }
    gStageFx->isShown = 1;
    fx = gStageFx;
    memset(isUsed, 0, sizeof(isUsed));
    tex = &fx->tex;
    tex0 = func_001F3918(&tex->entry[1], arg0, arg1);
    StageFx_MarkUsedTex(isUsed);
    for (i = 0; i < USED_TEX_NUM; i++) {
        if (isUsed[i]) {
            tex->entry[i + 1].tex0 = tex0 | (func_001F39D8(&tex->entry[i + 1]) << 37);
        }
    }
    tex->entry[0].tex0 = func_001F3830(&tex->entry[0], arg0, arg1);
    tex->entry[8].tex0 = func_001F3830(&tex->entry[8], arg0, arg1);
    tex->entry[9].tex0 = func_001F3830(&tex->entry[9], arg0, arg1);
    tex->entry[10].tex0 = func_001F3830(&tex->entry[10], arg0, arg1);
    tex->entry[11].tex0 = func_001F3830(&tex->entry[11], arg0, arg1);
}

/* Which colours the lists A and E use. */
void StageFx_MarkUsedTex(u8 *isUsed) {
    StageFxE *partE = gStageFx->listE;
    StageFxA *partA;
    s32 i;

    for (i = 0; i < STAGE_FX_E_NUM; i++, partE++) {
        if (partE->isUsed && partE->isShown) {
            if (partE->unk8E >= 0) {
                isUsed[partE->unk8E] = 1;
            }
        }
    }
    partA = gStageFx->listA;
    for (i = 0; i < STAGE_FX_A_NUM; i++, partA++) {
        if (partA->isUsed) {
            if (partA->colorIdx >= 0) {
                isUsed[partA->colorIdx] = 1;
            }
        }
    }
}

/* One step of the sorting: the nearer ones to the left of the returned place, the farther ones to its right. */
s32 StageFx_SplitE(StageFxE **list, s32 from, s32 to) {
    f32 depth = list[to]->depth;
    s32 i = from - 1;
    s32 j = to;
    StageFxE *part;

    for (;;) {
        while (list[++i]->depth < depth) {
        }
        while (i < --j && depth < list[j]->depth) {
        }
        if (i >= j) {
            break;
        }
        part = list[i];
        list[i] = list[j];
        list[j] = part;
    }
    part = list[i];
    list[i] = list[to];
    list[to] = part;
    return i;
}

void StageFx_SortE(StageFxE **list, s32 from, s32 to) {
    s32 mid;

    if (from < to) {
        mid = StageFx_SplitE(list, from, to);
        StageFx_SortE(list, from, mid - 1);
        StageFx_SortE(list, mid + 1, to);
    }
}

/* How far `b` lies from `a` along an axis, always positive. */
f32 StageFx_GetDepth(f32 *axis, f32 *a, f32 *b) {
    register f32 depth;

    __asm__ volatile(
        ".set noreorder\n"
        "lqc2 $vf2,0(%2)\n"
        "lqc2 $vf3,0(%3)\n"
        "lqc2 $vf1,0(%1)\n"
        "vsub.xyz $vf4,$vf3,$vf2\n"
        "vmul.xyz $vf1,$vf1,$vf4\n"
        "vaddy.x $vf1,$vf1,$vf1y\n"
        "vaddz.x $vf1,$vf1,$vf1z\n"
        ".word 0x4A2103BD\n" /* vsqrt $Q,$vf1x, with a bit set that the assembler leaves out */
        "vwaitq\n"
        "vaddq.x $vf1,$vf0,$Q\n"
        "qmfc2 $2,$vf1\n"
        "mtc1 $2,%0\n"
        ".set reorder\n"
        : "=f"(depth)
        : "r"(axis), "r"(a), "r"(b)
        : "$2");
    return depth;
}

/* The distance of the parts of listE; when there are many, all but the nearest seven change their alpha faster. */
void StageFx_SortListE(void) {
    VuMtx camera;
    VuVec pos;
    VuVec offset;
    StageFxE *list[STAGE_FX_E_NUM];
    StageFxE *part;
    s32 num = 0;
    s32 i;

    Mtx_InverseRT(camera, (VuVec *)D_00387A34);
    part = gStageFx->listE;
    for (i = 0; i < STAGE_FX_E_NUM; i++, part++) {
        part->depth = -1.0f;
        if (part->isUsed) {
            Mtx_MulVec4(offset, gStageFx->toView, part->dir);
            Vec4_Add(pos, part->pos, offset);
            part->depth = StageFx_GetDepth(camera[2], camera[3], pos);
            list[num] = part;
            num++;
        }
    }
    if (num >= SORT_MIN) {
        StageFx_SortE(list, 0, num - 1);
        for (i = 0; i < num; i++) {
            part = list[i];
            if (i >= SORT_MIN) {
                part->colorStep[3] *= 1.5f;
            }
        }
    }
}

/* Clears all lists. */
void StageFx_ClearLists(void) {
    if (gStageFx != NULL) {
        memset(gStageFx->listA, 0, sizeof(gStageFx->listA));
        memset(gStageFx->side, 0, sizeof(StageFxSide) * 2);
        memset(gStageFx->listB, 0, sizeof(StageFxB) * gStageFx->maxB);
        memset(gStageFx->listC, 0, sizeof(StageFxC) * STAGE_FX_C_NUM);
        memset(gStageFx->listD, 0, sizeof(StageFxD) * STAGE_FX_D_NUM);
        memset(gStageFx->listE, 0, sizeof(StageFxE) * STAGE_FX_E_NUM);
        memset(gStageFx->listF, 0, sizeof(StageFxF) * STAGE_FX_F_NUM);
        memset(gStageFx->listG, 0, sizeof(StageFxG) * STAGE_FX_G_NUM);
        memset(gStageFx->listH, 0, sizeof(StageFxH) * gStageFx->maxH);
        memset(gStageFx->listI, 0, sizeof(StageFxI) * gStageFx->maxI);
        gStageFx->numA = gStageFx->numB = gStageFx->numC = gStageFx->numD = gStageFx->numE = gStageFx->numF =
            gStageFx->numG = gStageFx->numH = gStageFx->numI = 0;
    }
}
