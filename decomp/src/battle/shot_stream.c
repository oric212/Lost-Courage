#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "gfx/collision.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* Kinds of attacks 0x4F, 0x75, 0xF5, 0xF6 and 0x14A: up to thirty beams, one after another, each a little beside the last. */

#define KIND_ROUND 0x75 /* the beams begin on a circle */

#define RAY_NUM 30
#define RAND_FLOAT() ((f32)rand() / 2147483647.0f)

#define FLAG_FIRED 0x10
#define FLAG_BLOCKED 0x20
#define FLAG_HAND 0x40
#define FLAG_STARTED 0x80
#define FLAG_RESET 0x100
#define FLAG_RAY 0x200

typedef struct {
    ShotFxGroup fx;
} ShotStreamSlotWork; /* 0x1E80 */

typedef struct {
    s32 unk0;
    EftTask *task;
} ShotRay; /* 0x8 */

typedef struct {
    s32 flags;
    s32 holdNode;
    s32 fireNode;
    s32 handNode;
    s32 num; /* 0x10: how often it fired */
    f32 speed;
    f32 baseSize;
    f32 size;
    f32 charge; /* 0x20 */
    f32 angle;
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
    s32 rayNum; /* 0xAB0 */
    ShotRay ray[RAY_NUM];
} ShotStreamWork; /* 0xBB0 */

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

f32 Side_GetCharge(s32 side);
f32 asinf(f32 x); /* arc sine (guess) */
s32 EftAim_GetDirOnce(ShotSlot *slot, f32 *dir, f32 *pos, s32 side);
void ShotEvent_TellKeep(s32 side);

void ShotStream_AddHit(EftTask *task);
void ShotStream_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group, u8 isBlast);
ShotRay *ShotStream_FindRay(ShotStreamWork *work);
s32 ShotStream_UpdateRays(EftTask *task);
void ShotStream_Init(EftTask *task, void *param);
void ShotStream_Term(EftTask *task);
void ShotStream_Update(EftTask *task);
void ShotStream_PostUpdate(EftTask *task);
void ShotStream_Reset(EftTask *task);
void ShotStream_Draw(EftTask *task);
void ShotStreamSlot_Init(EftTask *task, void *param);
void ShotStreamSlot_Term(EftTask *task);
void ShotStreamSlot_Update(EftTask *task);
void ShotStreamSlot_Reset(EftTask *task);

EftClass gShotStreamSlotClass = { ShotStreamSlot_Update, ShotStreamSlot_Init, ShotStreamSlot_Term, NULL, ShotStreamSlot_Reset };
EftClass gShotStreamClass = { ShotStream_Update, ShotStream_Init, ShotStream_Term, ShotStream_PostUpdate, ShotStream_Reset, ShotStream_Draw };

void ShotStream_AddHit(EftTask *task) {
    ShotStreamWork *work = task->work;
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

void ShotStream_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group, u8 isBlast) {
    ShotStreamWork *work = task->work;
    ShotSlot *slot = work->slot;
    ShotFxSort *sort;
    s32 what;
    s32 i;
    s32 j;

    for (i = 0; i < SHOT_FX_SORT_NUM; i++) {
        sort = &group->sort[i];
        for (j = 0; j < sort->num; j++) {
            if (sort->part[j].start == 2 && (sort->part[j].kind == 1 || sort->part[j].kind == 2)) {
                continue;
            }
            if (!isBlast) {
                what = ShotFx_GetAction(side, group, &work->fx, i, j, work->flags & SHOT_FLAG_OVER,
                                        work->flags & SHOT_FLAG_ENDED);
            } else {
                what = ShotFx_GetHitAction(group, &work->fx, i, j);
            }
            if (work->flags & FLAG_RESET) {
                what = 2;
            }
            if (slot->def->kind == KIND_ROUND) {
                what |= 0x48;
            }
            if (what) {
                ShotFx_UpdatePart(slot, group, &work->fx, &work->nodes, work->pos, work->dir, i, j, work->size, j, what);
            }
        }
    }
}

ShotRay *ShotStream_FindRay(ShotStreamWork *work) {
    ShotRay *ray = work->ray;
    ShotRay *found = NULL;
    s32 i;

    for (i = 0; i < RAY_NUM; i++) {
        if (ray->task == NULL) {
            found = ray;
        }
        ray++;
    }
    return found;
}

s32 ShotStream_UpdateRays(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotStreamWork *work = task->work;
    ShotStreamSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isAlive = 0;
    s32 i;

    if (Shot_TestBits(slot->req.side, 4)) {
        ShotRay *ray;

        work->num++;
        Side_GetNodePos(slot->req.side, work->from, work->fireNode);
        EftAim_GetDirOnce(slot, work->dir, work->path, slot->req.side);
        ray = ShotStream_FindRay(work);
        if (ray) {
            VuMtx mtx;
            VuVec from;
            VuVec dir;
            ShotRayParam param;

            Vec4_Copy(dir, work->dir);
            if (slot->def->kind != KIND_ROUND) {
                dir[0] += (RAND_FLOAT() - RAND_FLOAT()) * 0.2f;
                dir[1] += (RAND_FLOAT() - RAND_FLOAT()) * 0.1f;
                dir[2] += (RAND_FLOAT() - RAND_FLOAT()) * 0.2f;
                Vec3_Normalize(dir, dir);
                Vec4_Copy(from, work->from);
            } else {
                f32 pitch;
                f32 yaw;

                Vec4_Set(from, 0.0f, -3.0f, 0.0f, 1.0f);
                Mtx_StoreIdentity(mtx);
                Mtx_RotateZ(mtx, mtx, work->angle);
                Mtx_MulVec4(from, mtx, from);
                pitch = asinf(-work->dir[1]);
                yaw = atan2f(work->dir[0], work->dir[2]);
                Mtx_StoreIdentity(mtx);
                Mtx_RotateX(mtx, mtx, pitch);
                Mtx_RotateY(mtx, mtx, yaw);
                Mtx_MulVec4(from, mtx, from);
                Vec3_Add(from, from, work->path);
                work->angle += RAND_FLOAT() * 6.2831853f;
                if (work->angle >= 3.1415927f) {
                    work->angle -= 6.2831853f;
                }
            }
            param = (ShotRayParam){ slot, &group->fx, &work->nodes, from, dir, work->rayNum, RAY_NUM, 2, 1, 0.0f, work->size, work->speed };
            ray->task = ShotRay_Create(&param);
            if (work->num >= slot->def->num) {
                ShotRay_SetHitFlag10(ray->task);
            }
            work->rayNum++;
            work->flags |= FLAG_RAY;
        }
        ShotEvent_TellKeep(slot->req.side);
    }
    for (i = 0; i < RAY_NUM; i++) {
        ShotRay *ray = &work->ray[i];

        if (ShotRay_IsReady(ray->task)) {
            isAlive = 1;
        } else {
            ray->task = NULL;
        }
    }
    return isAlive;
}

void ShotStream_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = EftTask_GetOwner(task);
    ShotStreamWork *work = task->work;
    ShotStreamSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotStreamWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->baseSize = state->size;
    work->size = state->size;
    ShotFx_Init(&group->fx, &work->fx);
}

void ShotStream_Term(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotStreamWork *work = task->work;
    ShotStreamSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotFx_Term(&group->fx, &work->fx);
    if (slot->def->unk4) {
        Shot_SetHeldFlagA(slot->req.side);
    }
}

void ShotStream_Update(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotStreamWork *work = task->work;
    ShotStreamSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isNext = 0;
    s32 isAlive;
    s32 isShown;

    if (BtlScene_IsSideStopped(slot->req.side)) {
        return;
    }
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
                Side_GetNodePos(slot->req.side, work->hold, work->holdNode);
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
            Side_GetNodePos(slot->req.side, work->hold, work->holdNode);
            if (Shot_TestBits(slot->req.side, 0x40)) {
                work->handNode = work->nodes.line[5].at[0].node;
                Side_GetNodePos(slot->req.side, work->hand, work->handNode);
                work->flags |= FLAG_HAND;
            }
            if (Shot_TestBits(slot->req.side, 4)) {
                work->fireNode = work->nodes.line[1].at[0].node;
                Side_GetNodePos(slot->req.side, work->from, work->fireNode);
                Vec4_Copy(work->path, work->from);
                Vec4_Copy(work->pos, work->path);
                task->state = 3;
            }
            break;
        case 3:
            isNext = 1;
            break;
        case 4:
            Side_GetNodePos(slot->req.side, work->from, work->fireNode);
            if (Shot_TestBits(slot->req.side, 8)) {
                work->flags |= SHOT_FLAG_OVER | SHOT_FLAG_HIT;
                task->state = 5;
            }
            break;
        case 5:
            isNext = 1;
            break;
        }
    }
    isAlive = ShotStream_UpdateRays(task);
    if ((work->flags & FLAG_RAY) && !isAlive) {
        work->flags |= SHOT_FLAG_OVER;
    }
    if (Shot_TestBits(slot->req.side, 0x80)) {
        if (!(work->flags & SHOT_FLAG_HIT)) {
            work->flags |= SHOT_FLAG_ENDED;
        }
        work->flags |= SHOT_FLAG_OVER;
    }
    ShotFx_CheckEnd(&work->fx);
    ShotStream_UpdateFx(slot->req.side, task, &group->fx, 0);
    isShown = ShotFx_IsShown(&group->fx, &work->fx) != 0;
    if (isNext) {
        task->state++;
    }
    if (!isAlive && !isShown && (work->flags & SHOT_FLAG_FREE)) {
        EftTask_End(task);
    } else if (work->flags & SHOT_FLAG_OVER) {
        work->flags |= SHOT_FLAG_FREE;
    } else if ((slot->def->flags & 1) && (work->flags & FLAG_FIRED)) {
        ShotFx_GrowHit(&group->fx, &work->fx);
        ShotStream_AddHit(task);
    }
}

void ShotStream_PostUpdate(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotStreamWork *work = task->work;
    ShotStreamSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (BtlScene_IsSideStopped(slot->req.side)) {
        return;
    }
    if ((u16)task->result & 1) {
        Vec3_Copy(work->pos, task->pos);
        ShotStream_UpdateFx(slot->req.side, task, &group->fx, 1);
        if (!(work->flags & FLAG_BLOCKED)) {
            work->flags |= FLAG_BLOCKED;
        }
    }
    if ((u16)task->result & 4) {
        work->flags |= SHOT_FLAG_OVER;
    }
}

void ShotStream_Reset(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotStreamWork *work = task->work;
    ShotStreamSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (!(work->flags & FLAG_RESET)) {
        work->flags |= FLAG_RESET;
        ShotStream_UpdateFx(slot->req.side, task, &group->fx, 0);
    }
    EftTask_End(task);
}

void ShotStream_Draw(EftTask *task) {
}

void ShotStreamSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotStreamSlotWork *group = task->work;

    Shot_Stub(sizeof(ShotStreamSlotWork));
    memset(group, 0, sizeof(ShotStreamSlotWork));
    ShotFx_Load(slot, &group->fx);
    EftTask_MakeGroup(task, 2, sizeof(ShotStreamWork));
}

void ShotStreamSlot_Term(EftTask *task) {
    ShotStreamSlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
}

void ShotStreamSlot_Update(EftTask *task) {
    ShotStreamSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotStreamSlot_Reset(EftTask *task) {
}
