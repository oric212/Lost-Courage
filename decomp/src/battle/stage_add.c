#include "common.h"
#include "battle/stage_fx.h"
#include "sys/lib.h"
#include "sys/math3d.h"

/* What the events of a battle add to the ground: the dust, stones and rings of hits, landings, starts and shots. */

#define RAND_RANGE 2147483600.0f
#define RAND() (rand() / RAND_RANGE)
#define FRAMES 30.0f /* in a second */
#define SIZE_RATE 0.05f /* a fighter's size to that of the effects */
#define TEX_DUST 11
#define TEX_RING 8

/* StageFxSide.state */
#define SIDE_WAKE 2
#define SIDE_LIMBS 3

f32 Side_GetHeight(s32 side); /* guess: height of the fighter's head */
void func_00208798(s32 side, f32 *pos);
void func_002088F0(s32 side, f32 *angles);
void StageFx_AddLimbClouds(s32 side, VuPoint dir, f32 scale, f32 light);
void StageFx_AddWakeAt(VuPoint pos, VuPoint dir, f32 angle, f32 dist, f32 size, f32 light);
void StageFx_AddColorClouds(VuPoint pos, s32 arg1, s8 arg2, f32 arg3);
void StageFx_MakeQuat(f32 *quat, VuPoint from, VuPoint to); /* the turn from one direction to another */
void StageFx_QuatToMtx(VuMtx out, VuPoint quat);
extern VuPoint D_00344BE0; /* zero */

void StageFx_AddA(VuPoint pos, s32 delay, f32 speed, f32 size, f32 sizeStep, f32 sizeMax, f32 angle,
                  f32 turn, f32 accel, f32 drag, s32 alpha, f32 time, f32 light, s32 colorIdx);
void StageFx_AddThrownA(VuPoint pos, s32 delay, f32 speed, f32 size, f32 sizeStep, f32 sizeMax, f32 angle,
                        f32 turn, f32 accel, f32 drag, s32 alpha, f32 dist, f32 time, f32 light, s32 colorIdx);
void StageFx_AddFlash(VuPoint pos, s32 delay, s32 colorIdx, s32 alpha, f32 light);
void StageFx_AddB(s32 side, VuPoint pos, VuPoint dir, VuPoint colorFrom, VuPoint colorTo, f32 speed, f32 drag, f32 size,
                  f32 sizeStep, f32 sizeMax, f32 angle, f32 turn, f32 rise, u8 follows, u8 tex, u8 layer, f32 fadeIn,
                  f32 time, f32 delay, f32 light);
void StageFx_AddD(VuPoint pos, VuPoint dir, f32 speed, f32 drag, f32 size, f32 sizeEnd, f32 angle, f32 turn, u8 r, u8 g,
                  u8 b, f32 alpha, f32 accel, u8 tex, u8 layer, f32 time, f32 delay, f32 light);
void StageFx_AddF(VuPoint pos, VuPoint offset, f32 speed, f32 drag, f32 angle, f32 delay, u8 tex, u8 layer, f32 light);
void StageFx_AddG(VuPoint pos, VuPoint offset, f32 angle, f32 delay, u8 tex, u8 layer, f32 light);
void StageFx_AddH(VuPoint pos, VuPoint uv, f32 speed, f32 drag, f32 size, f32 sizeTo, f32 time, f32 course,
                  f32 courseStep, f32 courseDrag, f32 angle, f32 turn, f32 rise, u8 r, u8 g, u8 b, u8 tex, u8 layer,
                  f32 delay, f32 light);
void StageFx_AddI(VuPoint pos, VuPoint arg1, VuPoint up, f32 tilt, f32 size, f32 sizeStep, f32 sizeStepDrag, f32 alpha,
                  f32 time, f32 arg8, f32 arg9, u8 r, u8 g, u8 b, u8 tex, u8 layer, f32 delay, f32 light);

/* Nothing on a stage without dust. */
#define CHECK_KIND() \
    if (!gStageFx->kind) { \
        return 0; \
    }

/* A few of the parts are slow. */
#define SET_SPEED(speed, from) \
    speed = RAND() * 0.7f + from; \
    if (rand() % 100 < 3) { \
        speed = RAND() * 0.5f; \
    }

#define ANY_ANGLE() (RAND() * 360.0f)
#define ANY_TURN() (RAND() > 0.5f ? 0.5f : -0.5f)

/* A cloud with three thrown parts. */
s32 StageFx_AddBurst(VuPoint *pos) {
    f32 speed = 0.0f;
    s32 i;

    CHECK_KIND()
    for (i = 0; i < 8; i++) {
        f32 size;
        f32 angle;

        SET_SPEED(speed, 1.0f)
        size = RAND() * 1.3f + 1.8f;
        angle = ANY_ANGLE();
        StageFx_AddA(*pos, 0, speed, size, 0.0f, 3.0f, angle, ANY_TURN(), 0.0f, 8.0f, 70, 1.0f, 1.0f, -1);
    }
    for (i = 0; i < 3; i++) {
        f32 speed;
        f32 angle;
        f32 turn;

        speed = RAND() * 0.7f + 1.9f;
        angle = ANY_ANGLE();
        turn = ANY_TURN();
        StageFx_AddThrownA(*pos, 0, speed, 0.3f, 0.0f, 0.3f, angle, turn, 0.1f, 0.0f, 96 - rand() % 16, 5.0f, 0.3f,
                           1.0f, -1);
    }
    return 1;
}

/* The same in one of the colours, larger for two of the attacks. */
/* Not matching yet: the last call takes 1.0 from the register of the loop, where the original loads it again. */
#ifdef NON_MATCHING
s32 StageFx_AddColorBurst(VuPoint *pos, s32 colorIdx, s32 attack) {
    f32 size0 = 2.5f;
    f32 sizeMax = 3.0f;
    f32 thrownSize = 0.3f;
    f32 speedRate = 1.0f;
    f32 thrownSpeed = 1.9f;
    f32 speed;
    f32 dist;
    s32 i;

    CHECK_KIND()
    switch (attack) {
        case 133:
        case 134:
            size0 = 4.5f;
            sizeMax = 5.0f;
            thrownSize = 0.8f;
            thrownSpeed = 4.5f;
            speedRate = 2.0f;
            break;
    }
    for (i = 0; i < 8; i++) {
        f32 size;
        f32 angle;

        SET_SPEED(speed, 1.5f)
        size = size0 + RAND() * 1.3f;
        angle = ANY_ANGLE();
        StageFx_AddA(*pos, 0, speed * speedRate, size, 0.0f, sizeMax, angle, ANY_TURN(), 0.0f, 8.0f, 70, 1.0f, 1.0f,
                     colorIdx);
    }
    for (i = 0; i < 3; i++) {
        f32 speed;
        f32 angle;
        f32 turn;
        f32 light;

        speed = thrownSpeed + RAND() * 0.7f;
        angle = ANY_ANGLE();
        light = 1.0f;
        turn = ANY_TURN();
        dist = 5.0f;
        StageFx_AddThrownA(*pos, 0, speed, thrownSize, 0.0f, thrownSize, angle, turn, 0.1f, 0.0f, 96 - rand() % 16,
                           dist, 0.3f, light, colorIdx);
    }
    dist = 1.0f;
    StageFx_AddFlash(*pos, 0, colorIdx, 96, dist);
    return 1;
}
#else
__asm__(".section .lit4\n"
        ".globl D_00385210\nD_00385210: .word 0x3E999999\n"
        ".globl D_00385214\nD_00385214: .word 0x3FF33333\n"
        ".globl D_00385218\nD_00385218: .word 0x3F4CCCCC\n"
        ".globl D_0038521C\nD_0038521C: .word 0x4EFFFFFF\n"
        ".globl D_00385220\nD_00385220: .word 0x3F333333\n"
        ".globl D_00385224\nD_00385224: .word 0x3FA66666\n"
        ".globl D_00385228\nD_00385228: .word 0x4EFFFFFF\n"
        ".globl D_0038522C\nD_0038522C: .word 0x3F333333\n"
        ".globl D_00385230\nD_00385230: .word 0x3E999999\n"
        ".globl D_00385234\nD_00385234: .word 0x3DCCCCCC\n"
        ".section .text");
INCLUDE_ASM("asm/nonmatchings/battle/stage_add", StageFx_AddColorBurst);
#endif

#define SET_ACCEL(accel, way) \
    switch (way) { \
        case 0: \
            accel = 0.0f; \
            break; \
        case 1: \
            accel = -(RAND() * 0.05f + 0.01f); \
            break; \
        case 2: \
            accel = RAND() * 0.05f + 0.01f; \
            break; \
    }

/* A cloud of any size. way: 0: it stays, 1: it sinks, 2: it rises. */
s32 StageFx_AddCloud(VuPoint *pos, f32 scale, f32 time, s32 way) {
    f32 accel = 0.0f;
    f32 rate;
    f32 speed;
    f32 size;
    f32 sizeMax;
    f32 angle;
    f32 turn;
    s32 i;

    CHECK_KIND()
    rate = scale / 10.0f * 10.0f;
    for (i = 0; i < 8; i++) {
        SET_ACCEL(accel, way)
        SET_SPEED(speed, 1.0f)
        size = (RAND() * 1.3f + 1.8f) * scale;
        sizeMax = (RAND() * 1.3f + 1.8f) * scale * 3.0f;
        angle = ANY_ANGLE();
        StageFx_AddA(*pos, 0, speed * (rate * 1.2), size, 0.0f, sizeMax, angle, ANY_TURN(), accel, 8.0f, 70,
                     time, 1.0f, -1);
    }
    return 1;
}

#define SET_COLORS(from, to) \
    Vec4_Set(from.f, 128.0f, 128.0f, 128.0f, 0.0f); \
    Vec4_Set(to.f, 128.0f, 128.0f, 128.0f, 128 - rand() % 32);

#define SET_FLAT_DIR(dir, a) \
    dir.v.x = Mathf_SinFast(a); \
    dir.v.y = 0.0f; \
    dir.v.z = Mathf_CosFast(a); \
    dir.v.w = 1.0f;

/* Three clouds around a place, for a fighter of the size `scale`. The last value of `turn` is not used. */
#define ADD_THREE_CLOUDS(lightOf) \
    f32 start; \
    f32 step; \
    s32 i; \
\
    CHECK_KIND() \
    start = RAND() * TWO_PI; \
    step = TWO_PI / 3.0f; \
    for (i = 0; i < 3; i++) { \
        VuPoint dir; \
        VuPoint from; \
        VuPoint to; \
        f32 turn = 1.5f; \
        f32 rise = -0.04f; \
        f32 around = Mathf_WrapAngle(start + step * i); \
        f32 angle; \
        f32 speed; \
        f32 size; \
        f32 sizeStep; \
        f32 time; \
        f32 rate; \
\
        SET_FLAT_DIR(dir, around) \
        speed = RAND() * 0.5f + 0.8f; \
        size = RAND() * turn + 2.0f; \
        sizeStep = RAND() * 0.3f + 0.5f; \
        time = RAND() * 0.3f + 0.5f; \
        rate = scale * SIZE_RATE; \
        speed *= rate; \
        size *= rate; \
        sizeStep *= rate; \
        rise = rate * rise; \
        SET_COLORS(from, to) \
        angle = ANY_ANGLE(); \
        StageFx_AddB(0, *pos, dir, from, to, speed, -2.0f, size, sizeStep, size * 2.5f, angle, \
                     rand() % 2 ? turn : -1.5f, rise, 0, TEX_DUST, 0, 0.0f, time, 0.0f, lightOf); \
        turn = 0.0f; \
    } \
    return 1;

s32 StageFx_AddStep(VuPoint *pos, f32 scale) {
    ADD_THREE_CLOUDS(1.0f)
}

#define SET_SIDE_STATE(value) \
    StageFxSide *side = &gStageFx->side[idx]; \
\
    CHECK_KIND() \
    switch (isOn) { \
        case 0: \
            if (side->state != value) { \
                side->state = value; \
                side->idx = idx; \
                side->frame = 0; \
            } \
            break; \
        case 1: \
            if (side->state == value) { \
                side->frame = 0; \
                side->state = 0; \
            } \
            break; \
    } \
    return 1;

/* isOn: 0: starts the wake behind a fighter, 1: ends it. */
s32 StageFx_SetWake(s32 idx, u8 isOn) {
    SET_SIDE_STATE(SIDE_WAKE)
}

/* The same for the dust along the limbs. */
s32 StageFx_SetLimbDust(s32 idx, u8 isOn) {
    SET_SIDE_STATE(SIDE_LIMBS)
}

/* size: 0 to 2. */
s32 StageFx_AddHit(s32 side, VuPoint *dir, u8 size) {
    CHECK_KIND()
    switch (size) {
        case 0:
            StageFx_AddLimbClouds(side, *dir, 0.4f, 1.0f);
            break;
        case 1:
            StageFx_AddLimbClouds(side, *dir, 0.65f, 1.0f);
            break;
        case 2:
            StageFx_AddLimbClouds(side, *dir, 1.0f, 1.0f);
            break;
    }
    return 1;
}

/* A ring of clouds around the direction `dir`, three stones to the sides and one straight on. */
#define ADD_CRASH(lightOf) \
    VuPoint down; \
    VuMtx mtx; \
    f32 dot = Vec3_Dot(down.f, dir->f); \
    s32 i; \
\
    CHECK_KIND() \
    Vec4_Set(down.f, 0.0f, -1.0f, 0.0f, 1.0f); \
    if (dot != 1.0f && dot != -1.0f) { \
        VuPoint quat; \
\
        StageFx_MakeQuat(quat.f, down, *dir); \
        StageFx_QuatToMtx(mtx, quat); \
    } \
    { \
        f32 start = RAND() * TWO_PI; \
        f32 step = TWO_PI / 16.0f; \
\
        for (i = 0; i < 16; i++) { \
            f32 speed; \
            f32 size; \
            f32 time; \
            f32 angle; \
            VuPoint place; \
            VuPoint side; \
            VuPoint away; \
            VuPoint from; \
            VuPoint to; \
            f32 sizeStep; \
    \
            angle = Mathf_WrapAngle(start + step * i); \
            SET_FLAT_DIR(side, angle) \
            if (dot != 1.0f && dot != -1.0f) { \
                Mtx_MulVec4(side.f, mtx, side.f); \
            } \
            Vec4_Scale(away.f, side.f, 3.0f); \
            Vec4_Add(place.f, pos->f, away.f); \
            speed = RAND() * 2.0f + 3.5f; \
            size = RAND() * 3.0f + 6.0f; \
            sizeStep = RAND() * 0.5f + 0.8f; \
            time = RAND() + 2.0f; \
            SET_COLORS(from, to) \
            angle = ANY_ANGLE(); \
            StageFx_AddB(0, *pos, side, from, to, speed, -5.0f, size, sizeStep, size * 4.0f, angle, \
                         rand() % 2 ? 1.5f : -1.5f, -0.02f, 0, TEX_DUST, 0, 0.0f, time, 0.0f, lightOf); \
        } \
    } \
    { \
        f32 start = RAND() * TWO_PI; \
        f32 step = TWO_PI / 3.0f; \
\
        for (i = 0; i < 3; i++) { \
            f32 speed; \
            f32 size; \
            f32 time; \
            f32 angle; \
            f32 turn; \
            VuPoint side; \
    \
            speed = RAND() * 2.0f + 2.5f; \
            size = RAND() * 4.0f + 8.0f; \
            time = RAND() * 0.5f + 1.0f; \
            angle = Mathf_WrapAngle(start + step * i); \
            SET_FLAT_DIR(side, angle) \
            side.v.y -= RAND() * 0.6f + 0.4f; \
            Vec3_Normalize(side.f, side.f); \
            if (dot != 1.0f) { \
                if (dot == -1.0f) { \
                    side.v.y = -side.v.y; \
                } else { \
                    Mtx_MulVec4(side.f, mtx, side.f); \
                } \
            } \
            angle = ANY_ANGLE(); \
            turn = rand() % 2 ? 2.0f : -2.0f; \
            StageFx_AddD(*pos, side, speed, -24.0f, size, 2.0f, angle, turn, 128, 128, 128, 128 - rand() % 32, 0.03f, \
                         TEX_DUST, 0, time, 0.0f, lightOf); \
        } \
    } \
    { \
        f32 speed; \
        f32 size; \
        f32 time; \
        f32 angle; \
        f32 turn; \
\
        speed = RAND() * 2.0f + 4.0f; \
        size = RAND() * 4.0f + 12.0f; \
        time = RAND() + 1.5f; \
        angle = ANY_ANGLE(); \
        turn = rand() % 2 ? 2.0f : -2.0f; \
        StageFx_AddD(*pos, *dir, speed, -16.0f, size, 2.0f, angle, turn, 128, 128, 128, 128 - rand() % 32, 0.0f, \
                     TEX_DUST, 0, time, 0.0f, lightOf); \
    } \
    return 1;

s32 StageFx_AddCrash(VuPoint *pos, VuPoint *dir) {
    ADD_CRASH(1.0f)
}

/* Pictures in front of the camera: three that stand, eight that shoot up. */
s32 StageFx_AddScreenDust(VuPoint *pos) {
    f32 start;
    f32 step;
    s32 i;

    CHECK_KIND()
    start = ANY_ANGLE();
    step = 120.0f;
    for (i = 0; i < 3; i++) {
        StageFx_AddG(*pos, D_00344BE0, start + step * i, 0.0f, TEX_RING, 0, 1.0f);
    }
    start = ANY_ANGLE();
    step = 120.0f;
    for (i = 0; i < 3; i++) {
        StageFx_AddF(*pos, D_00344BE0, 4.0f, -4.0f, start + step * i, 0.1f, TEX_DUST, 0, 1.0f);
    }
    start = ANY_ANGLE();
    step = 72.0f;
    for (i = 0; i < 5; i++) {
        StageFx_AddF(*pos, D_00344BE0, 12.0f, -4.0f, start + step * i, 0.1f, TEX_DUST, 0, 1.0f);
    }
    return 1;
}

/* The picture as it is or mirrored. */
#define SET_ANY_UV(uv) \
    if (rand() % 2) { \
        Vec4_Set(uv.f, 0.0f, 0.0f, 1.0f, 1.0f); \
    } else { \
        Vec4_Set(uv.f, 1.0f, 0.0f, 0.0f, 1.0f); \
    }

/* `num` clouds that fly in bends around the feet of a fighter. One random number is not used. */
#define ADD_SIDE_SWIRL(lightOf) \
    f32 step; \
    f32 start; \
    s32 i; \
\
    CHECK_KIND() \
    step = 360.0f / num; \
    start = ANY_ANGLE(); \
    for (i = 0; i < num; i++) { \
        VuPoint pos; \
        VuPoint uv; \
        f32 rise = -0.1f; \
        f32 speed; \
        f32 size; \
        f32 sizeTo; \
        f32 course; \
        f32 courseStep; \
\
        func_00208798(side, pos.f); \
        pos.v.y -= Side_GetHeight(side) * SIZE_RATE * 1.2f; \
        speed = RAND() + 4.0f; \
        size = RAND() + 2.0f; \
        sizeTo = RAND() * 8.0f + 11.0f; \
        rand(); \
        course = start + step * i; \
        courseStep = RAND() * 6.0f + 24.0f; \
        speed *= Side_GetHeight(side) * SIZE_RATE; \
        size *= Side_GetHeight(side) * SIZE_RATE; \
        sizeTo *= Side_GetHeight(side) * SIZE_RATE; \
        rise = Side_GetHeight(side) * SIZE_RATE * rise; \
        SET_ANY_UV(uv) \
        StageFx_AddH(pos, uv, speed, -7.5f, size, sizeTo, 0.2f, course, courseStep, -7.0f, 0.0f, \
                     rand() % 2 ? 1.5f : -1.5f, rise, 128, 128, 128, TEX_DUST, 0, 0.0f, lightOf); \
    } \
    return 1;

s32 StageFx_AddSideSwirl(s32 side, s32 num) {
    ADD_SIDE_SWIRL(1.0f)
}

/* The same around a place, with sizes. */
#define ADD_SWIRL(scaleSpeed) \
    f32 step; \
    f32 start; \
    s32 i; \
\
    CHECK_KIND() \
    step = 360.0f / num; \
    start = ANY_ANGLE(); \
    for (i = 0; i < num; i++) { \
        VuPoint uv; \
        f32 rise = -0.1f; \
        f32 speed; \
        f32 size; \
        f32 sizeTo; \
        f32 course; \
        f32 courseStep; \
\
        speed = RAND() + 4.0f; \
        size = sizeFrom; \
        sizeTo = sizeEnd; \
        rand(); \
        course = start + step * i; \
        courseStep = RAND() * 6.0f + 24.0f; \
        scaleSpeed \
        size *= scale; \
        sizeTo *= scale; \
        rise = scale * rise; \
        SET_ANY_UV(uv) \
        StageFx_AddH(pos, uv, speed, -7.5f, size, sizeTo, 0.2f, course, courseStep, -7.0f, 0.0f, \
                     rand() % 2 ? 1.5f : -1.5f, rise, 128, 128, 128, TEX_DUST, 0, 0.0f, 1.0f); \
    } \
    return 1;

s32 StageFx_AddSwirl(VuPoint pos, f32 scale, s32 num, f32 sizeFrom, f32 sizeEnd) {
    ADD_SWIRL(speed *= scale;)
}

s32 StageFx_AddFastSwirl(VuPoint pos, f32 scale, f32 sizeFrom, f32 sizeEnd, f32 speedRate, s32 num) {
    ADD_SWIRL(speed *= scale; speed *= speedRate;)
}

/* Something of a fighter 0.15 seconds from now. */
#define START_TIMER() \
    StageFxSide *side = &gStageFx->side[idx]; \
    s32 n = 0; \
\
    CHECK_KIND() \
    if (!(side->mask & (1 << n))) { \
        side->idx = idx; \
        side->timer[n] = 0.15f * FRAMES; \
        side->mask |= 1 << n; \
    } \
    return 1;

s32 StageFx_StartTimer(s32 idx) {
    START_TIMER()
}

s32 StageFx_AddShake(VuPoint *pos, s32 arg1, u8 size, s32 arg3) {
    CHECK_KIND()
    switch (size) {
        case 0:
            StageFx_AddColorClouds(*pos, arg1, arg3, 1.0f);
            break;
        case 1:
            StageFx_AddColorClouds(*pos, arg1, arg3, 0.4f);
            break;
    }
    return 1;
}

/* Four rings that spread and eight clouds between them, for the size of a fighter. `extent` serves two purposes. */
#define ADD_RINGS(ringSize, ringStep, alpha0, timeRange, tiltRange, tilt0, ring8, ring9, blue, alpha, speed0, lightOf) \
    VuPoint place; \
    VuPoint away; \
    f32 start; \
    f32 step; \
    f32 angle; \
    f32 extent; \
    s32 i; \
\
    CHECK_KIND() \
    start = RAND() * TWO_PI; \
    step = TWO_PI / 4.0f; \
    for (i = 0; i < 4; i++) { \
        VuPoint move; \
        f32 size; \
        f32 sizeStep; \
        f32 alphaOf; \
        f32 time; \
\
        extent = 3.0f; \
        angle = Mathf_WrapAngle(start + step * i); \
        Vec4_Set(away.f, Mathf_SinFast(angle), 0.0f, Mathf_CosFast(angle), 1.0f); \
        Vec3_Normalize(away.f, away.f); \
        Vec4_Scale(move.f, away.f, 2.0f); \
        Vec4_Add(place.f, pos->f, move.f); \
        size = RAND() * extent + 2.0f; \
        ringSize \
        sizeStep = RAND() * 6.0f + 18.0f; \
        ringStep \
        alphaOf = RAND() * 32.0f + alpha0; \
        time = RAND() * 0.8f + 1.3f; \
        size *= Side_GetHeight(side) * SIZE_RATE; \
        sizeStep *= Side_GetHeight(side) * SIZE_RATE; \
        StageFx_AddI(place, *dir, away, RAND() * tiltRange + tilt0, size, sizeStep, -3.5f, alphaOf, time, \
                     ring8, ring9, 128, 128, 128, TEX_RING, 0, 0.0f, lightOf); \
        extent = -1.0f; \
    } \
    start = RAND() * TWO_PI; \
    step = TWO_PI / 8.0f; \
    for (i = 0; i < 8; i++) { \
        VuPoint from; \
        VuPoint to; \
        f32 speed; \
        f32 size; \
        f32 sizeStep; \
        f32 sizeMax; \
        f32 rise; \
\
        Vec4_Set(from.f, 128.0f, 128.0f, blue, 0.0f); \
        Vec4_Set(to.f, 128.0f, 128.0f, 128.0f, alpha - rand() % 16); \
        Vec4_Copy(place.f, pos->f); \
        place.v.y -= 6.0f; \
        speed = RAND() * 3.0f + speed0; \
        size = RAND() * 3.0f + 4.0f; \
        sizeStep = RAND() * 3.0f + 4.0f; \
        sizeMax = RAND() * 7.0f + 23.0f; \
        rise = RAND() * 0.2f + 0.35f; \
        extent = RAND() * 0.8f + 2.2f; \
        speed *= Side_GetHeight(side) * SIZE_RATE; \
        size *= Side_GetHeight(side) * SIZE_RATE; \
        sizeStep *= Side_GetHeight(side) * SIZE_RATE; \
        sizeMax *= Side_GetHeight(side) * SIZE_RATE; \
        rise *= Side_GetHeight(side) * SIZE_RATE; \
        angle = Mathf_WrapAngle(start + step * i); \
        Vec4_Set(away.f, Mathf_SinFast(angle), 0.0f, Mathf_CosFast(angle), 1.0f); \
        Vec3_Normalize(away.f, away.f); \
        StageFx_AddB(0, place, away, from, to, speed, -4.5f, size, sizeStep, sizeMax, 0.0f, \
                     rand() % 2 ? 0.3f : -0.3f, -rise, 0, TEX_DUST, 0, 0.0f, extent, 0.05f, lightOf); \
    } \
    return 1;

s32 StageFx_AddRings(VuPoint *pos, VuPoint *dir, s32 side) {
    ADD_RINGS(, , 96.0f, 0.8f, 0.1f, 0.8f, 1.2f, 0.6f, 128.0f, 128, 4.0f, 1.0f)
}

/* StageFx_AddBurst with a light. */
s32 StageFx_AddBurstLit(VuPoint *pos, f32 light) {
    f32 speed = 0.0f;
    s32 i;

    CHECK_KIND()
    for (i = 0; i < 8; i++) {
        f32 size;
        f32 angle;

        SET_SPEED(speed, 1.0f)
        size = RAND() * 1.3f + 1.8f;
        angle = ANY_ANGLE();
        StageFx_AddA(*pos, 0, speed, size, 0.0f, 3.0f, angle, ANY_TURN(), 0.0f, 70.0f, 0, 1.0f, light, -1);
    }
    for (i = 0; i < 3; i++) {
        f32 speed;
        f32 angle;
        f32 turn;

        speed = RAND() * 0.7f + 1.9f;
        angle = ANY_ANGLE();
        turn = ANY_TURN();
        StageFx_AddThrownA(*pos, 0, speed, 0.3f, 0.0f, 0.3f, angle, turn, 0.1f, 0.0f, 96 - rand() % 16, 5.0f, 0.3f,
                           light, -1);
    }
    StageFx_AddFlash(*pos, 0, -1, 96, light);
    return 1;
}

s32 StageFx_AddCloudLit(VuPoint *pos, f32 scale, f32 time, s32 way, f32 light) {
    f32 accel = 0.0f;
    f32 rate;
    f32 speed;
    f32 size;
    f32 sizeMax;
    f32 angle;
    f32 turn;
    s32 i;

    CHECK_KIND()
    rate = scale / 10.0f * 10.0f;
    for (i = 0; i < 8; i++) {
        SET_ACCEL(accel, way)
        SET_SPEED(speed, 1.0f)
        size = (RAND() * 1.3f + 1.8f) * scale;
        sizeMax = (RAND() * 1.3f + 1.8f) * scale * 3.0f;
        angle = ANY_ANGLE();
        StageFx_AddA(*pos, 0, speed * (rate * 1.2), size, 0.0f, sizeMax, angle, ANY_TURN(), accel, 8.0f, 70,
                     time, light, -1);
    }
    return 1;
}

s32 StageFx_AddStepLit(VuPoint *pos, f32 scale, f32 light) {
    ADD_THREE_CLOUDS(light)
}

s32 StageFx_SetWakeLit(s32 idx, u8 isOn) {
    SET_SIDE_STATE(SIDE_WAKE)
}

s32 StageFx_SetLimbDustLit(s32 idx, u8 isOn) {
    SET_SIDE_STATE(SIDE_LIMBS)
}

s32 StageFx_AddHitLit(s32 side, VuPoint *dir, u8 size, f32 light) {
    VuPoint unit;

    CHECK_KIND()
    Vec3_Normalize(unit.f, dir->f);
    switch (size) {
        case 0:
            StageFx_AddLimbClouds(side, unit, 0.4f, light);
            break;
        case 1:
            StageFx_AddLimbClouds(side, unit, 0.65f, light);
            break;
        case 2:
            StageFx_AddLimbClouds(side, unit, 1.0f, light);
            break;
    }
    return 1;
}

s32 StageFx_AddCrashLit(VuPoint *pos, VuPoint *dir, f32 light) {
    ADD_CRASH(light)
}

s32 StageFx_AddSideSwirlLit(s32 side, s32 num, f32 unused, f32 light) {
    ADD_SIDE_SWIRL(light)
}

s32 StageFx_StartTimerLit(s32 idx) {
    START_TIMER()
}

/* What StageFx_StartTimer waits for: a wake to both sides, forwards from the fighter. */
s32 StageFx_AddFork(s32 side, f32 light) {
    VuPoint dir;
    VuPoint angles;
    VuPoint pos;
    f32 dist;

    CHECK_KIND()
    dist = 80.0f;
    func_002088F0(side, angles.f);
    func_00208798(side, pos.f);
    SET_FLAT_DIR(dir, angles.v.y)
    StageFx_AddWakeAt(pos, dir, 45.0f, dist, Side_GetHeight(side), light);
    StageFx_AddWakeAt(pos, dir, -45.0f, dist, Side_GetHeight(side), light);
    return 1;
}

s32 StageFx_AddRingsLit(VuPoint *pos, VuPoint *dir, s32 side, f32 light) {
    ADD_RINGS(, , 148.0f, 0.8f, 0.2f, 0.7f, 1.4f, 0.6f, 168.0f, 168, 4.5f, light)
}

/* The same with factors for the rings. */
s32 StageFx_AddRingsScaled(VuPoint *pos, VuPoint *dir, s32 side, f32 light, f32 sizeRate, f32 stepRate) {
    ADD_RINGS(size *= sizeRate;, sizeStep *= stepRate;, 148.0f, 0.8f, 0.2f, 0.7f, 1.0f, 1.0f, 168.0f, 168, 4.5f, light)
}
