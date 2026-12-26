#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "gfx/collision.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* Kind of attack 0x150: when it hits it grows, and goes on at the opponent where the fighter's hand moves. */

#define NODE_BASE 0 /* guess */
#define NODE_TARGET 0x11 /* guess */
#define NODE_GRIP 0x34 /* guess */

#define FLAG_FIRED 0x10
#define FLAG_BLOCKED 0x20
#define FLAG_HAND 0x40
#define FLAG_STARTED 0x80
#define FLAG_RESET 0x100
#define FLAG_STUCK 0x200
#define FLAG_STUCK_HIT 0x400

#define STUCK_HEIGHT 19.35f /* of a fighter for whom the picture has its own size */
#define STUCK_MIN 0.7f
#define STUCK_GROW 3.0f

typedef struct {
    ShotFxGroup fx;
} ShotGrabSlotWork; /* 0x1E80 */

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
    VuVec from; /* 0x50 */
    VuVec hand;
    VuVec at; /* 0x70: at the opponent, after the hit */
    VuVec prevAt;
    VuVec path; /* 0x90 */
    VuVec pos;
    VuVec prevPos; /* 0xB0 */
    VuVec move;
    ShotSlot *slot; /* 0xD0 */
    ShotFx fx;
    ShotNodes nodes; /* 0x880 */
} ShotGrabWork; /* 0xAD0 */

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

void ShotEvent_TellHit(s32 side);
f32 Side_GetHeight(s32 side); /* guess: height of the fighter's head */
f32 Side_GetCharge(s32 side);
s32 Side_GetOther(s32 side); /* the other side */
s32 EftAim_GetDirOnce(ShotSlot *slot, f32 *dir, f32 *pos, s32 side);
void EftAim_TurnTo(f32 *out, f32 *pos, f32 *dir, s32 side, f32 speed, f32 maxTurn);

void ShotGrab_AddHit(EftTask *task);
void ShotGrab_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group, u8 isBlast);
void ShotGrab_Init(EftTask *task, void *param);
void ShotGrab_Term(EftTask *task);
void ShotGrab_Update(EftTask *task);
void ShotGrab_PostUpdate(EftTask *task);
void ShotGrab_Reset(EftTask *task);
void ShotGrab_Draw(EftTask *task);
void ShotGrabSlot_Init(EftTask *task, void *param);
void ShotGrabSlot_Term(EftTask *task);
void ShotGrabSlot_Update(EftTask *task);
void ShotGrabSlot_Reset(EftTask *task);

EftClass gShotGrabSlotClass = { ShotGrabSlot_Update, ShotGrabSlot_Init, ShotGrabSlot_Term, NULL, ShotGrabSlot_Reset };
EftClass gShotGrabClass = { ShotGrab_Update, ShotGrab_Init, ShotGrab_Term, ShotGrab_PostUpdate, ShotGrab_Reset, ShotGrab_Draw };

void ShotGrab_AddHit(EftTask *task) {
    ShotGrabWork *work = task->work;
    Effect *effect = EftHit_GetNew();
    f32 radius = work->hitSize * ShotFx_GetHitScale(&work->fx);
    ColSphere *cur;
    ColSphere *prev;

    *(EffectPath *)effect->from = *(EffectPath *)work->path;
    effect->task = task;
    effect->data = (EffectData *)work->slot;
    if (work->flags & FLAG_STUCK) {
        effect->flags |= 0x40;
        if (work->flags & FLAG_STUCK_HIT) {
            effect->flags |= 0x10;
        }
    }
    cur = EftHitArena_AllocSphere();
    prev = EftHitArena_AllocSphere();
    ColSphere_Set(cur, work->pos, radius);
    ColSphere_Set(prev, work->prevPos, radius);
    EftHit_SetShapeSpheres(effect, cur, prev);
    EftHit_Add(effect);
}

void ShotGrab_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group, u8 isBlast) {
    ShotGrabWork *work = task->work;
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

void ShotGrab_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = EftTask_GetOwner(task);
    ShotGrabWork *work = task->work;
    ShotGrabSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotGrabWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->baseSize = state->size;
    work->size = state->size;
    work->hitSize = state->size;
    ShotFx_Init(&group->fx, &work->fx);
}

void ShotGrab_Term(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotGrabWork *work = task->work;
    ShotGrabSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotFx_Term(&group->fx, &work->fx);
    if (slot->def->unk4) {
        Shot_SetHeldFlagA(slot->req.side);
    }
}

void ShotGrab_Update(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotGrabWork *work = task->work;
    ShotGrabSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isNext = 0;
    s32 isShown;
    VuVec pos;

    if (BtlScene_IsSideStopped(slot->req.side)) {
        return;
    }
    ShotNodes_Update(slot, &work->nodes);
    if (work->flags & FLAG_STUCK) {
        if (Shot_TestBits(slot->req.side, 0x10)) {
            work->flags |= FLAG_STUCK_HIT;
        }
        if (Shot_TestBits(slot->req.side, 0x20)) {
            work->flags |= SHOT_FLAG_OVER;
        }
        if (!(work->flags & SHOT_FLAG_OVER)) {
            s32 other = Side_GetOther(slot->req.side);
            f32 scale = Side_GetHeight(other) / STUCK_HEIGHT;
            VuVec origin;
            VuVec center;

            if (scale < STUCK_MIN) {
                scale = STUCK_MIN;
            }
            Side_GetNodePos(other, center, NODE_BASE);
            Side_GetNodePos(slot->req.side, work->at, NODE_GRIP);
            Side_GetNodePos(slot->req.side, origin, NODE_BASE);
            Vec3_Sub(work->at, work->at, origin);
            Vec3_Scale(work->at, work->at, scale * 1.5f);
            Vec4_Copy(work->prevAt, work->at);
            Vec3_Add(work->at, work->at, center);
        } else {
            VuVec diff;

            Vec3_Sub(diff, work->at, work->prevAt);
            Vec4_Copy(work->prevAt, work->at);
            Vec3_Add(work->at, work->at, diff);
        }
    }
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
                work->flags |= FLAG_FIRED;
                Side_GetNodePos(slot->req.side, pos, work->fireNode);
                Vec4_Copy(work->from, pos);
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
            if (!(work->flags & FLAG_STUCK)) {
                if (!(work->slot->def->flags & 2) && !(work->flags & FLAG_BLOCKED)) {
                    if (slot->state->unk10 > 0.0f) {
                        EftAim_TurnTo(work->dir, work->pos, work->dir, slot->req.side, work->speed, slot->state->unk10);
                        Vec3_Scale(work->move, work->dir, work->speed);
                    }
                    Vec3_Add(work->pos, work->pos, work->move);
                }
            } else {
                Vec4_Copy(work->pos, work->at);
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
    ShotFx_CheckEnd(&work->fx);
    ShotGrab_UpdateFx(slot->req.side, task, &group->fx, 0);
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
        ShotGrab_AddHit(task);
    }
}

void ShotGrab_PostUpdate(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotGrabWork *work = task->work;
    ShotGrabSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (BtlScene_IsSideStopped(slot->req.side) || (work->flags & FLAG_STUCK)) {
        return;
    }
    if ((u16)task->result & 1) {
        Vec3_Copy(work->pos, task->pos);
        ShotGrab_UpdateFx(slot->req.side, task, &group->fx, 1);
        if (!(work->flags & FLAG_BLOCKED)) {
            work->flags |= FLAG_BLOCKED;
        }
    }
    if (task->hit & 1) {
        if (task->hit & 2) {
            goto over;
        }
        if (!(work->flags & FLAG_STUCK)) {
            ShotEvent_TellHit(slot->req.side);
            work->flags |= FLAG_STUCK;
            work->hitSize *= STUCK_GROW;
        }
    } else {
        if (!(task->hit & 2)) {
            if (!(task->hit & 4)) {
                return;
            }
        }
    over:
        work->flags |= SHOT_FLAG_OVER;
        work->flags &= ~FLAG_FIRED;
    }
}

void ShotGrab_Reset(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotGrabWork *work = task->work;
    ShotGrabSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (!(work->flags & FLAG_RESET)) {
        work->flags |= FLAG_RESET;
        ShotGrab_UpdateFx(slot->req.side, task, &group->fx, 0);
    }
    EftTask_End(task);
}

void ShotGrab_Draw(EftTask *task) {
}

void ShotGrabSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotGrabSlotWork *group = task->work;

    Shot_Stub(sizeof(ShotGrabSlotWork));
    memset(group, 0, sizeof(ShotGrabSlotWork));
    ShotFx_Load(slot, &group->fx);
    EftTask_MakeGroup(task, 3, sizeof(ShotGrabWork));
}

void ShotGrabSlot_Term(EftTask *task) {
    ShotGrabSlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
}

void ShotGrabSlot_Update(EftTask *task) {
    ShotGrabSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotGrabSlot_Reset(EftTask *task) {
}
