#include "common.h"
#include "battle/battle_work.h"
#include "battle/eft_task.h"
#include "battle/shot_fx.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/* The ball that shot_gather.c lets grow above a fighter: one for each side. It floats up and down. */

#define SIDE_NUM 2

/* GatherBall.flags */
#define BALL_THROWN 2
#define BALL_RESET 4
#define BALL_FREE 8 /* in the next picture */
#define BALL_10 0x10
#define BALL_LIFTED 0x20

#define PI 3.1415927f
#define TWO_PI 6.2831853f

typedef struct {
    s32 side;
    VuVec pos; /* 0x10 */
    VuVec dir;
    ShotSlot *slot; /* 0x30 */
    ShotFxGroup *group;
} GatherParam; /* 0x40 */

typedef struct {
    GatherParam param;
    s32 flags; /* 0x40 */
    f32 power;
    f32 swing; /* 0x48: how far it floats up and down; also the size of its pictures */
    f32 size;
    f32 angle; /* 0x50 */
    VuVec ofs; /* 0x60 */
    ShotFx fx;
    ShotNodes nodes; /* 0x820 */
} GatherBall; /* 0xA70 */

typedef struct {
    EftTask *task[SIDE_NUM];
} GatherBallSet;

s32 EftHeap_GetCur(void);
void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
void EftTask_SetResetKind(EftTask *task, s32 flags);
void Side_GetShakenPos(s32 side, f32 *pos);
s32 Side_HasWarpedUp(s32 side);

void GatherBall_Update(EftTask *task);
void GatherBall_Init(EftTask *task, void *param);
void GatherBall_Term(EftTask *task);
void GatherBall_Reset(EftTask *task);
void GatherBall_TaskUpdate(EftTask *task);
void GatherBall_TaskInit(EftTask *task, void *param);
void GatherBall_TaskTerm(EftTask *task);
void GatherBall_TaskPostUpdate(EftTask *task);
void GatherBall_TaskReset(EftTask *task);
void GatherBall_TaskDraw(EftTask *task);

EftClass gGatherBallClass = { GatherBall_Update, GatherBall_Init, GatherBall_Term, NULL, GatherBall_Reset };
EftClass gGatherBallTaskClass = {
    GatherBall_TaskUpdate,     GatherBall_TaskInit,  GatherBall_TaskTerm,
    GatherBall_TaskPostUpdate, GatherBall_TaskReset, GatherBall_TaskDraw,
};

GatherBallSet *gGatherBall = NULL;
EftGroup *gGatherBallGroup = NULL;

void GatherBall_UpdateFx(s32 side, EftTask *task) {
    GatherBall *ball = task->work;
    ShotSlot *slot = ball->param.slot;
    ShotFxGroup *group = ball->param.group;
    VuVec pos;
    s32 i;
    s32 j;
    s32 what;

    Vec3_Add(pos, ball->param.pos, ball->ofs);
    pos[3] = 1.0f;
    for (i = 0; i < SHOT_FX_SORT_NUM; i++) {
        ShotFxSort *sort = &group->sort[i];

        for (j = 0; j < sort->num; j++) {
            if (sort->part[j].flags & 4) {
                what = ShotFx_GetAction(side, group, &ball->fx, i, j, ball->flags & BALL_THROWN, 0);
                if (ball->flags & BALL_RESET) {
                    what = FX_END;
                }
                if (what) {
                    ShotFx_UpdatePart(slot, group, &ball->fx, &ball->nodes, pos, ball->param.dir, i, j, ball->swing, j,
                                      what);
                }
            }
        }
    }
}

void GatherBall_TaskInit(EftTask *task, void *param) {
    GatherBall *ball = task->work;

    memset(ball, 0, sizeof(GatherBall));
    ball->param = *(GatherParam *)param;
    ball->swing = 1.0f;
    ball->size = ball->power * 8.0f;
    Vec4_Set(ball->ofs, 0.0f, 0.0f, 0.0f, 1.0f);
    ShotFx_Init(ball->param.group, &ball->fx);
    EftTask_SetResetKind(task, ball->param.side == 0 ? 0x800 : 0x1000);
}

void GatherBall_TaskTerm(EftTask *task) {
    GatherBall *ball = task->work;

    ball->flags = 0;
    ShotFx_Term(ball->param.group, &ball->fx);
    gGatherBall->task[ball->param.side] = NULL;
}

void GatherBall_TaskUpdate(EftTask *task) {
    GatherBall *ball = task->work;
    s32 isShown = 0;

    if (!(gBattle->flags & BATTLE_FLAG_100)) {
        if (Side_HasWarpedUp(ball->param.side) && !(ball->flags & BALL_LIFTED)) {
            Side_GetShakenPos(ball->param.side, ball->param.pos);
            ball->param.pos[1] -= ball->swing * 6.0f + 20.0f;
            ball->flags |= BALL_LIFTED;
        }
        ShotFx_CheckEnd(&ball->fx);
        ball->ofs[1] = sinf(ball->angle) * ball->swing;
        ball->angle += PI * 0.01f;
        if (ball->angle > PI) {
            ball->angle -= TWO_PI;
        }
        GatherBall_UpdateFx(ball->param.side, task);
        isShown = ShotFx_IsShown(ball->param.group, &ball->fx) != 0;
    }
    if (!isShown && (ball->flags & BALL_FREE)) {
        EftTask_End(task);
        return;
    }
    if (ball->flags & BALL_THROWN) {
        ball->flags |= BALL_FREE;
    }
}

void GatherBall_TaskPostUpdate(EftTask *task) {
}

void GatherBall_TaskReset(EftTask *task) {
    GatherBall *ball = task->work;

    if (!(ball->flags & BALL_RESET)) {
        ball->flags |= BALL_RESET;
        GatherBall_UpdateFx(ball->param.side, task);
    }
    EftTask_End(task);
}

void GatherBall_TaskDraw(EftTask *task) {
}

void GatherBall_Init(EftTask *task, void *param) {
    gGatherBall = EftHeap_Alloc(EftHeap_GetCur(), sizeof(GatherBallSet));
    memset(gGatherBall, 0, sizeof(GatherBallSet));
    gGatherBallGroup = EftTask_MakeGroup(task, SIDE_NUM, sizeof(GatherBall));
}

void GatherBall_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gGatherBall);
    gGatherBall = NULL;
}

void GatherBall_Update(EftTask *task) {
}

void GatherBall_Reset(EftTask *task) {
}

s32 GatherBall_Start(GatherParam *from) {
    GatherParam param = *from;
    EftTask *task;

    if (gGatherBall->task[param.side] != NULL) {
        return 0;
    }
    task = EftTask_Add(gGatherBallGroup, &gGatherBallTaskClass, &param);
    if (task == NULL) {
        return 0;
    }
    gGatherBall->task[param.side] = task;
    return 1;
}

s32 GatherBall_Throw(s32 side) {
    EftTask *task = gGatherBall->task[side];

    if (task == NULL) {
        return 0;
    }
    ((GatherBall *)task->work)->flags |= BALL_THROWN;
    return 1;
}

s32 GatherBall_SetFlag10(s32 side) {
    EftTask *task = gGatherBall->task[side];

    if (task == NULL) {
        return 0;
    }
    ((GatherBall *)task->work)->flags |= BALL_10;
    return 1;
}

s32 GatherBall_IsActive(s32 side) {
    return gGatherBall->task[side] != NULL;
}

s32 GatherBall_SetPos(s32 side, f32 *pos) {
    EftTask *task = gGatherBall->task[side];

    if (task == NULL) {
        return 0;
    }
    Vec4_Copy(((GatherBall *)task->work)->param.pos, pos);
    return 1;
}

s32 GatherBall_SetPower(s32 side, f32 power) {
    EftTask *task = gGatherBall->task[side];
    GatherBall *ball;

    if (task == NULL) {
        return 0;
    }
    ball = task->work;
    ball->power = power;
    ball->size = power * 8.0f;
    ball->swing = power * 8.0f;
    return 1;
}

f32 GatherBall_GetPower(s32 side) {
    f32 power = 0.0f;
    EftTask *task = gGatherBall->task[side];

    if (task != NULL) {
        power = ((GatherBall *)task->work)->power;
    }
    return power;
}

f32 GatherBall_GetSize(s32 side) {
    f32 size = 0.0f;
    EftTask *task = gGatherBall->task[side];

    if (task != NULL) {
        size = ((GatherBall *)task->work)->size;
    }
    return size;
}

s32 GatherBall_GetOffset(s32 side, f32 *ofs) {
    EftTask *task = gGatherBall->task[side];

    if (task == NULL) {
        return 0;
    }
    Vec4_Copy(ofs, ((GatherBall *)task->work)->ofs);
    return 1;
}
