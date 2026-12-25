#include "common.h"
#include "battle/battle_scene.h"
#include "battle/eft_shock.h"
#include "gfx/collision.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* The blast that a big energy ball leaves where it hits something other than a fighter: for a moment it can hit too. */

#define SHOCK_MAX 10

/* flags */
#define SHOCK_CAN_HIT 0x1
#define SHOCK_OVER 0x2

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

typedef struct {
    ShockParam param;
    VuVec from; /* 0x50 */
    VuVec pos;
    VuVec prevPos; /* 0x70 */
    VuVec dir;
    f32 time; /* 0x90 */
    f32 radius;
    s32 flags;
    f32 unk9C;
    u8 unkA0[0x10];
} EftShock; /* 0xB0 */

typedef struct {
    EftGroup *group;
    u8 unk4[0x13C];
} EftShockWork; /* 0x140 */

void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
s32 EftHeap_GetCur(void);
void HitSpark_Emit3(f32 *pos, s32 kind);

void EftShock_AddHit(EftTask *task);
void EftShock_Init(EftTask *task, void *param);
void EftShock_Term(EftTask *task);
void EftShock_Update(EftTask *task);
void EftShock_PostUpdate(EftTask *task);
void EftShock_Reset(EftTask *task);
void EftShock_Draw(EftTask *task);
void EftShockSet_Init(EftTask *task, void *param);
void EftShockSet_Term(EftTask *task);
void EftShockSet_Update(EftTask *task);
void EftShock_LoadFiles(void);
void EftShock_UpdateFiles(void);
void EftShock_ShowImpact(EftTask *task);
void EftShock_FreePicture(EftTask *task);

EftClass gEftShockSetClass = { EftShockSet_Update, EftShockSet_Init, EftShockSet_Term };
EftClass gEftShockClass = {
    EftShock_Update, EftShock_Init, EftShock_Term, EftShock_PostUpdate, EftShock_Reset, EftShock_Draw,
};

EftShockWork *gEftShock = NULL;

void EftShock_AddHit(EftTask *task) {
    EftShock *work = task->work;
    Effect *effect = EftHit_GetNew();
    f32 radius;
    ColSphere *cur;
    ColSphere *prev;

    effect->task = task;
    *(EffectPath *)effect->from = *(EffectPath *)work->from;
    effect->unk54 = 1;
    effect->flags |= 0x42;
    effect->blast = &work->param.blast;
    radius = work->radius;
    cur = EftHitArena_AllocSphere();
    prev = EftHitArena_AllocSphere();
    func_00295D70(cur, work->pos, radius);
    func_00295D70(prev, work->prevPos, radius);
    EftHit_SetShapeSpheres(effect, cur, prev);
    EftHit_Add(effect);
}

void EftShock_Init(EftTask *task, void *param) {
    EftShock *work = task->work;
    ShockParam *arg = param;

    memset(work, 0, sizeof(EftShock));
    work->param = *arg;
    Vec4_Copy(work->from, arg->pos);
    Vec4_Copy(work->pos, arg->pos);
    Vec4_Copy(work->prevPos, arg->pos);
    work->time = 0.9f * 30.0f;
    work->radius = 30.0f;
    work->unk9C = 1.0f;
    work->flags = SHOCK_CAN_HIT;
    EftShock_ShowImpact(task);
}

void EftShock_Term(EftTask *task) {
    EftShock_FreePicture(task);
}

void EftShock_Update(EftTask *task) {
    EftShock *work = task->work;

    if (BtlScene_IsTimeStopped()) {
        return;
    }
    if (work->flags & SHOCK_CAN_HIT) {
        EftShock_AddHit(task);
    }
    work->time -= 1.0f;
    if (work->time <= 0.0f) {
        work->flags |= SHOCK_OVER;
    }
    if (work->flags & SHOCK_OVER) {
        func_001F3638(task);
    }
}

void EftShock_Reset(EftTask *task) {
    func_001F3638(task);
}

void EftShock_PostUpdate(EftTask *task) {
    EftShock *work = task->work;

    if (task->hit & 3) {
        work->flags &= ~SHOCK_CAN_HIT;
    }
}

void EftShock_Draw(EftTask *task) {
}

void EftShockSet_Init(EftTask *task, void *param) {
    gEftShock = EftHeap_Alloc(EftHeap_GetCur(), sizeof(EftShockWork));
    memset(gEftShock, 0, sizeof(EftShockWork));
    EftShock_LoadFiles();
    gEftShock->group = func_001F3048(task, SHOCK_MAX, sizeof(EftShock));
}

void EftShockSet_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gEftShock);
    gEftShock = NULL;
}

void EftShockSet_Update(EftTask *task) {
    EftShock_UpdateFiles();
}

void EftShock_LoadFiles(void) {
}

void EftShock_UpdateFiles(void) {
}

void EftShock_ShowImpact(EftTask *task) {
    EftShock *work = task->work;

    HitSpark_Emit3(work->from, 3);
}

void EftShock_FreePicture(EftTask *task) {
}

s32 EftShock_Create(ShockParam *param) {
    ShockParam arg;

    if (gEftShock == NULL) {
        return 0;
    }
    arg = *param;
    return func_001F3398(gEftShock->group, &gEftShockClass, &arg) != NULL;
}
