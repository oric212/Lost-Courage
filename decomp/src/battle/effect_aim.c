/* Where an effect flies: directions from a point to the fighter it is meant for. */
#include "common.h"
#include "battle/battle_scene.h"
#include "sys/vu0.h"

#define AIM_POINT 0x11
#define AIM_TIME_MAX 15.0f

typedef struct {
    u8 unk0[0x600];
    void *view;
} AimViewWork;

typedef struct {
    u8 unk0[0x4A];
    s16 aimsOnce; /* guess */
} AimParam;

typedef struct {
    u8 unk0[0x20];
    AimParam *param;
    u8 unk24[0xC];
    VuVec dir;
    s32 flags;
} AimEffect;

#define AIM_FLAG_SET 2

extern AimViewWork *gBattleView;

s32 EftDemo_GetTarget(s32 side); /* the target when both sides share the screen */
void Side_GetNodePos(s32 side, f32 *pos, s32 point);
void Side_GetModelMove(s32 side, f32 *speed);
s32 Side_IsLockedOn(s32 side); /* sees the other side */
s32 Side_GetOther(s32 side); /* the other side */
void Side_GetBodyAimDir(s32 side, f32 *dir, f32 *pos);
void Side_GetAngles(s32 side, f32 *angle);
void Vec_TurnAround(f32 *out, f32 *vec, f32 *axis, f32 angle); /* turns a vector around an axis */

void *BtlView_Get(void) {
    return gBattleView->view;
}

s32 EftAim_GetDir(f32 *dir, f32 *pos, s32 side) {
    VuVec angle;
    VuVec target;

    if (BtlScene_IsWholeScreen()) {
        Side_GetNodePos(EftDemo_GetTarget(side), target, AIM_POINT);
        Vec3_Sub(dir, target, pos);
        Vec3_Normalize(dir, dir);
    } else if (Side_IsLockedOn(side)) {
        Side_GetBodyAimDir(side, dir, pos);
    } else {
        Side_GetAngles(side, angle);
        dir[0] = sinf(angle[1]);
        dir[1] = 0.0f;
        dir[2] = cosf(angle[1]);
        dir[3] = 1.0f;
    }
    return 1;
}

/* The same; an effect that aims only once keeps its first direction. */
s32 EftAim_GetDirOnce(AimEffect *effect, f32 *dir, f32 *pos, s32 side) {
    VuVec angle;
    VuVec target;

    if (BtlScene_IsWholeScreen()) {
        Side_GetNodePos(EftDemo_GetTarget(side), target, AIM_POINT);
        Vec3_Sub(dir, target, pos);
        Vec3_Normalize(dir, dir);
    } else if (Side_IsLockedOn(side)) {
        if (effect != NULL) {
            if (effect->param->aimsOnce == 0) {
                Side_GetBodyAimDir(side, dir, pos);
            } else if (!(effect->flags & AIM_FLAG_SET)) {
                Side_GetBodyAimDir(side, dir, pos);
                Vec4_Copy(effect->dir, dir);
                effect->flags |= AIM_FLAG_SET;
            } else {
                Vec4_Copy(dir, effect->dir);
            }
        }
    } else {
        Side_GetAngles(side, angle);
        dir[0] = sinf(angle[1]);
        dir[1] = 0.0f;
        dir[2] = cosf(angle[1]);
        dir[3] = 1.0f;
    }
    return 1;
}

/* Turns `dir` towards where the target will be when the effect gets there, at most by `maxTurn`. */
void EftAim_TurnTo(f32 *out, f32 *pos, f32 *dir, s32 side, f32 speed, f32 maxTurn) {
    VuVec target;
    VuVec move;
    VuVec lead;
    VuVec turned;
    VuVec front;
    VuVec diff;
    VuVec axis;
    s32 other;
    f32 time;
    f32 ahead;
    f32 dot;
    f32 angle;
    f32 turn;

    if (BtlScene_IsWholeScreen()) {
        other = EftDemo_GetTarget(side);
    } else {
        other = Side_GetOther(side);
    }
    Vec3_Normalize(dir, dir);
    if (!Side_IsLockedOn(side)) {
        Vec4_Copy(out, dir);
        return;
    }
    Side_GetNodePos(other, target, AIM_POINT);
    Vec4_Sub(diff, target, pos);
    time = sqrtf(Vec3_Dot(diff, diff)) / speed;
    ahead = time;
    if (ahead > AIM_TIME_MAX) {
        ahead = AIM_TIME_MAX;
    }
    Side_GetModelMove(other, move);
    Vec4_Scale(lead, move, ahead * 0.5f);
    Vec4_Add(target, target, lead);
    Vec4_Sub(diff, target, pos);
    Vec3_Normalize(diff, diff);
    Vec3_Normalize(front, dir);
    dot = Vec3_Dot(diff, front);
    if (dot > 0.0f) {
        if (dot > 1.0f) {
            dot = 1.0f;
        }
        angle = acosf(dot);
        if (time > 2.0f) {
            angle /= time * 0.5f;
        }
        turn = angle > maxTurn ? maxTurn : angle;
        Vec3_Cross(axis, front, diff);
        Vec3_Normalize(axis, axis);
        Vec_TurnAround(turned, front, axis, turn);
        Vec3_Normalize(turned, turned);
    } else {
        Vec4_Copy(turned, front);
    }
    Vec4_Copy(out, turned);
}
