#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "gfx/collision.h"
#include "gfx/eft_model.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* A kind of attack that throws a model. */

#define THROW_NUM 1
#define MODEL_FILE 0x17
#define TEX_FILE 0x18

#define FLAG_FIRED 0x10
#define FLAG_BLOCKED 0x20
#define FLAG_STARTED 0x80
#define FLAG_RESET 0x100

typedef struct {
    ShotFxGroup fx;
    EftModel *model; /* 0x1E80 */
    TexSet *tex;
    void *modelFile;
    void *texFile;
} ShotThrowSlotWork; /* 0x1E90 */

typedef struct {
    s32 flags;
    s32 holdNode;
    s32 fireNode;
    s32 unkC;
    s32 idx; /* 0x10: the next one to be thrown */
    s32 num;
    f32 speed;
    f32 baseSize;
    f32 size; /* 0x20 */
    f32 charge;
    VuVec dir; /* 0x30 */
    VuVec hold;
    VuVec from; /* 0x50 */
    VuVec handStart; /* the hand before the throw and in it: the way it turns */
    VuVec hand; /* 0x70 */
    VuVec path;
    VuVec pos; /* 0x90 */
    VuVec prevPos;
    VuVec move; /* 0xB0 */
    ShotSlot *slot; /* 0xC0 */
    ShotFx fx;
    ShotNodes nodes; /* 0x870 */
    EftTask *thrown[4]; /* 0xAC0 */
} ShotThrowWork; /* 0xAD0 */

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

typedef union {
    f32 f[4];
    s64 d[2];
} __attribute__((aligned(16))) ParamVec;

typedef struct {
    f32 unk0[7];
} ThrowInfo; /* 0x1C */

typedef struct {
    EftModel *model;
    s32 unk4;
    ShotSlot *slot;
    ShotFxGroup *group;
    ShotNodes *nodes; /* 0x10 */
    ThrowInfo info;
    ParamVec color; /* 0x30 */
    ParamVec pos;
    ParamVec dir; /* 0x50 */
    ParamVec axis;
    f32 speed; /* 0x70 */
    f32 size;
    s32 unk78;
    s32 unk7C;
    s32 side; /* 0x80 */
} ThrowParam; /* 0x90 */

void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
s32 EftHeap_GetCur(void);
EftTask *Thrown_Create(ThrowParam *param); /* creates one */
void Thrown_SetEvents(EftTask *thrown, s32 what);
void Thrown_Land(EftTask *thrown);
void Thrown_SetHitFlag10(EftTask *thrown);
s32 Thrown_IsReady(EftTask *thrown);
void Side_GetAngles(s32 side, f32 *angles);
f32 Side_GetCharge(s32 side); /* how long the attack was held (guess) */
s32 EftAim_GetDirOnce(ShotSlot *slot, f32 *dir, f32 *pos, s32 side);

void ShotThrow_Init(EftTask *task, void *param);
void ShotThrow_Term(EftTask *task);
void ShotThrow_Update(EftTask *task);
void ShotThrow_PostUpdate(EftTask *task);
void ShotThrow_Reset(EftTask *task);
void ShotThrow_Draw(EftTask *task);
void ShotThrowSlot_Init(EftTask *task, void *param);
void ShotThrowSlot_Term(EftTask *task);
void ShotThrowSlot_Update(EftTask *task);
void ShotThrowSlot_Reset(EftTask *task);

EftClass gShotThrowSlotClass = { ShotThrowSlot_Update, ShotThrowSlot_Init, ShotThrowSlot_Term, NULL, ShotThrowSlot_Reset };
EftClass gShotThrowClass = { ShotThrow_Update, ShotThrow_Init, ShotThrow_Term, ShotThrow_PostUpdate, ShotThrow_Reset, ShotThrow_Draw };

void ShotThrow_AddHit(EftTask *task) {
    ShotThrowWork *work = task->work;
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

/* isBlast: only the pictures that begin when it hits. */
void ShotThrow_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group, u8 isBlast) {
    ShotThrowWork *work = task->work;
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

void ShotThrow_Throw(EftTask *task, s32 idx) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotThrowWork *work = task->work;
    ShotThrowSlotWork *group = owner->work;
    ThrowInfo info = { { 3.0f, 5.0f, 0.5f, 15.0f, 0.0f, 0.0f, 0.0f } };
    ThrowParam param;

    param = (ThrowParam){
        group->model, 0, work->slot, &group->fx, &work->nodes, info, { { 128.0f, 128.0f, 128.0f, 128.0f } },
        *(ParamVec *)work->pos, *(ParamVec *)work->move, { { 0.0f } }, work->speed, work->size, 0, 0, work->slot->req.side
    };
    {
        VuVec angles;
        VuMtx mtx;

        Mtx_StoreIdentity(mtx);
        Side_GetAngles(work->slot->req.side, angles);
        Mtx_RotateY(mtx, mtx, -angles[1]);
        Vec3_Sub(param.axis.f, work->handStart, work->hand);
        Mtx_MulVec4(param.axis.f, mtx, param.axis.f);
        Vec3_Normalize(param.axis.f, param.axis.f);
    }
    work->thrown[idx] = Thrown_Create(&param);
    Thrown_SetEvents(work->thrown[idx], 4);
}

void ShotThrow_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = EftTask_GetOwner(task);
    ShotThrowWork *work = task->work;
    ShotThrowSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotThrowWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->baseSize = state->size;
    work->size = state->size;
    work->num = THROW_NUM;
    ShotFx_Init(&group->fx, &work->fx);
}

void ShotThrow_Term(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotThrowWork *work = task->work;
    ShotThrowSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotFx_Term(&group->fx, &work->fx);
    if (slot->def->unk4) {
        Shot_SetHeldFlagA(slot->req.side);
    }
}

void ShotThrow_Update(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotThrowWork *work = task->work;
    ShotThrowSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isNext = 0;
    s32 isShown;
    s32 i;
    VuVec pos;

    if (BtlScene_IsSideStopped(slot->req.side)) {
        return;
    }
    for (i = 0; i < work->num; i++) {
        Thrown_SetEvents(work->thrown[i], 0);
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
                Side_GetNodePos(slot->req.side, work->handStart, NODE_HAND);
            }
            if (Shot_TestBits(slot->req.side, 4)) {
                work->fireNode = work->nodes.line[1].at[0].node;
                Side_GetNodePos(slot->req.side, pos, work->fireNode);
                Vec4_Copy(work->from, pos);
                Vec4_Copy(work->path, work->from);
                Vec4_Copy(work->pos, work->path);
                Side_GetNodePos(slot->req.side, work->prevPos, NODE_FRONT);
                EftAim_GetDirOnce(slot, work->dir, work->pos, slot->req.side);
                Vec4_Copy(work->move, work->dir);
                Side_GetNodePos(slot->req.side, work->hand, NODE_HAND);
                ShotThrow_Throw(task, work->idx);
                work->idx++;
                if (work->idx >= work->num) {
                    task->state = 3;
                }
            }
            break;
        case 3:
            isNext = 1;
            break;
        case 4:
            if (Shot_TestBits(slot->req.side, 8)) {
                work->flags |= SHOT_FLAG_OVER | SHOT_FLAG_HIT;
                task->state = 5;
            }
            for (i = 0; i < work->num; i++) {
                if (Thrown_IsReady(work->thrown[i])) {
                    break;
                }
            }
            work->flags |= SHOT_FLAG_OVER | SHOT_FLAG_HIT;
            task->state = 5;
            break;
        case 5:
            isNext = 1;
            break;
        }
    }
    if (Shot_TestBits(slot->req.side, 0x80)) {
        if (!(work->flags & SHOT_FLAG_HIT)) {
            work->flags |= SHOT_FLAG_ENDED;
            for (i = 0; i < work->num; i++) {
                Thrown_Land(work->thrown[i]);
            }
        }
        work->flags |= SHOT_FLAG_OVER;
    }
    ShotFx_CheckEnd(&work->fx);
    ShotThrow_UpdateFx(slot->req.side, task, &group->fx, 0);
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
        ShotThrow_AddHit(task);
    }
}

void ShotThrow_PostUpdate(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotThrowWork *work = task->work;
    ShotThrowSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (BtlScene_IsSideStopped(slot->req.side)) {
        return;
    }
    if ((u16)task->result & 1) {
        Vec3_Copy(work->pos, task->pos);
        if (!(work->flags & FLAG_BLOCKED)) {
            ShotThrow_UpdateFx(slot->req.side, task, &group->fx, 1);
            work->flags |= FLAG_BLOCKED;
        }
    }
    if ((u16)task->result & 4) {
        work->flags |= SHOT_FLAG_OVER;
    }
}

void ShotThrow_Reset(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotThrowWork *work = task->work;
    ShotThrowSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (!(work->flags & FLAG_RESET)) {
        work->flags |= FLAG_RESET;
        ShotThrow_UpdateFx(slot->req.side, task, &group->fx, 0);
    }
    EftTask_End(task);
}

void ShotThrow_Draw(EftTask *task) {
}

void ShotThrowSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotThrowSlotWork *group = task->work;

    Shot_Stub(sizeof(ShotThrowSlotWork));
    memset(group, 0, sizeof(ShotThrowSlotWork));
    group->tex = EftHeap_Alloc(EftHeap_GetCur(), sizeof(TexSet));
    group->model = EftHeap_Alloc(EftHeap_GetCur(), sizeof(EftModel));
    memset(group->tex, 0, sizeof(TexSet));
    memset(group->model, 0, sizeof(EftModel));
    ShotFx_Load(slot, &group->fx);
    group->modelFile = BtlScene_GetPackEntry(slot->file, MODEL_FILE);
    group->texFile = BtlScene_GetPackEntry(slot->file, TEX_FILE);
    TexSet_Read(group->tex, group->texFile);
    EftModel_Init(group->model, group->modelFile);
    EftModel_SetTex(group->model, group->tex);
    EftModel_SetFrame(group->model, 0);
    EftTask_MakeGroup(task, 3, sizeof(ShotThrowWork));
}

void ShotThrowSlot_Term(EftTask *task) {
    ShotThrowSlotWork *group = task->work;

    EftHeap_Free(EftHeap_GetCur(), group->tex);
    EftHeap_Free(EftHeap_GetCur(), group->model);
    ShotFx_Unload(&group->fx);
}

void ShotThrowSlot_Update(EftTask *task) {
    ShotThrowSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
    group->tex->isSent = 0;
}

void ShotThrowSlot_Reset(EftTask *task) {
}
