#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "gfx/collision.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* Kinds of attacks that fire one shot after the other, up to ten at a time. */

#define RAY_NUM 10

#define FLAG_FIRED 0x10
#define FLAG_BLOCKED 0x20
#define FLAG_HAND 0x40
#define FLAG_STARTED 0x80
#define FLAG_RESET 0x100

#define FLAG_TINT 0x200 /* the picture is tinted at each shot */

typedef struct {
    ShotFxGroup fx;
} ShotSalvoSlotWork; /* 0x1E80 */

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
    f32 tint; /* 0x20: how strong the tint is */
    f32 tintTime;
    VuVec dir; /* 0x30 */
    VuVec hold;
    VuVec from;
    VuVec hand;
    VuVec path;
    VuVec pos;
    VuVec prevPos;
    VuVec move;
    ShotSlot *slot; /* 0xB0 */
    ShotFx fx;
    ShotNodes nodes; /* 0x860 */
    s32 num; /* 0xAB0: shots fired */
    ShotRay ray[RAY_NUM];
} ShotSalvoWork; /* 0xB10 */

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

f32 Side_GetCharge(s32 side); /* how long the attack was held (guess) */
s32 EftAim_GetDirOnce(ShotSlot *slot, f32 *dir, f32 *pos, s32 side);
void ShotEvent_TellKeep(s32 side);
s32 WarpRing_Add(s32 side, f32 *pos, f32 seconds, f32 radius, f32 speed, f32 width, f32 noise);

void ShotSalvo_Init(EftTask *task, void *param);
void ShotSalvo_Term(EftTask *task);
void ShotSalvo_Update(EftTask *task);
void ShotSalvo_PostUpdate(EftTask *task);
void ShotSalvo_Reset(EftTask *task);
void ShotSalvo_Draw(EftTask *task);
void ShotSalvoSlot_Init(EftTask *task, void *param);
void ShotSalvoSlot_Term(EftTask *task);
void ShotSalvoSlot_Update(EftTask *task);
void ShotSalvoSlot_Reset(EftTask *task);

EftClass gShotSalvoSlotClass = { ShotSalvoSlot_Update, ShotSalvoSlot_Init, ShotSalvoSlot_Term, NULL, ShotSalvoSlot_Reset };
EftClass gShotSalvoClass = { ShotSalvo_Update, ShotSalvo_Init, ShotSalvo_Term, ShotSalvo_PostUpdate, ShotSalvo_Reset, ShotSalvo_Draw };

void ShotSalvo_AddHit(EftTask *task) {
    ShotSalvoWork *work = task->work;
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

void ShotSalvo_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group, u8 isBlast) {
    ShotSalvoWork *work = task->work;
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

/* A place for one more shot, NULL when all are taken. */
ShotRay *ShotSalvo_FindRay(ShotSalvoWork *work) {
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

void ShotSalvo_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = EftTask_GetOwner(task);
    ShotSalvoWork *work = task->work;
    ShotSalvoSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotSalvoWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->baseSize = state->size;
    work->size = state->size;
    ShotFx_Init(&group->fx, &work->fx);
    if (!(gBattle->flags & 2) && work->slot->req.side == 0) {
        work->flags |= FLAG_TINT;
    }
}

void ShotSalvo_Term(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotSalvoWork *work = task->work;
    ShotSalvoSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotFx_Term(&group->fx, &work->fx);
    if (slot->def->unk4) {
        Shot_SetHeldFlagA(slot->req.side);
    }
}

void ShotSalvo_Update(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotSalvoWork *work = task->work;
    ShotSalvoSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isNext = 0;
    s32 isAlive = 0;
    s32 isShown;
    s32 i;
    ShotRay *ray;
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
    if (Shot_TestBits(slot->req.side, 4)) {
        EftAim_GetDirOnce(slot, work->dir, work->path, slot->req.side);
        ray = ShotSalvo_FindRay(work);
        if (ray != NULL) {
            ShotRayParam param;

            param = (ShotRayParam){ slot, &group->fx, &work->nodes, work->path, work->dir, work->num, RAY_NUM, 2, 1, 0.0f, work->size, slot->state->speed };
            ray->task = ShotRay_Create(&param);
            work->num++;
        }
        ShotEvent_TellKeep(slot->req.side);
        if (work->flags & FLAG_TINT) {
            WarpRing_Add(slot->req.side, work->path, 0.6f, 10.0f, 50.0f, 15.0f, 0.3f);
            WarpRing_Add(slot->req.side, work->path, 0.3f, 10.0f, 30.0f, 20.0f, 0.4f);
            work->tint = 1.0f;
            work->tintTime = 15.0f;
        }
    }
    if (work->flags & FLAG_TINT) {
        s32 a = work->tint * 8.0f;
        s32 b = work->tint * 32.0f;
        s32 c = work->tint * 128.0f;

        DashBlur_SetColorMiddle(0, 0x80, 0x80, 0x80, (u8)a);
        DashBlur_SetColorRing(0, 0x80, 0x80, 0x80, (u8)b);
        DashBlur_SetColorEdge(0, 0x80, 0x80, 0x80, (u8)c);
        DashBlur_SetDir(0, work->dir, 0);
        if (work->tintTime <= 0.0f) {
            if (work->tint > 0.0f) {
                work->tint -= 0.1f;
                if (work->tint < 0.0f) {
                    work->tint = 0.0f;
                }
            }
        } else {
            work->tintTime -= 1.0f;
        }
    }
    for (i = 0; i < RAY_NUM; i++) {
        ray = &work->ray[i];
        if (ShotRay_IsReady(ray->task)) {
            isAlive = 1;
        } else {
            ray->task = NULL;
        }
    }
    if (Shot_TestBits(slot->req.side, 0x80)) {
        if (!(work->flags & SHOT_FLAG_HIT)) {
            work->flags |= SHOT_FLAG_ENDED;
        }
        work->flags |= SHOT_FLAG_OVER;
    }
    ShotFx_CheckEnd(&work->fx);
    ShotSalvo_UpdateFx(slot->req.side, task, &group->fx, 0);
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
        ShotSalvo_AddHit(task);
    }
}

void ShotSalvo_PostUpdate(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotSalvoWork *work = task->work;
    ShotSalvoSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (BtlScene_IsSideStopped(slot->req.side)) {
        return;
    }
    if ((u16)task->result & 1) {
        Vec3_Copy(work->pos, task->pos);
        ShotSalvo_UpdateFx(slot->req.side, task, &group->fx, 1);
        if (!(work->flags & FLAG_BLOCKED)) {
            work->flags |= FLAG_BLOCKED;
        }
    }
    if ((u16)task->result & 4) {
        work->flags |= SHOT_FLAG_OVER;
    }
}

void ShotSalvo_Reset(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotSalvoWork *work = task->work;
    ShotSalvoSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (!(work->flags & FLAG_RESET)) {
        work->flags |= FLAG_RESET;
        ShotSalvo_UpdateFx(slot->req.side, task, &group->fx, 0);
    }
    EftTask_End(task);
}

void ShotSalvo_Draw(EftTask *task) {
}

void ShotSalvoSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotSalvoSlotWork *group = task->work;

    Shot_Stub(sizeof(ShotSalvoSlotWork));
    memset(group, 0, sizeof(ShotSalvoSlotWork));
    ShotFx_Load(slot, &group->fx);
    EftTask_MakeGroup(task, 2, sizeof(ShotSalvoWork));
}

void ShotSalvoSlot_Term(EftTask *task) {
    ShotSalvoSlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
}

void ShotSalvoSlot_Update(EftTask *task) {
    ShotSalvoSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotSalvoSlot_Reset(EftTask *task) {
}
