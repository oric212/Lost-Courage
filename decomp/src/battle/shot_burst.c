#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "gfx/collision.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* A kind of attack that flies up in front of the opponent and there bursts into eight shots. */

#define RAY_NUM 8
#define FLY_TIME 15.0f
#define FLY_WAY 0.65f /* of the way to the opponent */
#define FLY_HEIGHT 200.0f

#define FLAG_FIRED 0x10
#define FLAG_BLOCKED 0x20
#define FLAG_HAND 0x40
#define FLAG_STARTED 0x80
#define FLAG_RESET 0x100
#define FLAG_RAYS 0x200

typedef struct {
    ShotFxGroup fx;
} ShotBurstSlotWork; /* 0x1E80 */

typedef struct {
    s32 unk0;
    EftTask *task;
} ShotRay;

typedef struct {
    s32 flags;
    s32 holdNode;
    s32 fireNode;
    s32 handNode;
    s32 unk10;
    f32 speed;
    f32 size;
    f32 flyTime;
    f32 flyLeft; /* 0x20 */
    f32 unk24;
    f32 unk28;
    VuVec dir; /* 0x30 */
    VuVec hold;
    VuVec from; /* 0x50 */
    VuVec hand;
    VuVec target; /* 0x70 */
    VuVec path;
    VuVec pos; /* 0x90 */
    VuVec prevPos;
    VuVec move; /* 0xB0 */
    ShotSlot *slot; /* 0xC0 */
    ShotFx fx;
    ShotNodes nodes; /* 0x870 */
    ShotRay ray[RAY_NUM]; /* 0xAC0 */
} ShotBurstWork; /* 0xB00 */

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

s32 Side_GetOther(s32 side); /* the other side */

void ShotBurst_Init(EftTask *task, void *param);
void ShotBurst_Term(EftTask *task);
void ShotBurst_Update(EftTask *task);
void ShotBurst_PostUpdate(EftTask *task);
void ShotBurst_Reset(EftTask *task);
void ShotBurst_Draw(EftTask *task);
void ShotBurstSlot_Init(EftTask *task, void *param);
void ShotBurstSlot_Term(EftTask *task);
void ShotBurstSlot_Update(EftTask *task);
void ShotBurstSlot_Reset(EftTask *task);

EftClass gShotBurstSlotClass = { ShotBurstSlot_Update, ShotBurstSlot_Init, ShotBurstSlot_Term, NULL, ShotBurstSlot_Reset };
EftClass gShotBurstClass = { ShotBurst_Update, ShotBurst_Init, ShotBurst_Term, ShotBurst_PostUpdate, ShotBurst_Reset, ShotBurst_Draw };
/* Tells the hit tests where the shot is. */
void ShotBurst_AddHit(EftTask *task) {
    ShotBurstWork *work = task->work;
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
void ShotBurst_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group, u8 isBlast) {
    ShotBurstWork *work = task->work;
    ShotSlot *slot = work->slot;
    ShotFxSort *sort;
    s32 what;
    s32 i;
    s32 j;

    for (i = 0; i < SHOT_FX_SORT_NUM; i++) {
        sort = &group->sort[i];
        for (j = 0; j < sort->num; j++) {
            if (sort->part[j].start == 4 && !(sort->part[j].flags & 2)) {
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
            if (what) {
                ShotFx_UpdatePart(slot, group, &work->fx, &work->nodes, work->pos, work->dir, i, j, work->size, j, what);
            }
        }
    }
}
void ShotBurst_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = EftTask_GetOwner(task);
    ShotBurstWork *work = task->work;
    ShotBurstSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotBurstWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->size = state->size;
    work->flyTime = FLY_TIME;
    work->flyLeft = FLY_TIME;
    work->unk24 = -10.0f;
    work->unk28 = -1.0f;
    ShotFx_Init(&group->fx, &work->fx);
}

void ShotBurst_Term(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotBurstWork *work = task->work;
    ShotBurstSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotFx_Term(&group->fx, &work->fx);
    if (slot->def->unk4) {
        Shot_SetHeldFlagB(slot->req.side);
    }
}
void ShotBurst_Update(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotBurstWork *work = task->work;
    ShotBurstSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isNext = 0;
    s32 isAlive = 0;
    s32 isShown;
    VuVec pos;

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
            Side_GetNodePos(slot->req.side, pos, work->holdNode);
            Vec4_Copy(work->hold, pos);
            if (Shot_TestBits(slot->req.side, 0x40)) {
                work->handNode = work->nodes.line[5].at[0].node;
                Side_GetNodePos(slot->req.side, pos, work->handNode);
                Vec4_Copy(work->hand, pos);
                work->flags |= FLAG_HAND;
            }
            if (Shot_TestBits(slot->req.side, 4)) {
                work->fireNode = work->nodes.line[1].at[0].node;
                Side_GetNodePos(slot->req.side, pos, work->fireNode);
                Vec4_Copy(work->from, pos);
                Vec4_Copy(work->path, work->from);
                Vec4_Copy(work->pos, work->path);
                Side_GetNodePos(slot->req.side, work->prevPos, NODE_FRONT);
                EftAim_GetDir(work->dir, work->pos, slot->req.side);
                Side_GetNodePos(Side_GetOther(slot->req.side), work->target, NODE_FRONT);
                Vec3_Sub(work->target, work->target, work->path);
                Vec3_ScaleAdd(work->target, work->target, FLY_WAY, work->path);
                work->target[1] -= FLY_HEIGHT;
                Vec4_Sub(work->dir, work->target, work->path);
                work->dir[3] = 1.0f;
                work->speed = sqrtf(Vec3_Dot(work->dir, work->dir)) / work->flyTime;
                Vec3_Normalize(work->dir, work->dir);
                task->state = 3;
            }
            break;
        case 3:
            isNext = 1;
            break;
        case 4:
            Vec4_Copy(work->prevPos, work->pos);
            if (!(work->slot->def->flags & 2)) {
                if (!(work->flags & FLAG_BLOCKED)) {
                    if (work->flyLeft > 0.0f) {
                        Vec3_Scale(work->move, work->dir, work->speed);
                        Vec3_Add(work->pos, work->pos, work->move);
                        work->flyLeft -= 1.0f;
                    }
                }
            }
            Side_GetNodePos(slot->req.side, pos, work->fireNode);
            Vec4_Copy(work->from, pos);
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
    if (Shot_TestBits(slot->req.side, 0x80)) {
        if (!(work->flags & SHOT_FLAG_HIT)) {
            work->flags |= SHOT_FLAG_ENDED;
        }
        work->flags |= SHOT_FLAG_OVER;
    }
    if (!(work->flags & SHOT_FLAG_OVER) && work->flyLeft <= 0.0f && !(work->flags & FLAG_RAYS)) {
        s32 i;
        ShotRayParam param;

        Shot_SetHeldFlagA(slot->req.side);
        for (i = 0; i < RAY_NUM; i++) {
            param = (ShotRayParam){ slot, &group->fx, &work->nodes, work->pos, work->dir, i, RAY_NUM, 4, 2, 0.0f, work->size, slot->state->speed };
            work->ray[i].task = ShotRay_Create(&param);
            ShotRay_SetHitFlag10(work->ray[i].task);
        }
        work->flags |= FLAG_RAYS;
    }
    if (work->flags & FLAG_RAYS) {
        s32 i;

        for (i = 0; i < RAY_NUM; i++) {
            ShotRay *ray = &work->ray[i];

            if (ShotRay_IsReady(ray->task)) {
                isAlive = 1;
            } else {
                ray->task = NULL;
            }
        }
        if (!isAlive) {
            work->flags |= SHOT_FLAG_OVER;
        }
    }
    ShotFx_CheckEnd(&work->fx);
    ShotBurst_UpdateFx(slot->req.side, task, &group->fx, 0);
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
        ShotBurst_AddHit(task);
    }
}

void ShotBurst_PostUpdate(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotBurstWork *work = task->work;
    ShotBurstSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (BtlScene_IsSideStopped(slot->req.side)) {
        return;
    }
    if ((u16)task->result & 1) {
        Vec3_Copy(work->pos, task->pos);
        ShotBurst_UpdateFx(slot->req.side, task, &group->fx, 1);
        if (!(work->flags & FLAG_BLOCKED)) {
            work->flags |= FLAG_BLOCKED;
        }
    }
    if ((u16)task->result & 4) {
        work->flags |= SHOT_FLAG_OVER;
    }
}
/* The scene starts anew: ends all that is to be seen. */
void ShotBurst_Reset(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotBurstWork *work = task->work;
    ShotBurstSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (!(work->flags & FLAG_RESET)) {
        work->flags |= FLAG_RESET;
        ShotBurst_UpdateFx(slot->req.side, task, &group->fx, 0);
    }
    EftTask_End(task);
}
void ShotBurst_Draw(EftTask *task) {
}
void ShotBurstSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotBurstSlotWork *group = task->work;

    Shot_Stub(sizeof(ShotBurstSlotWork));
    memset(group, 0, sizeof(ShotBurstSlotWork));
    ShotFx_Load(slot, &group->fx);
    EftTask_MakeGroup(task, 2, sizeof(ShotBurstWork));
}

void ShotBurstSlot_Term(EftTask *task) {
    ShotBurstSlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
}

void ShotBurstSlot_Update(EftTask *task) {
    ShotBurstSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotBurstSlot_Reset(EftTask *task) {
}
