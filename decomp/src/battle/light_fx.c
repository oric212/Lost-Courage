#include "common.h"
#include "battle/battle_scene.h"
#include "battle/eft_task.h"
#include "battle/light_fx.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* Lights of effects (guess): each stands at a point until it is told to stop. */

#define FX_MAX 3
#define LIGHT_NONE -1

/* LightFxWork.flags */
#define LIGHT_IS_OVER 1

typedef struct {
    LightFxParam param;
    VuVec pos; /* 0x40 */
    s32 light; /* 0x50: number that func_00283910 gave */
    s32 flags;
} LightFxWork; /* 0x60 */

typedef struct {
    EftGroup *group;
} LightFxSet;

void *EftHeap_Alloc(s32 heap, s32 size);
s32 EftHeap_GetCur(void);
void EftHeap_Free(s32 heap, void *mem);
s32 func_00283910(f32 *pos, s32 time, s32 color, f32 size, s32 arg4); /* gives a light (guess) */
void func_00283988(s32 light);                                        /* takes it back (guess) */
void func_002839B0(s32 light, s32 isStopped);
void func_002839D8(s32 light, f32 *pos);

void LightFx_Init(EftTask *task, void *param);
void LightFx_Term(EftTask *task);
void LightFx_Update(EftTask *task);
void LightFx_Reset(EftTask *task);
void LightFx_PostUpdate(EftTask *task);
void LightFx_TaskDraw(EftTask *task);
void LightFxSet_Init(EftTask *task, void *param);
void LightFxSet_Term(EftTask *task);
void LightFxSet_Update(EftTask *task);

EftClass gLightFxSetClass = { LightFxSet_Update, LightFxSet_Init, LightFxSet_Term };
EftClass gLightFxClass = { LightFx_Update, LightFx_Init, LightFx_Term, LightFx_PostUpdate, LightFx_Reset, LightFx_TaskDraw };

LightFxSet *gLightFx = NULL;

void LightFx_Init(EftTask *task, void *arg) {
    LightFxParam *param = arg;
    LightFxWork *work = task->work;
    s32 color;

    memset(work, 0, sizeof(LightFxWork));
    work->param = *param;
    Vec4_Copy(work->pos, work->param.pos);
    color = (u64)work->param.color[0] | ((u64)work->param.color[1] << 8) | ((u64)work->param.color[2] << 16) | ((u64)work->param.color[3] << 24);
    work->light = func_00283910(work->param.pos, work->param.time, color, work->param.size, work->param.unk24);
}

void LightFx_Term(EftTask *task) {
    LightFxWork *work = task->work;

    if (work->light != LIGHT_NONE) {
        func_00283988(work->light);
    }
}

void LightFx_Update(EftTask *task) {
    LightFxWork *work = task->work;

    if (work->light == LIGHT_NONE) {
        return;
    }
    if (BtlScene_IsEffectStopped(work->param.side, work->param.pauseKind)) {
        func_002839B0(work->light, 1);
        return;
    }
    func_002839B0(work->light, 0);
    func_002839D8(work->light, work->pos);
    if (work->flags & LIGHT_IS_OVER) {
        func_001F3638(task);
    }
}

void LightFx_Reset(EftTask *task) {
    func_001F3638(task);
}

void LightFx_PostUpdate(EftTask *task) {
}

void LightFx_TaskDraw(EftTask *task) {
}

void LightFxSet_Init(EftTask *task, void *param) {
    gLightFx = EftHeap_Alloc(EftHeap_GetCur(), sizeof(LightFxSet));
    gLightFx->group = NULL;
    gLightFx->group = func_001F3048(task, FX_MAX, sizeof(LightFxWork));
}

void LightFxSet_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gLightFx);
    gLightFx = NULL;
}

void LightFxSet_Update(EftTask *task) {
}

EftTask *LightFx_Create(LightFxParam *param) {
    EftTask *task = NULL;

    if (gLightFx != NULL) {
        LightFxParam p = *param;

        task = func_001F3398(gLightFx->group, &gLightFxClass, &p);
    }
    return task;
}

void LightFx_SetPos(EftTask *task, f32 *pos) {
    if (gLightFx != NULL && task != NULL && task->cls->update == LightFx_Update && !(u8)(task->flags & 1)) {
        LightFxWork *work = task->work;

        Vec4_Copy(work->pos, pos);
    }
}

void LightFx_Stop(EftTask *task) {
    if (gLightFx != NULL && task != NULL && task->cls->update == LightFx_Update && !(u8)(task->flags & 1)) {
        LightFxWork *work = task->work;

        work->flags |= LIGHT_IS_OVER;
    }
}
