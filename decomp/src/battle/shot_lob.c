#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "gfx/collision.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/* A kind of attack that is thrown and falls. */

#define LOB_SPEED 3.5f
#define LOB_ANGLE 0.43633227f /* 25 degrees up */
#define LOB_FALL 0.4f /* in each picture */
#define NODE_LOB 0x2F

#define FLAG_FIRED 0x10
#define FLAG_BLOCKED 0x20
#define FLAG_HAND 0x40
#define FLAG_STARTED 0x80
#define FLAG_RESET 0x100

typedef struct {
    ShotFxGroup fx;
} ShotLobSlotWork; /* 0x1E80 */

typedef struct {
    s32 flags;
    s32 holdNode;
    s32 fireNode;
    s32 handNode;
    f32 speed; /* 0x10 */
    f32 baseSize;
    f32 size;
    f32 charge;
    VuVec unk20;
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
} ShotLobWork; /* 0xAB0 */

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

f32 Side_GetCharge(s32 side); /* how long the attack was held (guess) */
f32 asinf(f32 x); /* arc sine (guess) */
void EftAim_TurnTo(f32 *out, f32 *pos, f32 *dir, s32 side, f32 speed, f32 maxTurn);

void ShotLob_Init(EftTask *task, void *param);
void ShotLob_Term(EftTask *task);
void ShotLob_Update(EftTask *task);
void ShotLob_PostUpdate(EftTask *task);
void ShotLob_Reset(EftTask *task);
void ShotLob_Draw(EftTask *task);
void ShotLobSlot_Init(EftTask *task, void *param);
void ShotLobSlot_Term(EftTask *task);
void ShotLobSlot_Update(EftTask *task);
void ShotLobSlot_Reset(EftTask *task);

EftClass gShotLobSlotClass = { ShotLobSlot_Update, ShotLobSlot_Init, ShotLobSlot_Term, NULL, ShotLobSlot_Reset };
EftClass gShotLobClass = { ShotLob_Update, ShotLob_Init, ShotLob_Term, ShotLob_PostUpdate, ShotLob_Reset, ShotLob_Draw };
/* Tells the hit tests where the shot is. */
void ShotLob_AddHit(EftTask *task) {
    ShotLobWork *work = task->work;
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
void ShotLob_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group, u8 isBlast) {
    ShotLobWork *work = task->work;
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
void ShotLob_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = EftTask_GetOwner(task);
    ShotLobWork *work = task->work;
    ShotLobSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotLobWork));
    work->slot = slot;
    state = slot->state;
    work->speed = LOB_SPEED;
    work->baseSize = state->size;
    work->size = state->size;
    work->dir[0] = 0.0f;
    work->dir[1] = -sinf(Mathf_WrapAngle(LOB_ANGLE));
    work->dir[2] = cosf(Mathf_WrapAngle(LOB_ANGLE));
    work->dir[3] = 1.0f;
    ShotFx_Init(&group->fx, &work->fx);
}

void ShotLob_Term(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotLobWork *work = task->work;
    ShotLobSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotFx_Term(&group->fx, &work->fx);
    if (slot->def->unk4) {
        Shot_SetHeldFlagA(slot->req.side);
    }
}
void ShotLob_Update(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotLobWork *work = task->work;
    ShotLobSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isNext = 0;
    s32 isShown;
    VuVec pos;
    VuVec dir = { 0 };
    VuMtx m = { { 0 } };
    f32 pitch;
    f32 yaw;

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
                work->nodes.line[0].at[0].node = NODE_LOB;
                work->holdNode = NODE_LOB;
                Side_GetNodePos(slot->req.side, pos, work->holdNode);
                Vec4_Copy(work->hold, pos);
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
                work->nodes.line[1].at[0].node = NODE_LOB;
                ShotFx_TellFighter(slot->req.side, slot);
                work->fireNode = work->nodes.line[1].at[0].node;
                work->flags |= FLAG_FIRED;
                Side_GetNodePos(slot->req.side, pos, work->fireNode);
                Vec4_Copy(work->from, pos);
                Vec4_Copy(work->path, work->from);
                Vec4_Copy(work->pos, work->path);
                Side_GetNodePos(slot->req.side, work->prevPos, NODE_FRONT);
                EftAim_GetDir(dir, work->pos, slot->req.side);
                Mtx_StoreIdentity(m);
                pitch = Mathf_WrapAngle(asinf(-dir[1]));
                yaw = Mathf_WrapAngle(atan2f(dir[0], dir[2]));
                Mtx_RotateX(m, m, pitch);
                Mtx_RotateY(m, m, yaw);
                Mtx_MulVec4(work->dir, m, work->dir);
                Vec3_Scale(work->move, work->dir, work->speed);
                task->state = 3;
            }
            break;
        case 3:
            isNext = 1;
            Vec4_Set(work->dir, 0.0f, 0.0f, 1.0f, 1.0f);
            break;
        case 4:
            Vec4_Copy(work->prevPos, work->pos);
            if (!(work->slot->def->flags & 2)) {
                if (!(work->flags & FLAG_BLOCKED)) {
                    if (work->slot->def->unk18 > 0.0f) {
                        EftAim_TurnTo(work->dir, work->pos, work->dir, slot->req.side, work->speed,
                                      work->slot->def->unk18);
                        Vec3_Scale(work->move, work->dir, work->speed);
                    }
                    work->move[1] += LOB_FALL;
                    Vec3_Add(work->pos, work->pos, work->move);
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
    ShotFx_CheckEnd(&work->fx);
    ShotLob_UpdateFx(slot->req.side, task, &group->fx, 0);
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
        ShotLob_AddHit(task);
    }
}

void ShotLob_PostUpdate(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotLobWork *work = task->work;
    ShotLobSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (BtlScene_IsSideStopped(slot->req.side)) {
        return;
    }
    if ((u16)task->result & 1) {
        Vec3_Copy(work->pos, task->pos);
        ShotLob_UpdateFx(slot->req.side, task, &group->fx, 1);
        if (!(work->flags & FLAG_BLOCKED)) {
            work->flags |= FLAG_BLOCKED;
        }
    }
    if ((u16)task->result & 4) {
        work->flags |= SHOT_FLAG_OVER;
    }
}
/* The scene starts anew: ends all that is to be seen. */
void ShotLob_Reset(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotLobWork *work = task->work;
    ShotLobSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (!(work->flags & FLAG_RESET)) {
        work->flags |= FLAG_RESET;
        ShotLob_UpdateFx(slot->req.side, task, &group->fx, 0);
    }
    EftTask_End(task);
}
void ShotLob_Draw(EftTask *task) {
}
void ShotLobSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotLobSlotWork *group = task->work;

    Shot_Stub(sizeof(ShotLobSlotWork));
    memset(group, 0, sizeof(ShotLobSlotWork));
    ShotFx_Load(slot, &group->fx);
    EftTask_MakeGroup(task, 3, sizeof(ShotLobWork));
}

void ShotLobSlot_Term(EftTask *task) {
    ShotLobSlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
}

void ShotLobSlot_Update(EftTask *task) {
    ShotLobSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotLobSlot_Reset(EftTask *task) {
}
