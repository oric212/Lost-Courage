#include "include_asm.h"
#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "gfx/collision.h"
#include "sys/lib.h"
#include "sys/vu0.h"
#include "sys/vu0.h"

/* A kind of attack that sets off a row of blasts, one beside the other. */

#define FLAG_HIT 0x8
#define FLAG_ACTIVE 0x10
#define FLAG_BLOCKED 0x20
#define FLAG_HAND 0x40
#define FLAG_RESET 0x100

typedef struct {
    ShotFxGroup fx;
} ShotRowSlotWork; /* 0x1E80 */

typedef struct {
    u8 unk0[0x10];
    VuVec dir;
    u8 unk20[0x20];
    f32 speed; /* 0x40 */
    f32 curSpeed;
    f32 size; /* 0x48 */
    f32 curSize;
} RushBall;

typedef struct RushBallParam {
    u8 flags; /* 1: wide, 4: the last one */
    u8 idx;
    u8 unk2;
    s16 time;
    f32 size; /* 0x8 */
    f32 unkC;
    u8 unk10;
    u8 unk11;
    u8 unk12;
    u8 unk13;
    u8 unk14;
    u8 unk15;
    void (*update)(struct RushBallParam *param, RushBall *ball, s32 time); /* 0x18 */
    s32 unk1C;
    EftTask *task; /* 0x20 */
    ShotRowSlotWork *group;
    ShotSlot *slot;
    VuVec pos; /* 0x30 */
    VuVec prevPos;
    VuVec front; /* 0x50 */
    VuVec dir;
    f32 speed; /* 0x70 */
    f32 maxSpeed;
    f32 turn;
    f32 maxTurn;
} RushBallParam; /* 0x80 */

typedef struct {
    s32 flags;
    s32 state;
    ShotSlot *slot;
    EftTask *ball[1];
    s32 ballNum; /* 0x10 */
    s32 firedNum;
    f32 speed;
    f32 size;
    s32 holdNode; /* 0x20 */
    s32 fireNode;
    s32 handNode;
    VuVec dir; /* 0x30 */
    VuVec hold;
    VuVec from; /* 0x50 */
    VuVec hand;
    VuVec path; /* 0x70 */
    VuVec pos;
    VuVec prevPos; /* 0x90 */
    VuVec move;
    ShotFx fx; /* 0xB0 */
    ShotNodes nodes; /* 0x860 */
    s32 num; /* 0xAB0 */
    f32 sizeRate; /* of each blast to the one before */
    f32 scatter;
    f32 delay; /* in seconds */
} ShotRowWork; /* 0xAC0 */

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

void func_00181F58(RushBall *ball, s32 side, f32 *offset, u8 homing);
EftTask *func_00182A80(RushBallParam *param);
void func_00182AB8(EftTask *ball);
s32 func_00182B10(EftTask *ball); /* is it gone? */
f32 func_00212970(void); /* 0 to 1, at random */
void func_001EEDB8(f32 *out, f32 *in, f32 length); /* gives a vector a length */
void func_001EEEF0(f32 *out, f32 *in);
s32 func_0020B3D0(s32 side); /* the other side */
f32 func_0030D658(f32 x, f32 y); /* power */

void ShotRow_Init(EftTask *task, void *param);
void ShotRow_Term(EftTask *task);
void ShotRow_Update(EftTask *task);
void ShotRow_PostUpdate(EftTask *task);
void ShotRow_Reset(EftTask *task);
void ShotRowSlot_Init(EftTask *task, void *param);
void ShotRowSlot_Term(EftTask *task);
void ShotRowSlot_Update(EftTask *task);

EftClass gShotRowSlotClass = { ShotRowSlot_Update, ShotRowSlot_Init, ShotRowSlot_Term };
EftClass gShotRowClass = { ShotRow_Update, ShotRow_Init, ShotRow_Term, ShotRow_PostUpdate, ShotRow_Reset };
void ShotRow_UpdateBall(RushBallParam *param, RushBall *ball, s32 time) {
    ShotRowWork *work = param->task->work;

    func_00181F58(ball, work->slot->req.side, NULL, 0);
}

void ShotRow_AddHit(EftTask *task) {
    ShotRowWork *work = task->work;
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

#ifdef NON_MATCHING
void ShotRow_Fire(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotRowWork *work = task->work;
    ShotRowSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    f32 scale = func_0030D658(work->sizeRate, (work->firedNum + work->firedNum % 2) >> 1);
    RushBallParam param;

    if (work->firedNum < work->num) {
        param.flags = 1;
        param.idx = work->firedNum;
        param.unk2 = work->firedNum * (work->delay * 30.0f);
        param.time = slot->req.time * 30.0f;
        param.size = slot->state->size * scale;
        param.unkC = slot->state->size * scale * ShotFx_GetHitScale(&work->fx);
        param.unk10 = 0;
        param.unk11 = 1;
        param.unk12 = 0;
        param.unk13 = 0;
        param.unk14 = 0;
        param.unk15 = 0;
        param.update = ShotRow_UpdateBall;
        param.unk1C = 0;
        param.task = task;
        param.group = group;
        param.slot = slot;
        Vec4_Copy(param.pos, work->pos);
        if (work->firedNum != 0) {
            f32 length = 0.0f;
            s32 place = (work->firedNum + work->firedNum % 2) >> 1;
            f32 size = slot->state->size * ShotFx_GetHitScale(&work->fx);
            VuVec ofs;
            s32 i;

            for (i = 0; i <= place; i++) {
                f32 step = size * func_0030D658(work->sizeRate, i);

                if (i == 0) {
                    step *= 0.5f;
                } else if (i == place) {
                    step *= 0.5f;
                }
                length += step;
            }
            length *= work->firedNum % 2 * 2 - 1;
            func_001EEEF0(ofs, work->move);
            ofs[1] = 0.0f;
            func_001EEDB8(ofs, ofs, length);
            Vec3_Add(param.pos, param.pos, ofs);
            if (work->scatter != 0.0f) {
                f32 range = slot->state->size * ShotFx_GetHitScale(&work->fx) * work->scatter;
                VuVec shift;

                Vec3_Set(shift, (func_00212970() * (range + range) - range), (func_00212970() * (range + range) - range) + range, (func_00212970() * (range + range) - range));
                Vec3_Add(param.pos, param.pos, shift);
            }
        }
        Vec4_Copy(param.prevPos, param.pos);
        Vec4_Set(param.dir, 0.0f, -1.0f, 0.0f, 1.0f);
        Vec4_Sub(param.front, param.prevPos, param.dir);
        param.speed = param.maxSpeed = 0.1f;
        param.turn = param.maxTurn = 0.0f;
        work->ball[work->firedNum] = func_00182A80(&param);
        if (work->ball[work->firedNum] != NULL) {
            work->ballNum++;
        }
        work->firedNum++;
        if (work->firedNum < work->num) {
            ShotRow_Fire(task);
        }
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/shot_row", ShotRow_Fire);
#endif

void ShotRow_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group, u8 isBlast) {
    ShotRowWork *work = task->work;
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
            what = ShotFx_GetAction(side, group, &work->fx, i, j, work->flags & SHOT_FLAG_OVER,
                                    work->flags & SHOT_FLAG_ENDED);
            if (work->flags & FLAG_RESET) {
                what = FX_END;
            }
            if (what) {
                ShotFx_UpdatePart(slot, group, &work->fx, &work->nodes, work->pos, work->dir, i, j,
                                  work->slot->state->size, j, what);
            }
        }
    }
}

void ShotRow_FreeBalls(EftTask *task) {
    ShotRowWork *work = task->work;
    s32 i;

    for (i = 0; i < work->firedNum; i++) {
        if (work->ball[i] != NULL) {
            func_00182AB8(work->ball[i]);
            work->ball[i] = NULL;
        }
    }
    work->ballNum = 0;
    work->firedNum = 0;
}

void ShotRow_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = func_001F3758(task);
    ShotRowWork *work = task->work;
    ShotRowSlotWork *group = owner->work;

    memset(work, 0, sizeof(ShotRowWork));
    work->slot = slot;
    work->speed = slot->state->speed;
    work->size = slot->state->size;
    ShotFx_Init(&group->fx, &work->fx);
    work->state = 0;
    work->num = work->slot->def->num;
    work->sizeRate = 1.0f;
    work->scatter = 0.0f;
    work->delay = 0.0f;
}

void ShotRow_Term(EftTask *task) {
    ShotRowWork *work = task->work;

    if (work->slot->def->unk4) {
        Shot_SetHeldFlagB(work->slot->req.side);
    }
    ShotRow_FreeBalls(task);
}

void ShotRow_Update(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotRowWork *work = task->work;
    ShotRowSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 i;

    if (func_001264F0(slot->req.side)) {
        return;
    }
    ShotNodes_Update(slot, &work->nodes);
    switch (work->state) {
    case 0:
        if (Shot_TestBits(slot->req.side, 2)) {
            work->holdNode = work->nodes.line[0].at[0].node;
            func_00208DE8(slot->req.side, work->hold, work->holdNode);
            EftAim_GetDir(work->dir, work->hold, slot->req.side);
            work->state = 1;
        }
        break;
    case 1:
        work->state = 2;
        break;
    case 2:
        func_00208DE8(slot->req.side, work->hold, work->holdNode);
        if (Shot_TestBits(slot->req.side, 0x10)) {
            Shot_SetHeldFlagA(slot->req.side);
            func_00208DE8(func_0020B3D0(slot->req.side), work->path, NODE_FRONT);
            Vec4_Copy(work->pos, work->path);
            Vec4_Copy(work->prevPos, work->pos);
            EftAim_GetDir(work->dir, work->hold, slot->req.side);
            Vec3_Scale(work->move, work->dir, work->speed);
        }
        if (Shot_TestBits(slot->req.side, 0x40)) {
            work->handNode = work->nodes.line[5].at[0].node;
            func_00208DE8(slot->req.side, work->hand, work->handNode);
            work->flags |= FLAG_HAND;
            ShotRow_Fire(task);
        }
        if (Shot_TestBits(slot->req.side, 4)) {
            work->fireNode = work->nodes.line[1].at[0].node;
            work->state = 3;
        }
        break;
    case 3:
        work->state = 4;
        break;
    case 4:
        Vec4_Copy(work->prevPos, work->pos);
        if (work->fireNode == 0) {
            Vec4_Copy(work->from, work->path);
        } else {
            func_00208DE8(slot->req.side, work->from, work->fireNode);
        }
        if (Shot_TestBits(slot->req.side, 8)) {
            work->flags |= SHOT_FLAG_OVER | FLAG_HIT;
            work->state = 5;
        }
        break;
    case 5:
        work->state = 6;
        break;
    case 6:
        break;
    }
    if (Shot_TestBits(slot->req.side, 0x80)) {
        if (!(work->flags & FLAG_HIT)) {
            work->flags |= SHOT_FLAG_ENDED;
        }
        work->flags |= SHOT_FLAG_OVER | SHOT_FLAG_FREE;
    }
    ShotFx_CheckEnd(&work->fx);
    ShotRow_UpdateFx(slot->req.side, task, &group->fx, 0);
    if (!ShotFx_IsShown(&group->fx, &work->fx) && (work->flags & SHOT_FLAG_FREE)) {
        func_001F3638(task);
    } else if (work->flags & SHOT_FLAG_OVER) {
        if (work->firedNum == 0) {
            work->flags |= SHOT_FLAG_FREE;
        } else {
            for (i = 0; i < work->firedNum; i++) {
                if (work->ball[i] != NULL && func_00182B10(work->ball[i])) {
                    func_00182AB8(work->ball[i]);
                    work->ball[i] = NULL;
                    work->ballNum--;
                }
            }
            if (work->ballNum == 0) {
                work->flags |= SHOT_FLAG_FREE;
            }
        }
    } else if ((slot->def->flags & 1) && (work->flags & FLAG_ACTIVE)) {
        ShotRow_AddHit(task);
    }
}

void ShotRow_PostUpdate(EftTask *task) {
    ShotRowWork *work = task->work;
    s32 isHit;

    if (func_001264F0(work->slot->req.side)) {
        return;
    }
    work->flags &= ~FLAG_BLOCKED;
    isHit = task->result & 1;
    if (task->result & 4) {
        isHit = 1;
    }
    if (isHit) {
        work->flags |= FLAG_BLOCKED;
        Vec3_Copy(work->pos, task->pos);
        work->flags |= SHOT_FLAG_OVER;
        work->flags &= ~FLAG_ACTIVE;
    }
}

void ShotRow_Reset(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotRowWork *work = task->work;
    ShotRowSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (!(work->flags & FLAG_RESET)) {
        work->flags |= FLAG_RESET;
        ShotRow_UpdateFx(slot->req.side, task, &group->fx, 0);
    }
    func_001F3638(task);
}

void ShotRowSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotRowSlotWork *group = task->work;

    Shot_Stub(sizeof(ShotRowSlotWork));
    memset(group, 0, sizeof(ShotRowSlotWork));
    ShotFx_Load(slot, &group->fx);
    func_001F3048(task, 2, sizeof(ShotRowWork));
}

void ShotRowSlot_Term(EftTask *task) {
    ShotRowSlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
}

void ShotRowSlot_Update(EftTask *task) {
    ShotRowSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}
