#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "gfx/collision.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* Kind of attack 0x65: a thing is taken in the hand and, when it has hit, stays in the opponent's (guess). */

#define NODE_HOLD 0x1F /* guess */
#define NODE_TARGET 0x11 /* guess */
#define NODE_FROM 0x15 /* guess */

#define FLAG_FIRED 0x10
#define FLAG_BLOCKED 0x20
#define FLAG_HAND 0x40
#define FLAG_STARTED 0x80
#define FLAG_RESET 0x100

#define FLAG_TOLD 0x200
#define FLAG_LOOSE 0x400

#define MODEL_SHOWN 1
#define MODEL_ENDED 4
#define MODEL_USED 8
#define MODEL_AGAIN 0x10

typedef struct {
    s64 unk0[6];
} ModelBuf;

typedef struct {
    ShotFxGroup fx;
    struct {
        void *file; /* 0x1E80 */
        f32 side[2]; /* where it is on the point: in the fighter's hand, in the opponent's */
        f32 ahead[2];
        f32 scale;
    } model;
} ShotHandSlotWork; /* 0x1E98 */

typedef struct {
    s32 flags;
    s32 modelFlags;
    void *model;
    s32 holdNode;
    s32 fireNode; /* 0x10 */
    s32 handNode;
    f32 speed;
    f32 baseSize;
    f32 size; /* 0x20 */
    f32 hitSize;
    f32 charge;
    VuMtx modelMtx; /* 0x30 */
    VuVec modelPos;
    VuVec modelAngle;
    VuVec unk90;
    VuVec dir; /* 0xA0 */
    VuVec hold;
    VuVec from;
    VuVec hand;
    VuVec path;
    VuVec pos;
    VuVec prevPos;
    VuVec move;
    ShotSlot *slot; /* 0x120 */
    ShotFx fx;
    ShotNodes nodes; /* 0x8D0 */
    ModelBuf buf; /* 0xB20 */
} ShotHandWork; /* 0xB50 */

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

f32 Side_GetCharge(s32 side); /* how long the attack was held (guess) */
s32 Side_HasBlastHit(s32 side);
s32 Side_GetOther(s32 side); /* the other side */
void ShotEvent_TellHit(s32 side);
void *EftObj_Create(ModelBuf *buf, void *file);
void EftObj_Delete(void *model);
void EftObj_Show(void *model, s32 isShown);
void EftObj_SetFlag10(void *model, s32 arg1);
void EftObj_SetMtx(void *model, VuMtx mtx);

void ShotHand_Init(EftTask *task, void *param);
void ShotHand_Term(EftTask *task);
void ShotHand_Update(EftTask *task);
void ShotHand_PostUpdate(EftTask *task);
void ShotHand_Reset(EftTask *task);
void ShotHand_Draw(EftTask *task);
void ShotHandSlot_Init(EftTask *task, void *param);
void ShotHandSlot_Term(EftTask *task);
void ShotHandSlot_Update(EftTask *task);
void ShotHandSlot_Reset(EftTask *task);
void ShotHandSlot_Draw(EftTask *task);

EftClass gShotHandSlotClass = { ShotHandSlot_Update, ShotHandSlot_Init, ShotHandSlot_Term, NULL, ShotHandSlot_Reset, ShotHandSlot_Draw };
EftClass gShotHandClass = { ShotHand_Update, ShotHand_Init, ShotHand_Term, ShotHand_PostUpdate, ShotHand_Reset, ShotHand_Draw };

void ShotHand_SetModel(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotHandWork *work = task->work;
    ShotHandSlotWork *group = owner->work;

    work->model = EftObj_Create(&work->buf, group->model.file);
    EftObj_Show(work->model, 0);
    EftObj_SetFlag10(work->model, 0);
}

/* Shows the model and puts it on the hand that holds it. */
void ShotHand_UpdateModel(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotHandWork *work = task->work;
    ShotHandSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isOther = 0;
    VuMtx m = { { 0.0f } };
    VuVec side;
    VuVec up;
    VuVec ahead;
    VuVec from;
    VuVec to;
    VuVec scale;
    s32 who = slot->req.side;

    if (Shot_TestBits(who, 0x40)) {
        if (work->modelFlags & MODEL_USED) {
            work->modelFlags |= MODEL_AGAIN;
        }
    }
    if (Shot_TestBits(slot->req.side, 0x40)) {
        EftObj_Show(work->model, 1);
        work->modelFlags |= MODEL_SHOWN | MODEL_USED;
    }
    if (work->flags & (SHOT_FLAG_OVER | SHOT_FLAG_ENDED)) {
        EftObj_Show(work->model, 0);
        work->modelFlags |= MODEL_ENDED;
    }
    if (work->modelFlags & MODEL_USED) {
        isOther = 0;
        who = slot->req.side;
        Side_GetNodePos(who, work->modelPos, NODE_HOLD);
    }
    if (work->flags & FLAG_TOLD) {
        if (work->modelFlags & MODEL_AGAIN) {
            isOther = 1;
            who = Side_GetOther(slot->req.side);
            Side_GetNodePos(Side_GetOther(slot->req.side), work->modelPos, NODE_HOLD);
        }
    }
    Vec4_Set(up, 0.0f, -1.0f, 0.0f, 1.0f);
    Vec4_Set(scale, 1.0f, 1.0f, 1.0f, 1.0f);
    Side_GetNodePos(who, from, NODE_FROM);
    Side_GetNodePos(who, to, 0x19);
    Vec3_Sub(ahead, to, from);
    Side_GetNodePos(who, to, NODE_HOLD);
    Vec3_Sub(side, to, from);
    Vec3_Cross(up, ahead, side);
    Vec3_Cross(side, ahead, up);
    Vec3_Normalize(side, side);
    Vec3_Normalize(up, up);
    Vec3_Normalize(ahead, ahead);
    Vec3_Copy(m[0], side);
    Vec3_Copy(m[1], up);
    Vec3_Copy(m[2], ahead);
    Mtx_AxisZToEuler(work->modelAngle, m);
    Mtx_StoreIdentity(work->modelMtx);
    Mtx_RotateZXY(work->modelMtx, work->modelMtx, work->modelAngle);
    Mtx_ScaleDiag(work->modelMtx, work->modelMtx, scale);
    Vec3_Scale(from, side, group->model.side[isOther]);
    Vec3_Scale(to, ahead, group->model.ahead[isOther]);
    Mtx_Translate(work->modelMtx, work->modelMtx, from);
    Mtx_Translate(work->modelMtx, work->modelMtx, to);
    Mtx_Translate(work->modelMtx, work->modelMtx, work->modelPos);
    EftObj_SetMtx(work->model, work->modelMtx);
}

void ShotHand_FreeModel(EftTask *task) {
    ShotHandWork *work = task->work;

    EftObj_Delete(work->model);
}

void ShotHand_AddHit(EftTask *task) {
    ShotHandWork *work = task->work;
    Effect *effect = EftHit_GetNew();
    f32 radius = work->hitSize * ShotFx_GetHitScale(&work->fx);

    *(EffectPath *)effect->from = *(EffectPath *)work->path;
    effect->task = task;
    effect->data = (EffectData *)work->slot;
    effect->flags |= 0x4A;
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

void ShotHand_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group, u8 isBlast) {
    ShotHandWork *work = task->work;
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

void ShotHand_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = EftTask_GetOwner(task);
    ShotHandWork *work = task->work;
    ShotHandSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotHandWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->baseSize = state->size;
    work->size = state->size;
    work->hitSize = work->baseSize;
    ShotHand_SetModel(task);
    ShotFx_Init(&group->fx, &work->fx);
}

void ShotHand_Term(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotHandWork *work = task->work;
    ShotHandSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotHand_FreeModel(task);
    ShotFx_Term(&group->fx, &work->fx);
    if (slot->def->unk4) {
        Shot_SetHeldFlagA(slot->req.side);
    }
}

void ShotHand_Update(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotHandWork *work = task->work;
    ShotHandSlotWork *group = owner->work;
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
                work->fireNode = NODE_FROM;
                work->flags |= FLAG_FIRED;
                Side_GetNodePos(slot->req.side, work->from, work->fireNode);
                Vec4_Copy(work->path, work->from);
                Vec4_Copy(work->pos, work->path);
                Side_GetNodePos(slot->req.side, work->prevPos, NODE_TARGET);
                EftAim_GetDir(work->dir, work->pos, slot->req.side);
                Vec3_Scale(work->move, work->dir, work->speed);
                task->state = 3;
            }
            break;
        case 3:
            isNext = 1;
            break;
        case 4:
            if (Shot_TestBits(slot->req.side, 0x20)) {
                work->flags |= FLAG_LOOSE;
            }
            if (!(work->flags & FLAG_LOOSE)) {
                Vec4_Copy(work->prevPos, work->pos);
                Vec4_Copy(work->pos, work->modelPos);
            }
            if (Side_HasBlastHit(slot->req.side) && !(work->flags & FLAG_TOLD)) {
                ShotEvent_TellHit(slot->req.side);
                work->flags |= FLAG_TOLD;
            }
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
    ShotHand_UpdateModel(task);
    ShotFx_CheckEnd(&work->fx);
    ShotHand_UpdateFx(slot->req.side, task, &group->fx, 0);
    if (Shot_TestBits(slot->req.side, 0x80)) {
        if (!(work->flags & SHOT_FLAG_HIT)) {
            work->flags |= SHOT_FLAG_ENDED;
        }
        work->flags |= SHOT_FLAG_OVER;
    }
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
        ShotHand_AddHit(task);
    }
}

void ShotHand_PostUpdate(EftTask *task) {
    ShotHandWork *work = task->work;

    if (BtlScene_IsSideStopped(work->slot->req.side)) {
        return;
    }
}

void ShotHand_Reset(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotHandWork *work = task->work;
    ShotHandSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (!(work->flags & FLAG_RESET)) {
        work->flags |= FLAG_RESET;
        ShotHand_UpdateFx(slot->req.side, task, &group->fx, 0);
    }
    EftTask_End(task);
}

void ShotHand_Draw(EftTask *task) {
}

void ShotHandSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotHandSlotWork *group = task->work;
    s32 num;

    Shot_Stub(sizeof(ShotHandSlotWork));
    memset(group, 0, sizeof(ShotHandSlotWork));
    num = ShotFx_Load(slot, &group->fx);
    ShotFx_GetFiles(slot, &group->model.file, 1, num);
    EftTask_MakeGroup(task, 2, sizeof(ShotHandWork));
    group->model.scale = 1.0f;
    group->model.side[0] = 0.0f;
    group->model.ahead[0] = -0.9f;
    group->model.side[1] = -1.0f;
    group->model.ahead[1] = -0.4f;
}

void ShotHandSlot_Term(EftTask *task) {
    ShotHandSlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
    ShotFx_FreeFiles(&group->model.file, 1);
}

void ShotHandSlot_Update(EftTask *task) {
    ShotHandSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotHandSlot_Draw(EftTask *task) {
}

void ShotHandSlot_Reset(EftTask *task) {
}
