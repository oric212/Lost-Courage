#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "gfx/collision.h"
#include "gfx/eft_model.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* Kind of attack 0xA5: throws five models down, one after another, and is watched by its own camera. */

#define THROW_NUM 5
#define CAM_FILE 2
#define MODEL_FILE 0x19
#define TEX_FILE 0x1A
#define THROW_HEIGHT 19.35f /* of a fighter for whom the model has its own size */

#define NODE_CENTER 3 /* guess */
#define NODE_TARGET 0x11 /* guess */

#define FLAG_FIRED 0x10
#define FLAG_BLOCKED 0x20
#define FLAG_HAND 0x40
#define FLAG_STARTED 0x80
#define FLAG_RESET 0x100
#define FLAG_THROW 0x200
#define FLAG_CAMERA 0x400

typedef struct {
    ShotFxGroup fx;
    void *camFile; /* 0x1E80 */
    EftModel *model;
    TexSet *tex;
    void *modelFile;
    void *texFile; /* 0x1E90 */
    s32 unk1E94;
} ShotDropSlotWork; /* 0x1E98 */

typedef struct {
    s32 flags;
    s32 holdNode;
    s32 fireNode;
    s32 handNode;
    s32 idx; /* 0x10: the next one to be thrown */
    f32 speed;
    f32 baseSize;
    f32 size;
    f32 hitSize; /* 0x20 */
    f32 charge;
    s32 unk28;
    f32 time; /* since the first was thrown */
    VuVec dir; /* 0x30 */
    VuVec hold;
    VuVec from; /* 0x50 */
    VuVec hand;
    VuVec start; /* 0x70: where the models begin */
    VuVec path;
    VuVec pos; /* 0x90 */
    VuVec prevPos;
    VuVec move; /* 0xB0 */
    ShotSlot *slot; /* 0xC0 */
    ShotFx fx;
    ShotNodes nodes; /* 0x870 */
    EftTask *thrown[8]; /* 0xAC0 */
} ShotDropWork; /* 0xAE0 */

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
void Thrown_SetCanHit(EftTask *thrown, u8 isOn);
void Thrown_SetAngles(EftTask *thrown, f32 *angles);
f32 Side_GetHeight(s32 side); /* guess: height of the fighter's head */
f32 Side_GetCharge(s32 side);
s32 Side_HasBlastHit(s32 side);
s32 Side_GetOther(s32 side); /* the other side */

extern VuMtx *gCamera; /* the camera */

void ShotDrop_AddHit(EftTask *task);
void ShotDrop_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group, u8 isBlast);
void ShotDrop_Throw(EftTask *task, s32 idx);
void ShotDrop_UpdateThrow(EftTask *task);
void ShotDrop_Init(EftTask *task, void *param);
void ShotDrop_Term(EftTask *task);
void ShotDrop_Update(EftTask *task);
void ShotDrop_PostUpdate(EftTask *task);
void ShotDrop_Reset(EftTask *task);
void ShotDrop_Draw(EftTask *task);
void ShotDropSlot_Init(EftTask *task, void *param);
void ShotDropSlot_Term(EftTask *task);
void ShotDropSlot_Update(EftTask *task);
void ShotDropSlot_Reset(EftTask *task);

EftClass gShotDropSlotClass = { ShotDropSlot_Update, ShotDropSlot_Init, ShotDropSlot_Term, NULL, ShotDropSlot_Reset };
EftClass gShotDropClass = { ShotDrop_Update, ShotDrop_Init, ShotDrop_Term, ShotDrop_PostUpdate, ShotDrop_Reset, ShotDrop_Draw };

void ShotDrop_AddHit(EftTask *task) {
    ShotDropWork *work = task->work;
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

void ShotDrop_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group, u8 isBlast) {
    ShotDropWork *work = task->work;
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

void ShotDrop_Throw(EftTask *task, s32 idx) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotDropWork *work = task->work;
    ShotDropSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    ThrowInfo info = { { 3.0f, 5.0f, 0.5f, 0.5f, 0.1f, 1.0f, 2.0f } };
    ThrowParam param;

    param = (ThrowParam){
        group->model, 0, work->slot, &group->fx, &work->nodes, info, { { 128.0f, 128.0f, 128.0f, 128.0f } },
        *(ParamVec *)work->start, *(ParamVec *)work->move, { { 0.0f } }, work->speed, work->size, 0, 0, work->slot->req.side
    };
    {
        VuVec angles = { 1.5707963f, 0.0f, 0.0f, 1.0f };
        f32 scale = Side_GetHeight(Side_GetOther(slot->req.side)) / THROW_HEIGHT;

        info.unk0[5] *= scale;
        info.unk0[6] *= scale;
        Vec4_Set(param.axis.f, 0.0f, -1.0f, 0.0f, 1.0f);
        work->thrown[idx] = Thrown_Create(&param);
        Thrown_SetCanHit(work->thrown[idx], 0);
        Thrown_SetAngles(work->thrown[idx], angles);
        Thrown_SetEvents(work->thrown[idx], 4);
    }
}

void ShotDrop_UpdateThrow(EftTask *task) {
    ShotDropWork *work = task->work;

    if (work->flags & FLAG_THROW) {
        if (work->idx < THROW_NUM) {
            if (!((s32)work->time & 1)) {
                ShotDrop_Throw(task, work->idx);
                work->idx++;
            }
        } else {
            work->flags &= ~FLAG_THROW;
        }
        work->time += 1.0f;
    }
}

void ShotDrop_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = EftTask_GetOwner(task);
    ShotDropWork *work = task->work;
    ShotDropSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotDropWork));
    work->slot = slot;
    state = slot->state;
    work->speed = 0.8f;
    work->baseSize = state->size;
    work->size = state->size;
    work->hitSize = work->baseSize;
    ShotFx_Init(&group->fx, &work->fx);
}

void ShotDrop_Term(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotDropWork *work = task->work;
    ShotDropSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotFx_Term(&group->fx, &work->fx);
    if (slot->def->unk4) {
        Shot_SetHeldFlagA(slot->req.side);
    }
}

void ShotDrop_Update(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotDropWork *work = task->work;
    ShotDropSlotWork *group = owner->work;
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
                Side_GetNodePos(slot->req.side, work->from, work->fireNode);
                Vec4_Copy(work->path, work->from);
                Vec4_Copy(work->pos, work->path);
                Vec4_Copy(work->start, work->path);
                Side_GetNodePos(slot->req.side, work->prevPos, NODE_TARGET);
                EftAim_GetDir(work->dir, work->pos, slot->req.side);
                Vec3_Scale(work->move, work->dir, work->speed);
                task->state = 3;
                work->flags |= FLAG_THROW;
            }
            break;
        case 3:
            isNext = 1;
            break;
        case 4: {
            s32 other = Side_GetOther(slot->req.side);
            VuVec diff;
            VuVec center;
            VuVec eye;

            Side_GetNodePos(other, center, NODE_CENTER);
            Vec4_Copy(eye, gCamera[7][3]);
            Vec3_Sub(diff, eye, center);
            Vec3_Normalize(diff, diff);
            Vec3_Scale(diff, diff, 3.0f);
            Vec4_Add(work->pos, center, diff);
            if (Shot_TestBits(slot->req.side, 8)) {
                work->flags |= SHOT_FLAG_OVER | SHOT_FLAG_HIT;
                task->state = 5;
            }
            break;
        }
        case 5:
            isNext = 1;
            break;
        }
    }
    if (Side_HasBlastHit(slot->req.side) && !(work->flags & FLAG_CAMERA)) {
        EftCamArg arg = { (s32)group->camFile, slot->req.side, slot->def->kind };

        EftCam_Start(&arg);
        work->flags |= FLAG_CAMERA;
    }
    if (Shot_TestBits(slot->req.side, 0x80)) {
        if (!(work->flags & SHOT_FLAG_HIT)) {
            work->flags |= SHOT_FLAG_ENDED;
        }
        work->flags |= SHOT_FLAG_OVER;
    }
    ShotFx_CheckEnd(&work->fx);
    ShotDrop_UpdateFx(slot->req.side, task, &group->fx, 0);
    ShotDrop_UpdateThrow(task);
    isShown = ShotFx_IsShown(&group->fx, &work->fx) != 0;
    if (isNext) {
        task->state++;
    }
    if (!isShown && (work->flags & SHOT_FLAG_FREE)) {
        EftTask_End(task);
    } else if (work->flags & SHOT_FLAG_OVER) {
        if (work->flags & FLAG_CAMERA) {
            EftCam_Stop();
        }
        work->flags |= SHOT_FLAG_FREE;
    } else if ((slot->def->flags & 1) && (work->flags & FLAG_FIRED)) {
        ShotFx_GrowHit(&group->fx, &work->fx);
        ShotDrop_AddHit(task);
    }
}

void ShotDrop_PostUpdate(EftTask *task) {
    ShotDropWork *work = task->work;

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

void ShotDrop_Reset(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotDropWork *work = task->work;
    ShotDropSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (!(work->flags & FLAG_RESET)) {
        work->flags |= FLAG_RESET;
        ShotDrop_UpdateFx(slot->req.side, task, &group->fx, 0);
    }
    EftTask_End(task);
}

void ShotDrop_Draw(EftTask *task) {
}

void ShotDropSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotDropSlotWork *group = task->work;

    Shot_Stub(sizeof(ShotDropSlotWork));
    memset(group, 0, sizeof(ShotDropSlotWork));
    group->camFile = BtlScene_GetPackEntry(slot->file, CAM_FILE);
    group->tex = EftHeap_Alloc(EftHeap_GetCur(), sizeof(TexSet));
    group->model = EftHeap_Alloc(EftHeap_GetCur(), sizeof(EftModel));
    memset(group->tex, 0, sizeof(TexSet));
    memset(group->model, 0, sizeof(EftModel));
    group->modelFile = BtlScene_GetPackEntry(slot->file, MODEL_FILE);
    group->texFile = BtlScene_GetPackEntry(slot->file, TEX_FILE);
    ShotFx_Load(slot, &group->fx);
    TexSet_Read(group->tex, group->texFile);
    EftModel_Init(group->model, group->modelFile);
    EftModel_SetTex(group->model, group->tex);
    EftModel_SetFrame(group->model, 0);
    EftTask_MakeGroup(task, 2, sizeof(ShotDropWork));
}

void ShotDropSlot_Term(EftTask *task) {
    ShotDropSlotWork *group = task->work;

    EftHeap_Free(EftHeap_GetCur(), group->tex);
    EftHeap_Free(EftHeap_GetCur(), group->model);
    ShotFx_Unload(&group->fx);
}

void ShotDropSlot_Update(EftTask *task) {
    ShotDropSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
    group->tex->isSent = 0;
}

void ShotDropSlot_Reset(EftTask *task) {
}
