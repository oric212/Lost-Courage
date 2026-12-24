#include "common.h"
#include "battle/battle_scene.h"
#include "battle/shot_fx.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/*
 * A kind of attack that places eight balls in a ring around the fighter, one for each event of the motion. They float
 * there and then fly to the opponent one after the other.
 */

#define ORB_NUM 8

#define PI 3.1415927f
#define TWO_PI 6.2831853f
#define RAND_FLOAT() ((f32)rand() / 2147483647.0f)

#define RING_RADIUS 100.0f
#define RING_HEIGHT 50.0f
#define FLOAT_RANGE 12.0f
#define FLOAT_SPEED (TWO_PI * 0.03f)

#define FLAG_BLOCKED 0x20
#define FLAG_HAND 0x40
#define FLAG_STARTED 0x80
#define FLAG_RESET 0x100
#define FLAG_RELEASED 0x200
#define FLAG_PLACED 0x400
#define FLAG_AIMED 0x800

#define ORB_USED 0x1
#define ORB_ARRIVED 0x2

typedef struct {
    ShotFxGroup fx;
} ShotRingSlotWork; /* 0x1E80 */

typedef struct {
    s32 flags;
    EftTask *ball;
    s32 unk8[2];
    VuVec pos; /* 0x10: its place in the ring */
    VuVec path;
    f32 angle; /* 0x30: of the floating */
    f32 time;
    f32 duration; /* of the way there */
    s32 unk3C;
} ShotOrb; /* 0x40 */

typedef struct {
    s32 flags;
    s32 holdNode;
    s32 fireNode;
    s32 handNode;
    s32 num; /* 0x10: of events so far */
    f32 speed;
    f32 baseSize;
    f32 size;
    f32 charge; /* 0x20 */
    VuVec dir; /* 0x30 */
    VuVec hold;
    VuVec from; /* 0x50 */
    VuVec hand;
    VuVec path; /* 0x70 */
    VuVec pos;
    VuVec prevPos; /* 0x90 */
    VuVec move;
    ShotSlot *slot; /* 0xB0 */
    ShotFx fx;
    ShotNodes nodes; /* 0x860 */
    ShotOrb orb[ORB_NUM]; /* 0xAB0 */
    s32 orbNum; /* 0xCB0 */
} ShotRingWork; /* 0xCC0 */

typedef struct {
    ShotSlot *slot;
    ShotRingSlotWork *group;
    ShotNodes *nodes;
    f32 *pos;
    f32 *dir; /* 0x10 */
    s32 idx;
    s32 num;
    s32 unk1C;
    s32 unk20;
    s32 unk24;
    f32 size;
    f32 speed;
} OrbParam; /* 0x30 */

f32 func_0020A068(s32 side); /* how long the attack was held (guess) */
void func_00174100(s32 side);
EftTask *func_00191600(OrbParam *param);
s32 func_00191728(EftTask *ball); /* is it still there? */
s32 func_001917B0(EftTask *ball, u8 isHeld, f32 *pos);
s32 func_00191838(EftTask *ball, f32 *dir);
s32 func_00191960(EftTask *ball, u8 isHeld);
s32 func_001919C8(EftTask *ball);
s32 func_00191A18(EftTask *ball, f32 delay);

void ShotRing_Init(EftTask *task, void *param);
void ShotRing_Term(EftTask *task);
void ShotRing_Update(EftTask *task);
void ShotRing_PostUpdate(EftTask *task);
void ShotRing_Reset(EftTask *task);
void ShotRing_Draw(EftTask *task);
void ShotRingSlot_Init(EftTask *task, void *param);
void ShotRingSlot_Term(EftTask *task);
void ShotRingSlot_Update(EftTask *task);
void ShotRingSlot_Reset(EftTask *task);

EftClass gShotRingSlotClass = { ShotRingSlot_Update, ShotRingSlot_Init, ShotRingSlot_Term, NULL, ShotRingSlot_Reset };
EftClass gShotRingClass = { ShotRing_Update, ShotRing_Init, ShotRing_Term, ShotRing_PostUpdate, ShotRing_Reset, ShotRing_Draw };

void ShotRing_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group, u8 isBlast) {
    ShotRingWork *work = task->work;
    ShotSlot *slot = work->slot;
    ShotFxSort *sort;
    s32 what;
    s32 i;
    s32 j;

    for (i = 0; i < SHOT_FX_SORT_NUM; i++) {
        sort = &group->sort[i];
        for (j = 0; j < sort->num; j++) {
            ShotFxPart *part = &sort->part[j];

            if (part->start == 2 && (part->kind == 1 || part->kind == 2)) {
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

/* Adds the next ball to the ring. */
void ShotRing_AddOrb(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotRingWork *work = task->work;
    ShotRingSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    ShotOrb *orb = &work->orb[work->orbNum];
    VuMtx turn;
    VuVec center;
    VuVec offset;
    VuVec diff;
    f32 angle;

    if (orb != NULL) {
        OrbParam param = {
            slot, group, &work->nodes, work->path, work->dir, work->orbNum, 8, 2, 1, 0, work->size, slot->state->speed
        };

        orb->ball = func_00191600(&param);
        func_00191960(orb->ball, 1);
        if (work->num >= slot->def->num) {
            func_001919C8(orb->ball);
        }
        orb->flags |= ORB_USED;
        func_00208DE8(slot->req.side, center, NODE_FRONT);
        angle = work->orbNum / 8.0f * PI * 2.0f;
        if (angle >= PI) {
            angle -= TWO_PI;
        }
        Mtx_StoreIdentity(turn);
        Mtx_RotateY(turn, turn, angle);
        Vec4_Set(offset, 0.0f, 0.0f, -1.0f, 1.0f);
        Mtx_MulVec4(offset, turn, offset);
        Vec3_Sub(diff, center, work->path);
        angle = atan2f(diff[0], diff[2]);
        Mtx_StoreIdentity(turn);
        Mtx_RotateY(turn, turn, angle);
        Mtx_MulVec4(offset, turn, offset);
        offset[0] *= work->size * RING_RADIUS;
        offset[1] -= work->size * RING_HEIGHT;
        offset[2] *= work->size * RING_RADIUS;
        Vec3_Add(orb->pos, center, offset);
        Vec4_Copy(offset, orb->pos);
        orb->angle = RAND_FLOAT() * PI;
        offset[1] += sinf(orb->angle) * FLOAT_RANGE;
        Vec3_Sub(orb->path, offset, work->path);
        orb->duration = sqrtf(Vec3_Dot(orb->path, orb->path)) / slot->state->speed;
        orb->time = 0.0f;
        work->orbNum++;
        work->flags |= FLAG_PLACED;
    }
}

void ShotRing_FloatOrb(ShotOrb *orb) {
    VuVec pos;

    Vec4_Copy(pos, orb->pos);
    pos[1] += sinf(orb->angle) * FLOAT_RANGE;
    orb->angle += FLOAT_SPEED;
    if (orb->angle >= PI) {
        orb->angle -= TWO_PI;
    }
    func_001917B0(orb->ball, 1, pos);
}

s32 ShotRing_UpdateOrbs(EftTask *task) {
    ShotRingWork *work = task->work;
    ShotSlot *slot = work->slot;
    s32 isAlive = 0;
    s32 isDone = 1;
    s32 other = func_0020B3D0(slot->req.side);
    VuVec pos;
    VuVec dir;
    VuVec target;
    ShotOrb *orb;
    s32 i;

    for (i = 0; i < ORB_NUM; i++) {
        orb = &work->orb[i];
        if (func_00191728(orb->ball)) {
            isAlive = 1;
        } else {
            orb->ball = NULL;
        }
    }
    if (!(work->flags & FLAG_RELEASED)) {
        if (!(work->flags & SHOT_FLAG_OVER) && Shot_TestBits(slot->req.side, 4)) {
            work->num++;
            EftAim_GetDir(work->dir, work->path, slot->req.side);
            ShotRing_AddOrb(task);
            func_00174100(slot->req.side);
        }
        for (i = 0; i < ORB_NUM; i++) {
            orb = &work->orb[i];
            if (orb->ball != NULL) {
                if (!(orb->flags & ORB_ARRIVED)) {
                    Vec3_ScaleAdd(pos, orb->path, orb->time / orb->duration, work->path);
                    func_001917B0(orb->ball, 1, pos);
                    orb->time += 1.0f;
                    if (orb->time > orb->duration) {
                        orb->flags |= ORB_ARRIVED;
                    }
                } else {
                    ShotRing_FloatOrb(orb);
                }
            } else if (orb->flags & ORB_USED) {
                orb->flags |= ORB_ARRIVED;
            }
        }
        for (i = 0; i < ORB_NUM; i++) {
            orb = &work->orb[i];
            if (!(orb->flags & ORB_ARRIVED)) {
                isDone = 0;
                break;
            }
        }
        if (isDone) {
            for (i = 0; i < ORB_NUM; i++) {
                if (work->orb[i].ball != NULL) {
                    func_00191960(work->orb[i].ball, 0);
                }
            }
            Shot_SetHeldFlagA(slot->req.side);
            work->flags |= FLAG_RELEASED;
        }
    } else {
        if (!(work->flags & FLAG_AIMED)) {
            for (i = 0; i < ORB_NUM; i++) {
                orb = &work->orb[i];
                if (orb->ball != NULL) {
                    ShotRing_FloatOrb(orb);
                }
            }
        }
        if (Shot_TestBits(slot->req.side, 0x40)) {
            f32 delay = 0.0f;

            func_00208DE8(other, target, NODE_FRONT);
            for (i = 0; i < ORB_NUM; i++) {
                orb = &work->orb[i];
                if (orb->ball != NULL) {
                    func_001917B0(orb->ball, 0, NULL);
                    Vec3_Sub(dir, target, orb->pos);
                    Vec3_Normalize(dir, dir);
                    func_00191838(orb->ball, dir);
                    func_00191A18(orb->ball, delay);
                    delay += 1.0f;
                }
            }
            work->flags |= FLAG_AIMED;
        }
    }
    for (i = 0; i < ORB_NUM; i++) {
        orb = &work->orb[i];
        if (func_00191728(orb->ball)) {
            isAlive = 1;
        } else {
            orb->ball = NULL;
        }
    }
    return isAlive;
}

void ShotRing_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = func_001F3758(task);
    ShotRingWork *work = task->work;
    ShotRingSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotRingWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->baseSize = state->size;
    work->size = state->size;
    ShotFx_Init(&group->fx, &work->fx);
}

void ShotRing_Term(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotRingWork *work = task->work;
    ShotRingSlotWork *group = owner->work;
    ShotSlot *slot;

    slot = work->slot;
    ShotFx_Term(&group->fx, &work->fx);
    if (!(work->flags & FLAG_RELEASED)) {
        Shot_SetHeldFlagA(slot->req.side);
    }
    if (slot->def->unk4) {
        Shot_SetHeldFlagB(slot->req.side);
    }
}

void ShotRing_Update(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotRingWork *work = task->work;
    ShotRingSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isNext = 0;
    s32 isShown;
    s32 isAlive;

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
        VuVec pos;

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
    isAlive = ShotRing_UpdateOrbs(task);
    if ((work->flags & FLAG_PLACED) && !isAlive) {
        work->flags |= SHOT_FLAG_OVER;
    }
    ShotFx_CheckEnd(&work->fx);
    ShotRing_UpdateFx(slot->req.side, task, &group->fx, 0);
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

void ShotRing_PostUpdate(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotRingWork *work = task->work;
    ShotRingSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (func_001264F0(slot->req.side)) {
        return;
    }
    if ((u16)task->result & 1) {
        Vec3_Copy(work->pos, task->pos);
        ShotRing_UpdateFx(slot->req.side, task, &group->fx, 1);
        if (!(work->flags & FLAG_BLOCKED)) {
            work->flags |= FLAG_BLOCKED;
        }
    }
    if ((u16)task->result & 4) {
        work->flags |= SHOT_FLAG_OVER;
    }
}

/* The scene starts anew: ends all that is to be seen. */
void ShotRing_Reset(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotRingWork *work = task->work;
    ShotRingSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (!(work->flags & FLAG_RESET)) {
        work->flags |= FLAG_RESET;
        ShotRing_UpdateFx(slot->req.side, task, &group->fx, 0);
    }
    func_001F3638(task);
}

void ShotRing_Draw(EftTask *task) {
}

void ShotRingSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotRingSlotWork *group = task->work;

    Shot_Stub(sizeof(ShotRingSlotWork));
    memset(group, 0, sizeof(ShotRingSlotWork));
    ShotFx_Load(slot, &group->fx);
    func_001F3048(task, 2, sizeof(ShotRingWork));
}

void ShotRingSlot_Term(EftTask *task) {
    ShotRingSlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
}

void ShotRingSlot_Update(EftTask *task) {
    ShotRingSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotRingSlot_Reset(EftTask *task) {
}
