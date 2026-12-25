#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "gfx/collision.h"
#include "sys/math3d.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* A kind of attack of two shots: the second takes over when the first has hit. A model flies with it. */

#define PI 3.1415927f
#define TWO_PI 6.2831853f
#define MODEL_NUM 1
#define SPEED_FIRST 0.2f /* of the attack's */
#define USUAL_HEIGHT 19.35f /* guess */

#define FLAG_FIRED 0x10
#define FLAG_BLOCKED 0x20
#define FLAG_HAND 0x40
#define FLAG_STARTED 0x80
#define FLAG_ALL_OVER 0x100
#define FLAG_FIRST_HIT 0x200
#define FLAG_SECOND 0x400 /* the second has taken over */
#define FLAG_HELD 0x800
#define FLAG_LET_GO 0x1000

#define SHOW_MODEL 0x1
#define TURN_MODEL 0x2
#define DRAW_MODEL 0x8

#define MODEL_SET 0x1
#define MODEL_DRAWN 0x2
#define MODEL_TURNED 0x4

typedef struct {
    ShotFxGroup fx;
    void *file[1]; /* 0x1E80 */
} ShotRelaySlotWork; /* 0x1E88 */

typedef struct {
    s64 unk0[6];
} ModelBuf;

typedef struct {
    ModelBuf buf;
    void *model; /* 0x30 */
    s32 flags;
    f32 scale;
    f32 alpha; /* guess */
    VuVec pos; /* 0x40 */
    VuVec angles;
    VuVec turn; /* 0x60 */
    VuMtx mtx;
} RelayModel; /* 0xB0 */

typedef struct {
    s32 flags;
    s32 modelFlags;
    s32 target;
    s32 holdNode;
    s32 fireNode; /* 0x10 */
    s32 handNode;
    f32 speed;
    f32 size;
    f32 scale; /* 0x20: of the opponent (guess) */
    VuVec dir; /* 0x30 */
    VuVec hold;
    VuVec from; /* 0x50 */
    VuVec hand;
    VuVec path; /* 0x70 */
    VuVec pos;
    VuVec prevPos; /* 0x90 */
    VuVec move;
    VuVec path2; /* 0xB0: the second one */
    VuVec pos2;
    VuVec prevPos2; /* 0xD0 */
    VuVec move2;
    ShotSlot *slot; /* 0xF0 */
    ShotFx fx;
    ShotNodes nodes; /* 0x8A0 */
    RelayModel model[MODEL_NUM]; /* 0xAF0 */
} ShotRelayWork; /* 0xBA0 */

typedef struct {
    VuVec path;
    VuVec pos;
    VuVec prevPos;
    VuVec move;
} RelayPath;

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

void *EftObj_Create(ModelBuf *buf, void *file);
void EftObj_Delete(void *model);
void EftObj_Show(void *model, s32 isShown);
void EftObj_SetFlag10(void *model, s32 arg1);
void EftObj_SetMtx(void *model, VuMtx mtx);
void ShotEvent_TellHit(s32 side);
f32 Side_GetHeight(s32 side);
s32 Side_GetOther(s32 side); /* the other side */
f32 asinf(f32 x); /* arc sine (guess) */
void EftAim_TurnTo(f32 *out, f32 *pos, f32 *dir, s32 side, f32 speed, f32 maxTurn);

void ShotRelay_Init(EftTask *task, void *param);
void ShotRelay_Term(EftTask *task);
void ShotRelay_Update(EftTask *task);
void ShotRelay_PostUpdate(EftTask *task);
void ShotRelay_Reset(EftTask *task);
void ShotRelay_Draw(EftTask *task);
void ShotRelaySlot_Init(EftTask *task, void *param);
void ShotRelaySlot_Term(EftTask *task);
void ShotRelaySlot_Update(EftTask *task);
void ShotRelaySlot_Reset(EftTask *task);

EftClass gShotRelaySlotClass = { ShotRelaySlot_Update, ShotRelaySlot_Init, ShotRelaySlot_Term, NULL, ShotRelaySlot_Reset };
EftClass gShotRelayClass = { ShotRelay_Update, ShotRelay_Init, ShotRelay_Term, ShotRelay_PostUpdate, ShotRelay_Reset, ShotRelay_Draw };

void ShotRelay_CreateModels(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotRelayWork *work = task->work;
    ShotRelaySlotWork *group = owner->work;
    s32 i;

    for (i = 0; i < MODEL_NUM; i++) {
        RelayModel *model = &work->model[i];

        model->model = EftObj_Create(&model->buf, group->file[0]);
        EftObj_Show(model->model, 0);
        EftObj_SetFlag10(model->model, 0);
    }
}

void ShotRelay_FreeModels(EftTask *task) {
    ShotRelayWork *work = task->work;
    s32 i;

    for (i = 0; i < MODEL_NUM; i++) {
        EftObj_Delete(work->model[i].model);
    }
}

void ShotRelay_SetModel(EftTask *task, RelayModel *model) {
    ShotRelayWork *work = task->work;

    Vec4_Copy(model->pos, work->hold);
    model->angles[0] = asinf(-work->dir[1]);
    model->angles[1] = atan2f(work->dir[0], work->dir[2]);
    if (model->angles[1] >= PI) {
        model->angles[1] -= TWO_PI;
    }
    model->angles[2] = 0.0f;
    model->scale = 0.8f;
    model->turn[0] = 0.0f;
    model->turn[1] = 0.0f;
    model->turn[2] = 0.0f;
    model->alpha = 1.0f;
}

void ShotRelay_TurnModel(EftTask *task, RelayModel *model) {
    ShotRelayWork *work = task->work;

    model->angles[0] = asinf(-work->dir[1]);
    model->angles[1] = atan2f(work->dir[0], work->dir[2]);
    if (model->angles[1] >= PI) {
        model->angles[1] -= TWO_PI;
    }
    model->angles[2] = 0.0f;
}

void ShotRelay_UpdateModels(EftTask *task) {
    ShotRelayWork *work = task->work;
    ShotSlot *slot = work->slot;
    s32 i;
    s32 j;

    if (Shot_TestBits(slot->req.side, 0x10)) {
        work->modelFlags |= SHOW_MODEL | DRAW_MODEL;
    } else if (Shot_TestBits(slot->req.side, 0x20)) {
        work->modelFlags |= TURN_MODEL;
    }
    if (work->modelFlags & SHOW_MODEL) {
        for (i = 0; i < MODEL_NUM; i++) {
            RelayModel *model = &work->model[i];

            if (!(model->flags & MODEL_SET)) {
                ShotRelay_SetModel(task, model);
                model->flags |= MODEL_SET;
            }
            if (work->modelFlags & DRAW_MODEL) {
                if (!(model->flags & MODEL_DRAWN)) {
                    EftObj_Show(model->model, 1);
                    model->flags |= MODEL_DRAWN;
                }
            } else if (model->flags & MODEL_DRAWN) {
                EftObj_Show(model->model, 0);
                model->flags &= ~MODEL_DRAWN;
            }
            if (model->flags & MODEL_DRAWN) {
                if ((work->modelFlags & TURN_MODEL) && !(model->flags & MODEL_TURNED)) {
                    ShotRelay_TurnModel(task, model);
                    model->flags |= MODEL_TURNED;
                }
                Vec3_Add(model->angles, model->angles, model->turn);
                for (j = 0; j < 3; j++) {
                    if (model->angles[j] > PI) {
                        model->angles[j] -= TWO_PI;
                    } else if (model->angles[j] < -PI) {
                        model->angles[j] += TWO_PI;
                    }
                }
                Mtx_StoreIdentity(model->mtx);
                Mtx_ScaleDiagUniform(model->mtx, model->mtx, model->scale);
                Mtx_RotateX(model->mtx, model->mtx, model->angles[0]);
                Mtx_RotateY(model->mtx, model->mtx, model->angles[1]);
                Mtx_Translate(model->mtx, model->mtx, work->pos2);
                EftObj_SetMtx(model->model, model->mtx);
            }
        }
    }
}

void ShotRelay_AddHit(EftTask *task) {
    ShotRelayWork *work = task->work;
    Effect *effect = EftHit_GetNew();
    f32 radius = work->size * ShotFx_GetHitScale(&work->fx);
    RelayPath *path = (RelayPath *)work->path;
    ColSphere *cur;
    ColSphere *prev;

    if (work->flags & FLAG_SECOND) {
        path = (RelayPath *)work->path2;
        effect->flags |= 0x10;
    }
    *(EffectPath *)effect->from = *(EffectPath *)path;
    effect->task = task;
    effect->data = (EffectData *)work->slot;
    cur = EftHitArena_AllocSphere();
    prev = EftHitArena_AllocSphere();
    ColSphere_Set(cur, path->pos, radius);
    ColSphere_Set(prev, path->prevPos, radius);
    EftHit_SetShapeSpheres(effect, cur, prev);
    EftHit_Add(effect);
}

void ShotRelay_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group) {
    ShotRelayWork *work = task->work;
    ShotSlot *slot = work->slot;
    ShotFxSort *sort;
    VuVec pos;
    s32 isOver;
    s32 isEnded;
    s32 isAllOver = 0;
    s32 isSecond = 0;
    s32 what;
    s32 i;
    s32 j;

    Vec4_Copy(pos, work->pos);
    if (!(work->flags & FLAG_FIRST_HIT)) {
        isOver = work->flags & SHOT_FLAG_OVER;
    } else if (!(work->flags & FLAG_SECOND)) {
        isOver = work->flags & SHOT_FLAG_OVER;
        work->flags |= FLAG_SECOND;
    } else {
        Vec4_Copy(pos, work->pos2);
        isSecond = 1;
        isOver = work->flags & FLAG_ALL_OVER;
        isAllOver = isOver;
    }
    for (i = 0; i < SHOT_FX_SORT_NUM; i++) {
        sort = &group->sort[i];
        for (j = 0; j < sort->num; j++) {
            isEnded = work->flags & SHOT_FLAG_ENDED;
            if (isSecond) {
                isOver = isAllOver;
                if (sort->part[j].end == 0 && sort->part[j].rate > 0.0f) {
                    isOver = 0;
                    isEnded = 0;
                }
            }
            what = ShotFx_GetAction(side, group, &work->fx, i, j, isOver, isEnded);
            if (what) {
                ShotFx_UpdatePart(slot, group, &work->fx, &work->nodes, pos, work->dir, i, j, work->size, j, what);
            }
        }
    }
}

void ShotRelay_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = EftTask_GetOwner(task);
    ShotRelayWork *work = task->work;
    ShotRelaySlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotRelayWork));
    work->slot = slot;
    state = slot->state;
    work->target = Side_GetOther(slot->req.side);
    work->speed = state->speed * SPEED_FIRST;
    work->size = state->size;
    work->scale = Side_GetHeight(work->target) / USUAL_HEIGHT;
    if (work->scale < 0.7f) {
        work->scale = 0.7f;
    }
    ShotFx_Init(&group->fx, &work->fx);
    ShotRelay_CreateModels(task);
}

void ShotRelay_Term(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotRelayWork *work = task->work;
    ShotRelaySlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotFx_Term(&group->fx, &work->fx);
    ShotRelay_FreeModels(task);
    Shot_SetHeldFlagA(slot->req.side);
}

void ShotRelay_Update(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotRelayWork *work = task->work;
    ShotRelaySlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isNext = 0;
    s32 isShown;
    VuVec pos;

    if (BtlScene_IsSideStopped(slot->req.side)) {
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
    if (Shot_TestBits(slot->req.side, 0x10)) {
        Side_GetNodePos(slot->req.side, work->path2, work->nodes.line[3].at[0].node);
        Vec4_Copy(work->pos2, work->path2);
        EftAim_GetDir(work->dir, work->pos2, slot->req.side);
        Vec3_Scale(work->move2, work->dir, work->speed);
        work->flags |= FLAG_HELD;
    }
    if (Shot_TestBits(slot->req.side, 0x20)) {
        work->speed = slot->state->speed;
        EftAim_GetDir(work->dir, work->pos2, slot->req.side);
        Vec3_Scale(work->move2, work->dir, work->speed);
        work->flags |= FLAG_FIRED | FLAG_LET_GO;
        task->hit &= ~1;
        task->hit &= ~4;
        task->hit &= ~0x200;
    }
    if (work->flags & FLAG_STARTED) {
        switch (task->state) {
        case 0:
            if (Shot_TestBits(slot->req.side, 2)) {
                work->holdNode = work->nodes.line[0].at[0].node;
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
                work->handNode = work->nodes.line[5].at[0].node;
                Side_GetNodePos(slot->req.side, pos, work->handNode);
                Vec4_Copy(work->hand, pos);
                work->flags |= FLAG_HAND;
            }
            if (Shot_TestBits(slot->req.side, 4)) {
                work->fireNode = work->nodes.line[1].at[0].node;
                work->flags |= FLAG_FIRED;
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
            if (!(work->flags & FLAG_SECOND)) {
                Vec4_Copy(work->prevPos, work->pos);
                if (!(work->slot->def->flags & 2) && !(work->flags & FLAG_BLOCKED)) {
                    if (slot->state->unk10 > 0.0f) {
                        EftAim_TurnTo(work->dir, work->pos, work->dir, slot->req.side, work->speed, slot->state->unk10);
                        Vec3_Scale(work->move, work->dir, work->speed);
                    }
                    Vec3_Add(work->pos, work->pos, work->move);
                }
            }
            Side_GetNodePos(slot->req.side, pos, work->fireNode);
            Vec4_Copy(work->from, pos);
            if (Shot_TestBits(slot->req.side, 8)) {
                work->flags |= SHOT_FLAG_OVER | SHOT_FLAG_HIT | FLAG_ALL_OVER;
                task->state = 5;
            }
            break;
        case 5:
            isNext = 1;
            break;
        }
    }
    Vec4_Copy(work->prevPos2, work->pos2);
    if (work->flags & FLAG_LET_GO) {
        if (work->slot->def->unk18 > 0.0f) {
            EftAim_TurnTo(work->dir, work->pos2, work->dir, slot->req.side, work->speed, work->slot->def->unk18);
            Vec3_Scale(work->move2, work->dir, work->speed);
        }
        Vec3_Add(work->pos2, work->pos2, work->move2);
    } else if (work->flags & FLAG_HELD) {
        Side_GetNodePos(slot->req.side, work->pos2, work->nodes.line[3].at[0].node);
    }
    if (Shot_TestBits(slot->req.side, 0x80)) {
        if (!(work->flags & SHOT_FLAG_HIT)) {
            work->flags |= SHOT_FLAG_ENDED;
        }
        work->flags |= FLAG_ALL_OVER;
    }
    ShotRelay_UpdateModels(task);
    ShotFx_CheckEnd(&work->fx);
    ShotRelay_UpdateFx(slot->req.side, task, &group->fx);
    isShown = ShotFx_IsShown(&group->fx, &work->fx) != 0;
    if (isNext) {
        task->state++;
    }
    if (!isShown && (work->flags & SHOT_FLAG_FREE)) {
        EftTask_End(task);
    } else if (work->flags & FLAG_ALL_OVER) {
        work->flags |= SHOT_FLAG_FREE;
    } else if ((slot->def->flags & 1) && (work->flags & FLAG_FIRED)) {
        ShotFx_GrowHit(&group->fx, &work->fx);
        ShotRelay_AddHit(task);
    }
}

void ShotRelay_PostUpdate(EftTask *task) {
    ShotRelayWork *work = task->work;
    ShotSlot *slot = work->slot;

    if (BtlScene_IsSideStopped(slot->req.side)) {
        return;
    }
    work->flags &= ~FLAG_BLOCKED;
    if ((u16)task->result & 1) {
        Vec3_Copy(work->pos, task->pos);
        work->flags |= FLAG_BLOCKED;
    }
    if (task->hit & 1) {
        if (task->hit & 2) {
            work->flags |= FLAG_ALL_OVER;
            work->flags &= ~FLAG_FIRED;
        } else {
            ShotEvent_TellHit(slot->req.side);
            work->flags &= ~FLAG_FIRED;
            work->flags |= FLAG_FIRST_HIT;
        }
    } else if (task->hit & 2) {
        work->flags |= FLAG_ALL_OVER;
        work->flags &= ~FLAG_FIRED;
    } else if (task->hit & 4) {
        work->flags |= FLAG_ALL_OVER;
        work->flags &= ~FLAG_FIRED;
    }
    if ((u16)task->result & 4) {
        work->flags |= SHOT_FLAG_OVER;
        work->flags &= ~FLAG_FIRED;
    }
}

void ShotRelay_Reset(EftTask *task) {
    EftTask_End(task);
}

void ShotRelay_Draw(EftTask *task) {
}

void ShotRelaySlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotRelaySlotWork *group = task->work;
    s32 file;

    Shot_Stub(sizeof(ShotRelaySlotWork));
    memset(group, 0, sizeof(ShotRelaySlotWork));
    file = ShotFx_Load(slot, &group->fx);
    ShotFx_GetFiles(slot, group->file, 1, file);
    EftTask_MakeGroup(task, 2, sizeof(ShotRelayWork));
}

void ShotRelaySlot_Term(EftTask *task) {
    ShotRelaySlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
    ShotFx_FreeFiles(group->file, 1);
}

void ShotRelaySlot_Update(EftTask *task) {
    ShotRelaySlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotRelaySlot_Reset(EftTask *task) {
}
