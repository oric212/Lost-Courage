#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "gfx/collision.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* Kinds of attacks 0x174 and 0x175: one that flies a little down, and one that comes down on the opponent. */

#define NODE_TARGET 0x11 /* guess */
#define NODE_MODEL 0x18 /* guess */

#define KIND_LOW 0x174
#define KIND_FALL 0x175

#define RAISE_HEIGHT 80.0f
#define FALL_SIZE 4.0f
#define FALL_DIST 100.0f
#define GLOW_TIME 69 /* from here on in pictures */
#define FALL_TIME 113
#define LAND_TIME 234
#define MODEL_TIME 160
#define MODEL_FADE_TIME 175
#define MODEL_GROW 0.05f
#define TURN_MAX 0.01f

#define FLAG_FIRED 0x10
#define FLAG_BLOCKED 0x20
#define FLAG_HAND 0x40
#define FLAG_STARTED 0x80
#define FLAG_RESET 0x100
#define FLAG_END 0x200

typedef struct {
    ShotFxGroup fx;
} ShotFallSlotWork; /* 0x1E80 */

typedef struct {
    s32 flags;
    s32 holdNode;
    s32 fireNode;
    s32 handNode;
    f32 speed; /* 0x10 */
    f32 baseSize;
    f32 size;
    f32 hitSize;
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
    s32 time; /* 0xAB0 */
    s32 flyTime;
    s32 holdTime;
    s32 model;
    f32 modelScale; /* 0xAC0 */
} ShotFallWork; /* 0xAD0 */

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

typedef struct {
    VuVec pos;
    s32 color[4]; /* 0x10 */
    f32 rate; /* 0x20 */
    f32 radius;
    f32 size;
    f32 unk2C;
    f32 unk30;
    s32 unk34;
    s32 unk38;
    s32 side;
    s32 unk40;
    s32 unk44;
    s32 unk48;
    s32 unk4C;
    u8 unk50;
} GlowParam; /* 0x60 */

void *func_001B3880(GlowParam *param);
void func_001E7070(s32 *model);
void func_001E7078(s32 *model);
void func_001E70B0(s32 *model, void *file, s32 arg2, s32 arg3, s32 type, f32 scale, f32 *pos, FxTexC *tex, s32 side);
s32 func_001E7178(s32 *model);
void func_001E71D8(s32 *model, s32 time);
void func_001E7238(s32 *model, f32 *pos);
void func_001E7268(s32 *model, f32 scale);
s32 func_001F42D8(s32 side); /* the target when both sides share the screen */
void func_00208F18(s32 side, VuMtx out, s32 node);
f32 func_0020A068(s32 side);
void EftAim_TurnTo(f32 *out, f32 *pos, f32 *dir, f32 speed, f32 maxTurn, s32 side);

void ShotFall_AddHit(EftTask *task);
void ShotFall_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group, u8 isBlast);
void ShotFall_Init(EftTask *task, void *param);
void ShotFall_Term(EftTask *task);
void ShotFall_Update(EftTask *task);
void ShotFall_PostUpdate(EftTask *task);
void ShotFall_Reset(EftTask *task);
void ShotFall_Draw(EftTask *task);
void ShotFallSlot_Init(EftTask *task, void *param);
void ShotFallSlot_Term(EftTask *task);
void ShotFallSlot_Update(EftTask *task);
void ShotFallSlot_Reset(EftTask *task);
void ShotFall_SetDir(ShotFallWork *work);
void ShotFall_SlowDown(ShotFallWork *work);
void ShotFall_Fire(ShotFallWork *work);
void ShotFall_Hold(ShotFallWork *work);
void ShotFall_SetSize(ShotFallWork *work);
void ShotFall_CountHold(ShotFallWork *work);
void ShotFall_UpdateFall(ShotFallWork *work);
void ShotFall_AddGlow(s32 side, f32 *pos, s32 fadeIn, s32 fadeOut, s32 arg4, f32 rate);
void ShotFall_UpdateModel(ShotFxGroup *group, ShotFallWork *work);

EftClass gShotFallSlotClass = { ShotFallSlot_Update, ShotFallSlot_Init, ShotFallSlot_Term, NULL, ShotFallSlot_Reset };
EftClass gShotFallClass = { ShotFall_Update, ShotFall_Init, ShotFall_Term, ShotFall_PostUpdate, ShotFall_Reset, ShotFall_Draw };

void ShotFall_AddHit(EftTask *task) {
    ShotFallWork *work = task->work;
    Effect *effect = EftHit_GetNew();
    f32 radius = work->hitSize * ShotFx_GetHitScale(&work->fx);
    ColSphere *cur;
    ColSphere *prev;

    *(EffectPath *)effect->unk10 = *(EffectPath *)work->path;
    effect->task = task;
    effect->data = (EffectData *)work->slot;
    cur = EftHitArena_AllocSphere();
    prev = EftHitArena_AllocSphere();
    func_00295D70(cur, work->pos, radius);
    func_00295D70(prev, work->prevPos, radius);
    EftHit_SetShapeSpheres(effect, cur, prev);
    EftHit_Add(effect);
}

void ShotFall_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group, u8 isBlast) {
    ShotFallWork *work = task->work;
    ShotSlot *slot = work->slot;
    ShotFxSort *sort;
    s32 what;
    s32 i;
    s32 j;

    for (i = 0; i < SHOT_FX_SORT_NUM; i++) {
        sort = &group->sort[i];
        for (j = 0; j < sort->num; j++) {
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

void ShotFall_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = func_001F3758(task);
    ShotFallWork *work = task->work;
    ShotFallSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotFallWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->baseSize = state->size;
    work->size = state->size;
    work->hitSize = work->baseSize;
    ShotFx_Init(&group->fx, &work->fx);
    func_001E7070(&work->model);
}

void ShotFall_Term(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotFallWork *work = task->work;
    ShotFallSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotFx_Term(&group->fx, &work->fx);
    if (slot->def->unk4) {
        Shot_SetHeldFlagA(slot->req.side);
    }
    func_001E7078(&work->model);
}

void ShotFall_Update(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotFallWork *work = task->work;
    ShotFallSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isNext = 0;
    s32 isShown;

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
                ShotFall_Hold(work);
                task->state = 1;
            }
            break;
        case 1:
            isNext = 1;
            break;
        case 2:
            work->charge = func_0020A068(slot->req.side);
            work->size = work->baseSize * (work->charge * 0.5f + 1.0f);
            ShotFall_CountHold(work);
            func_00208DE8(slot->req.side, work->hold, work->holdNode);
            if (Shot_TestBits(slot->req.side, 0x40)) {
                work->handNode = work->nodes.line[5].at[0].node;
                func_00208DE8(slot->req.side, work->hand, work->handNode);
                work->flags |= FLAG_HAND;
            }
            if (Shot_TestBits(slot->req.side, 4)) {
                ShotFall_Fire(work);
                ShotFall_SetDir(work);
                Vec3_Normalize(work->dir, work->dir);
                Vec3_Scale(work->move, work->dir, work->speed);
                ShotFall_Fire(work);
                ShotFall_SetSize(work);
                task->state = 3;
            }
            break;
        case 3:
            isNext = 1;
            break;
        case 4:
            ShotFall_UpdateFall(work);
            Vec4_Copy(work->prevPos, work->pos);
            if (!(work->slot->def->flags & 2)) {
                if (!(work->flags & FLAG_BLOCKED)) {
                    EftAim_TurnTo(work->dir, work->pos, work->dir, work->speed, TURN_MAX, slot->req.side);
                    ShotFall_SlowDown(work);
                    Vec3_Scale(work->move, work->dir, work->speed);
                    Vec3_Add(work->pos, work->pos, work->move);
                } else {
                    Vec3_Copy(work->pos, task->pos);
                }
            }
            func_00208DE8(slot->req.side, work->from, work->fireNode);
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
    if (Shot_TestBits(slot->req.side, 0x80) || (work->flags & FLAG_END)) {
        if (!(work->flags & SHOT_FLAG_HIT)) {
            work->flags |= SHOT_FLAG_ENDED;
        }
        work->flags |= SHOT_FLAG_OVER;
    }
    ShotFx_CheckEnd(&work->fx);
    ShotFall_UpdateFx(slot->req.side, task, &group->fx, 0);
    isShown = ShotFx_IsShown(&group->fx, &work->fx) != 0;
    ShotFall_UpdateModel(&group->fx, work);
    func_001E7178(&work->model);
    if (isNext) {
        task->state++;
    }
    if (!isShown && (work->flags & SHOT_FLAG_FREE)) {
        func_001F3638(task);
    } else if (work->flags & SHOT_FLAG_OVER) {
        work->flags |= SHOT_FLAG_FREE;
    } else if ((slot->def->flags & 1) && (work->flags & FLAG_FIRED)) {
        ShotFx_GrowHit(&group->fx, &work->fx);
        ShotFall_AddHit(task);
    }
}

void ShotFall_PostUpdate(EftTask *task) {
    ShotFallWork *work = task->work;
    ShotSlot *slot = work->slot;

    if (func_001264F0(slot->req.side)) {
        return;
    }
    if ((u16)task->result & 1) {
        Vec3_Copy(work->pos, task->pos);
        if (!(work->flags & FLAG_BLOCKED)) {
            work->flags |= FLAG_BLOCKED;
        }
    } else {
        work->flags &= ~FLAG_BLOCKED;
    }
    if (task->result & 4) {
        work->flags |= SHOT_FLAG_OVER;
    }
}

void ShotFall_Reset(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotFallWork *work = task->work;
    ShotFallSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (!(work->flags & FLAG_RESET)) {
        work->flags |= FLAG_RESET;
        ShotFall_UpdateFx(slot->req.side, task, &group->fx, 0);
    }
    func_001F3638(task);
}

void ShotFall_Draw(EftTask *task) {
}

void ShotFallSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotFallSlotWork *group = task->work;

    Shot_Stub(sizeof(ShotFallSlotWork));
    memset(group, 0, sizeof(ShotFallSlotWork));
    ShotFx_Load(slot, &group->fx);
    func_001F3048(task, 2, sizeof(ShotFallWork));
}

void ShotFallSlot_Term(EftTask *task) {
    ShotFallSlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
}

void ShotFallSlot_Update(EftTask *task) {
    ShotFallSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotFallSlot_Reset(EftTask *task) {
}

void ShotFall_SetDir(ShotFallWork *work) {
    ShotSlot *slot = work->slot;

    EftAim_GetDir(work->dir, work->pos, slot->req.side);
    if (slot->def->kind == KIND_LOW) {
        work->dir[1] -= 0.4f;
    }
}

void ShotFall_SlowDown(ShotFallWork *work) {
    if (work->slot->def->kind == KIND_LOW) {
        work->speed *= 0.9f;
    }
}

void ShotFall_Fire(ShotFallWork *work) {
    ShotSlot *slot = work->slot;

    switch (slot->def->kind) {
    case KIND_LOW:
        work->flags |= FLAG_FIRED;
        work->fireNode = work->nodes.line[1].at[0].node;
        func_00208DE8(slot->req.side, work->from, work->fireNode);
        Vec4_Copy(work->path, work->from);
        Vec4_Copy(work->pos, work->path);
        func_00208DE8(slot->req.side, work->prevPos, NODE_TARGET);
        break;
    case KIND_FALL:
        work->flags |= FLAG_FIRED;
        work->fireNode = work->nodes.line[1].at[0].node;
        func_00208DE8(slot->req.side, work->from, work->fireNode);
        work->from[1] -= RAISE_HEIGHT;
        Vec4_Copy(work->path, work->from);
        Vec4_Copy(work->pos, work->path);
        func_00208DE8(slot->req.side, work->prevPos, NODE_TARGET);
        break;
    }
}

void ShotFall_Hold(ShotFallWork *work) {
    ShotSlot *slot = work->slot;

    switch (slot->def->kind) {
    case KIND_LOW:
        work->holdNode = work->nodes.line[0].at[0].node;
        func_00208DE8(slot->req.side, work->hold, work->holdNode);
        EftAim_GetDir(work->dir, work->hold, slot->req.side);
        break;
    case KIND_FALL:
        work->holdNode = work->nodes.line[0].at[0].node;
        func_00208DE8(slot->req.side, work->hold, work->holdNode);
        EftAim_GetDir(work->dir, work->hold, slot->req.side);
        break;
    }
}

void ShotFall_SetSize(ShotFallWork *work) {
    if (work->slot->def->kind == KIND_FALL) {
        work->size = FALL_SIZE;
    }
}

void ShotFall_CountHold(ShotFallWork *work) {
    work->holdTime++;
}

/* Puts the one that comes down over the opponent, then back where it began. */
void ShotFall_UpdateFall(ShotFallWork *work) {
    ShotSlot *slot = work->slot;
    s32 other = func_001F42D8(slot->req.side);
    VuVec pos;
    VuMtx mtx;

    work->flyTime++;
    if (slot->def->kind == KIND_FALL) {
        if (work->flyTime == FALL_TIME) {
            Mtx_StoreIdentity(mtx);
            func_00208F18(other, mtx, NODE_TARGET);
            func_00208DE8(other, pos, NODE_TARGET);
            pos[0] = pos[0] + mtx[2][0] * FALL_DIST;
            pos[1] = pos[1] + mtx[2][1] * FALL_DIST;
            pos[2] = pos[2] - mtx[2][2] * FALL_DIST;
            pos[3] = 1.0f;
            Vec4_Copy(work->pos, pos);
        }
        if (work->flyTime >= LAND_TIME) {
            Vec4_Copy(work->pos, work->path);
        }
        if (work->flyTime == GLOW_TIME) {
            pos[0] = 256.0f;
            pos[1] = 224.0f;
            pos[2] = 0.0f;
            pos[3] = 1.0f;
            ShotFall_AddGlow(slot->req.side, pos, 0, 0, 1, 1.4f);
        }
    }
}

void ShotFall_AddGlow(s32 side, f32 *pos, s32 fadeIn, s32 fadeOut, s32 arg4, f32 rate) {
    GlowParam param = { { 0.0f }, { 0xC0, 0xC0, 0xC0, 0x70 }, rate, 600.0f, 7.0f, 50.0f, 0.3f, 1, 0x24, side, 1, 1,
                        (f32)fadeIn, (f32)fadeOut, 1 };

    sceVu0CopyVector(param.pos, pos);
    func_001B3880(&param);
}

/* The model that grows at the fighter. */
void ShotFall_UpdateModel(ShotFxGroup *group, ShotFallWork *work) {
    ShotSlot *slot = work->slot;
    VuVec pos;

    work->time++;
    if (slot->def->kind == KIND_FALL) {
        s32 start;

        func_00208DE8(slot->req.side, pos, NODE_MODEL);
        pos[1] -= 0.8f;
        start = MODEL_TIME;
        if (work->time == start) {
            func_001E70B0(&work->model, group->fx5.file[0], 0, 0, 0, 0.1f, pos, &group->fx5.tex[0].tex,
                          slot->req.side);
            work->modelScale = 0.1f;
        } else if (work->time > start) {
            work->modelScale += MODEL_GROW;
            if (work->modelScale > 1.0f) {
                work->modelScale = 1.0f;
            }
        }
        if (work->time == MODEL_FADE_TIME) {
            func_001E71D8(&work->model, 0);
        }
        func_001E7268(&work->model, work->modelScale);
        func_001E7238(&work->model, pos);
    }
}
