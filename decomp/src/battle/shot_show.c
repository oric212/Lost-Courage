#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "gfx/collision.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* A kind of attack that is only to be seen: it flies the way the arm points and hits nothing. */

#define NODE_TARGET 0x11 /* guess */

#define FLAG_FIRED 0x10
#define FLAG_BLOCKED 0x20
#define FLAG_HAND 0x40
#define FLAG_STARTED 0x80
#define FLAG_RESET 0x100

typedef struct {
    ShotFxGroup fx;
} ShotShowSlotWork; /* 0x1E80 */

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
} ShotShowWork; /* 0xAB0 */

f32 Side_GetCharge(s32 side); /* how long the attack was held (guess) */

void ShotShow_Init(EftTask *task, void *param);
void ShotShow_Term(EftTask *task);
void ShotShow_Update(EftTask *task);
void ShotShow_PostUpdate(EftTask *task);
void ShotShow_Reset(EftTask *task);
void ShotShow_Draw(EftTask *task);
void ShotShowSlot_Init(EftTask *task, void *param);
void ShotShowSlot_Term(EftTask *task);
void ShotShowSlot_Update(EftTask *task);
void ShotShowSlot_Reset(EftTask *task);

EftClass gShotShowSlotClass = { ShotShowSlot_Update, ShotShowSlot_Init, ShotShowSlot_Term, NULL, ShotShowSlot_Reset };
EftClass gShotShowClass = { ShotShow_Update, ShotShow_Init, ShotShow_Term, ShotShow_PostUpdate, ShotShow_Reset, ShotShow_Draw };

void ShotShow_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group, u8 isBlast) {
    ShotShowWork *work = task->work;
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

void ShotShow_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = EftTask_GetOwner(task);
    ShotShowWork *work = task->work;
    ShotShowSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotShowWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->baseSize = state->size;
    work->size = state->size;
    work->hitSize = work->baseSize;
    ShotFx_Init(&group->fx, &work->fx);
}

void ShotShow_Term(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotShowWork *work = task->work;
    ShotShowSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotFx_Term(&group->fx, &work->fx);
    if (slot->def->unk4) {
        Shot_SetHeldFlagA(slot->req.side);
    }
}

void ShotShow_Update(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotShowWork *work = task->work;
    ShotShowSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isNext = 0;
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
            work->size = work->baseSize * (work->charge * 0.5f + 1.0f);
            Side_GetNodePos(slot->req.side, work->hold, work->holdNode);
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
                {
                    VuVec to = { 0.0f, 0.0f, 0.0f, 1.0f };
                    VuVec at = { 0.0f, 0.0f, 0.0f, 1.0f };

                    Side_GetNodePos(slot->req.side, to, 0x15);
                    Side_GetNodePos(slot->req.side, at, 0x14);
                    Vec3_Sub(work->dir, to, at);
                }
                Vec3_Normalize(work->dir, work->dir);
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
    ShotShow_UpdateFx(slot->req.side, task, &group->fx, 0);
    isShown = ShotFx_IsShown(&group->fx, &work->fx) != 0;
    if (isNext) {
        task->state++;
    }
    if (!isShown && (work->flags & SHOT_FLAG_FREE)) {
        EftTask_End(task);
    } else if (work->flags & SHOT_FLAG_OVER) {
        work->flags |= SHOT_FLAG_FREE;
    }
}

void ShotShow_PostUpdate(EftTask *task) {
    ShotShowWork *work = task->work;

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

void ShotShow_Reset(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotShowWork *work = task->work;
    ShotShowSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (!(work->flags & FLAG_RESET)) {
        work->flags |= FLAG_RESET;
        ShotShow_UpdateFx(slot->req.side, task, &group->fx, 0);
    }
    EftTask_End(task);
}

void ShotShow_Draw(EftTask *task) {
}

void ShotShowSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotShowSlotWork *group = task->work;

    Shot_Stub(sizeof(ShotShowSlotWork));
    memset(group, 0, sizeof(ShotShowSlotWork));
    ShotFx_Load(slot, &group->fx);
    EftTask_MakeGroup(task, 2, sizeof(ShotShowWork));
}

void ShotShowSlot_Term(EftTask *task) {
    ShotShowSlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
}

void ShotShowSlot_Update(EftTask *task) {
    ShotShowSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotShowSlot_Reset(EftTask *task) {
}
