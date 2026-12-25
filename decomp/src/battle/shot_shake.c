#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "gfx/collision.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/* Kinds of attacks 5, 6 and 0xBD: a shot that flies to the opponent unsteadily. */

#define NODE_TARGET 0x11 /* guess */

#define SPEED 9.8f
#define AIM_TIME_MAX 15.0f
#define SHAKE_DIST 10.0f /* nearer than this it flies straight */

#define FLAG_FIRED 0x10
#define FLAG_BLOCKED 0x20
#define FLAG_HAND 0x40
#define FLAG_STARTED 0x80
#define FLAG_RESET 0x100

typedef struct {
    ShotFxGroup fx;
} ShotShakeSlotWork; /* 0x1E80 */

typedef struct {
    s32 flags;
    s32 holdNode;
    s32 fireNode;
    s32 handNode;
    f32 speed; /* 0x10 */
    f32 baseSize;
    f32 size;
    f32 charge;
    s32 unk20;
    VuVec dir; /* 0x30 */
    VuVec hold;
    VuVec from; /* 0x50 */
    VuVec hand;
    VuVec path; /* 0x70 */
    VuVec pos;
    VuVec prevPos; /* 0x90 */
    VuVec move;
    ShotSlot *slot; /* 0xB0 */
    ShotFx fx;
    ShotNodes nodes; /* 0x860 */
} ShotShakeWork; /* 0xAB0 */

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

f32 Side_GetCharge(s32 side);
void Side_GetModelMove(s32 side, f32 *move);
s32 Side_GetOther(s32 side); /* the other side */
void Vec_TurnAround(f32 *out, f32 *v, f32 *axis, f32 angle);
f32 asinf(f32 x); /* arc sine (guess) */
s32 EftAim_GetDirOnce(ShotSlot *slot, f32 *dir, f32 *pos, s32 side);
void EftAim_TurnTo(f32 *out, f32 *pos, f32 *dir, s32 side, f32 speed, f32 maxTurn);

f32 ShotShake_TurnTo(f32 *out, f32 *pos, f32 *dir, f32 speed, f32 maxTurn, s32 side);
void ShotShake_AddHit(EftTask *task);
void ShotShake_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group, u8 isBlast);
void ShotShake_Init(EftTask *task, void *param);
void ShotShake_Term(EftTask *task);
void ShotShake_Update(EftTask *task);
void ShotShake_PostUpdate(EftTask *task);
void ShotShake_Reset(EftTask *task);
void ShotShake_Draw(EftTask *task);
void ShotShakeSlot_Init(EftTask *task, void *param);
void ShotShakeSlot_Term(EftTask *task);
void ShotShakeSlot_Update(EftTask *task);
void ShotShakeSlot_Reset(EftTask *task);

EftClass gShotShakeSlotClass = { ShotShakeSlot_Update, ShotShakeSlot_Init, ShotShakeSlot_Term, NULL, ShotShakeSlot_Reset };
EftClass gShotShakeClass = { ShotShake_Update, ShotShake_Init, ShotShake_Term, ShotShake_PostUpdate, ShotShake_Reset, ShotShake_Draw };

/* EftAim_TurnTo, but it always turns and returns the distance. */
f32 ShotShake_TurnTo(f32 *out, f32 *pos, f32 *dir, f32 speed, f32 maxTurn, s32 side) {
    VuVec target;
    VuVec move;
    VuVec lead;
    VuVec turned;
    VuVec front;
    VuVec diff;
    VuVec axis;
    s32 other;
    f32 dist;
    f32 time;
    f32 ahead;
    f32 dot;
    f32 angle;
    f32 turn;

    other = Side_GetOther(side);
    Vec3_Normalize(dir, dir);
    if (other < 0) {
        Vec4_Copy(out, dir);
        return 0.0f;
    }
    Side_GetNodePos(other, target, NODE_TARGET);
    Vec4_Sub(diff, target, pos);
    dist = sqrtf(Vec3_Dot(diff, diff));
    time = dist / speed;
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
        dist = 0.0f;
        Vec4_Copy(turned, front);
    }
    Vec4_Copy(out, turned);
    return dist;
}

void ShotShake_AddHit(EftTask *task) {
    ShotShakeWork *work = task->work;
    Effect *effect = EftHit_GetNew();
    f32 radius = work->size * ShotFx_GetHitScale(&work->fx);

    *(EffectPath *)effect->from = *(EffectPath *)work->path;
    effect->task = task;
    effect->data = (EffectData *)work->slot;
    switch (work->slot->def->shape) {
    case 1: {
        ColCapsule *cur = EftHitArena_AllocBeam();
        ColCapsule *prev = EftHitArena_AllocBeam();

        ColCapsule_Set(cur, work->from, work->pos, radius);
        ColCapsule_Set(prev, work->from, work->prevPos, radius);
        EftHit_SetShapeBeams(effect, cur, prev);
        break;
    }
    case 0: {
        ColSphere *cur = EftHitArena_AllocSphere();
        ColSphere *prev = EftHitArena_AllocSphere();

        ColSphere_Set(cur, work->pos, radius);
        ColSphere_Set(prev, work->prevPos, radius);
        EftHit_SetShapeSpheres(effect, cur, prev);
        break;
    }
    default: {
        ColCapsule *cur = EftHitArena_AllocBeam();
        ColCapsule *prev = EftHitArena_AllocBeam();

        ColCapsule_Set(cur, work->from, work->pos, radius);
        ColCapsule_Set(prev, work->from, work->prevPos, radius);
        EftHit_SetShapeBeams(effect, cur, prev);
        break;
    }
    }
    EftHit_Add(effect);
}

void ShotShake_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group, u8 isBlast) {
    ShotShakeWork *work = task->work;
    ShotSlot *slot = work->slot;
    ShotFxSort *sort;
    s32 what;
    s32 i;
    s32 j;

    for (i = 0; i < SHOT_FX_SORT_NUM; i++) {
        sort = &group->sort[i];
        for (j = 0; j < sort->num; j++) {
            if (!isBlast) {
                what = ShotFx_GetAction(side, group, &work->fx, i, j, work->flags & SHOT_FLAG_OVER,
                                        work->flags & SHOT_FLAG_ENDED);
            } else {
                what = ShotFx_GetHitAction(group, &work->fx, i, j);
            }
            if (work->flags & FLAG_RESET) {
                what = 2;
            }
            if (what) {
                ShotFx_UpdatePart(slot, group, &work->fx, &work->nodes, work->pos, work->dir, i, j, work->size, j, what);
            }
        }
    }
}

void ShotShake_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = EftTask_GetOwner(task);
    ShotShakeWork *work = task->work;
    ShotShakeSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotShakeWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->baseSize = state->size;
    work->size = state->size;
    work->speed = SPEED;
    Vec4_Set(work->dir, 0.0f, 0.0f, 1.0f, 1.0f);
    ShotFx_Init(&group->fx, &work->fx);
}

void ShotShake_Term(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotShakeWork *work = task->work;
    ShotShakeSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotFx_Term(&group->fx, &work->fx);
    if (slot->def->unk4) {
        Shot_SetHeldFlagA(slot->req.side);
    }
}

void ShotShake_Update(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotShakeWork *work = task->work;
    ShotShakeSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isShown;
    VuVec pos;
    VuVec dir = { 0.0f };
    VuMtx mtx = { { 0.0f } };
    s32 isNext = 0;

    if (BtlScene_IsSideStopped(slot->req.side)) {
        return;
    }
    ShotFx_TellFighter(slot->req.side, slot);
    ShotNodes_Update(slot, &work->nodes);
    if (!(work->flags & FLAG_STARTED)) {
        if (Shot_TestBits(slot->req.side, 2)) {
            task->state = 0;
            work->flags |= FLAG_STARTED;
        } else if (Shot_TestBits(slot->req.side, 4)) {
            task->state = 2;
            work->flags |= FLAG_STARTED;
        }
    }
    if (work->flags & FLAG_STARTED) {
        switch (task->state) {
        case 0:
            if (Shot_TestBits(slot->req.side, 2)) {
                work->holdNode = work->nodes.line[0].at[0].node;
                Side_GetNodePos(slot->req.side, pos, work->holdNode);
                Vec4_Copy(work->hold, pos);
                EftAim_GetDir(work->dir, work->hold, slot->req.side);
                task->state = 1;
            }
            break;
        case 1:
            isNext = 1;
            break;
        case 2:
            work->charge = Side_GetCharge(slot->req.side);
            work->size = work->baseSize * (work->charge + 1.0f);
            Side_GetNodePos(slot->req.side, pos, work->holdNode);
            Vec4_Copy(work->hold, pos);
            if (Shot_TestBits(slot->req.side, 0x40)) {
                work->handNode = work->nodes.line[5].at[0].node;
                Side_GetNodePos(slot->req.side, pos, work->handNode);
                Vec4_Copy(work->hand, pos);
                work->flags |= FLAG_HAND;
            }
            if (Shot_TestBits(slot->req.side, 4)) {
                Vec4_Set(work->dir, 0.0f, 0.0f, 1.0f, 1.0f);
                work->fireNode = work->nodes.line[1].at[0].node;
                work->flags |= FLAG_FIRED;
                Side_GetNodePos(slot->req.side, pos, work->fireNode);
                Vec4_Copy(work->from, pos);
                Vec4_Copy(work->path, work->from);
                Vec4_Copy(work->pos, work->path);
                Side_GetNodePos(slot->req.side, work->prevPos, NODE_TARGET);
                EftAim_GetDirOnce(slot, dir, work->pos, slot->req.side);
                Mtx_StoreIdentity(mtx);
                {
                    f32 pitch = Mathf_WrapAngle(asinf(-dir[1]));
                    f32 yaw = Mathf_WrapAngle(atan2f(dir[0], dir[2]));

                    Mtx_RotateX(mtx, mtx, pitch);
                    Mtx_RotateY(mtx, mtx, yaw);
                }
                Mtx_MulVec4(work->dir, mtx, work->dir);
                Vec3_Scale(work->move, work->dir, work->speed);
                task->state = 3;
            }
            break;
        case 3:
            isNext = 1;
            break;
        case 4: {
            VuVec shake = { 0.0f };
            f32 width = 0.0f;

            Vec4_Copy(work->prevPos, work->pos);
            if (!(work->slot->def->flags & 2)) {
                if (!(work->flags & FLAG_BLOCKED)) {
                    f32 dist;

                    if (work->slot->def->unk18 > 0.0f) {
                        EftAim_TurnTo(work->dir, work->pos, work->dir, slot->req.side, work->speed, work->slot->def->unk18);
                        Vec3_Scale(work->move, work->dir, work->speed);
                    }
                    dist = ShotShake_TurnTo(work->dir, work->pos, work->dir, work->speed, 1.0f, slot->req.side);
                    if (dist > SHAKE_DIST) {
                        if ((s32)dist % 3 == 0) {
                            f32 angle = Mathf_WrapAngle(Rand_FloatRange(0.0f, 6.2831853f));
                            f32 pitch;
                            f32 yaw;

                            width = Rand_FloatRange(2.0f, 3.5f);
                            shake[0] = cosf(angle) * width;
                            shake[1] = -sinf(angle) * width;
                            shake[2] = 0.0f;
                            shake[3] = 1.0f;
                            Mtx_StoreIdentity(mtx);
                            pitch = Mathf_WrapAngle(asinf(-work->dir[1]));
                            yaw = Mathf_WrapAngle(atan2f(work->dir[0], work->dir[2]));
                            Mtx_RotateX(mtx, mtx, pitch);
                            Mtx_RotateY(mtx, mtx, yaw);
                            Mtx_MulVec4(shake, mtx, shake);
                        }
                    } else {
                        Vec4_Set(shake, 0.0f, 0.0f, 0.0f, 1.0f);
                    }
                    Vec3_Scale(work->move, work->dir, work->speed);
                    Vec3_Add(work->move, work->move, shake);
                    Vec3_Add(work->pos, work->pos, work->move);
                } else {
                    Vec3_Copy(work->pos, task->pos);
                }
            }
            Side_GetNodePos(slot->req.side, pos, work->fireNode);
            Vec4_Copy(work->from, pos);
            if (Shot_TestBits(slot->req.side, 8)) {
                work->flags |= SHOT_FLAG_OVER | SHOT_FLAG_HIT;
                task->state = 5;
            }
            break;
        }
        case 5:
            isNext = 1;
            break;
        }
    }
    if (Shot_TestBits(slot->req.side, 0x80)) {
        if (!(work->flags & SHOT_FLAG_HIT)) {
            work->flags |= SHOT_FLAG_ENDED;
        }
        work->flags |= SHOT_FLAG_OVER;
    }
    ShotFx_CheckEnd(&work->fx);
    ShotShake_UpdateFx(slot->req.side, task, &group->fx, 0);
    isShown = ShotFx_IsShown(&group->fx, &work->fx) != 0;
    if (isNext) {
        task->state++;
    }
    if (!isShown && (work->flags & SHOT_FLAG_FREE)) {
        EftTask_End(task);
    } else if (work->flags & SHOT_FLAG_OVER) {
        work->flags |= SHOT_FLAG_FREE;
    } else if ((slot->def->flags & 1) && (work->flags & FLAG_FIRED)) {
        ShotFx_GrowHit(&group->fx, &work->fx);
        ShotShake_AddHit(task);
    }
}

void ShotShake_PostUpdate(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotShakeWork *work = task->work;
    ShotShakeSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (BtlScene_IsSideStopped(slot->req.side)) {
        return;
    }
    if ((u16)task->result & 1) {
        Vec3_Copy(work->pos, task->pos);
        if (!(work->flags & FLAG_BLOCKED)) {
            ShotShake_UpdateFx(slot->req.side, task, &group->fx, 1);
            work->flags |= FLAG_BLOCKED;
        }
    }
    if ((u16)task->result & 4) {
        work->flags |= SHOT_FLAG_OVER;
    }
}

void ShotShake_Reset(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotShakeWork *work = task->work;
    ShotShakeSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (!(work->flags & FLAG_RESET)) {
        work->flags |= FLAG_RESET;
        ShotShake_UpdateFx(slot->req.side, task, &group->fx, 0);
    }
    EftTask_End(task);
}

void ShotShake_Draw(EftTask *task) {
}

void ShotShakeSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotShakeSlotWork *group = task->work;

    Shot_Stub(sizeof(ShotShakeSlotWork));
    memset(group, 0, sizeof(ShotShakeSlotWork));
    ShotFx_Load(slot, &group->fx);
    EftTask_MakeGroup(task, 3, sizeof(ShotShakeWork));
}

void ShotShakeSlot_Term(EftTask *task) {
    ShotShakeSlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
}

void ShotShakeSlot_Update(EftTask *task) {
    ShotShakeSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotShakeSlot_Reset(EftTask *task) {
}
