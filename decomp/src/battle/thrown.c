#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "gfx/collision.h"
#include "gfx/eft_model.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/* The models that the attacks throw (shot_throw.c, shot_drop.c, shot_volley.c), and a small blast shown as a model. */

#define THROWN_MAX 16
#define THROWN_TEX_NUM 2
#define FILE_MODEL 0x8F
#define FILE_TEX 0x90
#define PI 3.1415927f

#define STATE_BEGIN 0
#define STATE_FLY 1
#define STATE_END 2

#define THROWN_READY 0x1
#define THROWN_HIT 0x2
#define THROWN_OVER 0x4
#define THROWN_FREE 0x8
#define THROWN_LANDED 0x10 /* guess: from outside */
#define THROWN_RESET 0x20
#define THROWN_IS_SHOT 0x40 /* belongs to an attack */
#define THROWN_MOVED 0x80
#define THROWN_HIT_FLAG_10 0x100
#define THROWN_CAN_HIT 0x200

typedef struct {
    f32 fadeIn; /* in pictures */
    f32 fadeOut;
    f32 turnAt; /* which part of its time it grows from the first scale to the second */
    f32 time; /* in seconds */
    f32 scale[3]; /* 0x10 */
} ThrownInfo; /* 0x1C */

typedef struct {
    EftModel *model;
    EffectBlast *blast;
    ShotSlot *slot;
    ShotFxGroup *group;
    ShotNodes *nodes; /* 0x10 */
    ThrownInfo info;
    VuVec color; /* 0x30 */
    VuVec pos;
    VuVec dir; /* 0x50 */
    VuVec axis;
    f32 speed; /* 0x70 */
    f32 size;
    s32 unk78;
    s32 unk7C;
    s32 side; /* 0x80 */
} ThrownParam; /* 0x90 */

typedef struct {
    ShotFxGroup *group;
    ShotSlot *slot;
    EffectBlast blast __attribute__((aligned(16))); /* 0x10 */
    struct {
        TexEntry image;
        TexEntry clut;
    } tex[THROWN_TEX_NUM]; /* 0x50 */
    ShotFx fx; /* 0x90 */
    ShotNodes nodes; /* 0x840 */
    ThrownInfo info; /* 0xA90 */
    EftModel model __attribute__((aligned(16))); /* 0xAB0 */
    VuVec from; /* 0xB30 */
    VuVec pos;
    VuVec prevPos; /* 0xB50 */
    VuVec dir;
    VuVec prevPos2; /* 0xB70: the one before */
    VuMtx m; /* 0xB80 */
    VuVec color; /* 0xBC0 */
    VuVec angles;
    f32 fadeOutAt; /* 0xBE0 */
    f32 fadeInStep;
    f32 fadeOutStep;
    f32 scale;
    f32 scaleStep; /* 0xBF0 */
    f32 scaleStep2;
    f32 size;
    f32 speed;
    f32 pitch; /* 0xC00 */
    f32 yaw;
    f32 roll;
    f32 time;
    f32 timeMax; /* 0xC10 */
    s32 unkC14;
    s32 unkC18;
    s32 side;
    s32 events; /* 0xC20 */
    u16 flags;
} ThrownWork; /* 0xC30 */

typedef struct {
    EftGroup *group;
    EftModel model __attribute__((aligned(16))); /* 0x10 */
    TexSet tex; /* 0x90 */
    void *modelFile; /* 0x298 */
    void *texFile;
} ThrownSet; /* 0x2A0 */

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

void EftAim_TurnTo(f32 *out, f32 *pos, f32 *dir, s32 side, f32 speed, f32 maxTurn);
s32 EftHeap_GetCur(void);
void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
void EftModel_Copy(EftModel *model, EftModel *from); /* a copy (guess) */
void func_001EC368(EftModel *model, s32 value);
void EftModel_SetColor(EftModel *model, u8 r, u8 g, u8 b, u8 a);
void EftModel_Draw(EftModel *model); /* draws it (guess) */
u64 func_001F3918(TexEntry *entry, s32 arg1, s32 arg2);
s32 func_001F39D8(TexEntry *entry);
s32 func_0020A440(s32 side); /* sees the other side */
s32 func_0020A540(s32 side);
f32 func_0030D610(f32 x); /* arc sine */

void Thrown_Update(EftTask *task);
void Thrown_Init(EftTask *task, void *param);
void Thrown_Term(EftTask *task);
void Thrown_PostUpdate(EftTask *task);
void Thrown_Reset(EftTask *task);
void Thrown_Draw(EftTask *task);
void ThrownSet_Update(EftTask *task);
void ThrownSet_Init(EftTask *task, void *param);
void ThrownSet_Term(EftTask *task);
void Thrown_Move(ThrownWork *work);
void Thrown_UpdateFx(EftTask *task, ShotFxGroup *group, s32 side, u8 isBlast);
void Thrown_AddBlastHit(EftTask *task);
void Thrown_AddHit(EftTask *task);
void Thrown_SetTex(ThrownWork *work);

EftClass gThrownSetClass = { ThrownSet_Update, ThrownSet_Init, ThrownSet_Term };
EftClass gThrownClass = { Thrown_Update, Thrown_Init, Thrown_Term, Thrown_PostUpdate, Thrown_Reset, Thrown_Draw };

ThrownSet *gThrown = NULL;

void ThrownSet_Init(EftTask *task, void *param) {
    gThrown = EftHeap_Alloc(EftHeap_GetCur(), sizeof(ThrownSet));
    memset(gThrown, 0, sizeof(ThrownSet));
    gThrown->modelFile = BtlScene_GetCommonEntry(FILE_MODEL);
    gThrown->texFile = BtlScene_GetCommonEntry(FILE_TEX);
    func_001F3DC8(&gThrown->tex, gThrown->texFile);
    EftModel_Init(&gThrown->model, gThrown->modelFile);
    EftModel_SetTex(&gThrown->model, &gThrown->tex);
    func_001EC370(&gThrown->model, 0);
    gThrown->group = func_001F3048(task, THROWN_MAX, sizeof(ThrownWork));
}

void ThrownSet_Update(EftTask *task) {
    gThrown->model.tex->isSent = 0;
}

void ThrownSet_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gThrown);
    gThrown = NULL;
}

#ifdef NON_MATCHING
/* The original keeps a second copy of the address of `param->info`. */
void Thrown_Init(EftTask *task, void *arg) {
    ThrownParam *param = arg;
    ThrownWork *work = task->work;
    ThrownInfo *info = &param->info;
    TexSet *tex;
    s32 i;

    memset(work, 0, sizeof(ThrownWork));
    EftModel_Copy(&work->model, param->model);
    tex = param->model->tex;
    for (i = 0; i < tex->num; i++) {
        ((TexEntry *)work->tex)[i * 2] = tex->entry[i];
        ((TexEntry *)work->tex)[i * 2 + 1] = tex->entry[i];
    }
    Vec4_Copy(work->pos, param->pos);
    Vec4_Copy(work->from, param->pos);
    func_00208DE8(param->side, work->prevPos, NODE_FRONT);
    Vec4_Copy(work->prevPos2, work->prevPos);
    Vec4_Copy(work->dir, param->dir);
    Vec4_Copy(work->color, param->color);
    work->speed = param->speed;
    work->size = param->size;
    work->pitch = Mathf_WrapAngle(func_0030D610(-param->dir[1]));
    work->yaw = Mathf_WrapAngle(atan2f(param->dir[0], param->dir[2]));
    work->roll = Mathf_WrapAngle(atan2f(param->axis[0], -param->axis[1]));
    work->unkC14 = param->unk78;
    work->unkC18 = param->unk7C;
    work->side = param->side;
    work->timeMax = param->info.time * 30.0f;
    work->info = param->info;
    work->group = param->group;
    work->fadeInStep = work->color[3] / param->info.fadeIn;
    work->fadeOutStep = work->color[3] / param->info.fadeOut;
    work->color[3] = 0.0f;
    work->fadeOutAt = work->timeMax - param->info.fadeOut;
    work->scaleStep = (info->scale[1] - info->scale[0]) / (work->timeMax * info->turnAt);
    work->scaleStep2 = (info->scale[2] - info->scale[1]) / (work->timeMax * (1.0f - info->turnAt));
    work->scale = info->scale[0];
    if (work->scale <= 0.0f) {
        work->scale = 1.0f;
    }
    if (work->group != NULL) {
        ShotFx_Init(work->group, &work->fx);
    }
    if (param->nodes != NULL) {
        work->nodes = *param->nodes;
    }
    work->slot = param->slot;
    if (param->blast != NULL) {
        work->blast = *param->blast;
    }
    work->flags = THROWN_READY | THROWN_CAN_HIT;
    if (work->group != NULL && work->slot != NULL) {
        work->flags = THROWN_READY | THROWN_CAN_HIT | THROWN_IS_SHOT;
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/thrown", Thrown_Init);
#endif

void Thrown_Update(EftTask *task) {
    ThrownWork *work = task->work;
    s32 isShown = 0;
    s32 isPaused = func_00126528((s32)task); /* the side belongs there */

    if (!(work->flags & THROWN_IS_SHOT)) {
        if (func_0020A540(work->side) && !(work->flags & THROWN_OVER)) {
            work->flags |= THROWN_OVER;
        }
    }
    if (!isPaused) {
        if (work->flags & THROWN_IS_SHOT) {
            ShotNodes_FollowSlot(work->slot, &work->nodes, work->events);
        }
        switch (task->state) {
            case STATE_BEGIN:
                task->state = STATE_FLY;
                break;
            case STATE_FLY:
                if (work->flags & THROWN_OVER) {
                    task->state = STATE_END;
                }
                break;
            case STATE_END:
                work->flags |= THROWN_FREE;
                break;
        }
        if (work->flags & THROWN_IS_SHOT) {
            if (work->slot != NULL && !(work->slot->def->flags & 2)) {
                Thrown_Move(work);
            }
        } else {
            Thrown_Move(work);
        }
        if (!(work->flags & THROWN_OVER)) {
            if (work->flags & THROWN_IS_SHOT) {
                ShotFx_GrowHit(work->group, &work->fx);
                if (work->flags & THROWN_CAN_HIT) {
                    Thrown_AddHit(task);
                }
            } else if (work->flags & THROWN_CAN_HIT) {
                Thrown_AddBlastHit(task);
            }
        }
    }
    if (work->flags & THROWN_IS_SHOT) {
        Thrown_UpdateFx(task, work->group, work->side, 0);
        ShotFx_CheckEnd(&work->fx);
        if (ShotFx_IsShown(work->group, &work->fx)) {
            isShown = 1;
        }
    }
    Thrown_SetTex(work);
    if (!isShown && (work->flags & THROWN_FREE)) {
        func_001F3638(task);
    }
}

void Thrown_PostUpdate(EftTask *task) {
    ThrownWork *work = task->work;

    if (func_001264F0(work->side)) {
        return;
    }
    if ((u16)task->result & 1) {
        Vec3_Copy(work->pos, task->pos);
        if (!(work->flags & THROWN_HIT)) {
            if (work->flags & THROWN_IS_SHOT) {
                Thrown_UpdateFx(task, work->group, work->side, 1);
            }
            work->flags |= THROWN_HIT;
        }
    }
    if (task->result & 4) {
        work->flags |= THROWN_OVER;
    }
}

void Thrown_Draw(EftTask *task) {
    ThrownWork *work = task->work;

    func_001EC368(&work->model, 1);
    EftModel_SetColor(&work->model, work->color[0], work->color[1], work->color[2], work->color[3]);
    if (!(work->flags & THROWN_OVER)) {
        EftModel_Draw(&work->model);
    }
}

void Thrown_Reset(EftTask *task) {
    ThrownWork *work = task->work;

    if (!(work->flags & THROWN_RESET)) {
        work->flags |= THROWN_RESET;
        if (work->flags & THROWN_IS_SHOT) {
            Thrown_UpdateFx(task, work->group, work->side, 0);
        }
    }
    func_001F3638(task);
}

void Thrown_Term(EftTask *task) {
    ThrownWork *work = task->work;

    if (work->flags & THROWN_IS_SHOT) {
        do {
            ShotFx_Term(work->group, &work->fx);
        } while (0);
    }
}

void Thrown_Move(ThrownWork *work) {
    ThrownInfo *info = &work->info;
    VuVec move = { 0.0f };
    f32 rate = work->time / work->timeMax;

    if (work->time < info->fadeIn) {
        work->color[3] += work->fadeInStep;
    }
    if (work->fadeOutAt <= work->time && work->time < work->timeMax) {
        work->color[3] -= work->fadeOutStep;
    }
    if (rate < info->turnAt) {
        work->scale += work->scaleStep;
    }
    if (info->turnAt <= rate && rate < 1.0f) {
        work->scale += work->scaleStep2;
    }
    Vec4_Clamp(work->color, work->color, 0.0f, 255.0f);
    if (work->blast.turn > 0.0f && func_0020A440(work->side)) {
        EftAim_TurnTo(work->dir, work->pos, work->dir, work->blast.side, work->speed, work->blast.turn);
        Vec4_Copy(move, work->dir);
        work->pitch = Mathf_WrapAngle(func_0030D610(-move[1]));
        work->yaw = Mathf_WrapAngle(atan2f(move[0], move[2]));
    }
    Vec3_Scale(move, work->dir, work->speed);
    if (work->flags & THROWN_MOVED) {
        Vec4_Copy(work->prevPos2, work->prevPos);
        Vec4_Copy(work->prevPos, work->pos);
    }
    Vec4_Add(work->pos, work->pos, move);
    Mtx_StoreIdentity(work->m);
    Mtx_ScaleDiagUniform(work->m, work->m, work->scale);
    Mtx_ScaleDiagUniform(work->m, work->m, work->size);
    Mtx_RotateZXY(work->m, work->m, work->angles);
    Mtx_RotateY(work->m, work->m, PI);
    Mtx_RotateZ(work->m, work->m, work->roll);
    Mtx_RotateX(work->m, work->m, work->pitch);
    Mtx_RotateY(work->m, work->m, work->yaw);
    if (!(work->flags & THROWN_HIT)) {
        Mtx_Translate(work->m, work->m, work->pos);
    }
    EftModel_SetMtx(&work->model, work->m);
    work->time += 1.0f;
    work->flags |= THROWN_MOVED;
    if (work->timeMax <= work->time) {
        work->flags |= THROWN_OVER;
    }
}

/* isBlast: only the pictures that begin when it hits. */
void Thrown_UpdateFx(EftTask *task, ShotFxGroup *group, s32 side, u8 isBlast) {
    ThrownWork *work = task->work;
    ShotSlot *slot = work->slot;
    ShotFxSort *sort;
    s32 what;
    s32 i;
    s32 j;

    for (i = 0; i < SHOT_FX_SORT_NUM; i++) {
        sort = &group->sort[i];
        for (j = 0; j < sort->num; j++) {
            if (!isBlast) {
                what = ShotFx_FindAction(side, group, &work->fx, i, j, work->flags & THROWN_OVER,
                                         work->flags & THROWN_LANDED, work->events);
            } else {
                what = ShotFx_GetHitAction(group, &work->fx, i, j);
            }
            if (work->flags & THROWN_RESET) {
                what = FX_END;
            }
            if (what) {
                ShotFx_UpdatePart(slot, group, &work->fx, &work->nodes, work->pos, work->dir, i, j, work->size, j, what);
            }
        }
    }
}

void Thrown_AddBlastHit(EftTask *task) {
    ThrownWork *work = task->work;
    Effect *effect = EftHit_GetNew();
    EffectBlast *blast = &work->blast;
    ColCapsule *cur;
    ColCapsule *prev;
    f32 radius;

    if (blast->hits == 0) {
        return;
    }
    *(EffectPath *)effect->from = *(EffectPath *)work->from;
    effect->task = task;
    effect->blast = blast;
    effect->unk54 = 0;
    if (work->flags & THROWN_HIT_FLAG_10) {
        effect->flags |= 0x10;
    }
    radius = work->size;
    cur = EftHitArena_AllocBeam();
    prev = EftHitArena_AllocBeam();
    func_00295988(cur, work->prevPos, work->pos, radius);
    func_00295988(prev, work->prevPos2, work->prevPos, radius);
    EftHit_SetShapeBeams(effect, cur, prev);
    EftHit_Add(effect);
}

void Thrown_AddHit(EftTask *task) {
    ThrownWork *work = task->work;
    Effect *effect = EftHit_GetNew();
    ColCapsule *cur;
    ColCapsule *prev;
    f32 radius;

    if (work->slot == NULL) {
        return;
    }
    radius = work->size * ShotFx_GetHitScale(&work->fx);
    *(EffectPath *)effect->from = *(EffectPath *)work->from;
    effect->task = task;
    effect->data = (EffectData *)work->slot;
    if (work->flags & THROWN_HIT_FLAG_10) {
        effect->flags |= 0x10;
    }
    cur = EftHitArena_AllocBeam();
    prev = EftHitArena_AllocBeam();
    func_00295988(cur, work->prevPos, work->pos, radius);
    func_00295988(prev, work->prevPos2, work->prevPos, radius);
    EftHit_SetShapeBeams(effect, cur, prev);
    EftHit_Add(effect);
}

void Thrown_SetTex(ThrownWork *work) {
    EftModel *model = &work->model;
    s32 i;

    for (i = 0; i < model->tex->num; i++) {
        s32 bit = 1 << i;

        if (!(model->tex->isSent & bit)) {
            u64 tex0;

            tex0 = func_001F3918(&work->tex[i].image, 1, 0);

            tex0 |= (u64)func_001F39D8(&work->tex[i].clut) << 37;
            model->tex->entry[i].tex0 = tex0;
            model->tex->isSent |= bit;
        }
    }
}

EftTask *Thrown_Create(ThrownParam *param) {
    if (gThrown == NULL) {
        return NULL;
    }
    return func_001F3398(gThrown->group, &gThrownClass, param);
}

/* Shows a small blast as a model of its own. */
void Thrown_CreateBlast(EffectBlast *blast) {
    ThrownInfo info = { 3.0f, 5.0f, 0.5f, 15.0f, { 0.0f, 0.0f, 0.0f } };
    ThrownParam param;

    param = (ThrownParam){ &gThrown->model, blast, NULL, NULL, NULL, info, { 128.0f, 128.0f, 128.0f, 128.0f },
                           { 0.0f }, { 0.0f }, { 0.0f }, 1.0f, 1.0f };
    func_00208DE8(blast->from, param.pos, blast->node);
    Vec4_Copy(param.dir, (f32 *)blast->unk0);
    Vec4_Set(param.axis, 0.4f, -0.5f, 0.0f, 1.0f);
    Vec3_Normalize(param.axis, param.axis);
    param.speed = blast->speed;
    param.size = blast->size;
    param.info.time = blast->time / 30.0f;
    param.side = blast->from;
    Thrown_Create(&param);
}

void Thrown_Finish(EftTask *task) {
    ThrownWork *work;

    if (task == NULL) {
        return;
    }
    if (task->cls->update != Thrown_Update) {
        return;
    }
    work = task->work;
    work->flags |= THROWN_OVER;
}

/* events: of the motion, for the pictures. */
void Thrown_SetEvents(EftTask *task, s32 events) {
    ThrownWork *work;

    if (task == NULL) {
        return;
    }
    if (task->cls->update != Thrown_Update) {
        return;
    }
    work = task->work;
    work->events = events;
}

void Thrown_Land(EftTask *task) {
    ThrownWork *work;

    if (task == NULL) {
        return;
    }
    if (task->cls->update != Thrown_Update) {
        return;
    }
    work = task->work;
    work->flags |= THROWN_LANDED;
}

void Thrown_SetHitFlag10(EftTask *task) {
    ThrownWork *work;

    if (task == NULL) {
        return;
    }
    if (task->cls->update != Thrown_Update) {
        return;
    }
    work = task->work;
    work->flags |= THROWN_HIT_FLAG_10;
}

void Thrown_SetCanHit(EftTask *task, u8 isOn) {
    ThrownWork *work;

    if (task == NULL) {
        return;
    }
    if (task->cls->update != Thrown_Update) {
        return;
    }
    work = task->work;
    if (isOn) {
        work->flags |= THROWN_CAN_HIT;
    } else {
        work->flags &= ~THROWN_CAN_HIT;
    }
}

void Thrown_SetAngles(EftTask *task, f32 *angles) {
    ThrownWork *work;
    s64 copy[2] __attribute__((aligned(16)));

    copy[0] = ((s64 *)angles)[0];
    copy[1] = ((s64 *)angles)[1];
    if (task == NULL) {
        return;
    }
    if (task->cls->update != Thrown_Update) {
        return;
    }
    work = task->work;
    Vec4_Copy(work->angles, (f32 *)copy);
}

s32 Thrown_IsReady(EftTask *task) {
    ThrownWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Thrown_Update) {
        return 0;
    }
    work = task->work;
    if (work->flags & THROWN_FREE) {
        return 0;
    }
    return 1;
}
