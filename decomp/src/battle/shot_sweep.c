#include "include_asm.h"
#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "battle/stg_col.h"
#include "gfx/collision.h"
#include "sys/math3d.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* A kind of attack whose beam sweeps over the stage and leaves explosions behind. */

#define PI 3.1415927f
#define TWO_PI 6.2831853f
#define MARK_NUM 15
#define MARK_TIME 15.0f /* in pictures, until it explodes */
#define MAX_DIST 800.0f

#define FLAG_HIT 0x8
#define FLAG_FIRED 0x10
#define FLAG_HAND 0x20
#define FLAG_STARTED 0x40
#define FLAG_AIMED 0x80

typedef struct {
    ShotFxGroup fx;
} ShotSweepSlotWork; /* 0x1E80 */

/* A place of the stage that the beam has touched. */
typedef struct {
    s32 isUsed;
    f32 time;
    VuVec pos; /* 0x10 */
} SweepMark; /* 0x20 */

typedef struct {
    s32 flags;
    s32 holdNode;
    s32 fireNode;
    s32 handNode;
    f32 speed; /* 0x10 */
    f32 size;
    VuVec dir; /* 0x20 */
    VuVec hold;
    VuVec from; /* 0x40 */
    VuVec hand;
    VuVec path; /* 0x60 */
    VuVec pos;
    VuVec prevPos; /* 0x80 */
    VuVec move;
    ShotSlot *slot; /* 0xA0 */
    ShotFx fx;
    ShotNodes nodes; /* 0x850 */
    f32 dist; /* 0xAA0 */
    f32 angle; /* from the straight line to the opponent */
    f32 turn; /* in each picture */
    SweepMark mark[MARK_NUM]; /* 0xAB0 */
} ShotSweepWork; /* 0xC90 */

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

void HitSpark_Emit3(f32 *pos, s32 arg1);
s32 Side_GetOther(s32 side); /* the other side */
void func_00295CC0(ColSeg *seg, f32 *from, f32 *to);
f32 asinf(f32 x); /* arc sine (guess) */
s32 EftAim_GetDirOnce(ShotSlot *slot, f32 *dir, f32 *pos, s32 side);

void ShotSweep_Init(EftTask *task, void *param);
void ShotSweep_Term(EftTask *task);
void ShotSweep_Update(EftTask *task);
void ShotSweep_PostUpdate(EftTask *task);
void ShotSweep_Reset(EftTask *task);
void ShotSweep_Draw(EftTask *task);
void ShotSweepSlot_Init(EftTask *task, void *param);
void ShotSweepSlot_Term(EftTask *task);
void ShotSweepSlot_Update(EftTask *task);
void ShotSweepSlot_Reset(EftTask *task);

EftClass gShotSweepSlotClass = { ShotSweepSlot_Update, ShotSweepSlot_Init, ShotSweepSlot_Term, NULL, ShotSweepSlot_Reset };
EftClass gShotSweepClass = { ShotSweep_Update, ShotSweep_Init, ShotSweep_Term, ShotSweep_PostUpdate, ShotSweep_Reset, ShotSweep_Draw };
#ifdef NON_MATCHING
void ShotSweep_AddMark(EftTask *task) {
    ShotSweepWork *work = task->work;
    StgColHit *hit = StgCol_GetHit();
    VuVec dir;
    VuVec back;
    s32 i;

    for (i = 0; i < MARK_NUM; i++) {
        f32 *pos = work->mark[i].pos;

        if (!work->mark[i].isUsed) {
            f32 radius;

            work->mark[i].time = MARK_TIME;
            work->mark[i].isUsed = 1;
            Vec4_Copy(pos, hit->pos);
            radius = work->size * ShotFx_GetHitScale(&work->fx);
            Vec3_Sub(back, work->from, pos);
            Vec3_Normalize(back, back);
            Vec3_Scale(back, back, radius * 0.5f);
            Vec3_Add(pos, pos, back);
            work->mark[i].pos[3] = 1.0f;
            Vec4_Copy(work->pos, pos);
            if (hit->obj >= 0) {
                Vec3_Sub(dir, work->pos, work->from);
                Vec3_Normalize(dir, dir);
                dir[3] = 1.0f;
                StageObj_Break(hit->obj, dir);
            }
            break;
        }
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/shot_sweep", ShotSweep_AddMark);
#endif

/* 0: there are none left. */
s32 ShotSweep_UpdateMarks(EftTask *task) {
    ShotSweepWork *work = task->work;
    ShotSlot *slot = work->slot;
    s32 isAny = 0;
    s32 i;
    s32 last = 0;

    for (i = 0; i < MARK_NUM; i++) {
        f32 *pos = work->mark[i].pos;

        if (work->mark[i].isUsed) {
            if (work->mark[i].time <= 0.0f) {
                HitSpark_Emit3(pos, slot->def->unkC);
                work->mark[i].isUsed = 0;
            } else {
                work->mark[i].time -= 1.0f;
                isAny = 1;
            }
        }
        if (i > last) { /* never read, but only so the loop counts upwards (guess) */
            last = i;
        }
    }
    return isAny;
}

void ShotSweep_InitAim(EftTask *task) {
    ShotSweepWork *work = task->work;
    ShotSlot *slot = work->slot;
    s32 other = Side_GetOther(slot->req.side);
    VuVec to;
    VuVec diff;

    Side_GetNodePos(slot->req.side, diff, NODE_CENTER);
    Side_GetNodePos(other, to, NODE_CENTER);
    Vec4_Sub(diff, to, diff);
    work->dist = sqrtf(Vec3_Dot(diff, diff)) + 50.0f;
    if (work->dist > MAX_DIST) {
        work->dist = MAX_DIST;
    }
    work->turn = 0.018849554f;
    work->angle = -0.20734509f;
}

void ShotSweep_UpdateAim(EftTask *task) {
    ShotSweepWork *work = task->work;
    ShotSlot *slot = work->slot;
    s32 other = Side_GetOther(slot->req.side);
    VuMtx side;
    VuMtx turn;
    VuVec diff;
    VuVec to;
    f32 pitch;
    f32 yaw;

    Side_GetNodePos(slot->req.side, diff, NODE_CENTER);
    Side_GetNodePos(other, to, NODE_CENTER);
    Vec4_Sub(diff, to, diff);
    work->dist = sqrtf(Vec3_Dot(diff, diff)) + 50.0f;
    if (work->dist > MAX_DIST) {
        work->dist = MAX_DIST;
    }
    Vec4_Set(work->pos, 0.0f, 0.0f, work->dist, 1.0f);
    Mtx_StoreIdentity(side);
    Mtx_RotateY(side, side, work->angle);
    Mtx_MulVec4(work->pos, side, work->pos);
    pitch = asinf(-work->dir[1]);
    yaw = atan2f(work->dir[0], work->dir[2]);
    Mtx_RotateX(turn, side, pitch);
    Mtx_RotateY(turn, turn, yaw);
    Mtx_MulVec4(work->pos, turn, work->pos);
    if (!(work->flags & FLAG_AIMED)) {
        Vec3_Add(work->prevPos, work->pos, work->from);
        work->flags |= FLAG_AIMED;
    } else {
        Vec3_Normalize(work->prevPos, work->pos);
    }
    Vec3_Add(work->pos, work->pos, work->from);
    work->angle += work->turn;
    if (work->angle > PI) {
        work->angle -= TWO_PI;
    }
}

void ShotSweep_AddHit(EftTask *task) {
    ShotSweepWork *work = task->work;
    Effect *effect = EftHit_GetNew();
    f32 radius = work->size * ShotFx_GetHitScale(&work->fx) * 1.5f;
    ColCapsule *cur;
    ColCapsule *prev;

    *(EffectPath *)effect->from = *(EffectPath *)work->path;
    effect->task = task;
    effect->data = (EffectData *)work->slot;
    effect->flags |= 0x40;
    cur = EftHitArena_AllocBeam();
    prev = EftHitArena_AllocBeam();
    func_00295988(cur, work->from, work->pos, radius);
    func_00295988(prev, work->from, work->prevPos, radius);
    EftHit_SetShapeBeams(effect, cur, prev);
    EftHit_Add(effect);
}

void ShotSweep_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group) {
    ShotSweepWork *work = task->work;
    ShotSlot *slot = work->slot;
    ShotFxSort *sort;
    s32 what;
    s32 i;
    s32 j;

    for (i = 0; i < SHOT_FX_SORT_NUM; i++) {
        sort = &group->sort[i];
        for (j = 0; j < sort->num; j++) {
            what = ShotFx_GetAction(side, group, &work->fx, i, j, work->flags & SHOT_FLAG_OVER,
                                 work->flags & SHOT_FLAG_ENDED);
            if (what) {
                ShotFx_UpdatePart(slot, group, &work->fx, &work->nodes, work->pos, work->dir, i, j, work->size, j, what);
            }
        }
    }
}

void ShotSweep_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = EftTask_GetOwner(task);
    ShotSweepWork *work = task->work;
    ShotSweepSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotSweepWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->size = state->size;
    ShotFx_Init(&group->fx, &work->fx);
    ShotSweep_InitAim(task);
}

void ShotSweep_Term(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotSweepWork *work = task->work;
    ShotSweepSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotFx_Term(&group->fx, &work->fx);
    if (slot->def->unk4) {
        Shot_SetHeldFlagA(slot->req.side);
    }
}

void ShotSweep_Update(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotSweepWork *work = task->work;
    ShotSweepSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isNext = 0;
    s32 isShown;
    s32 isAny;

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
                Side_GetNodePos(slot->req.side, work->hold, work->holdNode);
                EftAim_GetDir(work->dir, work->hold, slot->req.side);
                task->state = 1;
            }
            break;
        case 1:
            isNext = 1;
            break;
        case 2:
            Side_GetNodePos(slot->req.side, work->hold, work->holdNode);
            if (Shot_TestBits(slot->req.side, 0x40)) {
                work->handNode = work->nodes.line[5].at[0].node;
                Side_GetNodePos(slot->req.side, work->hand, work->handNode);
                work->flags |= FLAG_HAND;
            }
            if (Shot_TestBits(slot->req.side, 4)) {
                work->flags |= FLAG_FIRED;
                work->fireNode = work->nodes.line[1].at[0].node;
                Side_GetNodePos(slot->req.side, work->from, work->fireNode);
                Vec4_Copy(work->path, work->from);
                Vec4_Copy(work->pos, work->path);
                Vec4_Copy(work->prevPos, work->pos);
                EftAim_GetDirOnce(slot, work->dir, work->pos, slot->req.side);
                Vec3_Scale(work->move, work->dir, work->speed);
                task->state = 3;
            }
            break;
        case 3:
            isNext = 1;
            break;
        case 4: {
            ColSeg seg;

            Side_GetNodePos(slot->req.side, work->from, work->fireNode);
            ShotSweep_UpdateAim(task);
            func_00295CC0(&seg, work->from, work->pos);
            if (StgCol_TraceSegment(&seg)) {
                ShotSweep_AddMark(task);
            }
            if (Shot_TestBits(slot->req.side, 8)) {
                work->flags |= SHOT_FLAG_OVER | FLAG_HIT;
                task->state = 5;
            }
            break;
        }
        case 5:
            isNext = 1;
            break;
        }
    }
    if (Shot_TestBits(slot->req.side, 0x80)) {
        if (!(work->flags & FLAG_HIT)) {
            work->flags |= SHOT_FLAG_ENDED;
        }
        work->flags |= SHOT_FLAG_OVER;
    }
    ShotFx_CheckEnd(&work->fx);
    ShotSweep_UpdateFx(slot->req.side, task, &group->fx);
    isShown = ShotFx_IsShown(&group->fx, &work->fx) != 0;
    if (isNext) {
        task->state++;
    }
    isAny = ShotSweep_UpdateMarks(task);
    if (!isShown && !isAny && (work->flags & SHOT_FLAG_FREE)) {
        EftTask_End(task);
    } else if (work->flags & SHOT_FLAG_OVER) {
        work->flags |= SHOT_FLAG_FREE;
    } else if ((slot->def->flags & 1) && (work->flags & FLAG_FIRED)) {
        ShotFx_GrowHit(&group->fx, &work->fx);
        ShotSweep_AddHit(task);
    }
}

void ShotSweep_PostUpdate(EftTask *task) {
    ShotSweepWork *work = task->work;

    if (func_001264F0(work->slot->req.side)) {
        return;
    }
    if (task->hit & 4) {
        Vec3_Copy(work->pos, task->pos);
    }
    if (task->hit & 1) {
        work->flags &= ~FLAG_FIRED;
    } else if (task->hit & 2) {
        work->flags &= ~FLAG_FIRED;
    }
}

void ShotSweep_Reset(EftTask *task) {
    EftTask_End(task);
}

void ShotSweep_Draw(EftTask *task) {
}

void ShotSweepSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotSweepSlotWork *group = task->work;

    Shot_Stub(sizeof(ShotSweepSlotWork));
    memset(group, 0, sizeof(ShotSweepSlotWork));
    ShotFx_Load(slot, &group->fx);
    EftTask_MakeGroup(task, 3, sizeof(ShotSweepWork));
}

void ShotSweepSlot_Term(EftTask *task) {
    ShotSweepSlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
}

void ShotSweepSlot_Update(EftTask *task) {
    ShotSweepSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotSweepSlot_Reset(EftTask *task) {
}
