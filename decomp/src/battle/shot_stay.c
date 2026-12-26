#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "gfx/collision.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* A kind of attack that stays at the fighter and points ahead of them. */

#define NODE_AHEAD 3 /* guess */

#define FLAG_FIRED 0x10
#define FLAG_BLOCKED 0x20
#define FLAG_HAND 0x40
#define FLAG_STARTED 0x80
#define FLAG_RESET 0x100

typedef struct {
    ShotFxGroup fx;
} ShotStaySlotWork; /* 0x1E80 */

typedef struct {
    s32 flags;
    s32 holdNode;
    s32 fireNode;
    s32 handNode;
    f32 speed; /* 0x10 */
    f32 baseSize;
    f32 size;
    f32 hitSize;
    f32 charge; /* 0x20 */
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
} ShotStayWork; /* 0xAB0 */

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

f32 Side_GetCharge(s32 side); /* how long the attack was held (guess) */

void ShotStay_Init(EftTask *task, void *param);
void ShotStay_Term(EftTask *task);
void ShotStay_Update(EftTask *task);
void ShotStay_PostUpdate(EftTask *task);
void ShotStay_Reset(EftTask *task);
void ShotStay_Draw(EftTask *task);
void ShotStaySlot_Init(EftTask *task, void *param);
void ShotStaySlot_Term(EftTask *task);
void ShotStaySlot_Update(EftTask *task);
void ShotStaySlot_Reset(EftTask *task);

EftClass gShotStaySlotClass = { ShotStaySlot_Update, ShotStaySlot_Init, ShotStaySlot_Term, NULL, ShotStaySlot_Reset };
EftClass gShotStayClass = { ShotStay_Update, ShotStay_Init, ShotStay_Term, ShotStay_PostUpdate, ShotStay_Reset, ShotStay_Draw };

void ShotStay_AddHit(EftTask *task) {
    ShotStayWork *work = task->work;
    Effect *effect = EftHit_GetNew();
    f32 radius = work->hitSize * ShotFx_GetHitScale(&work->fx);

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

/* isBlast: only the pictures that begin when it hits. */
void ShotStay_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group, u8 isBlast) {
    ShotStayWork *work = task->work;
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

void ShotStay_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = EftTask_GetOwner(task);
    ShotStayWork *work = task->work;
    ShotStaySlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotStayWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->baseSize = state->size;
    work->size = state->size;
    work->hitSize = work->baseSize;
    ShotFx_Init(&group->fx, &work->fx);
}

void ShotStay_Term(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotStayWork *work = task->work;
    ShotStaySlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotFx_Term(&group->fx, &work->fx);
    if (slot->def->unk4) {
        Shot_SetHeldFlagA(slot->req.side);
    }
}

void ShotStay_Update(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotStayWork *work = task->work;
    ShotStaySlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isNext = 0;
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
                work->holdNode = 0;
                Side_GetNodePos(slot->req.side, work->hold, 0);
                Side_GetNodePos(slot->req.side, pos, NODE_AHEAD);
                Vec3_Sub(work->dir, pos, work->hold);
                Vec3_Normalize(work->dir, work->dir);
                task->state = 1;
            }
            break;
        case 1:
            isNext = 1;
            break;
        case 2:
            work->charge = Side_GetCharge(slot->req.side);
            work->size = work->baseSize * (work->charge * 0.5f + 1.0f);
            Side_GetNodePos(slot->req.side, work->hold, work->holdNode);
            if (Shot_TestBits(slot->req.side, 0x40)) {
                work->handNode = work->nodes.line[5].at[0].node;
                Side_GetNodePos(slot->req.side, work->hand, work->handNode);
                work->flags |= FLAG_HAND;
            }
            if (Shot_TestBits(slot->req.side, 4)) {
                work->holdNode = 4;
                work->fireNode = work->nodes.line[1].at[0].node;
                work->flags |= FLAG_FIRED;
                Side_GetNodePos(slot->req.side, pos, NODE_AHEAD);
                Vec4_Copy(work->prevPos, pos);
                task->state = 3;
            }
            break;
        case 3:
            isNext = 1;
            break;
        case 4:
            Vec4_Copy(work->prevPos, work->pos);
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
    if (task->state != 0 && !(work->flags & SHOT_FLAG_OVER)) {
        Side_GetNodePos(slot->req.side, work->hold, work->holdNode);
        Side_GetNodePos(slot->req.side, pos, NODE_AHEAD);
        Vec4_Copy(work->pos, work->hold);
        Vec3_Sub(work->dir, pos, work->hold);
        Vec3_Normalize(work->dir, work->dir);
    }
    if (Shot_TestBits(slot->req.side, 0x80)) {
        if (!(work->flags & SHOT_FLAG_HIT)) {
            work->flags |= SHOT_FLAG_ENDED;
        }
        work->flags |= SHOT_FLAG_OVER;
    }
    ShotFx_CheckEnd(&work->fx);
    ShotStay_UpdateFx(slot->req.side, task, &group->fx, 0);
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
        ShotStay_AddHit(task);
    }
}

void ShotStay_PostUpdate(EftTask *task) {
    ShotStayWork *work = task->work;

    if (BtlScene_IsSideStopped(work->slot->req.side)) {
        return;
    }
    if ((u16)task->result & 1) {
        Vec3_Copy(work->pos, task->pos);
        if (!(work->flags & FLAG_BLOCKED)) {
            work->flags |= FLAG_BLOCKED;
        }
    } else {
        work->flags &= ~FLAG_BLOCKED;
    }
    if (task->hit & 3) {
        work->flags &= ~FLAG_FIRED;
    }
}

void ShotStay_Reset(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotStayWork *work = task->work;
    ShotStaySlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (!(work->flags & FLAG_RESET)) {
        work->flags |= FLAG_RESET;
        ShotStay_UpdateFx(slot->req.side, task, &group->fx, 0);
    }
    EftTask_End(task);
}

void ShotStay_Draw(EftTask *task) {
}

void ShotStaySlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotStaySlotWork *group = task->work;

    Shot_Stub(sizeof(ShotStaySlotWork));
    memset(group, 0, sizeof(ShotStaySlotWork));
    ShotFx_Load(slot, &group->fx);
    EftTask_MakeGroup(task, 2, sizeof(ShotStayWork));
}

void ShotStaySlot_Term(EftTask *task) {
    ShotStaySlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
}

void ShotStaySlot_Update(EftTask *task) {
    ShotStaySlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotStaySlot_Reset(EftTask *task) {
}
