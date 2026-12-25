#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "gfx/collision.h"
#include "sys/math3d.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* A kind of attack that is a model: it is held in the hands and flies when it is let go. */

#define PI 3.1415927f

#define FLAG_FIRED 0x10
#define FLAG_BLOCKED 0x20
#define FLAG_HAND 0x40
#define FLAG_STARTED 0x80
#define FLAG_RESET 0x100

#define MODEL_HELD 0x1
#define MODEL_FLIES 0x2
#define MODEL_HIDDEN 0x4

typedef struct {
    ShotFxGroup fx;
    void *file[1]; /* 0x1E80 */
} ShotModelSlotWork; /* 0x1E88 */

typedef struct {
    s64 unk0[6];
} ModelBuf;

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
    f32 charge;
    VuMtx mtx; /* 0x30 */
    VuVec modelPos;
    VuVec dir; /* 0x80 */
    VuVec hold;
    VuVec from;
    VuVec hand;
    VuVec path;
    VuVec pos;
    VuVec prevPos;
    VuVec move;
    ShotSlot *slot; /* 0x100 */
    ShotFx fx;
    ShotNodes nodes; /* 0x8B0 */
    ModelBuf buf; /* 0xB00 */
} ShotModelWork; /* 0xB30 */

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

void *EftObj_Create(ModelBuf *buf, void *file);
void EftObj_Delete(void *model);
void EftObj_Show(void *model, s32 isShown);
void EftObj_SetFlag10(void *model, s32 arg1);
void EftObj_SetMtx(void *model, VuMtx mtx);
f32 Side_GetCharge(s32 side); /* how long the attack was held (guess) */
void Side_SetArmHidden(s32 side, s32 isOn);
f32 asinf(f32 x); /* arc sine (guess) */
s32 EftAim_GetDirOnce(ShotSlot *slot, f32 *dir, f32 *pos, s32 side);
void EftAim_TurnTo(f32 *out, f32 *pos, f32 *dir, s32 side, f32 speed, f32 maxTurn);

void ShotModel_Init(EftTask *task, void *param);
void ShotModel_Term(EftTask *task);
void ShotModel_Update(EftTask *task);
void ShotModel_PostUpdate(EftTask *task);
void ShotModel_Reset(EftTask *task);
void ShotModel_Draw(EftTask *task);
void ShotModelSlot_Init(EftTask *task, void *param);
void ShotModelSlot_Term(EftTask *task);
void ShotModelSlot_Update(EftTask *task);
void ShotModelSlot_Reset(EftTask *task);

EftClass gShotModelSlotClass = { ShotModelSlot_Update, ShotModelSlot_Init, ShotModelSlot_Term, NULL, ShotModelSlot_Reset };
EftClass gShotModelClass = { ShotModel_Update, ShotModel_Init, ShotModel_Term, ShotModel_PostUpdate, ShotModel_Reset, ShotModel_Draw };

void ShotModel_CreateModel(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotModelWork *work = task->work;
    ShotModelSlotWork *group = owner->work;

    work->model = EftObj_Create(&work->buf, group->file[0]);
    EftObj_Show(work->model, 0);
    EftObj_SetFlag10(work->model, 0);
}

void ShotModel_UpdateModel(EftTask *task) {
    ShotModelWork *work = task->work;
    ShotSlot *slot = work->slot;
    f32 pitch;
    f32 yaw;

    if (Shot_TestBits(slot->req.side, 2)) {
        Vec4_Copy(work->modelPos, work->hold);
        work->modelFlags |= MODEL_HELD;
    }
    if (Shot_TestBits(slot->req.side, 4)) {
        Vec4_Copy(work->modelPos, work->hold);
        EftObj_Show(work->model, 1);
        work->modelFlags |= MODEL_FLIES;
    }
    if (work->flags & (SHOT_FLAG_OVER | SHOT_FLAG_ENDED)) {
        EftObj_Show(work->model, 0);
        work->modelFlags |= MODEL_HIDDEN;
    }
    Mtx_StoreIdentity(work->mtx);
    Mtx_RotateY(work->mtx, work->mtx, Mathf_WrapAngle(PI));
    pitch = asinf(-work->dir[1]);
    yaw = atan2f(work->dir[0], work->dir[2]);
    Mtx_RotateX(work->mtx, work->mtx, Mathf_WrapAngle(pitch));
    Mtx_RotateY(work->mtx, work->mtx, Mathf_WrapAngle(yaw));
    if (work->modelFlags & MODEL_FLIES) {
        Vec4_Copy(work->modelPos, work->pos);
    }
    Mtx_Translate(work->mtx, work->mtx, work->modelPos);
    EftObj_SetMtx(work->model, work->mtx);
}

void ShotModel_FreeModel(EftTask *task) {
    ShotModelWork *work = task->work;

    EftObj_Delete(work->model);
}

void ShotModel_AddHit(EftTask *task) {
    ShotModelWork *work = task->work;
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
void ShotModel_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group, u8 isBlast) {
    ShotModelWork *work = task->work;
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

void ShotModel_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = EftTask_GetOwner(task);
    ShotModelWork *work = task->work;
    ShotModelSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotModelWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->baseSize = state->size;
    work->size = state->size;
    ShotModel_CreateModel(task);
    ShotFx_Init(&group->fx, &work->fx);
}

void ShotModel_Term(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotModelWork *work = task->work;
    ShotModelSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotFx_Term(&group->fx, &work->fx);
    ShotModel_FreeModel(task);
    if (slot->def->unk4) {
        Shot_SetHeldFlagA(slot->req.side);
    }
}

void ShotModel_Update(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotModelWork *work = task->work;
    ShotModelSlotWork *group = owner->work;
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
            work->charge = Side_GetCharge(slot->req.side);
            work->size = work->baseSize * (work->charge * 0.5f + 1.0f);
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
                Side_GetNodePos(slot->req.side, work->prevPos, NODE_FRONT);
                EftAim_GetDirOnce(slot, work->dir, work->pos, slot->req.side);
                Vec3_Scale(work->move, work->dir, work->speed);
                Side_SetArmHidden(slot->req.side, 1);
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
    ShotModel_UpdateFx(slot->req.side, task, &group->fx, 0);
    ShotModel_UpdateModel(task);
    isShown = ShotFx_IsShown(&group->fx, &work->fx) != 0;
    if (isNext) {
        task->state++;
    }
    if (!isShown && (work->flags & SHOT_FLAG_FREE)) {
        Side_SetArmHidden(slot->req.side, 0);
        EftTask_End(task);
    } else if (work->flags & SHOT_FLAG_OVER) {
        work->flags |= SHOT_FLAG_FREE;
    } else if ((slot->def->flags & 1) && (work->flags & FLAG_FIRED)) {
        ShotFx_GrowHit(&group->fx, &work->fx);
        ShotModel_AddHit(task);
    }
}

void ShotModel_PostUpdate(EftTask *task) {
    ShotModelWork *work = task->work;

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

void ShotModel_Reset(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotModelWork *work = task->work;
    ShotModelSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (!(work->flags & FLAG_RESET)) {
        work->flags |= FLAG_RESET;
        ShotModel_UpdateFx(slot->req.side, task, &group->fx, 0);
    }
    EftTask_End(task);
}

void ShotModel_Draw(EftTask *task) {
}

void ShotModelSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotModelSlotWork *group = task->work;
    s32 file;

    Shot_Stub(sizeof(ShotModelSlotWork));
    memset(group, 0, sizeof(ShotModelSlotWork));
    file = ShotFx_Load(slot, &group->fx);
    ShotFx_GetFiles(slot, group->file, 1, file);
    EftTask_MakeGroup(task, 3, sizeof(ShotModelWork));
}

void ShotModelSlot_Term(EftTask *task) {
    ShotModelSlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
    ShotFx_FreeFiles(group->file, 1);
}

void ShotModelSlot_Update(EftTask *task) {
    ShotModelSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotModelSlot_Reset(EftTask *task) {
}
