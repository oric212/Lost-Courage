#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "gfx/collision.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* A kind of attack with a camera cut and a flash when it hits. */

#define NODE_TARGET 0x2E
#define NODE_SHOT 0x36 /* the shot stays there */
#define CAM_FILE 2

#define FLAG_FIRED 0x10
#define FLAG_BLOCKED 0x20
#define FLAG_HAND 0x40
#define FLAG_STARTED 0x80
#define FLAG_RESET 0x100
#define FLAG_CAMERA 0x400

typedef struct {
    ShotFxGroup fx;
    void *camFile; /* 0x1E80 */
} ShotFlashSlotWork; /* 0x1E88 */

typedef struct {
    s32 flags;
    s32 holdNode;
    s32 fireNode;
    s32 handNode;
    s32 unk10;
    f32 speed;
    f32 baseSize;
    f32 size;
    f32 hitSize; /* 0x20 */
    f32 charge;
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
    s32 unkAB0;
} ShotFlashWork; /* 0xAC0 */

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

typedef union {
    f32 f[4];
    s64 d[2];
} __attribute__((aligned(16))) ParamVec;

typedef struct {
    f32 color[4];
    f32 unk10[4];
} __attribute__((aligned(16))) FlashParam; /* 0x20 */

typedef struct {
    ParamVec pos;
    s32 side;
    s32 unk14;
    s32 unk18;
    s32 unk1C;
    s32 kind; /* 0x20 */
} BurstParam; /* 0x30 */

EftTask *ScreenFlash_Add(FlashParam *param);
void SeRepeat_Add(BurstParam *param);
f32 Side_GetCharge(s32 side); /* how long the attack was held (guess) */
s32 Side_IsInHitScene(s32 side);
s32 Side_HasBlastHit(s32 side);
s32 Side_GetOther(s32 side); /* the other side */
s32 Side_GetModelView(s32 side); /* the target (guess) */

void ShotFlash_Init(EftTask *task, void *param);
void ShotFlash_Term(EftTask *task);
void ShotFlash_Update(EftTask *task);
void ShotFlash_PostUpdate(EftTask *task);
void ShotFlash_Reset(EftTask *task);
void ShotFlash_Draw(EftTask *task);
void ShotFlashSlot_Init(EftTask *task, void *param);
void ShotFlashSlot_Term(EftTask *task);
void ShotFlashSlot_Update(EftTask *task);
void ShotFlashSlot_Reset(EftTask *task);

EftClass gShotFlashSlotClass = { ShotFlashSlot_Update, ShotFlashSlot_Init, ShotFlashSlot_Term, NULL, ShotFlashSlot_Reset };
EftClass gShotFlashClass = { ShotFlash_Update, ShotFlash_Init, ShotFlash_Term, ShotFlash_PostUpdate, ShotFlash_Reset, ShotFlash_Draw };

void ShotFlash_AddHit(EftTask *task) {
    ShotFlashWork *work = task->work;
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

/* isBlast: only the pictures that begin when it hits. */
void ShotFlash_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group, u8 isBlast) {
    ShotFlashWork *work = task->work;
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

void ShotFlash_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = EftTask_GetOwner(task);
    ShotFlashWork *work = task->work;
    ShotFlashSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotFlashWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->baseSize = state->size;
    work->size = state->size;
    work->hitSize = work->baseSize;
    ShotFx_Init(&group->fx, &work->fx);
}

void ShotFlash_Term(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotFlashWork *work = task->work;
    ShotFlashSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    EftCam_Stop();
    ShotFx_Term(&group->fx, &work->fx);
    if (slot->def->unk4) {
        Shot_SetHeldFlagA(slot->req.side);
    }
}

void ShotFlash_Update(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotFlashWork *work = task->work;
    ShotFlashSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isNext = 0;
    s32 isShown;
    VuVec target = { 0.0f };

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
                Side_GetNodePos(Side_GetModelView(slot->req.side), target, NODE_TARGET);
                Vec4_Sub(work->dir, target, work->pos);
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
            Side_GetNodePos(slot->req.side, work->pos, NODE_SHOT);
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
    if (Side_IsInHitScene(slot->req.side)) {
        if (Shot_TestBits(Side_GetOther(slot->req.side), 0x40)) {
            BurstParam burst;

            burst = (BurstParam){ { { work->pos[0], work->pos[1], work->pos[2], 1.0f } }, slot->req.side, 0x24, 1, 1, 0 };
            {
                FlashParam flash = { { 255.0f, 255.0f, 255.0f, 255.0f }, { 0.5f, 0.0f, 1.0f, 0.0f } };

                burst.kind = 0;
                SeRepeat_Add(&burst);
                burst.kind = 3;
                burst.unk14 = 0x11;
                SeRepeat_Add(&burst);
                ScreenFlash_Add(&flash);
            }
        }
    }
    if (Shot_TestBits(slot->req.side, 0x80)) {
        if (!(work->flags & SHOT_FLAG_HIT)) {
            work->flags |= SHOT_FLAG_ENDED;
        }
        work->flags |= SHOT_FLAG_OVER;
    }
    ShotFx_CheckEnd(&work->fx);
    ShotFlash_UpdateFx(slot->req.side, task, &group->fx, 0);
    if (Side_HasBlastHit(slot->req.side) && !(work->flags & FLAG_CAMERA)) {
        EftCamArg arg;

        arg = (EftCamArg){ (s32)group->camFile, slot->req.side, slot->def->kind };
        EftCam_Start(&arg);
        work->flags |= FLAG_CAMERA;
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
        ShotFlash_AddHit(task);
    }
}

void ShotFlash_PostUpdate(EftTask *task) {
    ShotFlashWork *work = task->work;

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

void ShotFlash_Reset(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotFlashWork *work = task->work;
    ShotFlashSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (!(work->flags & FLAG_RESET)) {
        work->flags |= FLAG_RESET;
        ShotFlash_UpdateFx(slot->req.side, task, &group->fx, 0);
    }
    EftTask_End(task);
}

void ShotFlash_Draw(EftTask *task) {
}

void ShotFlashSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotFlashSlotWork *group = task->work;

    Shot_Stub(sizeof(ShotFlashSlotWork));
    memset(group, 0, sizeof(ShotFlashSlotWork));
    group->camFile = BtlScene_GetPackEntry(slot->file, CAM_FILE);
    ShotFx_Load(slot, &group->fx);
    EftTask_MakeGroup(task, 2, sizeof(ShotFlashWork));
}

void ShotFlashSlot_Term(EftTask *task) {
    ShotFlashSlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
}

void ShotFlashSlot_Update(EftTask *task) {
    ShotFlashSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotFlashSlot_Reset(EftTask *task) {
}
