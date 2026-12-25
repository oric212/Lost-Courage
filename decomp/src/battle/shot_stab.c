#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "gfx/collision.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* Kind of attack 0xAA: like the one of shot_stick.c, but it can also hit as a beam. */

#define FLAG_FIRED 0x10
#define FLAG_BLOCKED 0x20
#define FLAG_HAND 0x40
#define FLAG_STARTED 0x80
#define FLAG_OVER 0x100
#define FLAG_STUCK 0x200
#define FLAG_AT_OTHER 0x800

#define STUCK_HEIGHT 19.35f /* of a fighter for whom the picture has its own size */
#define STUCK_MIN 0.7f

typedef struct {
    ShotFxGroup fx;
    u8 unk1E80[8];
} ShotStabSlotWork; /* 0x1E88 */

typedef struct {
    s32 flags;
    s32 unk4;
    s32 other; /* the side that is hit */
    s32 holdNode;
    s32 fireNode; /* 0x10 */
    s32 handNode;
    f32 speed;
    f32 size;
    f32 stuckSize; /* 0x20 */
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
} ShotStabWork; /* 0xAB0 */

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

void ShotEvent_TellHit(s32 side);
f32 Side_GetHeight(s32 side); /* guess: height of the fighter's head */
s32 Side_GetOther(s32 side); /* the other side */
s32 EftAim_GetDirOnce(ShotSlot *slot, f32 *dir, f32 *pos, s32 side);
void EftAim_TurnTo(f32 *out, f32 *pos, f32 *dir, s32 side, f32 speed, f32 maxTurn);

void ShotStab_AddHit(EftTask *task);
void ShotStab_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group);
void ShotStab_Init(EftTask *task, void *param);
void ShotStab_Term(EftTask *task);
void ShotStab_Update(EftTask *task);
void ShotStab_PostUpdate(EftTask *task);
void ShotStab_Reset(EftTask *task);
void ShotStab_Draw(EftTask *task);
void ShotStabSlot_Init(EftTask *task, void *param);
void ShotStabSlot_Term(EftTask *task);
void ShotStabSlot_Update(EftTask *task);
void ShotStabSlot_Reset(EftTask *task);

EftClass gShotStabSlotClass = { ShotStabSlot_Update, ShotStabSlot_Init, ShotStabSlot_Term, NULL, ShotStabSlot_Reset };
EftClass gShotStabClass = { ShotStab_Update, ShotStab_Init, ShotStab_Term, ShotStab_PostUpdate, ShotStab_Reset, ShotStab_Draw };

void ShotStab_AddHit(EftTask *task) {
    ShotStabWork *work = task->work;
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

void ShotStab_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group) {
    ShotStabWork *work = task->work;
    ShotSlot *slot = work->slot;
    s32 isStuck = 0;
    s32 isStuckOver = 0;
    s32 isOver;
    s32 isEnded;
    s32 what;
    s32 i;
    s32 j;
    VuVec at;

    Vec4_Copy(at, work->pos);
    if (!(work->flags & FLAG_STUCK)) {
        isOver = work->flags & SHOT_FLAG_OVER;
    } else if (!(work->flags & FLAG_AT_OTHER)) {
        isOver = work->flags & SHOT_FLAG_OVER;
        work->flags |= FLAG_AT_OTHER;
    } else {
        Side_GetNodePos(work->other, at, NODE_CENTER);
        isStuck = 1;
        isStuckOver = work->flags & FLAG_OVER;
        isOver = isStuckOver;
    }
    for (i = 0; i < SHOT_FX_SORT_NUM; i++) {
        ShotFxSort *sort = &group->sort[i];

        for (j = 0; j < sort->num; j++) {
            ShotFxPart *part = &sort->part[j];
            f32 size;

            isEnded = work->flags & SHOT_FLAG_ENDED;
            if (isStuck) {
                isOver = isStuckOver;
                if (part->end == 0 && part->rate > 0.0f) {
                    isOver = 0;
                    isEnded = 0;
                }
            }
            what = ShotFx_GetAction(side, group, &work->fx, i, j, isOver, isEnded);
            size = work->size;
            if (isStuck && part->kind == 2) {
                size = work->stuckSize;
            }
            if (what) {
                ShotFx_UpdatePart(slot, group, &work->fx, &work->nodes, at, work->dir, i, j, size, j, what);
            }
        }
    }
}

void ShotStab_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = EftTask_GetOwner(task);
    ShotStabWork *work = task->work;
    ShotStabSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotStabWork));
    work->slot = slot;
    state = slot->state;
    work->other = Side_GetOther(slot->req.side);
    work->speed = state->speed;
    work->size = state->size;
    work->stuckSize = Side_GetHeight(work->other) / STUCK_HEIGHT;
    if (work->stuckSize < STUCK_MIN) {
        work->stuckSize = STUCK_MIN;
    }
    ShotFx_Init(&group->fx, &work->fx);
}

void ShotStab_Term(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotStabWork *work = task->work;
    ShotStabSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotFx_Term(&group->fx, &work->fx);
    Shot_SetHeldFlagA(slot->req.side);
}

void ShotStab_Update(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotStabWork *work = task->work;
    ShotStabSlotWork *group = owner->work;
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
                work->flags |= FLAG_FIRED;
                Side_GetNodePos(slot->req.side, pos, work->fireNode);
                Vec4_Copy(work->from, pos);
                Vec4_Copy(work->path, work->from);
                Vec4_Copy(work->pos, work->path);
                Vec4_Copy(work->prevPos, work->pos);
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
                    if (work->slot->def->unk18 > 0.0f) {
                        EftAim_TurnTo(work->dir, work->pos, work->dir, slot->req.side, work->speed, work->slot->def->unk18);
                        Vec3_Scale(work->move, work->dir, work->speed);
                    }
                    Vec3_Add(work->pos, work->pos, work->move);
                }
            }
            Side_GetNodePos(slot->req.side, pos, work->fireNode);
            Vec4_Copy(work->from, pos);
            if (Shot_TestBits(slot->req.side, 8)) {
                work->flags |= FLAG_OVER | SHOT_FLAG_OVER | SHOT_FLAG_HIT;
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
        work->flags |= FLAG_OVER;
    }
    ShotFx_CheckEnd(&work->fx);
    ShotStab_UpdateFx(slot->req.side, task, &group->fx);
    isShown = ShotFx_IsShown(&group->fx, &work->fx) != 0;
    if (isNext) {
        task->state++;
    }
    if (!isShown && (work->flags & SHOT_FLAG_FREE)) {
        EftTask_End(task);
    } else if (work->flags & FLAG_OVER) {
        work->flags |= SHOT_FLAG_FREE;
    } else if ((slot->def->flags & 1) && (work->flags & FLAG_FIRED)) {
        ShotFx_GrowHit(&group->fx, &work->fx);
        ShotStab_AddHit(task);
    }
}

void ShotStab_PostUpdate(EftTask *task) {
    ShotStabWork *work = task->work;
    ShotSlot *slot = work->slot;

    if (BtlScene_IsSideStopped(slot->req.side)) {
        return;
    }
    work->flags &= ~FLAG_BLOCKED;
    if ((u16)task->result & 1) {
        Vec3_Copy(work->pos, task->pos);
        work->unk4 &= ~8;
        work->flags |= FLAG_BLOCKED;
    }
    if (task->hit & 1) {
        if (task->hit & 2) {
            goto over;
        }
        ShotEvent_TellHit(slot->req.side);
        work->flags &= ~FLAG_FIRED;
        work->flags |= FLAG_STUCK;
    } else {
        if (!(task->hit & 2)) {
            if (!(task->hit & 4)) {
                goto next;
            }
        }
    over:
        work->flags |= FLAG_OVER;
        work->flags &= ~FLAG_FIRED;
    }
next:
    if ((u16)task->result & 4) {
        work->flags |= SHOT_FLAG_OVER;
        work->unk4 &= ~8;
        work->flags &= ~FLAG_FIRED;
    }
}

void ShotStab_Reset(EftTask *task) {
    EftTask_End(task);
}

void ShotStab_Draw(EftTask *task) {
}

void ShotStabSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotStabSlotWork *group = task->work;

    Shot_Stub(sizeof(ShotStabSlotWork));
    memset(group, 0, sizeof(ShotStabSlotWork));
    ShotFx_Load(slot, &group->fx);
    EftTask_MakeGroup(task, 3, sizeof(ShotStabWork));
}

void ShotStabSlot_Term(EftTask *task) {
    ShotStabSlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
}

void ShotStabSlot_Update(EftTask *task) {
    ShotStabSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotStabSlot_Reset(EftTask *task) {
}
