#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "gfx/collision.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* The usual attack, a ball or a beam, that most kinds are: it is held at a point of the fighter and flies ahead. */

#define NODE_BACK 0x30 /* guess */

#define NODE_TARGET 0x11 /* guess */

#define FLAG_FIRED 0x10
#define FLAG_BLOCKED 0x20
#define FLAG_HAND 0x40
#define FLAG_STARTED 0x80
#define FLAG_RESET 0x100
#define FLAG_BACK 0x200 /* flies away from the point NODE_BACK */

typedef struct {
    ShotFxGroup fx;
} ShotMainSlotWork; /* 0x1E80 */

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
} ShotMainWork; /* 0xAB0 */

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

f32 Side_GetCharge(s32 side); /* how long the attack was held (guess) */
s32 EftAim_GetDirOnce(ShotSlot *slot, f32 *dir, f32 *pos, s32 side);
void EftAim_TurnTo(f32 *out, f32 *pos, f32 *dir, s32 side, f32 speed, f32 maxTurn);

void ShotMain_Init(EftTask *task, void *param);
void ShotMain_Term(EftTask *task);
void ShotMain_Update(EftTask *task);
void ShotMain_PostUpdate(EftTask *task);
void ShotMain_Reset(EftTask *task);
void ShotMain_Draw(EftTask *task);
void ShotMainSlot_Init(EftTask *task, void *param);
void ShotMainSlot_Term(EftTask *task);
void ShotMainSlot_Update(EftTask *task);
void ShotMainSlot_Reset(EftTask *task);

EftClass gShotMainSlotClass = { ShotMainSlot_Update, ShotMainSlot_Init, ShotMainSlot_Term, NULL, ShotMainSlot_Reset };
EftClass gShotMainClass = { ShotMain_Update, ShotMain_Init, ShotMain_Term, ShotMain_PostUpdate, ShotMain_Reset, ShotMain_Draw };

void ShotMain_AddHit(EftTask *task) {
    ShotMainWork *work = task->work;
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

void ShotMain_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group, u8 isBlast) {
    ShotMainWork *work = task->work;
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

void ShotMain_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = EftTask_GetOwner(task);
    ShotMainWork *work = task->work;
    ShotMainSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotMainWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->baseSize = state->size;
    work->size = state->size;
    work->hitSize = work->baseSize;
    switch (slot->def->kind) {
    case 0x3A:
    case 0x10B:
    case 0x10C:
    case 0x14F:
        work->flags |= FLAG_BACK;
        break;
    }
    ShotFx_Init(&group->fx, &work->fx);
}

void ShotMain_Term(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotMainWork *work = task->work;
    ShotMainSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotFx_Term(&group->fx, &work->fx);
    if (slot->def->unk4) {
        Shot_SetHeldFlagA(slot->req.side);
    }
}

void ShotMain_Update(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotMainWork *work = task->work;
    ShotMainSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isNext = 0;
    s32 isShown;
    VuVec pos;

    if (BtlScene_IsSideStopped(slot->req.side)) {
        return;
    }
    if (!slot->def->unk4) {
        ShotFx_TellFighter(slot->req.side, slot);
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
                if (work->flags & FLAG_BACK) {
                    Side_GetNodePos(slot->req.side, pos, NODE_BACK);
                    Vec3_Sub(work->dir, work->hold, pos);
                    Vec3_Normalize(work->dir, work->dir);
                }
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
            if (work->flags & FLAG_BACK) {
                Side_GetNodePos(slot->req.side, pos, NODE_BACK);
                Vec3_Sub(work->dir, work->hold, pos);
                Vec3_Normalize(work->dir, work->dir);
            }
            if (Shot_TestBits(slot->req.side, 0x40)) {
                work->handNode = work->nodes.line[5].at[0].node;
                Side_GetNodePos(slot->req.side, work->hand, work->handNode);
                work->flags |= FLAG_HAND;
            }
            if (Shot_TestBits(slot->req.side, 4)) {
                work->fireNode = work->nodes.line[1].at[0].node;
                work->flags |= FLAG_FIRED;
                Side_GetNodePos(slot->req.side, work->from, work->fireNode);
                Vec4_Copy(work->path, work->from);
                Vec4_Copy(work->pos, work->path);
                Side_GetNodePos(slot->req.side, work->prevPos, NODE_TARGET);
                EftAim_GetDirOnce(slot, work->dir, work->pos, slot->req.side);
                Vec3_Scale(work->move, work->dir, work->speed);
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
                    if (slot->state->unk10 > 0.0f) {
                        EftAim_TurnTo(work->dir, work->pos, work->dir, slot->req.side, work->speed, slot->state->unk10);
                        Vec3_Scale(work->move, work->dir, work->speed);
                    }
                    Vec3_Add(work->pos, work->pos, work->move);
                } else {
                    Vec3_Copy(work->pos, task->pos);
                }
            }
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
    if (Shot_TestBits(slot->req.side, 0x80)) {
        if (!(work->flags & SHOT_FLAG_HIT)) {
            work->flags |= SHOT_FLAG_ENDED;
        }
        work->flags |= SHOT_FLAG_OVER;
    }
    ShotFx_CheckEnd(&work->fx);
    ShotMain_UpdateFx(slot->req.side, task, &group->fx, 0);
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
        ShotMain_AddHit(task);
    }
}

void ShotMain_PostUpdate(EftTask *task) {
    ShotMainWork *work = task->work;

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
    if ((u16)task->result & 4) {
        work->flags |= SHOT_FLAG_OVER;
    }
}

void ShotMain_Reset(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotMainWork *work = task->work;
    ShotMainSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (!(work->flags & FLAG_RESET)) {
        work->flags |= FLAG_RESET;
        ShotMain_UpdateFx(slot->req.side, task, &group->fx, 0);
    }
    EftTask_End(task);
}

void ShotMain_Draw(EftTask *task) {
}

void ShotMainSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotMainSlotWork *group = task->work;

    Shot_Stub(sizeof(ShotMainSlotWork));
    memset(group, 0, sizeof(ShotMainSlotWork));
    ShotFx_Load(slot, &group->fx);
    EftTask_MakeGroup(task, 2, sizeof(ShotMainWork));
}

void ShotMainSlot_Term(EftTask *task) {
    ShotMainSlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
}

void ShotMainSlot_Update(EftTask *task) {
    ShotMainSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotMainSlot_Reset(EftTask *task) {
}
