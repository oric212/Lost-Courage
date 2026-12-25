#include "common.h"
#include "battle/battle_scene.h"
#include "battle/emitter.h"
#include "battle/shot_fx.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/*
 * Carries the effects of a shot at a place of its own, beside the shot itself: for attacks that throw several things
 * one after the other (ShotToss, ShotToss2).
 */

#define HIT_MAX 10

#define EVENT_BEGIN 0x2
#define EVENT_FIRE 0x4

/* ShotHitWork.state */
#define HIT_LIVES 1
#define HIT_ENDS 2 /* waits until nothing is shown any more */
#define HIT_OVER 3

typedef struct {
    EmitVec from;
    EmitVec pos;
    EmitVec unk20;
    EmitVec unk30;
} ShotHitPlace; /* 0x40 */

typedef struct {
    ShotSlot *slot;
    ShotFxGroup *group;
    ShotHitPlace place; /* 0x10 */
    EmitVec dir; /* 0x50 */
    f32 size; /* 0x60 */
    s32 side;
} ShotHitParam; /* 0x70 */

typedef struct {
    ShotHitParam param;
    ShotFx fx; /* 0x70 */
    ShotNodes nodes; /* 0x820 */
    ShotHitPlace place; /* 0xA70 */
    EmitVec dir; /* 0xAB0 */
    s32 isEnded; /* 0xAC0 */
    s32 isOver;
    s32 events;
    s32 state;
} ShotHitWork; /* 0xAD0 */

typedef struct {
    EftGroup *group;
} ShotHitSet;

void ShotHitSet_Init(EftTask *task, void *param);
void ShotHitSet_Update(EftTask *task);
void ShotHitSet_Term(EftTask *task);
void ShotHit_Init(EftTask *task, void *param);
void ShotHit_Update(EftTask *task);
void ShotHit_Reset(EftTask *task);
void ShotHit_Term(EftTask *task);
void ShotHit_UpdateFx(EftTask *task);

EftClass gShotHitSetClass = { ShotHitSet_Update, ShotHitSet_Init, ShotHitSet_Term };
EftClass gShotHitClass = { ShotHit_Update, ShotHit_Init, ShotHit_Term, NULL, ShotHit_Reset };
ShotHitSet *gShotHitSet = NULL;

void ShotHitSet_Init(EftTask *task, void *param) {
    gShotHitSet = EftHeap_Alloc(EftHeap_GetCur(), sizeof(ShotHitSet));
    gShotHitSet->group = NULL;
    gShotHitSet->group = func_001F3048(task, HIT_MAX, sizeof(ShotHitWork));
}

void ShotHitSet_Update(EftTask *task) {
}

void ShotHitSet_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gShotHitSet);
    gShotHitSet = NULL;
}

void ShotHit_Init(EftTask *task, void *param) {
    ShotHitWork *work = task->work;
    ShotHitParam *p = param;

    memset(work, 0, sizeof(ShotHitWork));
    work->param.slot = p->slot;
    work->param.group = p->group;
    work->param.size = p->size;
    work->param.side = p->side;
    work->place = p->place;
    work->dir = p->dir;
    work->state = HIT_LIVES;
    ShotFx_Init(p->group, &work->fx);
}

void ShotHit_Update(EftTask *task) {
    ShotHitWork *work = task->work;

    ShotNodes_FollowSlot(work->param.slot, &work->nodes, work->events);
    ShotFx_CheckEnd(&work->fx);
    ShotHit_UpdateFx(task);
    if (work->isOver || work->isEnded) {
        work->state = HIT_ENDS;
    }
    if (!ShotFx_IsShown(work->param.group, &work->fx) && work->state == HIT_ENDS) {
        work->state = HIT_OVER;
    }
    if (work->state == HIT_OVER) {
        func_001F3638(task);
        task = NULL;
    }
}

void ShotHit_Reset(EftTask *task) {
    func_001F3638(task);
}

void ShotHit_Term(EftTask *task) {
    ShotHitWork *work = task->work;

    ShotFx_Term(work->param.group, &work->fx);
}

void ShotHit_UpdateFx(EftTask *task) {
    ShotHitWork *work = task->work;
    ShotSlot *slot = work->param.slot;
    ShotFxSort *sort;
    s32 what;
    s32 i;
    s32 j;

    for (i = 0; i < SHOT_FX_SORT_NUM; i++) {
        sort = &work->param.group->sort[i];
        for (j = 0; j < sort->num; j++) {
            what = ShotFx_FindAction(work->param.side, work->param.group, &work->fx, i, j, work->isOver, work->isEnded,
                                     work->events);
            if (what) {
                ShotFx_UpdatePart(slot, work->param.group, &work->fx, &work->nodes, &work->place.pos.x, &work->dir.x, i, j,
                                  work->param.size, j, what);
            }
        }
    }
}

EftTask *ShotHit_Create(ShotSlot *slot, ShotFxGroup *group, ShotHitPlace place, EmitVec dir, f32 size, s32 side) {
    ShotHitParam param;

    memset(&param, 0, sizeof(ShotHitParam));
    if (gShotHitSet == NULL || slot == NULL || group == NULL) {
        return NULL;
    }
    param.slot = slot;
    param.group = group;
    param.place = place;
    param.dir = dir;
    param.size = size;
    param.side = side;
    return func_001F3398(gShotHitSet->group, &gShotHitClass, &param);
}

EftTask *ShotHit_CreateFrom(ShotHitParam param) {
    return func_001F3398(gShotHitSet->group, &gShotHitClass, &param);
}

/* 0: it has ended. */
s32 ShotHit_IsAlive(EftTask *task) {
    ShotHitWork *work;

    if (task == NULL) {
        return 0;
    }
    work = task->work;
    if (work == NULL) {
        return 0;
    }
    return work->state != HIT_OVER;
}

void ShotHit_End(EftTask *task) {
    ShotHitWork *work;

    if (task == NULL) {
        return;
    }
    work = task->work;
    if (work == NULL) {
        return;
    }
    work->state = HIT_ENDS;
}

void ShotHit_SetEvents(EftTask *task, s32 events) {
    ShotHitWork *work;
    s32 isKnown;

    if (task == NULL) {
        return;
    }
    work = task->work;
    if (work == NULL) {
        return;
    }
    isKnown = 0;
    if (events & EVENT_BEGIN) {
        isKnown = 1;
    }
    if (events & EVENT_FIRE) {
        isKnown = 1;
    }
    if (events == 0) {
        isKnown = 1;
    }
    if (isKnown) {
        work->events = events;
    }
}

void ShotHit_SetDir(EftTask *task, EmitVec dir) {
    ShotHitWork *work;

    if (task == NULL) {
        return;
    }
    work = task->work;
    if (work == NULL) {
        return;
    }
    work->dir = dir;
}

void ShotHit_SetPlace(EftTask *task, ShotHitPlace place) {
    ShotHitWork *work;

    if (task == NULL) {
        return;
    }
    work = task->work;
    if (work == NULL) {
        return;
    }
    work->place = place;
}

void ShotHit_SetNodes(EftTask *task, ShotNodes nodes) {
    ShotHitWork *work;

    if (task == NULL) {
        return;
    }
    work = task->work;
    if (work == NULL) {
        return;
    }
    work->nodes = nodes;
}

ShotHitPlace *ShotHit_GetPlace(EftTask *task) {
    ShotHitWork *work;

    if (task == NULL) {
        return NULL;
    }
    work = task->work;
    if (work == NULL) {
        return NULL;
    }
    return &work->place;
}

EmitVec *ShotHit_GetDir(EftTask *task) {
    ShotHitWork *work;

    if (task == NULL) {
        return NULL;
    }
    work = task->work;
    if (work == NULL) {
        return NULL;
    }
    return &work->dir;
}

void ShotHit_SetOver(EftTask *task, s32 isOver) {
    ShotHitWork *work;

    if (task == NULL) {
        return;
    }
    work = task->work;
    if (work == NULL) {
        return;
    }
    work->isOver = isOver;
}

void ShotHit_SetEnded(EftTask *task, s32 isEnded) {
    ShotHitWork *work;

    if (task == NULL) {
        return;
    }
    work = task->work;
    if (work == NULL) {
        return;
    }
    work->isEnded = isEnded;
}
