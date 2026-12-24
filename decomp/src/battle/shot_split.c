#include "common.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* Kind of attack 0x58: a beam in the hand, then three at a time side by side. */

#define RAY_NUM 25
#define SIDE_RAY_NUM 3
#define RAND_FLOAT() ((f32)rand() / 2147483647.0f)

#define FLAG_FIRED 0x10
#define FLAG_BLOCKED 0x20
#define FLAG_HAND 0x40
#define FLAG_STARTED 0x80
#define FLAG_RESET 0x100
#define FLAG_SPLIT 0x200 /* the beam in the hand has ended */

#define RAY_HAND 1

typedef struct {
    ShotFxGroup fx;
} ShotSplitSlotWork; /* 0x1E80 */

typedef struct {
    s32 flags;
    ShotNodes nodes; /* 0x10: its own, for where it begins */
    EftTask *task; /* 0x260 */
} ShotRay; /* 0x270 */

typedef struct {
    s32 flags;
    s32 holdNode;
    s32 fireNode;
    s32 handNode;
    s32 num; /* 0x10: how often it fired */
    f32 speed;
    f32 baseSize;
    f32 size;
    f32 charge; /* 0x20 */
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
    ShotRay ray[RAY_NUM]; /* 0xAB0 */
} ShotSplitWork; /* 0x47A0 */

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

void ShotEvent_TellKeep(s32 side);
void func_00191688(EftTask *ray); /* ends it (guess) */
s32 func_001917B0(EftTask *ray, u8 isHeld, f32 *pos);
s32 func_00191838(EftTask *ray, f32 *dir);
s32 func_00191890(EftTask *ray, u8 isHeld);
s32 func_001918F8(EftTask *ray, s32 arg1);
f32 func_0020A068(s32 side);
f32 func_0030D610(f32 x); /* arc sine (guess) */
s32 EftAim_GetDirOnce(ShotSlot *slot, f32 *dir, f32 *pos, s32 side);

void ShotSplit_AddHit(EftTask *task);
void ShotSplit_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group, u8 isBlast);
ShotRay *ShotSplit_FindRay(ShotSplitWork *work);
void ShotSplit_AddHandRay(EftTask *task);
void ShotSplit_FireRays(EftTask *task);
s32 ShotSplit_UpdateRays(EftTask *task);
void ShotSplit_Init(EftTask *task, void *param);
void ShotSplit_Term(EftTask *task);
void ShotSplit_Update(EftTask *task);
void ShotSplit_PostUpdate(EftTask *task);
void ShotSplit_Reset(EftTask *task);
void ShotSplit_Draw(EftTask *task);
void ShotSplitSlot_Init(EftTask *task, void *param);
void ShotSplitSlot_Term(EftTask *task);
void ShotSplitSlot_Update(EftTask *task);
void ShotSplitSlot_Reset(EftTask *task);

EftClass gShotSplitSlotClass = { ShotSplitSlot_Update, ShotSplitSlot_Init, ShotSplitSlot_Term, NULL, ShotSplitSlot_Reset };
EftClass gShotSplitClass = { ShotSplit_Update, ShotSplit_Init, ShotSplit_Term, ShotSplit_PostUpdate, ShotSplit_Reset, ShotSplit_Draw };

void ShotSplit_AddHit(EftTask *task) {
    ShotSplitWork *work = task->work;
    Effect *effect = EftHit_GetNew();
    f32 radius = work->size * ShotFx_GetHitScale(&work->fx);

    *(EffectPath *)effect->unk10 = *(EffectPath *)work->path;
    effect->task = task;
    effect->data = (EffectData *)work->slot;
    switch (work->slot->def->shape) {
    case 1: {
        ColCapsule *cur = EftHitArena_AllocBeam();
        ColCapsule *prev = EftHitArena_AllocBeam();

        func_00295988(cur, work->from, work->pos, radius);
        func_00295988(prev, work->from, work->prevPos, radius);
        EftHit_SetShapeBeams(effect, cur, prev);
        break;
    }
    case 0: {
        ColSphere *cur = EftHitArena_AllocSphere();
        ColSphere *prev = EftHitArena_AllocSphere();

        func_00295D70(cur, work->pos, radius);
        func_00295D70(prev, work->prevPos, radius);
        EftHit_SetShapeSpheres(effect, cur, prev);
        break;
    }
    default: {
        ColCapsule *cur = EftHitArena_AllocBeam();
        ColCapsule *prev = EftHitArena_AllocBeam();

        func_00295988(cur, work->from, work->pos, radius);
        func_00295988(prev, work->from, work->prevPos, radius);
        EftHit_SetShapeBeams(effect, cur, prev);
        break;
    }
    }
    EftHit_Add(effect);
}

void ShotSplit_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group, u8 isBlast) {
    ShotSplitWork *work = task->work;
    ShotSlot *slot = work->slot;
    ShotFxSort *sort;
    s32 what;
    s32 i;
    s32 j;

    for (i = 0; i < SHOT_FX_SORT_NUM; i++) {
        sort = &group->sort[i];
        for (j = 0; j < sort->num; j++) {
            if (sort->part[j].start == 1) {
                continue;
            }
            if (sort->part[j].start == 2 && (sort->part[j].kind == 1 || sort->part[j].kind == 2)) {
                continue;
            }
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

/* A ray that is free. */
ShotRay *ShotSplit_FindRay(ShotSplitWork *work) {
    ShotRay *ray = work->ray;
    ShotRay *found = NULL;
    s32 i;

    for (i = 0; i < RAY_NUM; i++) {
        if (ray->task == NULL) {
            found = ray;
        }
        ray++;
    }
    return found;
}

/* The beam in the hand. */
void ShotSplit_AddHandRay(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotSplitWork *work = task->work;
    ShotSplitSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    ShotRay *ray;

    EftAim_GetDir(work->dir, work->path, slot->req.side);
    ray = ShotSplit_FindRay(work);
    if (ray) {
        ShotRayParam param;

        param = (ShotRayParam){ slot, &group->fx, &work->nodes, work->hold, work->dir, 0, RAY_NUM, 1, 3, 0.0f, work->size, work->speed };
        ray->task = func_00191600(&param);
        func_00191890(ray->task, 1);
        func_001918F8(ray->task, 1);
        ray->flags |= RAY_HAND;
    }
}

/* Three beams side by side. */
void ShotSplit_FireRays(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotSplitWork *work = task->work;
    ShotSplitSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    VuMtx aim;
    VuMtx turn;
    VuVec from;
    VuVec dir;
    ShotRayParam param;
    f32 pitch;
    f32 yaw;
    f32 width = 1.0f;
    s32 i;

    EftAim_GetDirOnce(slot, work->dir, work->path, slot->req.side);
    pitch = func_0030D610(-work->dir[1]);
    yaw = atan2f(work->dir[0], work->dir[2]);
    Mtx_StoreIdentity(aim);
    Mtx_RotateX(aim, aim, pitch);
    Mtx_RotateY(aim, aim, yaw);
    for (i = 0; i < SIDE_RAY_NUM; i++) {
        f32 side = i;
        ShotRay *ray;

        Vec4_Set(dir, 0.0f, 0.0f, 1.0f, 1.0f);
        Mtx_StoreIdentity(turn);
        side -= 1.0f;
        Mtx_RotateY(turn, turn, side * 3.1415927f * 0.01f);
        Mtx_MulVec4(dir, turn, dir);
        Mtx_MulVec4(dir, aim, dir);
        Vec4_Set(from, side * width, (RAND_FLOAT() - RAND_FLOAT()) * 8.0f, 0.0f, 1.0f);
        Mtx_MulVec4(from, aim, from);
        Vec3_Add(from, from, work->from);
        ray = ShotSplit_FindRay(work);
        if (ray) {
            ray->nodes = work->nodes;
            Vec4_Copy(ray->nodes.line[1].at[0].pos.f, from);
            param = (ShotRayParam){ slot, &group->fx, &ray->nodes, from, dir, 0, RAY_NUM, 2, 1, 0.0f, work->size, work->speed };
            ray->task = func_00191600(&param);
            if (work->num >= slot->def->num) {
                func_001919C8(ray->task);
            }
        }
    }
}

s32 ShotSplit_UpdateRays(EftTask *task) {
    ShotSplitWork *work = task->work;
    ShotSlot *slot = work->slot;
    s32 isAlive = 0;
    s32 i;

    if (Shot_TestBits(slot->req.side, 0x40)) {
        ShotSplit_AddHandRay(task);
    }
    if (Shot_TestBits(slot->req.side, 4)) {
        work->num++;
        if (!(work->flags & FLAG_SPLIT)) {
            for (i = 0; i < RAY_NUM; i++) {
                ShotRay *ray = &work->ray[i];

                if (ray->flags & RAY_HAND) {
                    func_00191688(ray->task);
                }
            }
            work->flags |= FLAG_SPLIT;
        }
        ShotSplit_FireRays(task);
    }
    for (i = 0; i < RAY_NUM; i++) {
        ShotRay *ray = &work->ray[i];

        if (func_00191728(ray->task)) {
            isAlive = 1;
        } else {
            ray->task = NULL;
        }
    }
    return isAlive;
}

void ShotSplit_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = func_001F3758(task);
    ShotSplitWork *work = task->work;
    ShotSplitSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotSplitWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->baseSize = state->size;
    work->size = state->size;
    ShotFx_Init(&group->fx, &work->fx);
}

void ShotSplit_Term(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotSplitWork *work = task->work;
    ShotSplitSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotFx_Term(&group->fx, &work->fx);
    if (slot->def->unk4) {
        Shot_SetHeldFlagA(slot->req.side);
    }
}

void ShotSplit_Update(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotSplitWork *work = task->work;
    ShotSplitSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isNext = 0;
    s32 isAlive;
    s32 isShown;
    VuVec pos;

    if (func_001264F0(slot->req.side)) {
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
                func_00208DE8(slot->req.side, pos, work->holdNode);
                Vec4_Copy(work->hold, pos);
                EftAim_GetDir(work->dir, work->hold, slot->req.side);
                task->state = 1;
            }
            break;
        case 1:
            isNext = 1;
            break;
        case 2:
            work->charge = func_0020A068(slot->req.side);
            work->size = work->baseSize * (work->charge + 1.0f);
            func_00208DE8(slot->req.side, pos, work->holdNode);
            Vec4_Copy(work->hold, pos);
            if (Shot_TestBits(slot->req.side, 0x40)) {
                work->handNode = work->nodes.line[5].at[0].node;
                func_00208DE8(slot->req.side, pos, work->handNode);
                Vec4_Copy(work->hand, pos);
                work->flags |= FLAG_HAND;
            }
            if (Shot_TestBits(slot->req.side, 4)) {
                work->fireNode = work->nodes.line[1].at[0].node;
                func_00208DE8(slot->req.side, pos, work->fireNode);
                Vec4_Copy(work->from, pos);
                Vec4_Copy(work->path, work->from);
                Vec4_Copy(work->pos, work->path);
                task->state = 3;
            }
            break;
        case 3:
            isNext = 1;
            break;
        case 4:
            func_00208DE8(slot->req.side, pos, work->fireNode);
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
    ShotSplit_UpdateFx(slot->req.side, task, &group->fx, 0);
    isAlive = ShotSplit_UpdateRays(task);
    isShown = ShotFx_IsShown(&group->fx, &work->fx) != 0;
    if (isNext) {
        task->state++;
    }
    if (!isAlive && !isShown && (work->flags & SHOT_FLAG_FREE)) {
        func_001F3638(task);
    } else if (work->flags & SHOT_FLAG_OVER) {
        work->flags |= SHOT_FLAG_FREE;
    } else if ((slot->def->flags & 1) && (work->flags & FLAG_FIRED)) {
        ShotFx_GrowHit(&group->fx, &work->fx);
        ShotSplit_AddHit(task);
    }
}

void ShotSplit_PostUpdate(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotSplitWork *work = task->work;
    ShotSplitSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (func_001264F0(slot->req.side)) {
        return;
    }
    if ((u16)task->result & 1) {
        Vec3_Copy(work->pos, task->pos);
        ShotSplit_UpdateFx(slot->req.side, task, &group->fx, 1);
        if (!(work->flags & FLAG_BLOCKED)) {
            work->flags |= FLAG_BLOCKED;
        }
    }
    if ((u16)task->result & 4) {
        work->flags |= SHOT_FLAG_OVER;
    }
}

void ShotSplit_Reset(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotSplitWork *work = task->work;
    ShotSplitSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (!(work->flags & FLAG_RESET)) {
        work->flags |= FLAG_RESET;
        ShotSplit_UpdateFx(slot->req.side, task, &group->fx, 0);
    }
    func_001F3638(task);
}

void ShotSplit_Draw(EftTask *task) {
}

void ShotSplitSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotSplitSlotWork *group = task->work;

    Shot_Stub(sizeof(ShotSplitSlotWork));
    memset(group, 0, sizeof(ShotSplitSlotWork));
    ShotFx_Load(slot, &group->fx);
    func_001F3048(task, 2, sizeof(ShotSplitWork));
}

void ShotSplitSlot_Term(EftTask *task) {
    ShotSplitSlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
}

void ShotSplitSlot_Update(EftTask *task) {
    ShotSplitSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotSplitSlot_Reset(EftTask *task) {
}
