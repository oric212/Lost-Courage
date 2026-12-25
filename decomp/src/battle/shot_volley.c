#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "gfx/collision.h"
#include "gfx/eft_model.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* A kind of attack that sends off five clouds, one after the other. */

#define CLOUD_NUM 5
#define CLOUD_MAX 8

#define FLAG_FIRED 0x10 /* guess */
#define FLAG_BLAST 0x20
#define FLAG_STARTED 0x80
#define FLAG_RESET 0x100

typedef struct {
    ShotFxGroup fx;
    EftModel *model; /* 0x1E80 */
    TexSet *tex;
    u32 *modelFile;
    u32 *texFile;
} ShotVolleySlotWork; /* 0x1E90 */

typedef struct {
    s32 flags;
    s32 holdNode;
    s32 fireNode;
    s32 unkC;
    s32 num; /* 0x10: of clouds sent off */
    s32 max;
    f32 speed;
    f32 baseSize;
    f32 size; /* 0x20 */
    f32 charge;
    VuVec dir; /* 0x30 */
    VuVec hold;
    VuVec from; /* 0x50 */
    VuVec hand;
    VuVec aim; /* 0x70 */
    VuVec path;
    VuVec pos; /* 0x90 */
    VuVec prevPos;
    VuVec move; /* 0xB0 */
    ShotSlot *slot; /* 0xC0 */
    ShotFx fx;
    ShotNodes nodes; /* 0x870 */
    EftTask *cloud[CLOUD_MAX]; /* 0xAC0 */
} ShotVolleyWork; /* 0xAE0 */

typedef struct {
    f32 unk0[7];
} CloudShape;

typedef struct {
    f32 v[4];
} __attribute__((aligned(16))) CloudVec;

typedef struct {
    EftModel *model;
    f32 unk4;
    ShotSlot *slot;
    ShotVolleySlotWork *group;
    ShotNodes *nodes; /* 0x10 */
    CloudShape shape;
    CloudVec color;
    CloudVec pos;
    CloudVec move; /* 0x50 */
    VuVec dir;
    f32 speed; /* 0x70 */
    f32 size;
    f32 unk78;
    f32 unk7C;
    s32 side; /* 0x80 */
} CloudParam; /* 0x90 */

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
s32 EftHeap_GetCur(void);
f32 Side_GetCharge(s32 side); /* how long the attack was held (guess) */

EftTask *Thrown_Create(CloudParam *param);
void Thrown_SetEvents(EftTask *cloud, s32 value);
void Thrown_Land(EftTask *cloud);
void Thrown_SetHitFlag10(EftTask *cloud);
s32 Thrown_IsReady(EftTask *cloud);
void Side_GetAngles(s32 side, f32 *angle);

void ShotVolley_Init(EftTask *task, void *param);
void ShotVolley_Term(EftTask *task);
void ShotVolley_Update(EftTask *task);
void ShotVolley_PostUpdate(EftTask *task);
void ShotVolley_Reset(EftTask *task);
void ShotVolley_Draw(EftTask *task);
void ShotVolleySlot_Init(EftTask *task, void *param);
void ShotVolleySlot_Term(EftTask *task);
void ShotVolleySlot_Update(EftTask *task);
void ShotVolleySlot_Reset(EftTask *task);

EftClass gShotVolleySlotClass = { ShotVolleySlot_Update, ShotVolleySlot_Init, ShotVolleySlot_Term, NULL, ShotVolleySlot_Reset };
EftClass gShotVolleyClass = { ShotVolley_Update, ShotVolley_Init, ShotVolley_Term, ShotVolley_PostUpdate, ShotVolley_Reset, ShotVolley_Draw };

/* Tells the hit tests where the shot is. */
void ShotVolley_AddHit(EftTask *task) {
    ShotVolleyWork *work = task->work;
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

void ShotVolley_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group, u8 isBlast) {
    ShotVolleyWork *work = task->work;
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

void ShotVolley_SendCloud(EftTask *task, s32 idx) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotVolleyWork *work = task->work;
    ShotVolleySlotWork *group = owner->work;
    CloudShape shape = { { 3.0f, 5.0f, 0.5f, 15.0f, 0.0f, 0.0f, 0.0f } };
    CloudParam param = {
        group->model,
        0.0f,
        work->slot,
        group,
        &work->nodes,
        shape,
        { { 128.0f, 128.0f, 128.0f, 128.0f } },
        *(CloudVec *)work->pos,
        *(CloudVec *)work->move,
        { 0.0f, 0.0f, 0.0f, 0.0f },
        work->speed,
        work->size,
        0.0f,
        0.0f,
        work->slot->req.side,
    };
    {
        VuVec angle;
        VuMtx turn;

        Mtx_StoreIdentity(turn);
        Side_GetAngles(work->slot->req.side, angle);
        Mtx_RotateY(turn, turn, -angle[1]);
        Vec3_Sub(param.dir, work->hand, work->aim);
        Mtx_MulVec4(param.dir, turn, param.dir);
        Vec3_Normalize(param.dir, param.dir);
    }
    work->cloud[idx] = Thrown_Create(&param);
    if (idx == work->max - 1) {
        Thrown_SetHitFlag10(work->cloud[idx]);
    }
    Thrown_SetEvents(work->cloud[idx], 4);
}

void ShotVolley_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = EftTask_GetOwner(task);
    ShotVolleyWork *work = task->work;
    ShotVolleySlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotVolleyWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->baseSize = state->size;
    work->size = state->size;
    work->max = CLOUD_NUM;
    ShotFx_Init(&group->fx, &work->fx);
}

void ShotVolley_Term(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotVolleyWork *work = task->work;
    ShotVolleySlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotFx_Term(&group->fx, &work->fx);
    if (slot->def->unk4) {
        Shot_SetHeldFlagA(slot->req.side);
    }
}

void ShotVolley_Update(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotVolleyWork *work = task->work;
    ShotVolleySlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isNext = 0;
    s32 isShown;
    s32 i;

    if (BtlScene_IsSideStopped(slot->req.side)) {
        return;
    }
    for (i = 0; i < work->max; i++) {
        Thrown_SetEvents(work->cloud[i], 0);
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
        VuVec pos;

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
                Side_GetNodePos(slot->req.side, work->hand, NODE_HAND);
            }
            if (Shot_TestBits(slot->req.side, 4)) {
                work->fireNode = work->nodes.line[1].at[0].node;
                Side_GetNodePos(slot->req.side, pos, work->fireNode);
                Vec4_Copy(work->from, pos);
                Vec4_Copy(work->path, work->from);
                Vec4_Copy(work->pos, work->path);
                Side_GetNodePos(slot->req.side, work->prevPos, NODE_FRONT);
                EftAim_GetDir(work->dir, work->pos, slot->req.side);
                Vec4_Copy(work->move, work->dir);
                Side_GetNodePos(slot->req.side, work->aim, NODE_HAND);
                ShotVolley_SendCloud(task, work->num);
                work->num++;
                if (work->num >= work->max) {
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
            for (i = 0; i < work->max; i++) {
                if (Thrown_IsReady(work->cloud[i])) {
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
            for (i = 0; i < work->max; i++) {
                Thrown_Land(work->cloud[i]);
            }
        }
        work->flags |= SHOT_FLAG_OVER;
    }
    ShotFx_CheckEnd(&work->fx);
    ShotVolley_UpdateFx(slot->req.side, task, &group->fx, 0);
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
        ShotVolley_AddHit(task);
    }
}

void ShotVolley_PostUpdate(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotVolleyWork *work = task->work;
    ShotVolleySlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (BtlScene_IsSideStopped(slot->req.side)) {
        return;
    }
    if ((u16)task->result & 1) {
        Vec3_Copy(work->pos, task->pos);
        if (!(work->flags & FLAG_BLAST)) {
            ShotVolley_UpdateFx(slot->req.side, task, &group->fx, 1);
            work->flags |= FLAG_BLAST;
        }
    }
    if ((u16)task->result & 4) {
        work->flags |= SHOT_FLAG_OVER;
    }
}

/* The scene starts anew: ends all that is to be seen. */
void ShotVolley_Reset(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotVolleyWork *work = task->work;
    ShotVolleySlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (!(work->flags & FLAG_RESET)) {
        work->flags |= FLAG_RESET;
        ShotVolley_UpdateFx(slot->req.side, task, &group->fx, 0);
    }
    EftTask_End(task);
}

void ShotVolley_Draw(EftTask *task) {
}

void ShotVolleySlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotVolleySlotWork *group = task->work;

    Shot_Stub(sizeof(ShotVolleySlotWork));
    memset(group, 0, sizeof(ShotVolleySlotWork));
    group->tex = EftHeap_Alloc(EftHeap_GetCur(), sizeof(TexSet));
    group->model = EftHeap_Alloc(EftHeap_GetCur(), sizeof(EftModel));
    memset(group->tex, 0, sizeof(TexSet));
    memset(group->model, 0, sizeof(EftModel));
    ShotFx_Load(slot, &group->fx);
    group->modelFile = BtlScene_GetPackEntry(slot->file, 0x17);
    group->texFile = BtlScene_GetPackEntry(slot->file, 0x18);
    TexSet_Read(group->tex, group->texFile);
    EftModel_Init(group->model, group->modelFile);
    EftModel_SetTex(group->model, group->tex);
    EftModel_SetFrame(group->model, 0);
    EftTask_MakeGroup(task, 3, sizeof(ShotVolleyWork));
}

void ShotVolleySlot_Term(EftTask *task) {
    ShotVolleySlotWork *group = task->work;

    EftHeap_Free(EftHeap_GetCur(), group->tex);
    EftHeap_Free(EftHeap_GetCur(), group->model);
    ShotFx_Unload(&group->fx);
}

void ShotVolleySlot_Update(EftTask *task) {
    ShotVolleySlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
    group->tex->isSent = 0;
}

void ShotVolleySlot_Reset(EftTask *task) {
}
