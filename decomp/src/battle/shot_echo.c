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

s32 PicRef_Update(s32 *model);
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
    f32 radius = work->size * ShotFx_GetHitScale(&work->fx);

    *(EffectPath *)effect->from = *(EffectPath *)work->path;
    effect->task = task;
    effect->data = (EffectData *)work->slot;
    switch (work->slot->def->shape) {
    case 1: {
        ColCapsule *cur = EftHitArena_AllocBeam();
        ColCapsule *prev = EftHitArena_AllocBeam();

        ColCapsule_Set(cur, work->from, work->pos, radius);
        ColCapsule_Set(prev, work->from, work->prevPos, radius);
        EftHit_SetShapeBeams(effect, cur, prev);
        break;
    }
    case 0: {
        ColSphere *cur = EftHitArena_AllocSphere();
        ColSphere *prev = EftHitArena_AllocSphere();

        ColSphere_Set(cur, work->pos, radius);
        ColSphere_Set(prev, work->prevPos, radius);
        EftHit_SetShapeSpheres(effect, cur, prev);
        break;
    }
    default: {
        ColCapsule *cur = EftHitArena_AllocBeam();
        ColCapsule *prev = EftHitArena_AllocBeam();

        ColCapsule_Set(cur, work->from, work->pos, radius);
        ColCapsule_Set(prev, work->from, work->prevPos, radius);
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
            PicRef_Update(&echo->model[j]);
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
            ShotFxPart *part = &sort->part[j];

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
                    ShotFx_Update5(group, part, group->fx5.file[j], &echo->model[j], what, side, part->rate,
                                   work->size, echo->pos[j], work->size, echo->scale[j] * work->size, echo->dir[j],
                                   &echo->scale[j]);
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
            what = ShotFx_GetAction(side, group, &work->fx, i, j, work->flags & SHOT_FLAG_OVER, work->flags & SHOT_FLAG_ENDED);
            if (what) {
                if (i == ECHO_SORT && sort->part[j].kind == 2) {
                    work->isEchoing = 1;
                } else {
                    ShotFx_UpdatePart(slot, group, &work->fx, &work->nodes, work->pos, work->dir, i, j, work->size, j, what);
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
    EftTask *owner = EftTask_GetOwner(task);
    ShotEchoWork *work = task->work;
    ShotEchoSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotEchoWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->size = state->size;
    ShotFx_Init(&group->fx, &work->fx);
}

void ShotEcho_Term(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotEchoWork *work = task->work;
    ShotEchoSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotFx_Term(&group->fx, &work->fx);
    if (slot->def->unk4) {
        Shot_SetHeldFlagA(slot->req.side);
    }
}

void ShotEcho_Update(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotEchoWork *work = task->work;
    ShotEchoSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isNext = 0;
    s32 isShown;
    VuVec pos;

    if (BtlScene_IsSideStopped(slot->req.side)) {
        return;
    }
    ShotFx_TellFighter(slot->req.side, slot);
    if (!(work->flags & FLAG_STARTED)) {
        if (Shot_TestBits(slot->req.side, 2)) {
            task->state = 0;
            work->flags |= FLAG_STARTED;
        } else if (Shot_TestBits(slot->req.side, 4)) {
            task->state = 2;
            work->flags |= FLAG_STARTED;
        }
    }
    ShotNodes_Update(slot, &work->nodes);
    if (work->flags & FLAG_STARTED) {
        switch (task->state) {
        case 0:
            if (Shot_TestBits(slot->req.side, 2)) {
                work->holdNode = Shot_GetAttrKind(slot->req.side, 2);
                Side_GetNodePos(slot->req.side, pos, work->holdNode);
                Vec4_Copy(work->hold, pos);
                EftAim_GetDir(work->dir, work->hold, slot->req.side);
                task->state = 1;
            }
            break;
        case 1:
            isNext = 1;
            break;
        case 2:
            Side_GetNodePos(slot->req.side, pos, work->holdNode);
            Vec4_Copy(work->hold, pos);
            if (Shot_TestBits(slot->req.side, 0x40)) {
                if (slot->def->unk4 == 0) {
                    work->handNode = work->nodes.line[5].at[0].node;
                } else {
                    work->handNode = Shot_GetAttrKind(slot->req.side, 0x40);
                }
                Side_GetNodePos(slot->req.side, pos, work->handNode);
                Vec4_Copy(work->hand, pos);
                work->flags |= FLAG_HAND;
            }
            if (Shot_TestBits(slot->req.side, 4)) {
                if (slot->def->unk4 == 0) {
                    work->fireNode = work->nodes.line[1].at[0].node;
                } else {
                    work->fireNode = Shot_GetAttrKind(slot->req.side, 4);
                }
                work->flags |= SHOT_FLAG_HIT;
                Side_GetNodePos(slot->req.side, pos, work->fireNode);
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
            Side_GetNodePos(slot->req.side, pos, work->fireNode);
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
    ShotFx_CheckEnd(&work->fx);
    ShotEcho_UpdateFx(slot->req.side, task, &group->fx);
    isShown = ShotFx_IsShown(&group->fx, &work->fx) != 0;
    if (isNext) {
        task->state++;
    }
    if ((slot->def->flags & 1) && (work->flags & SHOT_FLAG_HIT)) {
        ShotFx_GrowHit(&group->fx, &work->fx);
        ShotEcho_AddHit(task);
    }
    if (!isShown && !work->isEchoing && (work->flags & SHOT_FLAG_FREE)) {
        EftTask_End(task);
        return;
    }
    if (work->flags & SHOT_FLAG_OVER) {
        work->flags |= SHOT_FLAG_FREE;
    }
}

void ShotEcho_PostUpdate(EftTask *task) {
    ShotEchoWork *work = task->work;

    if (BtlScene_IsSideStopped(work->slot->req.side)) {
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
    EftTask_End(task);
}

void ShotEcho_Draw(EftTask *task) {
}

void ShotEchoSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotEchoSlotWork *group = task->work;

    Shot_Stub(sizeof(ShotEchoSlotWork));
    memset(group, 0, sizeof(ShotEchoSlotWork));
    ShotFx_Load(slot, &group->fx);
    EftTask_MakeGroup(task, 2, sizeof(ShotEchoWork));
}

void ShotEchoSlot_Term(EftTask *task) {
    ShotEchoSlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
}

void ShotEchoSlot_Update(EftTask *task) {
    ShotEchoSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotEchoSlot_Reset(EftTask *task) {
}
