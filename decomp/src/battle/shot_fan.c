#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "gfx/collision.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* A kind of attack that fires five shots side by side. */

#define RAY_NUM 5
#define PERCENT 0.01f
#define RAND_RANGE 2147483600.0f

#define FLAG_FIRED 0x10
#define FLAG_BLOCKED 0x20
#define FLAG_HAND 0x40
#define FLAG_STARTED 0x80
#define FLAG_RESET 0x100
#define FLAG_RAYS 0x200

typedef struct {
    ShotFxGroup fx;
} ShotFanSlotWork; /* 0x1E80 */

typedef struct {
    s32 unk0;
    EftTask *task;
} ShotRay;

typedef struct {
    s32 flags;
    s32 holdNode;
    s32 fireNode;
    s32 handNode;
    f32 speed; /* 0x10 */
    f32 baseSize;
    f32 size;
    f32 charge;
    VuVec dir; /* 0x20 */
    VuVec hold;
    VuVec from; /* 0x40 */
    VuVec hand;
    VuVec path; /* 0x60 */
    VuVec pos;
    VuVec prevPos; /* 0x80 */
    VuVec move;
    ShotSlot *slot; /* 0xA0 */
    ShotFx fx;
    ShotNodes nodes; /* 0x850 */
    ShotRay ray[RAY_NUM]; /* 0xAA0 */
} ShotFanWork; /* 0xAD0 */

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

f32 Side_GetCharge(s32 side); /* how long the attack was held (guess) */
f32 asinf(f32 x); /* arc sine (guess) */

void ShotFan_Init(EftTask *task, void *param);
void ShotFan_Term(EftTask *task);
void ShotFan_Update(EftTask *task);
void ShotFan_PostUpdate(EftTask *task);
void ShotFan_Reset(EftTask *task);
void ShotFan_Draw(EftTask *task);
void ShotFanSlot_Init(EftTask *task, void *param);
void ShotFanSlot_Term(EftTask *task);
void ShotFanSlot_Update(EftTask *task);
void ShotFanSlot_Reset(EftTask *task);

EftClass gShotFanSlotClass = { ShotFanSlot_Update, ShotFanSlot_Init, ShotFanSlot_Term, NULL, ShotFanSlot_Reset };
EftClass gShotFanClass = { ShotFan_Update, ShotFan_Init, ShotFan_Term, ShotFan_PostUpdate, ShotFan_Reset, ShotFan_Draw };
/* Tells the hit tests where the shot is. */
void ShotFan_AddHit(EftTask *task) {
    ShotFanWork *work = task->work;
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
void ShotFan_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group, u8 isBlast) {
    ShotFanWork *work = task->work;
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
            if (what) {
                ShotFx_UpdatePart(slot, group, &work->fx, &work->nodes, work->pos, work->dir, i, j, work->size, j, what);
            }
        }
    }
}
/* Fires them: each a little to the side and by chance higher or lower. */
void ShotFan_FireRays(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotFanWork *work = task->work;
    ShotFanSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 i;
    VuMtx m;
    VuVec dir;
    ShotRayParam param;

    for (i = 0; i < RAY_NUM; i++) {
        f32 pitch;
        f32 yaw;

        Vec4_Set(dir, 0.0f, 0.0f, 1.0f, 1.0f);
        Mtx_StoreIdentity(m);
        Mtx_RotateX(m, m, (rand() / RAND_RANGE - rand() / RAND_RANGE) * 3.1415927f * PERCENT);
        Mtx_RotateY(m, m, (i - 2) * 3.1415927f * 0.005f);
        Mtx_MulVec4(dir, m, dir);
        pitch = asinf(-work->dir[1]);
        yaw = atan2f(work->dir[0], work->dir[2]);
        Mtx_StoreIdentity(m);
        Mtx_RotateX(m, m, pitch);
        Mtx_RotateY(m, m, yaw);
        Mtx_MulVec4(dir, m, dir);
        param = (ShotRayParam){ slot, &group->fx, &work->nodes, work->path, dir, i, RAY_NUM, 2, 1, 0.0f, work->size, slot->state->speed };
        work->ray[i].task = ShotRay_Create(&param);
        ShotRay_SetHitFlag10(work->ray[i].task);
    }
}

s32 ShotFan_UpdateRays(EftTask *task) {
    ShotFanWork *work = task->work;
    s32 isAlive = 0;
    s32 i;

    if (Shot_TestBits(work->slot->req.side, 4)) {
        ShotFan_FireRays(task);
        work->flags |= FLAG_RAYS;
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

void ShotFan_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = EftTask_GetOwner(task);
    ShotFanWork *work = task->work;
    ShotFanSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotFanWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->baseSize = state->size;
    work->size = state->size;
    ShotFx_Init(&group->fx, &work->fx);
}

void ShotFan_Term(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotFanWork *work = task->work;
    ShotFanSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotFx_Term(&group->fx, &work->fx);
    if (slot->def->unk4) {
        Shot_SetHeldFlagA(slot->req.side);
    }
}
void ShotFan_Update(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotFanWork *work = task->work;
    ShotFanSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isNext = 0;
    s32 isAlive;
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
                work->fireNode = work->nodes.line[1].at[0].node;
                Side_GetNodePos(slot->req.side, pos, work->fireNode);
                Vec4_Copy(work->from, pos);
                Vec4_Copy(work->path, work->from);
                Vec4_Copy(work->pos, work->path);
                task->state = 3;
            }
            break;
        case 3:
            isNext = 1;
            break;
        case 4:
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
    isAlive = ShotFan_UpdateRays(task);
    if ((work->flags & FLAG_RAYS) && !isAlive) {
        work->flags |= SHOT_FLAG_OVER;
    }
    if (Shot_TestBits(slot->req.side, 0x80)) {
        if (!(work->flags & SHOT_FLAG_HIT)) {
            work->flags |= SHOT_FLAG_ENDED;
        }
        work->flags |= SHOT_FLAG_OVER;
    }
    ShotFx_CheckEnd(&work->fx);
    ShotFan_UpdateFx(slot->req.side, task, &group->fx, 0);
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
        ShotFan_AddHit(task);
    }
}

void ShotFan_PostUpdate(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotFanWork *work = task->work;
    ShotFanSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (BtlScene_IsSideStopped(slot->req.side)) {
        return;
    }
    if ((u16)task->result & 1) {
        Vec3_Copy(work->pos, task->pos);
        ShotFan_UpdateFx(slot->req.side, task, &group->fx, 1);
        if (!(work->flags & FLAG_BLOCKED)) {
            work->flags |= FLAG_BLOCKED;
        }
    }
    if ((u16)task->result & 4) {
        work->flags |= SHOT_FLAG_OVER;
    }
}
/* The scene starts anew: ends all that is to be seen. */
void ShotFan_Reset(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotFanWork *work = task->work;
    ShotFanSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (!(work->flags & FLAG_RESET)) {
        work->flags |= FLAG_RESET;
        ShotFan_UpdateFx(slot->req.side, task, &group->fx, 0);
    }
    EftTask_End(task);
}
void ShotFan_Draw(EftTask *task) {
}
void ShotFanSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotFanSlotWork *group = task->work;

    Shot_Stub(sizeof(ShotFanSlotWork));
    memset(group, 0, sizeof(ShotFanSlotWork));
    ShotFx_Load(slot, &group->fx);
    EftTask_MakeGroup(task, 2, sizeof(ShotFanWork));
}

void ShotFanSlot_Term(EftTask *task) {
    ShotFanSlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
}

void ShotFanSlot_Update(EftTask *task) {
    ShotFanSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotFanSlot_Reset(EftTask *task) {
}
