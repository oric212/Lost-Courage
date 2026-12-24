#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "gfx/collision.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* Kinds of attacks that leave a train of up to eight pictures behind, which follow along the way of the shot. */

#define ECHO_NUM 8
#define ECHO_PART_NUM 7
#define ECHO_SORT 5
#define ECHO_WAIT 4.0f

#define ECHO_SHOWN 0x1

#define FLAG_BLOCKED 0x10
#define FLAG_HAND 0x20
#define FLAG_STARTED 0x40

typedef struct {
    ShotFxGroup fx;
} ShotEchoSlotWork; /* 0x1E80 */

/* What the parts of sort 5 hold. */
typedef struct {
    u8 kind; /* 2: one that makes echoes */
    u8 unk1[7];
    f32 unk8;
    f32 scale; /* 0xC */
    f32 grow;
    u8 unk14[0xC];
} EchoPart; /* 0x20 */

typedef struct {
    s32 flags[ECHO_PART_NUM];
    f32 scale[ECHO_PART_NUM]; /* 0x1C */
    VuVec pos[ECHO_PART_NUM]; /* 0x40 */
    VuVec dir[ECHO_PART_NUM]; /* 0xB0 */
    s32 model[ECHO_PART_NUM]; /* 0x120 */
} EchoSet; /* 0x140 */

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
    u8 isEchoing; /* 0xAA0 */
    s32 next; /* which echo starts next */
    f32 wait; /* 0xAA8: until then */
    EchoSet echo[ECHO_NUM]; /* 0xAB0 */
} ShotEchoWork; /* 0x14B0 */

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

void func_001501C0(ShotFxGroup *group, EchoPart *part, s32 file, s32 *model, f32 rate, f32 size, f32 posScale,
                   f32 scale, s32 what, s32 side, f32 *pos, f32 *dir, f32 *curScale);
void func_00152960(s32 side, ShotSlot *slot);
s32 func_001E7178(s32 *model);
void EftAim_TurnTo(f32 *out, f32 *pos, f32 *dir, s32 side, f32 speed, f32 maxTurn);

void ShotEcho_Init(EftTask *task, void *param);
void ShotEcho_Term(EftTask *task);
void ShotEcho_Update(EftTask *task);
void ShotEcho_PostUpdate(EftTask *task);
void ShotEcho_Reset(EftTask *task);
void ShotEcho_Draw(EftTask *task);
void ShotEchoSlot_Init(EftTask *task, void *param);
void ShotEchoSlot_Term(EftTask *task);
void ShotEchoSlot_Update(EftTask *task);
void ShotEchoSlot_Reset(EftTask *task);

EftClass gShotEchoSlotClass = { ShotEchoSlot_Update, ShotEchoSlot_Init, ShotEchoSlot_Term, NULL, ShotEchoSlot_Reset };
EftClass gShotEchoClass = { ShotEcho_Update, ShotEcho_Init, ShotEcho_Term, ShotEcho_PostUpdate, ShotEcho_Reset, ShotEcho_Draw };

/* Tells the hit tests where the shot is. */
void ShotEcho_AddHit(EftTask *task) {
    ShotEchoWork *work = task->work;
    Effect *effect = EftHit_GetNew();
    f32 radius = work->size * func_00152958(&work->fx);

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

/* Forgets the echoes that have ended. */
void ShotEcho_CheckEnd(EftTask *task, ShotFxGroup *group) {
    ShotEchoWork *work = task->work;
    ShotFxSort *sort = &group->sort[ECHO_SORT];
    s32 isEnd = 1;
    s32 i;
    s32 j;

    for (i = 0; i < ECHO_NUM; i++) {
        EchoSet *echo = &work->echo[i];

        for (j = 0; j < sort->num; j++) {
            func_001E7178(&echo->model[j]);
            if (echo->model[j] == 0) {
                echo->flags[j] = 0;
            } else {
                isEnd = 0;
            }
        }
    }
    if (isEnd == 1) {
        work->isEchoing = 0;
    }
}

void ShotEcho_UpdateEchoes(s32 side, EftTask *task, ShotFxGroup *group) {
    ShotEchoWork *work = task->work;
    ShotFxSort *sort = &group->sort[ECHO_SORT];
    s32 i;
    s32 j;
    s32 isNew;
    s32 isAdded = 0;
    s32 what;

    work->wait -= 1.0f;
    for (i = 0; i < ECHO_NUM; i++) {
        EchoSet *echo = &work->echo[i];

        what = 0;
        isNew = 0;
        if (!(work->flags & SHOT_FLAG_OVER)) {
            if (work->wait <= 0.0f && work->next == i) {
                isNew = 1;
                for (j = 0; j < sort->num; j++) {
                    if (echo->model[j] != 0) {
                        isNew = 0;
                        break;
                    }
                }
                if (isNew) {
                    what = 1;
                    isAdded = 1;
                    work->wait = ECHO_WAIT;
                }
            }
        } else {
            what = 2;
        }
        for (j = 0; j < sort->num; j++) {
            EchoPart *part = (EchoPart *)&sort->part[j];

            if (part->kind == 2) {
                if (isNew) {
                    echo->flags[j] |= ECHO_SHOWN;
                    echo->scale[j] = part->scale;
                    Vec4_Copy(echo->pos[j], work->from);
                    Vec4_Copy(echo->dir[j], work->dir);
                }
                if (echo->flags[j] & ECHO_SHOWN) {
                    what |= 0x20;
                    what |= 8;
                }
                if (what) {
                    func_001501C0(group, part, group->echoFile[j], &echo->model[j], part->unk8, work->size, work->size,
                                  echo->scale[j] * work->size, what, side, echo->pos[j], echo->dir[j], &echo->scale[j]);
                    if (echo->flags[j] & ECHO_SHOWN) {
                        Vec3_ScaleAdd(echo->pos[j], echo->dir[j], work->speed, echo->pos[j]);
                    }
                }
            }
        }
    }
    if (isAdded == 1) {
        work->next++;
        if (work->next >= ECHO_NUM) {
            work->next = 0;
        }
    }
}

void ShotEcho_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group) {
    ShotEchoWork *work = task->work;
    ShotSlot *slot = work->slot;
    s32 what;
    s32 i;
    s32 j;

    for (i = 0; i < SHOT_FX_SORT_NUM; i++) {
        ShotFxSort *sort = &group->sort[i];

        for (j = 0; j < sort->num; j++) {
            what = func_0014EFA8(side, group, &work->fx, i, j, work->flags & SHOT_FLAG_OVER, work->flags & SHOT_FLAG_ENDED);
            if (what) {
                if (i == ECHO_SORT && sort->part[j].unk0 == 2) {
                    work->isEchoing = 1;
                } else {
                    func_001513D0(slot, group, &work->fx, &work->nodes, work->pos, work->dir, i, j, work->size, j, what);
                }
            }
        }
    }
    if (work->isEchoing == 1) {
        ShotEcho_UpdateEchoes(side, task, group);
        ShotEcho_CheckEnd(task, group);
    }
}

void ShotEcho_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = func_001F3758(task);
    ShotEchoWork *work = task->work;
    ShotEchoSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotEchoWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->size = state->size;
    func_0014EAE8(&group->fx, &work->fx);
}

void ShotEcho_Term(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotEchoWork *work = task->work;
    ShotEchoSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    func_0014EEF8(&group->fx, &work->fx);
    if (slot->def->unk4) {
        Shot_SetHeldFlagA(slot->req.side);
    }
}

void ShotEcho_Update(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotEchoWork *work = task->work;
    ShotEchoSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isNext = 0;
    s32 isShown;
    VuVec pos;

    if (func_001264F0(slot->req.side)) {
        return;
    }
    func_00152960(slot->req.side, slot);
    if (!(work->flags & FLAG_STARTED)) {
        if (Shot_TestBits(slot->req.side, 2)) {
            task->state = 0;
            work->flags |= FLAG_STARTED;
        } else if (Shot_TestBits(slot->req.side, 4)) {
            task->state = 2;
            work->flags |= FLAG_STARTED;
        }
    }
    func_00152530(slot, &work->nodes);
    if (work->flags & FLAG_STARTED) {
        switch (task->state) {
        case 0:
            if (Shot_TestBits(slot->req.side, 2)) {
                work->holdNode = Shot_GetAttrKind(slot->req.side, 2);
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
            func_00208DE8(slot->req.side, pos, work->holdNode);
            Vec4_Copy(work->hold, pos);
            if (Shot_TestBits(slot->req.side, 0x40)) {
                if (slot->def->unk4 == 0) {
                    work->handNode = work->nodes.line[5].node;
                } else {
                    work->handNode = Shot_GetAttrKind(slot->req.side, 0x40);
                }
                func_00208DE8(slot->req.side, pos, work->handNode);
                Vec4_Copy(work->hand, pos);
                work->flags |= FLAG_HAND;
            }
            if (Shot_TestBits(slot->req.side, 4)) {
                if (slot->def->unk4 == 0) {
                    work->fireNode = work->nodes.line[1].node;
                } else {
                    work->fireNode = Shot_GetAttrKind(slot->req.side, 4);
                }
                work->flags |= SHOT_FLAG_HIT;
                func_00208DE8(slot->req.side, pos, work->fireNode);
                Vec4_Copy(work->from, pos);
                Vec4_Copy(work->path, work->from);
                Vec4_Copy(work->pos, work->path);
                Vec4_Copy(work->prevPos, work->pos);
                EftAim_GetDir(work->dir, work->pos, slot->req.side);
                Vec3_Scale(work->move, work->dir, work->speed);
                task->state = 3;
            }
            break;
        case 3:
            isNext = 1;
            break;
        case 4:
            Vec4_Copy(work->prevPos, work->pos);
            if (!(work->slot->def->flags & 2)) {
                if (!(work->flags & FLAG_BLOCKED)) {
                    if (work->slot->def->unk18 > 0.0f) {
                        EftAim_TurnTo(work->dir, work->pos, work->dir, slot->req.side, work->speed,
                                      work->slot->def->unk18);
                        Vec3_Scale(work->move, work->dir, work->speed);
                    }
                    Vec3_Add(work->pos, work->pos, work->move);
                }
            }
            func_00208DE8(slot->req.side, pos, work->fireNode);
            Vec4_Copy(work->from, pos);
            if (Shot_TestBits(slot->req.side, 8)) {
                work->flags |= SHOT_FLAG_OVER;
                task->state = 5;
            }
            break;
        case 5:
            isNext = 1;
            break;
        }
    }
    if (Shot_TestBits(slot->req.side, 0x80)) {
        work->flags |= SHOT_FLAG_OVER | SHOT_FLAG_ENDED;
    }
    func_00151FB0(&work->fx);
    ShotEcho_UpdateFx(slot->req.side, task, &group->fx);
    isShown = func_00152200(&group->fx, &work->fx) != 0;
    if (isNext) {
        task->state++;
    }
    if ((slot->def->flags & 1) && (work->flags & SHOT_FLAG_HIT)) {
        func_00152930(&group->fx, &work->fx);
        ShotEcho_AddHit(task);
    }
    if (!isShown && !work->isEchoing && (work->flags & SHOT_FLAG_FREE)) {
        func_001F3638(task);
        return;
    }
    if (work->flags & SHOT_FLAG_OVER) {
        work->flags |= SHOT_FLAG_FREE;
    }
}

void ShotEcho_PostUpdate(EftTask *task) {
    ShotEchoWork *work = task->work;

    if (func_001264F0(work->slot->req.side)) {
        return;
    }
    work->flags &= ~FLAG_BLOCKED;
    if ((u16)task->result & 1) {
        Vec3_Copy(work->pos, task->pos);
        work->flags |= FLAG_BLOCKED;
    }
    if ((u16)task->result & 4) {
        work->flags |= SHOT_FLAG_OVER;
    }
}

void ShotEcho_Reset(EftTask *task) {
    func_001F3638(task);
}

void ShotEcho_Draw(EftTask *task) {
}

void ShotEchoSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotEchoSlotWork *group = task->work;

    Shot_Stub(sizeof(ShotEchoSlotWork));
    memset(group, 0, sizeof(ShotEchoSlotWork));
    func_0014E258(slot, &group->fx);
    func_001F3048(task, 2, sizeof(ShotEchoWork));
}

void ShotEchoSlot_Term(EftTask *task) {
    ShotEchoSlotWork *group = task->work;

    func_0014E968(&group->fx);
}

void ShotEchoSlot_Update(EftTask *task) {
    ShotEchoSlotWork *group = task->work;

    func_0014E970(&group->fx);
}

void ShotEchoSlot_Reset(EftTask *task) {
}
