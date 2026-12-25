#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "gfx/collision.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* A kind of attack that flies on its own and turns to the opponent, with the picture blurred behind it. */

#define BLUR_STEP 0.2f

#define FLAG_FIRED 0x10
#define FLAG_BLOCKED 0x20
#define FLAG_HAND 0x40
#define FLAG_STARTED 0x80
#define FLAG_RESET 0x100
#define FLAG_BLUR 0x200

typedef struct {
    ShotFxGroup fx;
} ShotBallSlotWork; /* 0x1E80 */

typedef struct {
    s32 flags;
    s32 holdNode;
    s32 fireNode;
    s32 handNode;
    f32 speed; /* 0x10 */
    f32 baseSize;
    f32 size;
    f32 charge;
    f32 blur; /* 0x20: 0 to 1 */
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
} ShotBallWork; /* 0xAB0 */

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

f32 Side_GetCharge(s32 side); /* how long the attack was held (guess) */

s32 EftAim_GetDirOnce(ShotSlot *slot, f32 *dir, f32 *pos, s32 side);
void EftAim_TurnTo(f32 *out, f32 *pos, f32 *dir, s32 side, f32 speed, f32 maxTurn);

void ShotBall_Init(EftTask *task, void *param);
void ShotBall_Term(EftTask *task);
void ShotBall_Update(EftTask *task);
void ShotBall_PostUpdate(EftTask *task);
void ShotBall_Reset(EftTask *task);
void ShotBall_Draw(EftTask *task);
void ShotBallSlot_Init(EftTask *task, void *param);
void ShotBallSlot_Term(EftTask *task);
void ShotBallSlot_Update(EftTask *task);
void ShotBallSlot_Reset(EftTask *task);

EftClass gShotBallSlotClass = { ShotBallSlot_Update, ShotBallSlot_Init, ShotBallSlot_Term, NULL, ShotBallSlot_Reset };
EftClass gShotBallClass = { ShotBall_Update, ShotBall_Init, ShotBall_Term, ShotBall_PostUpdate, ShotBall_Reset, ShotBall_Draw };

/* Tells the hit tests where the shot is. */
void ShotBall_AddHit(EftTask *task) {
    ShotBallWork *work = task->work;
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

void ShotBall_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group, u8 isBlast) {
    ShotBallWork *work = task->work;
    ShotSlot *slot = work->slot;
    ShotFxSort *sort;
    s32 what;
    s32 i;
    s32 j;

    work->nodes.flags |= 0x80;
    Side_GetNodePos(slot->req.side, work->nodes.line[3].at[0].pos.f, NODE_AIM);
    Side_GetNodePos(slot->req.side, work->nodes.line[3].at[1].pos.f, 0x2D);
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
                if (sort->part[j].start == 4) {
                    what |= 0x80;
                }
                ShotFx_UpdatePart(slot, group, &work->fx, &work->nodes, work->pos, work->dir, i, j, work->size, j, what);
            }
        }
    }
}

void ShotBall_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = EftTask_GetOwner(task);
    ShotBallWork *work = task->work;
    ShotBallSlotWork *group = owner->work;
    ShotState *state;
    VuVec pos;

    memset(work, 0, sizeof(ShotBallWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->baseSize = state->size;
    work->size = state->size;
    ShotFx_Init(&group->fx, &work->fx);
    Side_GetNodePos(work->slot->req.side, pos, NODE_FRONT);
    EftAim_GetDir(work->dir, pos, work->slot->req.side);
}

void ShotBall_Term(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotBallWork *work = task->work;
    ShotBallSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotFx_Term(&group->fx, &work->fx);
    if (slot->def->unk4) {
        Shot_SetHeldFlagA(slot->req.side);
    }
}

void ShotBall_Update(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotBallWork *work = task->work;
    ShotBallSlotWork *group = owner->work;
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
                Side_GetNodePos(slot->req.side, work->prevPos, NODE_FRONT);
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
    if (!(work->flags & FLAG_BLUR)) {
        if (Shot_TestBits(slot->req.side, 0x10)) {
            work->flags |= FLAG_BLUR;
        }
    }
    if (Shot_TestBits(slot->req.side, 2)) {
        work->flags &= ~FLAG_BLUR;
        work->blur = 0.0f;
    }
    if (work->flags & FLAG_BLUR) {
        work->blur += BLUR_STEP;
        if (work->blur > 1.0f) {
            work->blur = 1.0f;
        }
    }
    {
        s32 a = work->blur * 32.0f;
        s32 b = work->blur * 64.0f;
        s32 c = work->blur * 128.0f;

        DashBlur_SetColorMiddle(0, 0x80, 0x80, 0x80, (u8)a);
        DashBlur_SetColorRing(0, 0x80, 0x80, 0x80, (u8)b);
        DashBlur_SetColorEdge(0, 0x80, 0x80, 0x80, (u8)c);
    }
    DashBlur_SetDir(0, work->dir, 0);
    ShotFx_CheckEnd(&work->fx);
    ShotBall_UpdateFx(slot->req.side, task, &group->fx, 0);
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
        ShotBall_AddHit(task);
    }
}

void ShotBall_PostUpdate(EftTask *task) {
    ShotBallWork *work = task->work;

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

/* The scene starts anew: ends all that is to be seen. */
void ShotBall_Reset(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotBallWork *work = task->work;
    ShotBallSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (!(work->flags & FLAG_RESET)) {
        work->flags |= FLAG_RESET;
        ShotBall_UpdateFx(slot->req.side, task, &group->fx, 0);
    }
    EftTask_End(task);
}

void ShotBall_Draw(EftTask *task) {
}

void ShotBallSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotBallSlotWork *group = task->work;

    Shot_Stub(sizeof(ShotBallSlotWork));
    memset(group, 0, sizeof(ShotBallSlotWork));
    ShotFx_Load(slot, &group->fx);
    EftTask_MakeGroup(task, 2, sizeof(ShotBallWork));
}

void ShotBallSlot_Term(EftTask *task) {
    ShotBallSlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
}

void ShotBallSlot_Update(EftTask *task) {
    ShotBallSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotBallSlot_Reset(EftTask *task) {
}
