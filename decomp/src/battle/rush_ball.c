#include "include_asm.h"
#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/effect.h"
#include "battle/rush_ball.h"
#include "gfx/collision.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/* The balls in flight of the attacks that fire several: `shot_rush.c` and `shot_row.c`. */

#define BALL_MAX 0x30
#define EVENT_NUM 0x20

/* flags */
#define BALL_IS_OVER 0x2
#define BALL_ENDED 0x4
#define BALL_FREE 0x8
#define BALL_CAN_HIT 0x10
#define BALL_STARTED 0x20
#define BALL_HIT 0x40
#define BALL_OVER_SEEN 0x80
#define BALL_RESET 0x200

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

typedef struct {
    ShotFx fx;
    ShotNodes nodes; /* 0x7B0 */
    RushBallParam param; /* 0xA00 */
    s32 flags; /* 0xA80 */
    s32 time;
    f32 radius;
    s32 frame;
    s32 events[EVENT_NUM]; /* 0xA90: of the fighter, the last one first */
} RushBallWork; /* 0xB10 */

typedef struct {
    s32 unk0;
} RushBallSet;

void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
s32 EftHeap_GetCur(void);
s32 ShotEvent_Get(s32 side); /* events of the fighter's motion */
s32 Side_GetOther(s32 side); /* the other side */
void func_00208B40(s32 side, f32 *move);
void Vec_TurnAround(f32 *out, f32 *vec, f32 *axis, f32 angle); /* turns a vector around an axis */

void RushBall_Init(EftTask *task, void *param);
void RushBall_Term(EftTask *task);
void RushBall_Update(EftTask *task);
void RushBall_PostUpdate(EftTask *task);
void RushBall_Reset(EftTask *task);
void RushBallSet_Init(EftTask *task, void *param);
void RushBallSet_Term(EftTask *task);

EftClass gRushBallSetClass = { NULL, RushBallSet_Init, RushBallSet_Term };
EftClass gRushBallClass = { RushBall_Update, RushBall_Init, RushBall_Term, RushBall_PostUpdate, RushBall_Reset };

RushBallSet *gRushBall = NULL;
EftGroup *gRushBallGroup = NULL;

/* One step towards where the opponent will be. */
void RushBall_Move(RushBall *ball, s32 side, f32 *offset, u8 homing) {
    s32 other = Side_GetOther(side);
    VuVec target;
    VuVec move;
    VuVec diff;
    VuVec axis;
    VuVec step;
    f32 time;
    f32 angle;
    f32 dot;

    if (other < 0) {
        return;
    }
    Side_GetNodePos(other, target, NODE_FRONT);
    if (offset != NULL) {
        Vec3_Add(target, target, offset);
    }
    Vec4_Sub(diff, target, ball->pos);
    time = sqrtf(Vec3_Dot(diff, diff)) / ball->curSpeed;
    if (time > 15.0f) {
        time = 15.0f;
    }
    func_00208B40(other, move);
    Vec4_Scale(move, move, time * 0.5f);
    Vec4_Add(target, target, move);
    Vec4_Sub(diff, target, ball->pos);
    Vec3_Normalize(diff, diff);
    Vec3_Normalize(ball->dir, ball->dir);
    dot = Vec3_Dot(diff, ball->dir);
    if (homing == 0 || (homing == 1 && dot > 0.0f)) {
        angle = acosf(dot < 0.0f ? 0.0f : (dot > 1.0f ? 1.0f : dot));
        if (angle > ball->curTurn) {
            angle = ball->curTurn;
        }
        Vec3_Cross(axis, ball->dir, diff);
        Vec3_Normalize(axis, axis);
        Vec_TurnAround(ball->dir, ball->dir, axis, angle);
        Vec3_Normalize(ball->dir, ball->dir);
    }
    Vec4_Copy(ball->prevPos, ball->pos);
    Vec4_Scale(step, ball->dir, ball->curSpeed);
    Vec4_Add(ball->pos, ball->pos, step);
}

void RushBall_AddHit(EftTask *task) {
    RushBallWork *work = task->work;
    Effect *effect = EftHit_GetNew();
    RushBallParam *param = &work->param;
    ShotSlot *slot = param->slot;
    f32 radius = work->radius;

    *(EffectPath *)effect->from = *(EffectPath *)param->ball.from;
    if (param->flags & RUSH_BALL_LAST) {
        effect->flags |= 0x10;
    }
    effect->task = task;
    effect->data = (EffectData *)param->slot;
    switch (slot->def->shape) {
    case 1: {
        ColCapsule *cur = EftHitArena_AllocBeam();
        ColCapsule *prev = EftHitArena_AllocBeam();

        ColCapsule_Set(cur, (f32 *)effect->from, effect->pos, radius);
        ColCapsule_Set(prev, (f32 *)effect->from, effect->prevPos, radius);
        EftHit_SetShapeBeams(effect, cur, prev);
        break;
    }
    case 0: {
        ColSphere *cur = EftHitArena_AllocSphere();
        ColSphere *prev = EftHitArena_AllocSphere();

        ColSphere_Set(cur, effect->pos, radius);
        ColSphere_Set(prev, effect->prevPos, radius);
        EftHit_SetShapeSpheres(effect, cur, prev);
        break;
    }
    default: {
        ColCapsule *cur = EftHitArena_AllocBeam();
        ColCapsule *prev = EftHitArena_AllocBeam();

        ColCapsule_Set(cur, (f32 *)effect->from, effect->pos, radius);
        ColCapsule_Set(prev, (f32 *)effect->from, effect->prevPos, radius);
        EftHit_SetShapeBeams(effect, cur, prev);
        break;
    }
    }
    EftHit_Add(effect);
}

s32 RushBall_FindAction(s32 side, ShotFxGroup *group, ShotFx *fx, s32 sort, s32 part, s32 isHit, s32 isOver, s32 events) {
    return ShotFx_FindAction(side, group, fx, sort, part, isHit, isOver, events);
}

void RushBall_UpdateFx(EftTask *task, ShotFxGroup *group, u8 isBlast) {
    RushBallWork *work = task->work;
    RushBallParam *param = &work->param;
    ShotSlot *slot = param->slot;
    ShotFxSort *sort;
    s32 what;
    s32 i;
    s32 j;
    s32 k;

    for (k = param->delay; k > 0; k--) {
        work->events[k] = work->events[k - 1];
    }
    work->events[0] = ShotEvent_Get(slot->req.side) & ~0x80;
    for (i = 0; i < SHOT_FX_SORT_NUM; i++) {
        if (slot->def->kind == 0xEC || slot->def->kind == 0xED || slot->def->kind == 0xEE || slot->def->kind == 0xF0 ||
            slot->def->kind == 0xF9) {
            if ((gBattle->flags & BATTLE_FLAG_SPLIT) && i == 2) {
                continue;
            }
        } else if (slot->def->kind == 0xFC) {
            if (i == 7) {
                continue;
            }
        } else if (slot->def->kind == 0xFD) {
            if (i == 10 || i == 11) {
                continue;
            }
        }
        sort = &group->sort[i];
        for (j = 0; j < sort->num; j++) {
            if (!param->shows[sort->part[j].start]) {
                continue;
            }
            if (!isBlast) {
                what = RushBall_FindAction(slot->req.side, group, &work->fx, i, j, work->flags & BALL_IS_OVER,
                                           work->flags & BALL_ENDED, work->events[param->delay]);
            } else {
                what = ShotFx_GetHitAction(group, &work->fx, i, j);
            }
            if (work->flags & BALL_RESET) {
                what = FX_END;
            }
            if (what) {
                ShotFx_UpdatePart(slot, group, &work->fx, &work->nodes, param->ball.pos, param->ball.dir, i, j,
                                  param->size, j, what);
            }
        }
    }
    if (!isBlast) {
        if (work->flags & BALL_IS_OVER) {
            work->flags |= BALL_OVER_SEEN;
        }
        if (task->state == 0) {
            work->flags |= BALL_STARTED;
            task->state++;
        }
    }
}

void RushBall_Init(EftTask *task, void *param) {
    RushBallWork *work = task->work;
    RushBallParam *own = &work->param;

    memset(work, 0, sizeof(RushBallWork));
    *own = *(RushBallParam *)param;
    work->flags |= BALL_CAN_HIT;
    work->time = 0;
    work->radius = own->radius;
    if (own->flags & RUSH_BALL_NO_FX) {
        ShotFx_Init(own->group, &work->fx);
    } else {
        ShotFx_Init(own->group, &work->fx);
    }
}

void RushBall_Term(EftTask *task) {
    RushBallWork *work = task->work;
    RushBallParam *param = &work->param;

    if (param->flags & RUSH_BALL_NO_FX) {
        ShotFx_Term(param->group, &work->fx);
    } else {
        ShotFx_Term(param->group, &work->fx);
    }
}

void RushBall_Update(EftTask *task) {
    RushBallWork *work = task->work;
    RushBallParam *param = &work->param;
    ShotSlot *slot = param->slot;

    if (!func_001264F0(slot->req.side)) {
        work->frame++;
        if (param->flags & RUSH_BALL_NO_FX) {
            ShotFx_CheckEnd(&work->fx);
            if (param->update != NULL) {
                param->update(param, &param->ball, work->time);
            }
            work->time++;
        } else {
            ShotNodes_UpdateSide(slot->req.side, &work->nodes);
            ShotFx_CheckEnd(&work->fx);
            if ((work->flags & BALL_STARTED) && !(work->flags & BALL_HIT)) {
                if (param->update != NULL) {
                    param->update(param, &param->ball, work->time);
                }
                work->time++;
            }
        }
        if (work->frame >= param->delay) {
            if (param->updateRadius != NULL) {
                param->updateRadius(param, &work->radius, work->time);
            } else {
                ShotFx_GrowHit(param->group, &work->fx);
                work->radius = slot->state->size * ShotFx_GetHitScale(&work->fx) * param->size;
            }
            if (work->flags & BALL_CAN_HIT) {
                RushBall_AddHit(task);
            }
        }
        if (!(param->flags & RUSH_BALL_NO_FX)) {
            RushBall_UpdateFx(task, param->group, 0);
        }
        if (work->flags & BALL_FREE) {
            EftTask_End(task);
        }
        if (work->frame >= param->delay) {
            if (--param->time <= 0) {
                work->flags |= BALL_IS_OVER;
            }
        }
    }
}

#ifdef NON_MATCHING
/* Two registers are swapped. */
void RushBall_PostUpdate(EftTask *task) {
    RushBallWork *work = task->work;
    RushBallParam *param = &work->param;
    s32 isHit;

    if (!func_001264F0(param->slot->req.side)) {
        work->flags &= ~BALL_HIT;
        isHit = task->result & 1;
        if (task->result & 4) {
            if (!(param->flags & RUSH_BALL_GOES_ON)) {
                isHit = 1;
            }
            work->flags &= ~BALL_CAN_HIT;
            work->flags |= BALL_IS_OVER;
        }
        if (isHit) {
            Vec3_Copy(param->ball.pos, task->pos);
            if (!(param->flags & RUSH_BALL_NO_FX)) {
                RushBall_UpdateFx(task, param->group, 1);
            }
            work->flags |= BALL_HIT;
            work->flags &= ~BALL_STARTED;
        }
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/rush_ball", RushBall_PostUpdate);
#endif

void RushBall_Reset(EftTask *task) {
    RushBallWork *work = task->work;
    RushBallParam *param = &work->param;

    if (!(work->flags & BALL_RESET)) {
        work->flags |= BALL_RESET;
        RushBall_UpdateFx(task, param->group, 1);
    }
    EftTask_End(task);
}

void RushBallSet_Init(EftTask *task, void *param) {
    gRushBall = EftHeap_Alloc(EftHeap_GetCur(), sizeof(RushBallSet));
    gRushBall->unk0 = 0;
    gRushBallGroup = EftTask_MakeGroup(task, BALL_MAX, sizeof(RushBallWork));
}

void RushBallSet_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gRushBall);
    gRushBall = NULL;
}

EftTask *RushBall_Create(RushBallParam *param) {
    EftTask *task = EftTask_Add(gRushBallGroup, &gRushBallClass, param);

    if (task != NULL) {
        task->state = 0;
    }
    return task;
}

void RushBall_Free(EftTask *task) {
    RushBallWork *work;

    if (task != NULL && task->cls->update == RushBall_Update && !(u8)(task->flags & 1)) {
        work = task->work;
        if (work != NULL) {
            work->flags |= BALL_IS_OVER | BALL_ENDED | BALL_FREE;
        }
    }
}

s32 RushBall_IsOver(EftTask *task) {
    RushBallWork *work;
    s32 isOver = 1;

    if (task != NULL) {
        work = task->work;
        if (work != NULL) {
            isOver = (work->flags & BALL_IS_OVER) != 0;
        }
    }
    return isOver;
}
