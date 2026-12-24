#include "include_asm.h"
#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "gfx/collision.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* A kind of attack that sticks to the opponent when it hits, and goes on there. */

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
} ShotStickSlotWork; /* 0x1E88 */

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
} ShotStickWork; /* 0xAB0 */

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

void func_001740C0(s32 side);
f32 func_00207EE8(s32 side); /* guess: height of the fighter's head */
s32 func_0020B3D0(s32 side); /* the other side */
s32 EftAim_GetDirOnce(ShotSlot *slot, f32 *dir, f32 *pos, s32 side);
void EftAim_TurnTo(f32 *out, f32 *pos, f32 *dir, s32 side, f32 speed, f32 maxTurn);

void ShotStick_Init(EftTask *task, void *param);
void ShotStick_Term(EftTask *task);
void ShotStick_Update(EftTask *task);
void ShotStick_PostUpdate(EftTask *task);
void ShotStick_Reset(EftTask *task);
void ShotStick_Draw(EftTask *task);
void ShotStickSlot_Init(EftTask *task, void *param);
void ShotStickSlot_Term(EftTask *task);
void ShotStickSlot_Update(EftTask *task);
void ShotStickSlot_Reset(EftTask *task);

EftClass gShotStickSlotClass = { ShotStickSlot_Update, ShotStickSlot_Init, ShotStickSlot_Term, NULL, ShotStickSlot_Reset };
EftClass gShotStickClass = { ShotStick_Update, ShotStick_Init, ShotStick_Term, ShotStick_PostUpdate, ShotStick_Reset, ShotStick_Draw };
/* Tells the hit tests where the shot is. */
void ShotStick_AddHit(EftTask *task) {
    ShotStickWork *work = task->work;
    Effect *effect = EftHit_GetNew();
    f32 radius = work->size * ShotFx_GetHitScale(&work->fx);
    ColSphere *cur;
    ColSphere *prev;

    *(EffectPath *)effect->unk10 = *(EffectPath *)work->path;
    effect->task = task;
    effect->data = (EffectData *)work->slot;
    cur = EftHitArena_AllocSphere();
    prev = EftHitArena_AllocSphere();
    func_00295D70(cur, work->pos, radius);
    func_00295D70(prev, work->prevPos, radius);
    EftHit_SetShapeSpheres(effect, cur, prev);
    EftHit_Add(effect);
}

#ifdef NON_MATCHING
void ShotStick_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group) {
    ShotStickWork *work = task->work;
    ShotSlot *slot = work->slot;
    s32 isStuck = 0;
    s32 isStuckOver = 0;
    s32 isOver;
    s32 isEnded;
    s32 what;
    s32 i;
    s32 j;
    VuVec pos;
    VuVec at;

    Vec4_Copy(at, work->pos);
    if (work->flags & FLAG_STUCK) {
        if (!(work->flags & FLAG_AT_OTHER)) {
            isOver = work->flags & SHOT_FLAG_OVER;
            work->flags |= FLAG_AT_OTHER;
        } else {
            func_00208DE8(work->other, pos, NODE_CENTER);
            Vec4_Copy(at, pos);
            isStuck = 1;
            isStuckOver = work->flags & FLAG_OVER;
            isOver = isStuckOver;
        }
    } else {
        isOver = work->flags & SHOT_FLAG_OVER;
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
#else
INCLUDE_ASM("asm/nonmatchings/battle/shot_stick", ShotStick_UpdateFx);
#endif

void ShotStick_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = func_001F3758(task);
    ShotStickWork *work = task->work;
    ShotStickSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotStickWork));
    work->slot = slot;
    state = slot->state;
    work->other = func_0020B3D0(slot->req.side);
    work->speed = state->speed;
    work->size = state->size;
    work->stuckSize = func_00207EE8(work->other) / STUCK_HEIGHT;
    if (work->stuckSize < STUCK_MIN) {
        work->stuckSize = STUCK_MIN;
    }
    ShotFx_Init(&group->fx, &work->fx);
}

void ShotStick_Term(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotStickWork *work = task->work;
    ShotStickSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotFx_Term(&group->fx, &work->fx);
    Shot_SetHeldFlagA(slot->req.side);
}

void ShotStick_Update(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotStickWork *work = task->work;
    ShotStickSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isNext = 0;
    s32 isShown;
    VuVec pos;

    if (func_001264F0(slot->req.side)) {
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
                func_00208DE8(slot->req.side, pos, work->holdNode);
                Vec4_Copy(work->hold, pos);
                EftAim_GetDir(work->dir, work->hold, slot->req.side);
                task->state = 1;
            }
            break;
        case 1:
            isNext = 1;
            break;
        case 2:
            func_00208DE8(slot->req.side, pos, work->holdNode);
            Vec4_Copy(work->hold, pos);
            if (Shot_TestBits(slot->req.side, 0x40)) {
                work->handNode = work->nodes.line[5].at[0].node;
                func_00208DE8(slot->req.side, pos, work->handNode);
                Vec4_Copy(work->hand, pos);
                work->flags |= FLAG_HAND;
            }
            if (Shot_TestBits(slot->req.side, 4)) {
                work->fireNode = work->nodes.line[1].at[0].node;
                work->flags |= FLAG_FIRED;
                func_00208DE8(slot->req.side, pos, work->fireNode);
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
                    if (slot->state->unk10 > 0.0f) {
                        EftAim_TurnTo(work->dir, work->pos, work->dir, slot->req.side, work->speed, slot->state->unk10);
                        Vec3_Scale(work->move, work->dir, work->speed);
                    }
                    Vec3_Add(work->pos, work->pos, work->move);
                }
            }
            func_00208DE8(slot->req.side, pos, work->fireNode);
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
    ShotStick_UpdateFx(slot->req.side, task, &group->fx);
    isShown = ShotFx_IsShown(&group->fx, &work->fx) != 0;
    if (isNext) {
        task->state++;
    }
    if (!isShown && (work->flags & SHOT_FLAG_FREE)) {
        func_001F3638(task);
    } else if (work->flags & FLAG_OVER) {
        work->flags |= SHOT_FLAG_FREE;
    } else if ((slot->def->flags & 1) && (work->flags & FLAG_FIRED)) {
        ShotFx_GrowHit(&group->fx, &work->fx);
        ShotStick_AddHit(task);
    }
}

void ShotStick_PostUpdate(EftTask *task) {
    ShotStickWork *work = task->work;
    ShotSlot *slot = work->slot;

    if (func_001264F0(slot->req.side)) {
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
        func_001740C0(slot->req.side);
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

void ShotStick_Reset(EftTask *task) {
    func_001F3638(task);
}

void ShotStick_Draw(EftTask *task) {
}

void ShotStickSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotStickSlotWork *group = task->work;

    Shot_Stub(sizeof(ShotStickSlotWork));
    memset(group, 0, sizeof(ShotStickSlotWork));
    ShotFx_Load(slot, &group->fx);
    func_001F3048(task, 2, sizeof(ShotStickWork));
}

void ShotStickSlot_Term(EftTask *task) {
    ShotStickSlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
}

void ShotStickSlot_Update(EftTask *task) {
    ShotStickSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotStickSlot_Reset(EftTask *task) {
}
