#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/eft_task.h"
#include "battle/emitter.h"
#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/*
 * A picture that drifts through the world for a while and always faces the camera. Not
 * used by the game: nothing allocates the set, and it is not among the sets that eft_sets.c creates.
 */

#define DRIFT_SPEED 7.0f

typedef struct {
    EftGroup *group;
    s32 unk4;
    TexSet tex;
} DriftSet;

typedef struct {
    VuVec unk0;
    s32 time;
    s32 *side;
} DriftParam; /* 0x20 */

typedef struct {
    TexSet *tex;
    s32 unk4[7];
    VuVec pos; /* 0x20 */
    VuVec unk30;
    VuVec move; /* 0x40 */
    DriftParam param; /* 0x50 */
} DriftWork; /* 0x70 */

void EftHeap_Free(s32 heap, void *ptr);
s32 EftHeap_GetCur(void);
s32 BtlScene_IsSideStopped(s32 side);
void Prim_DrawSceneRect(f32 x, f32 y, f32 z, s32 r, s32 g, s32 b, s32 a, s32 width, s32 height, s32 arg8, s32 arg9,
                   s32 argA, s32 argB, s32 argC, s32 argD, TexSet *tex);

EftTask *DriftFx_Create(void *param);
void DriftSet_Init(EftTask *task, void *param);
void DriftSet_Term(EftTask *task);
void DriftSet_Update(EftTask *task);
void DriftFx_Init(EftTask *task, void *param);
void DriftFx_Term(EftTask *task);
void DriftFx_PostUpdate(EftTask *task);
void DriftFx_Reset(EftTask *task);
void DriftFx_Update(EftTask *task);
void DriftFx_Draw(EftTask *task);

EftClass gDriftSetClass = { DriftSet_Update, DriftSet_Init, DriftSet_Term, NULL, NULL, NULL };
EftClass gDriftFxClass = {
    DriftFx_Update, DriftFx_Init, DriftFx_Term, DriftFx_PostUpdate, DriftFx_Reset, DriftFx_Draw,
};

DriftSet *gDriftSet = NULL;

EftTask *DriftFx_Create(void *param) {
    return EftTask_Add(gDriftSet->group, &gDriftFxClass, param);
}

void DriftSet_Init(EftTask *task, void *param) {
}

void DriftSet_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gDriftSet);
    gDriftSet = NULL;
}

void DriftSet_Update(EftTask *task) {
    if (task->group->first != NULL) {
        TexSet_Send(&gDriftSet->tex, 1, 0);
    }
}

void DriftFx_Init(EftTask *task, void *param) {
    DriftWork *work = task->work;

    memset(work, 0, sizeof(DriftWork));
    work->param = *(DriftParam *)param;
    work->tex = &gDriftSet->tex;
}

void DriftFx_Term(EftTask *task) {
}

void DriftFx_PostUpdate(EftTask *task) {
}

void DriftFx_Reset(EftTask *task) {
    EftTask_End(task);
}

void DriftFx_Update(EftTask *task) {
    DriftWork *work = task->work;
    VuVec step;

    if (!BtlScene_IsSideStopped(*work->param.side)) {
        Vec4_Scale(step, work->move, DRIFT_SPEED);
        Vec4_Add(work->pos, work->pos, step);
        if (--work->param.time <= 0) {
            EftTask_End(task);
        }
    }
}

void DriftFx_Draw(EftTask *task) {
    DriftWork *work = task->work;

    Prim_DrawSceneRect(work->pos[0], work->pos[1], work->pos[2], 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0, 0, 0x20, 0x20, 0, 0,
                  work->tex);
}
