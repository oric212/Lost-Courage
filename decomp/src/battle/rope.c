#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "gfx/collision.h"
#include "gfx/eft_model.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/* The ropes of the attacks in shot_rope.c: a model that flies ahead and then holds the opponent. */

#define ROPE_MAX 8
#define RAND_RANGE 2147483600.0f
#define TWO_PI 6.2831853f
#define HALF_PI 1.5707964f

#define ROPE_MOVES 0x2
#define ROPE_OVER 0x8
#define ROPE_ENDED 0x10
#define ROPE_FREE 0x20
#define ROPE_CLOSES 0x80
#define ROPE_OPENS 0x100
#define ROPE_HOLDS 0x200
#define ROPE_MOVED 0x400
#define ROPE_HAS_HIT 0x800
#define ROPE_TUMBLES 0x1000

#define MODEL_ON 0x1
#define MODEL_FADES 0x10
#define MODEL_GONE 0x20
#define MODEL_GROWS 0x80
#define MODEL_SHRINKS 0x100
#define MODEL_ALPHA_UP 0x200
#define MODEL_ALPHA_DOWN 0x400
#define MODEL_ROLLS 0x800
#define MODEL_SPINS 0x1000
#define MODEL_TIMED 0x2000

typedef struct {
    EftGroup *group;
} RopeSet;

typedef struct {
    EftModel model;
    f32 scale; /* 0x80 */
    f32 scaleStep;
    f32 scaleTo;
    f32 heightMin;
    f32 alpha; /* 0x90 */
    f32 alphaStep;
    f32 alphaTo;
    f32 roll;
    f32 rollStep; /* 0xA0 */
    f32 spin;
    f32 spinStep;
    f32 time;
    s32 flags; /* 0xB0 */
    s32 unkB4[3];
} RopeModel; /* 0xC0 */

typedef union {
    f32 f[4];
    s64 d[2];
} __attribute__((aligned(16))) ParamVec;

/* The same as in shot_rope.c. */
typedef struct {
    ParamVec pos;
    ParamVec dir;
    ShotSlot *slot; /* 0x20 */
    ShotFxGroup *group;
    EftModel *model;
    s32 side;
    s32 time; /* 0x30: in pictures */
    s32 idx;
    s32 delay; /* 0x38 */
    f32 speed;
    f32 maxTurn; /* 0x40 */
    f32 size;
    f32 radius;
} RopeParam; /* 0x50 */

typedef struct {
    ShotFx fx;
    ShotNodes nodes; /* 0x7B0 */
    ShotFxGroup *group; /* 0xA00 */
    RopeModel model __attribute__((aligned(16))); /* 0xA10 */
    RopeParam param; /* 0xAD0 */
    VuVec from; /* 0xB20 */
    VuVec pos;
    VuVec prevPos; /* 0xB40 */
    VuVec dir;
    VuVec start; /* 0xB60 */
    s32 flags; /* 0xB70 */
} RopeWork; /* 0xB80 */

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

s32 EftHeap_GetCur(void);
void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
void EftModel_SetMtx(EftModel *model, VuMtx mtx);
void EftModel_Copy(EftModel *model, EftModel *from); /* a copy (guess) */
void EftModel_SetColor(EftModel *model, u8 r, u8 g, u8 b, u8 a);
void EftModel_Draw(EftModel *model); /* draws it (guess) */
void func_001F3738(EftTask *task, s32 flags);
void func_00312698(VuMtx out, VuMtx in, f32 *pos); /* sceVu0TransMatrix (guess) */
void sceVu0RotMatrixX(VuMtx out, VuMtx in, f32 angle); /* sceVu0RotMatrixX (guess) */
void func_003129D8(VuMtx out, VuMtx in, f32 *angle); /* sceVu0RotMatrix (guess) */
void EftAim_TurnTo(f32 *out, f32 *pos, f32 *dir, s32 side, f32 speed, f32 maxTurn);
s32 func_00207EC0(s32 side); /* who the fighter is (guess) */
f32 func_00207F60(s32 side); /* the size of the fighter (guess) */
s32 Side_GetOther(s32 side); /* the other side */

s32 Rope_IsRope(EftTask *task);
void RopeSet_Update(EftTask *task);
void RopeSet_Init(EftTask *task, void *param);
void RopeSet_Term(EftTask *task);
void Rope_Update(EftTask *task);
void Rope_Init(EftTask *task, void *param);
void Rope_Term(EftTask *task);
void Rope_PostUpdate(EftTask *task);
void Rope_Reset(EftTask *task);
void Rope_Draw(EftTask *task);
void Rope_Move(RopeWork *work);
void Rope_AddHit(EftTask *task);
void Rope_UpdateNodes(s32 side, ShotNodes *nodes, RopeWork *work);
f32 Rope_GetFighterSize(s32 side);
void Rope_InitModel(RopeSet *set, RopeWork *work, s32 idx);
void Rope_SetModel(RopeSet *set, RopeWork *work, s32 flags, f32 scale, f32 heightMin, f32 alpha, f32 time, f32 last);
void Rope_UpdateModel(EftTask *task);
void Rope_DrawModel(EftTask *task);
void Rope_FadeModel(RopeWork *work);
void Rope_ScaleModel(RopeWork *work, s32 what);
void Rope_PlaceModel(RopeWork *work);
void Rope_PlaceModelHeld(RopeWork *work);
void Rope_MakeTurn(VuMtx out, f32 *axis, f32 angle);
void Rope_GetHeldPos(f32 *out, s32 side, s32 idx);

EftClass gRopeSetClass = { RopeSet_Update, RopeSet_Init, RopeSet_Term };
EftClass gRopeClass = { Rope_Update, Rope_Init, Rope_Term, Rope_PostUpdate, Rope_Reset, Rope_Draw };

RopeSet *gRope = NULL;

EftTask *Rope_Create(RopeParam *param) {
    return EftTask_Add(gRope->group, &gRopeClass, param);
}

void Rope_End(EftTask *task) {
    if (Rope_IsRope(task)) {
        RopeWork *work = task->work;

        work->flags |= ROPE_OVER;
    }
}

void Rope_Start(EftTask *task) {
    if (Rope_IsRope(task)) {
        RopeWork *work = task->work;

        work->flags |= ROPE_MOVES;
    }
}

void Rope_SetTumbles(EftTask *task) {
    if (Rope_IsRope(task)) {
        RopeWork *work = task->work;

        work->flags |= ROPE_TUMBLES;
    }
}

void Rope_Free(EftTask *task) {
    if (Rope_IsRope(task)) {
        RopeWork *work = task->work;

        work->flags |= ROPE_OVER | ROPE_FREE;
    }
}

s32 Rope_HasHit(EftTask *task) {
    if (Rope_IsRope(task)) {
        RopeWork *work = task->work;

        return (work->flags & ROPE_HAS_HIT) != 0;
    }
    return 0;
}

void Rope_Hold(EftTask *task) {
    if (Rope_IsRope(task)) {
        RopeWork *work = task->work;

        if (!(work->flags & ROPE_HOLDS)) {
            work->flags |= ROPE_HOLDS | ROPE_CLOSES;
        }
    }
}

void Rope_Open(EftTask *task) {
    if (Rope_IsRope(task)) {
        RopeWork *work = task->work;

        if (!(work->flags & ROPE_OVER)) {
            if (work->flags & ROPE_HOLDS) {
                work->flags |= ROPE_OPENS;
            }
        }
    }
}

s32 Rope_IsShown(EftTask *task) {
    if (Rope_IsRope(task)) {
        RopeWork *work = task->work;

        return !(work->flags & ROPE_ENDED);
    }
    return 0;
}

s32 Rope_IsRope(EftTask *task) {
    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Rope_Update) {
        return 0;
    }
    if (task->flags & 1) {
        return 0;
    }
    return 1;
}

void Rope_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group) {
    RopeWork *work = task->work;
    ShotSlot *slot = work->param.slot;
    ShotFxSort *sort;
    s32 what;
    s32 i;
    s32 j;

    for (i = 0; i < SHOT_FX_SORT_NUM; i++) {
        if ((gBattle->flags & BATTLE_FLAG_SPLIT) && (i == 10 || i == 7)) {
            continue;
        }
        sort = &group->sort[i];
        for (j = 0; j < sort->num; j++) {
            if (i == 8 || i == 4 || i == 11 || (i == 6 && j == 0) || i == 5) {
                continue;
            }
            what = ShotFx_GetAction(side, group, &work->fx, i, j, work->flags & ROPE_OVER, work->flags & 0x40);
            if ((work->flags & ROPE_HOLDS) && !(work->flags & ROPE_OVER)) {
                if (i == 10 && j == 0) {
                    what = FX_END;
                }
                if (i == 7 && j == 0) {
                    what = FX_END;
                }
            }
            if (what) {
                ShotFx_UpdatePart(slot, group, &work->fx, &work->nodes, work->pos, work->dir, i, j, work->param.size, j,
                                  what);
            }
        }
    }
}

void RopeSet_Init(EftTask *task, void *param) {
    gRope = EftHeap_Alloc(EftHeap_GetCur(), sizeof(RopeSet));
    gRope->group = NULL;
    gRope->group = EftTask_MakeGroup(task, ROPE_MAX, sizeof(RopeWork));
}

void RopeSet_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gRope);
    gRope = NULL;
}

void RopeSet_Update(EftTask *task) {
}

void Rope_Init(EftTask *task, void *arg) {
    RopeParam *param = arg;
    EftTask *owner = EftTask_GetOwner(task);
    RopeWork *work = task->work;
    RopeSet *set = owner->work;
    ShotSlot *slot = param->slot;
    VuVec front;

    memset(work, 0, sizeof(RopeWork));
    work->param = *param;
    Vec4_Copy(work->from, param->pos.f);
    Vec4_Copy(work->pos, param->pos.f);
    Side_GetNodePos(slot->req.side, front, NODE_FRONT);
    Vec4_Set(work->prevPos, front[0], front[1], front[2], 1.0f);
    Vec4_Copy(work->prevPos, front);
    Vec4_Copy(work->dir, param->dir.f);
    Vec4_Copy(work->start, work->pos);
    work->start[3] = 1.0f;
    work->group = work->param.group;
    ShotFx_Init(work->group, &work->fx);
    Rope_InitModel(set, work, work->param.idx);
    func_001F3738(task, slot->req.side == 0 ? 0x800 : 0x1000);
}

void Rope_Term(EftTask *task) {
    RopeWork *work = task->work;

    ShotFx_Term(work->group, &work->fx);
}

void Rope_Reset(EftTask *task) {
    EftTask_End(task);
}

void Rope_Update(EftTask *task) {
    RopeWork *work = task->work;
    ShotSlot *slot = work->param.slot;
    s32 isShown;

    if (func_001264F0(slot->req.side)) {
        return;
    }
    Rope_Move(work);
    Rope_UpdateNodes(slot->req.side, &work->nodes, work);
    ShotFx_CheckEnd(&work->fx);
    Rope_UpdateFx(slot->req.side, task, work->group);
    isShown = ShotFx_IsShown(work->group, &work->fx) != 0;
    Rope_UpdateModel(task);
    if (!isShown && (work->flags & ROPE_OVER)) {
        Rope_FadeModel(work);
        work->flags |= ROPE_ENDED;
    }
    if (work->flags & ROPE_FREE) {
        EftTask_End(task);
        return;
    }
    if (!(work->flags & ROPE_HOLDS)) {
        Rope_AddHit(task);
    }
}

void Rope_PostUpdate(EftTask *task) {
    RopeWork *work = task->work;
    ShotSlot *slot = work->param.slot;

    if (task->hit & 0x3F) {
        work->pos[0] = task->pos[0];
        work->pos[1] = task->pos[1];
        work->pos[2] = task->pos[2];
        work->param.time = 0;
        if ((task->hit & 1) && !(task->hit & 2)) {
            if (!(work->flags & ROPE_HOLDS)) {
                work->flags |= ROPE_HAS_HIT;
                Rope_GetHeldPos(work->pos, Side_GetOther(slot->req.side), work->param.idx);
            }
        } else {
            work->flags |= ROPE_OVER;
        }
    }
}

void Rope_Draw(EftTask *task) {
    Rope_DrawModel(task);
}

void Rope_Move(RopeWork *work) {
    RopeParam *param = &work->param;
    ShotSlot *slot = param->slot;
    VuVec dir;
    VuVec step;

    if (--work->param.delay > 0) {
        return;
    }
    work->param.delay = 0;
    if (!(work->model.flags & MODEL_ON)) {
        work->model.flags |= MODEL_ON;
    }
    if (work->flags & ROPE_CLOSES) {
        Rope_ScaleModel(work, MODEL_GROWS);
        work->flags &= ~ROPE_CLOSES;
    }
    if (work->flags & ROPE_OPENS) {
        Rope_ScaleModel(work, MODEL_SHRINKS);
        work->flags &= ~ROPE_OPENS;
    }
    if (work->flags & ROPE_HOLDS) {
        Rope_GetHeldPos(work->pos, Side_GetOther(slot->req.side), work->param.idx);
    }
    if ((work->flags & ROPE_MOVES) && !(work->flags & ROPE_HOLDS)) {
        EftAim_TurnTo(dir, work->pos, work->dir, slot->req.side, param->speed, param->maxTurn);
        Vec4_Copy(work->dir, dir);
        if (work->flags & ROPE_MOVED) {
            Vec4_Copy(work->prevPos, work->pos);
        }
        Vec3_Scale(step, work->dir, param->speed);
        Vec3_Add(work->pos, work->pos, step);
        work->flags |= ROPE_MOVED;
    }
}

void Rope_AddHit(EftTask *task) {
    RopeWork *work = task->work;
    RopeParam *param = &work->param;
    Effect *effect = EftHit_GetNew();
    ColSphere *cur;
    ColSphere *prev;
    f32 radius;

    effect->task = task;
    *(EffectPath *)effect->from = *(EffectPath *)work->from;
    effect->data = (EffectData *)param->slot;
    radius = param->radius;
    cur = EftHitArena_AllocSphere();
    prev = EftHitArena_AllocSphere();
    func_00295D70(cur, work->pos, radius);
    func_00295D70(prev, work->prevPos, radius);
    EftHit_SetShapeSpheres(effect, cur, prev);
    EftHit_Add(effect);
}

static __inline__ s32 ShotNodes_Has(ShotNodes *nodes, s32 line, s32 end) {
    return nodes->flags & (1 << (line * 2 + end));
}

/* As `ShotNodes_Follow`, but the fourth line begins where the rope began. */
void Rope_UpdateNodes(s32 side, ShotNodes *nodes, RopeWork *work) {
    s32 bits[6] = { 2, 4, 8, 0x10, 0x20, 0x40 };
    s32 i;

    for (i = 0; i < 6; i++) {
        if (i == 3) {
            nodes->flags |= 1 << (3 * 2);
            Vec4_Copy(nodes->line[3].at[0].pos.f, work->start);
            continue;
        }
        if (!ShotNodes_Has(nodes, i, 0)) {
            if (Shot_TestBits(side, bits[i])) {
                nodes->flags |= 1 << (i * 2);
                if (Shot_HasTwoAttrs(side, bits[i])) {
                    nodes->flags |= 1 << (i * 2 + 1);
                    Shot_GetAttrPair(side, bits[i], &nodes->line[i].at[0].node, &nodes->line[i].at[1].node);
                } else {
                    nodes->line[i].at[0].node = 0;
                }
            }
        }
        if (ShotNodes_Has(nodes, i, 0)) {
            Side_GetNodePos(side, nodes->line[i].at[0].pos.f, nodes->line[i].at[0].node);
        } else if (nodes->flags & 1) {
            Side_GetNodePos(side, nodes->line[i].at[0].pos.f, nodes->line[0].at[0].node);
        }
        if (ShotNodes_Has(nodes, i, 1)) {
            Side_GetNodePos(side, nodes->line[i].at[1].pos.f, nodes->line[i].at[1].node);
        } else if (nodes->flags & 1) {
            Side_GetNodePos(side, nodes->line[i].at[1].pos.f, nodes->line[0].at[0].node);
        }
    }
}

f32 Rope_GetFighterSize(s32 side) {
    f32 size = func_00207F60(side);

    switch (func_00207EC0(side)) {
    case 0x45:
    case 0x46:
    case 0x6A:
    case 0x6B:
    case 0x6C:
    case 0x6D:
    case 0x79:
        size *= 0.8f;
        break;
    case 0x15:
    case 0x1A:
    case 0x3D:
        size *= 0.7f;
        break;
    case 0x68:
        size *= 0.5f;
        break;
    }
    return size;
}

void Rope_InitModel(RopeSet *set, RopeWork *work, s32 idx) {
    f32 scale = 1.0f;
    f32 heightMin = 1.0f;

    memset(&work->model, 0, sizeof(RopeModel));
    switch (idx) {
    case 0:
        scale = 2.0f;
        heightMin = 4.0f;
        break;
    case 1:
        scale = 1.5f;
        heightMin = 3.0f;
        break;
    case 2:
        scale = 1.0f;
        heightMin = 2.0f;
        break;
    }
    Rope_SetModel(set, work, 0x4000 | MODEL_ROLLS | MODEL_GROWS, scale, heightMin, 128.0f, 0.15f, 0.0f);
}

void Rope_SetModel(RopeSet *set, RopeWork *work, s32 flags, f32 scale, f32 heightMin, f32 alpha, f32 time, f32 last) {
    RopeModel *model = &work->model;
    VuMtx m;

    sceVu0UnitMatrix(m);
    EftModel_Copy(&model->model, work->param.model);
    func_00312698(m, m, work->pos);
    EftModel_SetMtx(&model->model, m);
    model->heightMin = heightMin;
    model->roll = Mathf_WrapAngle(rand() / RAND_RANGE * TWO_PI);
    model->rollStep = 1.0f;
    model->spin = Mathf_WrapAngle(rand() / RAND_RANGE * TWO_PI);
    model->spinStep = 0.3f;
    model->time = last * 30.0f;
    model->flags = flags;
    if (flags & MODEL_GROWS) {
        model->scaleTo = scale;
        model->scale = 0.0f;
        model->scaleStep = scale / (time * 30.0f);
    } else if (flags & MODEL_SHRINKS) {
        model->scale = scale;
        model->scaleTo = 0.0f;
        model->scaleStep = scale / (time * 30.0f);
    } else {
        model->scale = scale;
        model->scaleStep = 0.0f;
        model->scaleTo = 0.0f;
    }
    if (flags & MODEL_ALPHA_UP) {
        model->alphaTo = alpha;
        model->alpha = 0.0f;
        model->alphaStep = alpha / (time * 30.0f);
    } else if (flags & MODEL_ALPHA_DOWN) {
        model->alphaTo = 0.0f;
        model->alpha = alpha;
        model->alphaStep = alpha / (time * 30.0f);
    } else {
        model->alpha = alpha;
        model->alphaStep = 0.0f;
        model->alphaTo = 0.0f;
    }
}

void Rope_UpdateModel(EftTask *task) {
    RopeWork *work = task->work;
    RopeModel *model = &work->model;

    if (model->flags & MODEL_TIMED) {
        model->time -= 1.0f;
        if (model->flags & MODEL_FADES) {
            model->flags |= MODEL_GONE;
        }
    }
    if (model->flags & MODEL_ON) {
        if (model->flags & MODEL_GROWS) {
            model->scale += model->scaleStep;
            if (model->scale >= model->scaleTo) {
                model->scale = model->scaleTo;
                model->flags &= ~MODEL_GROWS;
            }
        } else if (model->flags & MODEL_SHRINKS) {
            model->scale += model->scaleStep;
            if (model->scale <= model->scaleTo) {
                model->scale = model->scaleTo;
                model->flags &= ~MODEL_SHRINKS;
            }
        }
        if (!(model->flags & MODEL_FADES)) {
            if (model->flags & MODEL_ALPHA_UP) {
                model->alpha += model->alphaStep;
                if (model->alpha >= model->alphaTo) {
                    model->alpha = model->alphaTo;
                    model->flags &= ~MODEL_ALPHA_UP;
                }
            } else if (model->flags & MODEL_ALPHA_DOWN) {
                model->alpha -= model->alphaStep;
                if (model->alpha <= model->alphaTo) {
                    model->alpha = model->alphaTo;
                    model->flags &= ~MODEL_ALPHA_DOWN;
                }
            }
        }
        if (model->flags & MODEL_ROLLS) {
            model->roll = Mathf_WrapAngle(model->roll - model->rollStep);
        }
        model->spin = Mathf_WrapAngle(model->spin - model->spinStep);
        EftModel_SetColor(&model->model, 0x80, 0x80, 0x80, model->alpha);
        if (work->flags & ROPE_HOLDS) {
            Rope_PlaceModelHeld(work);
        } else {
            Rope_PlaceModel(work);
        }
    }
    if (model->flags & MODEL_FADES) {
        model->alpha -= model->alphaStep;
        if (model->alpha <= 0.0f) {
            model->alpha = 0.0f;
            model->flags |= MODEL_GONE;
        }
    }
}

void Rope_DrawModel(EftTask *task) {
    RopeWork *work = task->work;
    RopeModel *model = &work->model;

    if (model->flags != 0) {
        if (model->flags & MODEL_GONE) {
            return;
        }
        if (!(model->flags & MODEL_ON)) {
            return;
        }
        EftModel_Draw(&model->model);
    }
}

void Rope_FadeModel(RopeWork *work) {
    RopeModel *model = &work->model;

    if (model->flags != 0 && !(model->flags & MODEL_FADES)) {
        model->flags |= MODEL_FADES;
        model->alphaStep = model->alpha / 0.6f;
    }
}

void Rope_ScaleModel(RopeWork *work, s32 what) {
    RopeModel *model = &work->model;
    s32 other = Side_GetOther(work->param.slot->req.side);

    if (model->flags == 0) {
        return;
    }
    if (what & MODEL_GROWS) {
        f32 size = Rope_GetFighterSize(other);

        model->scale = 1.0f;
        model->heightMin = 2.0f;
        model->scaleTo = size * 2.0f * 0.2f;
        model->scaleStep = (model->scaleTo - model->scale) / (0.3f * 30.0f);
        model->flags |= MODEL_SPINS | MODEL_GROWS;
    } else if (what & MODEL_SHRINKS) {
        model->scaleTo = Rope_GetFighterSize(other) * 0.2f;
        model->scaleStep = (model->scaleTo - model->scale) / (0.1f * 30.0f);
        model->flags &= ~MODEL_SPINS;
        model->flags |= MODEL_SHRINKS;
    }
}

#ifdef NON_MATCHING
void Rope_PlaceModel(RopeWork *work) {
    RopeModel *model = &work->model;
    VuMtx m;
    VuMtx turn;
    VuMtx tilt;

    sceVu0UnitMatrix(m);
    sceVu0UnitMatrix(turn);
    sceVu0UnitMatrix(tilt);
    m[0][0] *= model->scale;
    m[1][1] *= model->scale < model->heightMin ? model->heightMin : model->scale;
    m[2][2] *= model->scale;
    if (!(work->flags & ROPE_TUMBLES)) {
        sceVu0RotMatrixX(tilt, tilt, -HALF_PI);
        Mtx_MakeFromDir(turn, work->dir, model->roll);
        sceVu0MulMatrix(turn, turn, tilt);
        sceVu0MulMatrix(m, turn, m);
    } else {
        VuVec angle;

        angle[0] = 0.0f;
        angle[1] = model->spin;
        angle[2] = sinf(model->spin) * 0.3f;
        angle[3] = 1.0f;
        func_003129D8(turn, turn, angle);
        sceVu0MulMatrix(m, turn, m);
    }
    func_00312698(m, m, work->pos);
    EftModel_SetMtx(&model->model, m);
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/rope", Rope_PlaceModel);
#endif

#ifdef NON_MATCHING
void Rope_PlaceModelHeld(RopeWork *work) {
    RopeModel *model = &work->model;
    VuMtx m;
    VuMtx turn;
    VuMtx tilt;
    VuVec axis = { 0.0f, 0.0f, 1.0f, 1.0f };

    sceVu0UnitMatrix(m);
    sceVu0UnitMatrix(turn);
    sceVu0UnitMatrix(tilt);
    m[0][0] *= model->scale;
    m[1][1] *= model->scale < model->heightMin ? model->heightMin : model->scale;
    m[2][2] *= model->scale;
    sceVu0RotMatrixY(turn, turn, model->roll);
    if (model->flags & MODEL_SPINS) {
        VuMtx spin;

        sceVu0UnitMatrix(spin);
        sceVu0RotMatrixY(spin, spin, model->spin);
        sceVu0ApplyMatrix(axis, spin, axis);
        Rope_MakeTurn(tilt, axis, 0.047123890f);
    }
    sceVu0MulMatrix(turn, tilt, turn);
    sceVu0MulMatrix(m, m, turn);
    func_00312698(m, m, work->pos);
    EftModel_SetMtx(&model->model, m);
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/rope", Rope_PlaceModelHeld);
#endif

/* Turns around an axis of length 1. */
void Rope_MakeTurn(VuMtx out, f32 *axis, f32 angle) {
    f32 s;
    f32 c;
    f32 t;
    f32 x;
    f32 y;
    f32 z;

    angle = -angle;
    s = sinf(angle);
    c = cosf(angle);
    t = 1.0f - c;
    x = axis[0];
    y = axis[1];
    z = axis[2];
    {
        f32 zz = z * z;
        f32 xz = x * z;
        f32 xy = x * y;
        f32 yz = y * z;
        f32 xx = x * x;
        f32 yy = y * y;
        f32 xs = x * s;
        f32 ys = y * s;
        f32 zs = z * s;

        out[0][0] = c + xx * t;
        out[0][1] = xy * t + zs;
        out[0][2] = xz * t - ys;
        out[0][3] = 0.0f;
        out[1][0] = xy * t - zs;
        out[1][1] = c + yy * t;
        out[1][2] = yz * t + xs;
        out[1][3] = 0.0f;
        out[2][0] = xz * t + ys;
        out[2][1] = yz * t - xs;
        out[2][2] = c + zz * t;
        out[2][3] = 0.0f;
    }
    out[3][0] = 0.0f;
    out[3][1] = 0.0f;
    out[3][2] = 0.0f;
    out[3][3] = 1.0f;
}

/* Where on the fighter it is when it holds. */
void Rope_GetHeldPos(f32 *out, s32 side, s32 idx) {
    switch (idx) {
    case 0:
        Side_GetNodePos(side, out, NODE_FRONT);
        break;
    case 1:
        Side_GetNodePos(side, out, NODE_CENTER);
        break;
    case 2: {
        VuVec a;
        VuVec b;

        Side_GetNodePos(side, a, 0xA);
        Side_GetNodePos(side, b, 0xE);
        sceVu0AddVector(out, a, b);
        sceVu0ScaleVectorXYZ(out, out, 0.5f);
        break;
    }
    }
}
