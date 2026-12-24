#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "battle/stg_col.h"
#include "gfx/collision.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* Kind of attack 0x109: beams to a point that goes round the fighter, with a burst where they meet the stage. */

#define RAY_NUM 5
#define BURST_NUM 5
#define ANGLE_START -0.1570796f
#define ANGLE_STEP 0.0157079604f
#define RADIUS_MAX 700.0f

#define FLAG_HAND 0x10
#define FLAG_STARTED 0x20
#define FLAG_TURNED 0x40
#define FLAG_RAY 0x80
#define FLAG_FIRED 0x100

typedef struct {
    ShotFxGroup fx;
} ShotOrbitSlotWork; /* 0x1E80 */

typedef struct {
    s32 unk0;
    EftTask *task;
} ShotRay; /* 0x8 */

typedef struct {
    s32 isUsed;
    f32 time;
    VuVec pos; /* 0x10 */
} ShotBurst; /* 0x20 */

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
    f32 radius; /* 0xAA0 */
    f32 angle;
    f32 angleStep;
    s32 rayNum;
    ShotRay ray[RAY_NUM]; /* 0xAB0 */
    ShotBurst burst[BURST_NUM]; /* 0xAE0 */
} ShotOrbitWork; /* 0xB80 */

EftTask *func_00191600(ShotRayParam *param);
s32 func_00191728(EftTask *ray);
void ShotEvent_TellKeep(s32 side);
void func_0019F3B0(f32 *pos, s32 arg1);
s32 func_0020B3D0(s32 side); /* the other side */
void func_00295CC0(ColSeg *seg, f32 *from, f32 *to);
f32 func_0030D610(f32 x); /* arc sine (guess) */

void ShotOrbit_AddBurst(EftTask *task);
s32 ShotOrbit_UpdateBursts(EftTask *task);
void ShotOrbit_InitTurn(EftTask *task);
void ShotOrbit_Turn(EftTask *task);
void ShotOrbit_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group);
ShotRay *ShotOrbit_FindRay(ShotOrbitWork *work);
s32 ShotOrbit_UpdateRays(EftTask *task);
void ShotOrbit_Init(EftTask *task, void *param);
void ShotOrbit_Term(EftTask *task);
void ShotOrbit_Update(EftTask *task);
void ShotOrbit_PostUpdate(EftTask *task);
void ShotOrbit_Reset(EftTask *task);
void ShotOrbit_Draw(EftTask *task);
void ShotOrbitSlot_Init(EftTask *task, void *param);
void ShotOrbitSlot_Term(EftTask *task);
void ShotOrbitSlot_Update(EftTask *task);
void ShotOrbitSlot_Reset(EftTask *task);

EftClass gShotOrbitSlotClass = { ShotOrbitSlot_Update, ShotOrbitSlot_Init, ShotOrbitSlot_Term, NULL, ShotOrbitSlot_Reset };
EftClass gShotOrbitClass = { ShotOrbit_Update, ShotOrbit_Init, ShotOrbit_Term, ShotOrbit_PostUpdate, ShotOrbit_Reset, ShotOrbit_Draw };

#ifdef NON_MATCHING
/* The original keeps the address of the place beside that of the burst. */
/* A burst where the beam meets the stage. */
void ShotOrbit_AddBurst(EftTask *task) {
    ShotOrbitWork *work = task->work;
    StgColHit *hit = StgCol_GetHit();
    VuVec normal;
    VuVec dir;
    s32 i;

    for (i = 0; i < BURST_NUM; i++) {
        ShotBurst *burst = &work->burst[i];

        if (!burst->isUsed) {
            burst->time = 0.0f;
            burst->isUsed = 1;
            Vec4_Copy(burst->pos, hit->pos);
            Vec3_Sub(dir, work->from, burst->pos);
            Vec3_Normalize(dir, dir);
            Vec3_Scale(dir, dir, 0.0f);
            Vec3_Add(burst->pos, burst->pos, dir);
            burst->pos[3] = 1.0f;
            Vec4_Copy(work->pos, burst->pos);
            if (hit->obj >= 0) {
                Vec3_Sub(normal, work->pos, work->from);
                Vec3_Normalize(normal, normal);
                normal[3] = 1.0f;
            }
            break;
        }
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/shot_orbit", ShotOrbit_AddBurst);
#endif

#ifdef NON_MATCHING
/* The two addresses of the loop are made and stepped in the other order. */
s32 ShotOrbit_UpdateBursts(EftTask *task) {
    ShotOrbitWork *work = task->work;
    ShotSlot *slot = work->slot;
    s32 isAlive = 0;
    ShotBurst *bursts = work->burst;
    s32 i;

    for (i = 0; i < BURST_NUM; i++) {
        f32 *pos = work->burst[i].pos;

        if (bursts[i].isUsed) {
            if (bursts[i].time <= 0.0f) {
                func_0019F3B0(pos, slot->def->unkC);
                bursts[i].isUsed = 0;
            } else {
                bursts[i].time -= 1.0f;
                isAlive = 1;
            }
        }
    }
    return isAlive;
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/shot_orbit", ShotOrbit_UpdateBursts);
#endif

void ShotOrbit_InitTurn(EftTask *task) {
    ShotOrbitWork *work = task->work;
    ShotSlot *slot = work->slot;
    s32 other = func_0020B3D0(slot->req.side);
    VuVec pos;
    VuVec diff;

    func_00208DE8(slot->req.side, diff, NODE_CENTER);
    func_00208DE8(other, pos, NODE_CENTER);
    Vec4_Sub(diff, pos, diff);
    work->radius = sqrtf(Vec3_Dot(diff, diff));
    if (work->radius > RADIUS_MAX) {
        work->radius = RADIUS_MAX;
    }
    work->angleStep = ANGLE_STEP;
    work->angle = ANGLE_START;
}

/* Turns the point round the fighter. */
void ShotOrbit_Turn(EftTask *task) {
    ShotOrbitWork *work = task->work;
    VuMtx turn;
    VuMtx aim;
    f32 pitch;
    f32 yaw;

    Vec4_Set(work->pos, 0.0f, 0.0f, work->radius, 1.0f);
    Mtx_StoreIdentity(turn);
    Mtx_RotateY(turn, turn, work->angle);
    Mtx_MulVec4(work->pos, turn, work->pos);
    pitch = func_0030D610(-work->dir[1]);
    yaw = atan2f(work->dir[0], work->dir[2]);
    Mtx_RotateX(aim, turn, pitch);
    Mtx_RotateY(aim, aim, yaw);
    Mtx_MulVec4(work->pos, aim, work->pos);
    if (!(work->flags & FLAG_TURNED)) {
        Vec3_Add(work->prevPos, work->pos, work->from);
        work->flags |= FLAG_TURNED;
    } else {
        Vec3_Normalize(work->prevPos, work->pos);
    }
    Vec3_Add(work->pos, work->pos, work->from);
    work->angle += work->angleStep;
    if (work->angle > 3.1415927f) {
        work->angle -= 6.2831853f;
    }
}

void ShotOrbit_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group) {
    ShotOrbitWork *work = task->work;
    ShotSlot *slot = work->slot;
    ShotFxSort *sort;
    s32 what;
    s32 i;
    s32 j;

    for (i = 0; i < SHOT_FX_SORT_NUM; i++) {
        sort = &group->sort[i];
        for (j = 0; j < sort->num; j++) {
            if (sort->part[j].start == 2 && (sort->part[j].kind == 1 || sort->part[j].kind == 2)) {
                continue;
            }
            what = ShotFx_GetAction(side, group, &work->fx, i, j, work->flags & SHOT_FLAG_OVER,
                                    work->flags & SHOT_FLAG_ENDED);
            if (what) {
                ShotFx_UpdatePart(slot, group, &work->fx, &work->nodes, work->pos, work->dir, i, j, work->size, j, what);
            }
        }
    }
}

ShotRay *ShotOrbit_FindRay(ShotOrbitWork *work) {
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

s32 ShotOrbit_UpdateRays(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotOrbitWork *work = task->work;
    ShotOrbitSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isAlive = 0;
    s32 i;

    if (!(work->flags & SHOT_FLAG_OVER)) {
        if (Shot_TestBits(slot->req.side, 4)) {
            ShotRay *ray = ShotOrbit_FindRay(work);

            if (ray) {
                VuVec dir;
                ShotRayParam param;

                Vec3_Sub(dir, work->pos, work->from);
                Vec3_Normalize(dir, dir);
                dir[3] = 1.0f;
                param = (ShotRayParam){ slot, &group->fx, &work->nodes, work->pos, dir, work->rayNum, RAY_NUM, 2, 1, 1.0f, work->size, 0.0f };
                ray->task = func_00191600(&param);
                work->rayNum++;
                work->flags |= FLAG_RAY;
            }
            ShotEvent_TellKeep(slot->req.side);
        }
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

void ShotOrbit_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = func_001F3758(task);
    ShotOrbitWork *work = task->work;
    ShotOrbitSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotOrbitWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->size = state->size;
    ShotFx_Init(&group->fx, &work->fx);
    ShotOrbit_InitTurn(task);
}

void ShotOrbit_Term(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotOrbitWork *work = task->work;
    ShotOrbitSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotFx_Term(&group->fx, &work->fx);
    if (slot->def->unk4) {
        Shot_SetHeldFlagA(slot->req.side);
    }
}

void ShotOrbit_Update(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotOrbitWork *work = task->work;
    ShotOrbitSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isNext = 0;
    s32 isRay;
    s32 isBurst;
    s32 isShown;

    if (func_001264F0(slot->req.side)) {
        return;
    }
    ShotNodes_Update(slot, &work->nodes);
    if (!(work->flags & FLAG_STARTED)) {
        if (Shot_TestBits(slot->req.side, 2)) {
            task->state = 0;
            work->flags |= FLAG_STARTED;
        }
    }
    if (work->flags & FLAG_STARTED) {
        switch (task->state) {
        case 0:
            if (Shot_TestBits(slot->req.side, 2)) {
                work->holdNode = work->nodes.line[0].at[0].node;
                func_00208DE8(slot->req.side, work->hold, work->holdNode);
                EftAim_GetDir(work->dir, work->hold, slot->req.side);
                task->state = 1;
            }
            break;
        case 1:
            isNext = 1;
            break;
        case 2:
            func_00208DE8(slot->req.side, work->hold, work->holdNode);
            if (Shot_TestBits(slot->req.side, 0x40)) {
                work->handNode = work->nodes.line[5].at[0].node;
                func_00208DE8(slot->req.side, work->hold, work->handNode);
                work->flags |= FLAG_HAND;
            }
            if (Shot_TestBits(slot->req.side, 4)) {
                task->state = 3;
            }
            break;
        case 3:
            isNext = 1;
            break;
        case 4:
            break;
        case 5:
            isNext = 1;
            break;
        }
    }
    if (!(work->flags & FLAG_FIRED)) {
        if (Shot_TestBits(slot->req.side, 4)) {
            work->fireNode = work->nodes.line[1].at[0].node;
            func_00208DE8(slot->req.side, work->from, work->fireNode);
            Vec4_Copy(work->path, work->from);
            Vec4_Copy(work->pos, work->path);
            Vec4_Copy(work->prevPos, work->pos);
            EftAim_GetDir(work->dir, work->pos, slot->req.side);
            work->flags |= FLAG_FIRED;
        }
    }
    if (work->flags & FLAG_FIRED) {
        func_00208DE8(slot->req.side, work->from, work->fireNode);
        ShotOrbit_Turn(task);
        if (Shot_TestBits(slot->req.side, 4)) {
            ColSeg seg;

            func_00295CC0(&seg, work->from, work->pos);
            if (StgCol_TraceSegment(&seg)) {
                ShotOrbit_AddBurst(task);
            }
        }
        if (Shot_TestBits(slot->req.side, 8)) {
            work->flags |= SHOT_FLAG_OVER | SHOT_FLAG_HIT;
        }
    }
    isRay = ShotOrbit_UpdateRays(task);
    if ((work->flags & FLAG_RAY) && !isRay) {
        work->flags |= SHOT_FLAG_OVER;
    }
    if (Shot_TestBits(slot->req.side, 0x80)) {
        if (!(work->flags & SHOT_FLAG_HIT)) {
            work->flags |= SHOT_FLAG_ENDED;
        }
        work->flags |= SHOT_FLAG_OVER;
    }
    ShotFx_CheckEnd(&work->fx);
    ShotOrbit_UpdateFx(slot->req.side, task, &group->fx);
    isShown = ShotFx_IsShown(&group->fx, &work->fx) != 0;
    if (isNext) {
        task->state++;
    }
    isBurst = ShotOrbit_UpdateBursts(task);
    if (!isShown && !isBurst && (work->flags & SHOT_FLAG_FREE)) {
        func_001F3638(task);
    } else if (work->flags & SHOT_FLAG_OVER) {
        work->flags |= SHOT_FLAG_FREE;
    }
}

void ShotOrbit_PostUpdate(EftTask *task) {
    ShotOrbitWork *work = task->work;

    if (func_001264F0(work->slot->req.side)) {
        return;
    }
    if (task->hit & 4) {
        Vec3_Copy(work->pos, task->pos);
    }
}

void ShotOrbit_Reset(EftTask *task) {
    func_001F3638(task);
}

void ShotOrbit_Draw(EftTask *task) {
}

void ShotOrbitSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotOrbitSlotWork *group = task->work;

    Shot_Stub(sizeof(ShotOrbitSlotWork));
    memset(group, 0, sizeof(ShotOrbitSlotWork));
    ShotFx_Load(slot, &group->fx);
    func_001F3048(task, 3, sizeof(ShotOrbitWork));
}

void ShotOrbitSlot_Term(EftTask *task) {
    ShotOrbitSlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
}

void ShotOrbitSlot_Update(EftTask *task) {
    ShotOrbitSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotOrbitSlot_Reset(EftTask *task) {
}
