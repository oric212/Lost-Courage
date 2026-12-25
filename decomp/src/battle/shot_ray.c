#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "gfx/collision.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/*
 * The single shots of an attack that fires several at once. The attack's own task creates them and may hold, turn and
 * end them; the pictures come from its slot.
 */

#define RAY_MAX 60
#define RAND_RANGE 2147483600.0f
#define PI 3.1415927f
#define TWO_PI 6.2831853f

#define RAY_READY 0x1
#define RAY_OVER 0x2
#define RAY_FREE 0x4
#define RAY_ENDED 0x8
#define RAY_RESET 0x10
#define RAY_BLOCKED 0x20
#define RAY_STILL 0x40
#define RAY_NO_HIT 0x80
#define RAY_HIT_FLAG_80 0x100
#define RAY_HELD 0x200
#define RAY_TIMED 0x400
#define RAY_HIT_FLAG_10 0x800

typedef struct {
    s32 unk0;
} ShotRaySet;

typedef struct {
    ShotRayParam param;
    s32 flags; /* 0x30 */
    f32 time;
    f32 size;
    f32 delay; /* pictures until it moves */
    VuVec dir; /* 0x40 */
    VuVec held;
    ShotFx fx; /* 0x60 */
    VuVec from; /* 0x810 */
    VuVec pos;
    VuVec prevPos; /* 0x830 */
    VuVec move;
} ShotRayWork; /* 0x850 */

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

void EftAim_TurnTo(f32 *out, f32 *pos, f32 *dir, s32 side, f32 speed, f32 maxTurn);
s32 Side_GetOther(s32 side); /* the other side */
f32 asinf(f32 x); /* arc sine */
void *EftHeap_Alloc(void *heap, s32 size);
void EftHeap_Free(void *heap, void *ptr);
void *EftHeap_GetCur(void);

void ShotRay_Update(EftTask *task);
void ShotRay_Init(EftTask *task, void *param);
void ShotRay_Term(EftTask *task);
void ShotRay_PostUpdate(EftTask *task);
void ShotRay_Reset(EftTask *task);
void ShotRay_Draw(EftTask *task);
void ShotRaySet_Update(EftTask *task);
void ShotRaySet_Init(EftTask *task, void *param);
void ShotRaySet_Term(EftTask *task);
void ShotRaySet_Reset(EftTask *task);

EftClass gShotRaySetClass = { ShotRaySet_Update, ShotRaySet_Init, ShotRaySet_Term, NULL, ShotRaySet_Reset };
EftClass gShotRayClass = { ShotRay_Update, ShotRay_Init, ShotRay_Term, ShotRay_PostUpdate, ShotRay_Reset, ShotRay_Draw };

ShotRaySet *gShotRay = NULL;
EftGroup *gShotRayGroup = NULL;

void ShotRay_AddHit(EftTask *task) {
    ShotRayWork *work = task->work;
    Effect *effect = EftHit_GetNew();
    ShotSlot *slot = work->param.slot;
    f32 radius = work->size * ShotFx_GetHitScale(&work->fx);

    *(EffectPath *)effect->from = *(EffectPath *)work->from;
    effect->task = task;
    effect->data = (EffectData *)slot;
    if (work->flags & RAY_HIT_FLAG_80) {
        effect->flags |= 0x80;
    }
    if (work->flags & RAY_HIT_FLAG_10) {
        effect->flags |= 0x10;
    }
    switch (slot->def->shape) {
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

/* isBlast: only the pictures that begin when it hits. */
void ShotRay_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group, u8 isBlast) {
    ShotRayWork *work = task->work;
    ShotSlot *slot = work->param.slot;
    ShotFxSort *sort;
    s32 what;
    s32 i;
    s32 j;

    for (i = 0; i < SHOT_FX_SORT_NUM; i++) {
        if (slot->def->kind == 0x54 || slot->def->kind == 0x90) {
            if (i == 10 || i == 11) {
                continue;
            }
        } else if (slot->def->kind == 0x7D) {
            if ((gBattle->flags & BATTLE_FLAG_SPLIT) && i == 7) {
                continue;
            }
        }
        sort = &group->sort[i];
        for (j = 0; j < sort->num; j++) {
            if (slot->def->kind == 0x58 && i == 11) {
                if (!(gBattle->flags & BATTLE_FLAG_SPLIT)) {
                    if (j == 2) {
                        continue;
                    }
                } else if (j == 0 || j == 2) {
                    continue;
                }
            }
            if (sort->part[j].start != work->param.start) {
                continue;
            }
            if (sort->part[j].kind != work->param.mode && (sort->part[j].kind != 2 || (sort->part[j].flags & 2))) {
                continue;
            }
            if (!isBlast) {
                what = ShotFx_GetAction(side, group, &work->fx, i, j, work->flags & RAY_OVER, work->flags & RAY_ENDED);
            } else {
                what = ShotFx_GetHitAction(group, &work->fx, i, j);
            }
            if (work->flags & RAY_RESET) {
                what = 2;
            }
            if (what) {
                ShotFx_UpdatePart(slot, group, &work->fx, work->param.nodes, work->pos, work->dir, i, j, work->size, j,
                                  what);
            }
        }
    }
}

void ShotRay_Init(EftTask *task, void *arg) {
    ShotRayParam *param = arg;
    ShotRayWork *work = task->work;
    ShotSlot *slot = param->slot;
    f32 zero = 0.0f;

    memset(work, 0, sizeof(ShotRayWork));
    work->param = *param;
    work->flags |= RAY_READY;
    if (param->time > 0.0f) {
        work->flags |= RAY_TIMED;
        work->time = param->time * 30.0f;
    }
    work->size = param->size;
    Vec4_Copy(work->from, param->pos);
    Vec4_Copy(work->pos, work->from);
    Vec4_Copy(work->dir, param->dir);
    if (slot->def->kind == 0x54) {
        VuMtx m;
        VuVec ofs;
        f32 half = PI;
        f32 angle;
        f32 pitch;
        f32 yaw;
        f32 spread;

        work->delay = 3.0f;
        Side_GetNodePos(Side_GetOther(slot->req.side), work->dir, NODE_FRONT);
        Vec3_Sub(work->dir, work->dir, work->pos);
        Vec3_Normalize(work->dir, work->dir);
        angle = (f32)param->idx / (f32)param->num * half * 2.0f;
        spread = rand() / RAND_RANGE * 0.35f + 0.15f;
        if (angle >= half) {
            angle -= TWO_PI;
        }
        Vec4_Set(ofs, zero, spread, 1.0f - spread, 1.0f);
        Mtx_StoreIdentity(m);
        Mtx_RotateZ(m, m, angle);
        Mtx_MulVec4(ofs, m, ofs);
        pitch = asinf(-work->dir[1]);
        yaw = atan2f(work->dir[0], work->dir[2]);
        Mtx_StoreIdentity(m);
        Mtx_RotateX(m, m, pitch);
        Mtx_RotateY(m, m, yaw);
        Mtx_MulVec4(work->dir, m, ofs);
        Vec3_Normalize(work->dir, work->dir);
        Vec3_Sub(work->prevPos, work->pos, work->dir);
        work->prevPos[3] = 1.0f;
    } else {
        work->delay = 1.0f;
        Side_GetNodePos(slot->req.side, work->prevPos, NODE_FRONT);
    }
    Vec3_Scale(work->move, work->dir, param->speed);
    ShotFx_Init(work->param.group, &work->fx);
}

void ShotRay_Term(EftTask *task) {
    ShotRayWork *work = task->work;

    work->flags = 0;
    ShotFx_Term(work->param.group, &work->fx);
}

void ShotRay_Update(EftTask *task) {
    ShotRayWork *work = task->work;
    ShotSlot *slot = work->param.slot;

    if (BtlScene_IsSideStopped(slot->req.side)) {
        return;
    }
    if (work->delay <= 0.0f) {
        Vec4_Copy(work->prevPos, work->pos);
        if (!(slot->def->flags & 2)) {
            if (work->flags & RAY_BLOCKED) {
            } else if (work->flags & RAY_STILL) {
            } else if (work->flags & RAY_HELD) {
                Vec4_Copy(work->pos, work->held);
            } else {
                if (slot->state->unk10 > 0.0f) {
                    EftAim_TurnTo(work->dir, work->pos, work->dir, slot->req.side, work->param.speed, slot->state->unk10);
                    Vec3_Scale(work->move, work->dir, work->param.speed);
                }
                Vec3_Add(work->pos, work->pos, work->move);
            }
        }
    }
    if (work->delay > 0.0f) {
        work->delay -= 1.0f;
    }
    if (work->flags & RAY_TIMED) {
        work->time -= 1.0f;
        if (work->time <= 0.0f) {
            work->flags |= RAY_OVER;
        }
    }
    if (Shot_TestBits(slot->req.side, 0x80)) {
        work->flags |= RAY_OVER;
    }
    ShotFx_CheckEnd(&work->fx);
    ShotRay_UpdateFx(slot->req.side, task, work->param.group, 0);
    if (!ShotFx_IsShown(work->param.group, &work->fx) && (work->flags & RAY_FREE)) {
        EftTask_End(task);
    } else if (work->flags & RAY_OVER) {
        work->flags |= RAY_FREE;
    } else if (!(work->flags & RAY_NO_HIT)) {
        ShotFx_GrowHit(work->param.group, &work->fx);
        ShotRay_AddHit(task);
    }
}

void ShotRay_PostUpdate(EftTask *task) {
    ShotRayWork *work = task->work;
    ShotSlot *slot = work->param.slot;

    if (BtlScene_IsSideStopped(slot->req.side)) {
        return;
    }
    if ((u16)task->result & 1) {
        Vec3_Copy(work->pos, task->pos);
        ShotRay_UpdateFx(slot->req.side, task, work->param.group, 1);
        if (!(work->flags & RAY_BLOCKED)) {
            work->flags |= RAY_BLOCKED;
        }
    }
    if (task->result & 4) {
        work->flags |= RAY_OVER;
    }
}

void ShotRay_Reset(EftTask *task) {
    ShotRayWork *work = task->work;
    ShotSlot *slot = work->param.slot;

    if (!(work->flags & RAY_RESET)) {
        work->flags |= RAY_RESET;
        ShotRay_UpdateFx(slot->req.side, task, work->param.group, 0);
    }
    EftTask_End(task);
}

void ShotRay_Draw(EftTask *task) {
}

void ShotRaySet_Init(EftTask *task, void *param) {
    gShotRay = EftHeap_Alloc(EftHeap_GetCur(), sizeof(ShotRaySet));
    gShotRay->unk0 = 0;
    gShotRayGroup = EftTask_MakeGroup(task, RAY_MAX, sizeof(ShotRayWork));
}

void ShotRaySet_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gShotRay);
    gShotRay = NULL;
}

void ShotRaySet_Update(EftTask *task) {
}

void ShotRaySet_Reset(EftTask *task) {
}

EftTask *ShotRay_Create(ShotRayParam *param) {
    ShotRayParam copy = *param;

    return EftTask_Add(gShotRayGroup, &gShotRayClass, &copy);
}

s32 ShotRay_Finish(EftTask *task) {
    ShotRayWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != ShotRay_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & RAY_READY)) {
        return 0;
    }
    work->flags |= RAY_OVER;
    return 1;
}

s32 ShotRay_Free(EftTask *task) {
    ShotRayWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != ShotRay_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & RAY_READY)) {
        return 0;
    }
    work->flags |= RAY_FREE;
    return 1;
}

/* 0: it has ended. */
s32 ShotRay_IsReady(EftTask *task) {
    ShotRayWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != ShotRay_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & RAY_READY)) {
        return 0;
    }
    return 1;
}

s32 ShotRay_IsFree(EftTask *task) {
    ShotRayWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != ShotRay_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & RAY_READY)) {
        return 0;
    }
    if (!(work->flags & RAY_FREE)) {
        return 0;
    }
    return 1;
}

/* Keeps it at a place, or lets it go. */
s32 ShotRay_Hold(EftTask *task, u8 isHeld, f32 *pos) {
    ShotRayWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != ShotRay_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & RAY_READY)) {
        return 0;
    }
    if (isHeld) {
        work->flags |= RAY_HELD;
        Vec4_Copy(work->held, pos);
    } else {
        work->flags &= ~RAY_HELD;
    }
    return 1;
}

s32 ShotRay_SetDir(EftTask *task, f32 *dir) {
    ShotRayWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != ShotRay_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & RAY_READY)) {
        return 0;
    }
    Vec4_Copy(work->dir, dir);
    return 1;
}

s32 ShotRay_SetStill(EftTask *task, u8 isOn) {
    ShotRayWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != ShotRay_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & RAY_READY)) {
        return 0;
    }
    if (isOn) {
        work->flags |= RAY_STILL;
    } else {
        work->flags &= ~RAY_STILL;
    }
    return 1;
}

s32 ShotRay_SetNoHit(EftTask *task, u8 isOn) {
    ShotRayWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != ShotRay_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & RAY_READY)) {
        return 0;
    }
    if (isOn) {
        work->flags |= RAY_NO_HIT;
    } else {
        work->flags &= ~RAY_NO_HIT;
    }
    return 1;
}

s32 ShotRay_SetHitFlag80(EftTask *task, u8 isOn) {
    ShotRayWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != ShotRay_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & RAY_READY)) {
        return 0;
    }
    if (isOn) {
        work->flags |= RAY_HIT_FLAG_80;
    } else {
        work->flags &= ~RAY_HIT_FLAG_80;
    }
    return 1;
}

s32 ShotRay_SetHitFlag10(EftTask *task) {
    ShotRayWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != ShotRay_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & RAY_READY)) {
        return 0;
    }
    work->flags |= RAY_HIT_FLAG_10;
    return 1;
}

s32 ShotRay_SetDelay(EftTask *task, f32 delay) {
    ShotRayWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != ShotRay_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & RAY_READY)) {
        return 0;
    }
    work->delay = delay;
    return 1;
}
