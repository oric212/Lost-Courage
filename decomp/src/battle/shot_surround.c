#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "gfx/collision.h"
#include "sys/math3d.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* A kind of attack that sets orbs around the opponent, one after the other, and then sends them all at them. */

#define ORB_NUM 10
#define NODE_TARGET 0x11 /* guess */
#define PI 3.1415927f
#define RAND_FLOAT() ((f32)rand() / 2147483647.0f)

#define FLAG_FIRED 0x10
#define FLAG_BLOCKED 0x20
#define FLAG_HAND 0x40
#define FLAG_STARTED 0x80
#define FLAG_RESET 0x100

#define FLAG_ALL_THERE 0x200
#define FLAG_THROWN 0x400
#define FLAG_SENT 0x800

#define ORB_USED 1
#define ORB_THERE 2

typedef struct {
    ShotFxGroup fx;
} ShotSurroundSlotWork; /* 0x1E80 */

typedef struct {
    s32 flags;
    EftTask *task;
    VuVec pos; /* 0x10: its place around the opponent */
    VuVec move; /* the way there from the hand */
    f32 phase; /* 0x30: of its floating up and down */
    f32 time;
    f32 endTime;
} NOrb; /* 0x40 */

typedef struct {
    s32 flags;
    s32 holdNode;
    s32 fireNode;
    s32 handNode;
    s32 num; /* 0x10: orbs asked for */
    f32 speed;
    f32 baseSize;
    f32 size;
    f32 charge; /* 0x20 */
    VuVec dir; /* 0x30 */
    VuVec hold;
    VuVec from;
    VuVec hand;
    VuVec path;
    VuVec pos;
    VuVec prevPos;
    VuVec move;
    ShotSlot *slot; /* 0xB0 */
    ShotFx fx;
    ShotNodes nodes; /* 0x860 */
    NOrb orb[ORB_NUM]; /* 0xAB0 */
    s32 count; /* 0xD30 */
} ShotSurroundWork; /* 0xD40 */

f32 func_0020A068(s32 side); /* how long the attack was held (guess) */
s32 EftAim_GetDirOnce(ShotSlot *slot, f32 *dir, f32 *pos, s32 side);
void ShotEvent_TellKeep(s32 side);
s32 func_0020B3D0(s32 side); /* the other side */
f32 func_00207EE8(s32 side); /* guess: height of the fighter */
s32 func_001917B0(EftTask *ball, u8 isHeld, f32 *pos);
s32 func_00191838(EftTask *ball, f32 *dir);
s32 func_00191960(EftTask *ball, u8 isHeld);
s32 func_00191A18(EftTask *ball, f32 delay);

void ShotSurround_Init(EftTask *task, void *param);
void ShotSurround_Term(EftTask *task);
void ShotSurround_Update(EftTask *task);
void ShotSurround_PostUpdate(EftTask *task);
void ShotSurround_Reset(EftTask *task);
void ShotSurround_Draw(EftTask *task);
void ShotSurroundSlot_Init(EftTask *task, void *param);
void ShotSurroundSlot_Term(EftTask *task);
void ShotSurroundSlot_Update(EftTask *task);
void ShotSurroundSlot_Reset(EftTask *task);

EftClass gShotSurroundSlotClass = { ShotSurroundSlot_Update, ShotSurroundSlot_Init, ShotSurroundSlot_Term, NULL, ShotSurroundSlot_Reset };
EftClass gShotSurroundClass = { ShotSurround_Update, ShotSurround_Init, ShotSurround_Term, ShotSurround_PostUpdate, ShotSurround_Reset, ShotSurround_Draw };

void ShotSurround_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group, u8 isBlast) {
    ShotSurroundWork *work = task->work;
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

/* Throws the next orb to its place around the opponent. */
void ShotSurround_ThrowOrb(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotSurroundWork *work = task->work;
    ShotSurroundSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 other = func_0020B3D0(slot->req.side);
    NOrb *orb = &work->orb[work->count];
    VuMtx m;
    VuVec target;
    VuVec dir;
    VuVec diff;
    f32 angle;
    f32 scale;

    if (orb != NULL) {
        ShotRayParam param;

        param = (ShotRayParam){ slot, &group->fx, &work->nodes, work->path, work->dir, work->count, ORB_NUM, 2, 1, 0.0f, work->size, slot->state->speed };
        orb->task = func_00191600(&param);
        func_00191960(orb->task, 1);
        if (work->num >= slot->def->num) {
            func_001919C8(orb->task);
        }
        orb->flags |= ORB_USED;
        func_00208DE8(other, target, NODE_TARGET);
        angle = work->count / 10.0f * PI * 2.0f;
        if (angle >= PI) {
            angle -= PI * 2.0f;
        }
        Mtx_StoreIdentity(m);
        Mtx_RotateY(m, m, angle);
        Vec4_Set(dir, 0.0f, 0.0f, -1.0f, 1.0f);
        Mtx_MulVec4(dir, m, dir);
        Vec3_Sub(diff, target, work->path);
        angle = atan2f(diff[0], diff[2]);
        Mtx_StoreIdentity(m);
        Mtx_RotateY(m, m, angle);
        Mtx_MulVec4(dir, m, dir);
        scale = func_00207EE8(other) / 19.35f;
        if (scale < 0.7f) {
            scale = 0.7f;
        }
        dir[0] *= scale * 100.0f;
        dir[1] -= scale * (RAND_FLOAT() * 3.0f + 50.0f);
        dir[2] *= scale * 100.0f;
        Vec3_Add(orb->pos, target, dir);
        Vec4_Copy(dir, orb->pos);
        orb->phase = RAND_FLOAT() * PI;
        dir[1] += sinf(orb->phase) * 10.0f;
        Vec3_Sub(orb->move, dir, work->path);
        orb->endTime = sqrtf(Vec3_Dot(orb->move, orb->move)) / slot->state->speed;
        orb->time = 0.0f;
        work->count++;
        work->flags |= FLAG_THROWN;
    }
}

/* An orb at its place floats up and down. */
void ShotSurround_FloatOrb(NOrb *orb) {
    VuVec pos;

    Vec4_Copy(pos, orb->pos);
    pos[1] += sinf(orb->phase) * 10.0f;
    orb->phase += PI * 0.06f;
    if (orb->phase >= PI) {
        orb->phase -= PI * 2.0f;
    }
    func_001917B0(orb->task, 1, pos);
}

/* Returns whether any orb is left. */
s32 ShotSurround_UpdateOrbs(EftTask *task) {
    ShotSurroundWork *work = task->work;
    ShotSlot *slot = work->slot;
    s32 isAlive = 0;
    s32 isAllThere = 1;
    s32 other = func_0020B3D0(slot->req.side);
    s32 i;
    VuVec pos;
    VuVec dir;
    VuVec target;

    for (i = 0; i < ORB_NUM; i++) {
        if (func_00191728(work->orb[i].task)) {
            isAlive = 1;
        } else {
            work->orb[i].task = NULL;
        }
    }
    if (!(work->flags & FLAG_ALL_THERE)) {
        if (!(work->flags & SHOT_FLAG_OVER) && Shot_TestBits(slot->req.side, 4)) {
            work->num++;
            EftAim_GetDirOnce(slot, work->dir, work->path, slot->req.side);
            ShotSurround_ThrowOrb(task);
            ShotEvent_TellKeep(slot->req.side);
        }
        for (i = 0; i < ORB_NUM; i++) {
            NOrb *orb = &work->orb[i];

            if (orb->task != NULL) {
                if (!(orb->flags & ORB_THERE)) {
                    Vec3_ScaleAdd(pos, orb->move, orb->time / orb->endTime, work->path);
                    func_001917B0(orb->task, 1, pos);
                    orb->time += 1.0f;
                    if (orb->time > orb->endTime) {
                        orb->flags |= ORB_THERE;
                    }
                } else {
                    ShotSurround_FloatOrb(orb);
                }
            } else if (orb->flags & ORB_USED) {
                orb->flags |= ORB_THERE;
            }
        }
        for (i = 0; i < ORB_NUM; i++) {
            NOrb *orb = &work->orb[i];

            if (!(orb->flags & ORB_THERE)) {
                isAllThere = 0;
                break;
            }
        }
        if (isAllThere) {
            for (i = 0; i < ORB_NUM; i++) {
                if (work->orb[i].task != NULL) {
                    func_00191960(work->orb[i].task, 0);
                }
            }
            Shot_SetHeldFlagA(slot->req.side);
            work->flags |= FLAG_ALL_THERE;
        }
    } else {
        if (!(work->flags & FLAG_SENT)) {
            for (i = 0; i < ORB_NUM; i++) {
                NOrb *orb = &work->orb[i];

                if (orb->task != NULL) {
                    ShotSurround_FloatOrb(orb);
                }
            }
        }
        if (Shot_TestBits(slot->req.side, 0x40)) {
            f32 delay;

            func_00208DE8(other, target, NODE_TARGET);
            delay = 0.0f;
            for (i = 0; i < ORB_NUM; i++) {
                NOrb *orb = &work->orb[i];

                if (orb->task != NULL) {
                    func_001917B0(orb->task, 0, NULL);
                    Vec3_Sub(dir, target, orb->pos);
                    Vec3_Normalize(dir, dir);
                    func_00191838(orb->task, dir);
                    func_00191A18(orb->task, delay);
                    delay += 1.0f;
                }
            }
            work->flags |= FLAG_SENT;
        }
    }
    for (i = 0; i < ORB_NUM; i++) {
        if (func_00191728(work->orb[i].task)) {
            isAlive = 1;
        } else {
            work->orb[i].task = NULL;
        }
    }
    return isAlive;
}

void ShotSurround_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = func_001F3758(task);
    ShotSurroundWork *work = task->work;
    ShotSurroundSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotSurroundWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->baseSize = state->size;
    work->size = state->size;
    ShotFx_Init(&group->fx, &work->fx);
}

void ShotSurround_Term(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotSurroundWork *work = task->work;
    ShotSurroundSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotFx_Term(&group->fx, &work->fx);
    if (!(work->flags & FLAG_ALL_THERE)) {
        Shot_SetHeldFlagA(slot->req.side);
    }
    if (slot->def->unk4) {
        Shot_SetHeldFlagB(slot->req.side);
    }
}

void ShotSurround_Update(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotSurroundWork *work = task->work;
    ShotSurroundSlotWork *group = owner->work;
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
    isAlive = ShotSurround_UpdateOrbs(task);
    if ((work->flags & FLAG_THROWN) && !isAlive) {
        work->flags |= SHOT_FLAG_OVER;
    }
    ShotFx_CheckEnd(&work->fx);
    ShotSurround_UpdateFx(slot->req.side, task, &group->fx, 0);
    isShown = ShotFx_IsShown(&group->fx, &work->fx) != 0;
    if (isNext) {
        task->state++;
    }
    if (!isAlive && !isShown && (work->flags & SHOT_FLAG_FREE)) {
        func_001F3638(task);
    } else if (work->flags & SHOT_FLAG_OVER) {
        work->flags |= SHOT_FLAG_FREE;
    }
}

void ShotSurround_PostUpdate(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotSurroundWork *work = task->work;
    ShotSurroundSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (func_001264F0(slot->req.side)) {
        return;
    }
    if ((u16)task->result & 1) {
        Vec3_Copy(work->pos, task->pos);
        ShotSurround_UpdateFx(slot->req.side, task, &group->fx, 1);
        if (!(work->flags & FLAG_BLOCKED)) {
            work->flags |= FLAG_BLOCKED;
        }
    }
    if ((u16)task->result & 4) {
        work->flags |= SHOT_FLAG_OVER;
    }
}

void ShotSurround_Reset(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotSurroundWork *work = task->work;
    ShotSurroundSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (!(work->flags & FLAG_RESET)) {
        work->flags |= FLAG_RESET;
        ShotSurround_UpdateFx(slot->req.side, task, &group->fx, 0);
    }
    func_001F3638(task);
}

void ShotSurround_Draw(EftTask *task) {
}

void ShotSurroundSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotSurroundSlotWork *group = task->work;

    Shot_Stub(sizeof(ShotSurroundSlotWork));
    memset(group, 0, sizeof(ShotSurroundSlotWork));
    ShotFx_Load(slot, &group->fx);
    func_001F3048(task, 2, sizeof(ShotSurroundWork));
}

void ShotSurroundSlot_Term(EftTask *task) {
    ShotSurroundSlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
}

void ShotSurroundSlot_Update(EftTask *task) {
    ShotSurroundSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotSurroundSlot_Reset(EftTask *task) {
}
