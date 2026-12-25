#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/* Kinds of attacks 0x68 and 0x69: a thing floats at the fighter and flies ahead. */

#define DEBRIS_NUM 1
#define NODE_TARGET 0x11 /* guess */
#define PI 3.1415927f
#define TWO_PI 6.2831853f
#define RAND_FLOAT() ((f32)rand() / 2147483647.0f)

#define FLAG_FIRED 0x10
#define FLAG_BLOCKED 0x20
#define FLAG_HAND 0x40
#define FLAG_STARTED 0x80
#define FLAG_RESET 0x100

/* for all the pieces */
#define DEBRIS_ALIVE 1
#define DEBRIS_FLY 2
#define DEBRIS_SHOW 8

/* for one */
#define PIECE_READY 1
#define PIECE_SHOWN 2
#define PIECE_FLIES 4

typedef struct {
    s64 unk0[6];
} ModelBuf;

typedef struct {
    ShotFxGroup fx;
    void *file; /* 0x1E80: the model */
    s32 unk1E84;
} ShotPieceSlotWork; /* 0x1E88 */

typedef struct {
    ModelBuf buf;
    void *model; /* 0x30 */
    s32 flags;
    f32 size;
    f32 swingPhase; /* of its going up and down */
    VuVec pos; /* 0x40 */
    VuVec angle;
    VuVec spin; /* 0x60 */
    VuMtx mtx;
} NPiece; /* 0xB0 */

typedef struct {
    s32 flags;
    s32 pieceFlags;
    s32 holdNode;
    s32 fireNode;
    s32 handNode; /* 0x10 */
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
    NPiece piece[DEBRIS_NUM]; /* 0xAB0 */
} ShotPieceWork; /* 0xB60 */

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

f32 Side_GetCharge(s32 side); /* how long the attack was held (guess) */
void *EftObj_Create(ModelBuf *buf, void *file);
void EftObj_Delete(void *model);
void EftObj_Show(void *model, s32 isShown);
void EftObj_SetFlag10(void *model, s32 arg1);
void EftObj_SetMtx(void *model, VuMtx mtx);
s32 EftAim_GetDirOnce(ShotSlot *slot, f32 *dir, f32 *pos, s32 side);
void EftAim_TurnTo(f32 *out, f32 *pos, f32 *dir, s32 side, f32 speed, f32 maxTurn);

void ShotPiece_Init(EftTask *task, void *param);
void ShotPiece_Term(EftTask *task);
void ShotPiece_Update(EftTask *task);
void ShotPiece_PostUpdate(EftTask *task);
void ShotPiece_Reset(EftTask *task);
void ShotPiece_Draw(EftTask *task);
void ShotPieceSlot_Init(EftTask *task, void *param);
void ShotPieceSlot_Term(EftTask *task);
void ShotPieceSlot_Update(EftTask *task);
void ShotPieceSlot_Reset(EftTask *task);

EftClass gShotPieceSlotClass = { ShotPieceSlot_Update, ShotPieceSlot_Init, ShotPieceSlot_Term, NULL, ShotPieceSlot_Reset };
EftClass gShotPieceClass = { ShotPiece_Update, ShotPiece_Init, ShotPiece_Term, ShotPiece_PostUpdate, ShotPiece_Reset, ShotPiece_Draw };

void ShotPiece_SetModels(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotPieceSlotWork *group = owner->work;
    ShotPieceWork *work = task->work;
    void **file = &group->file;
    s32 i;

    for (i = 0; i < DEBRIS_NUM; i++) {
        NPiece *piece = &work->piece[i];

        piece->model = EftObj_Create(&piece->buf, *file);
        EftObj_Show(piece->model, 0);
        EftObj_SetFlag10(piece->model, 0);
    }
}

void ShotPiece_FreeModels(EftTask *task) {
    ShotPieceWork *work = task->work;
    s32 i;

    for (i = 0; i < DEBRIS_NUM; i++) {
        EftObj_Delete(work->piece[i].model);
    }
}

void ShotPiece_StartPiece(EftTask *task, NPiece *piece) {
    ShotPieceWork *work = task->work;
    ShotSlot *slot = work->slot;

    Vec4_Copy(piece->pos, work->hold);
    if (slot->def->kind == 0x68) {
        piece->angle[0] = 0.0f;
        piece->size = 0.4f;
    } else {
        piece->angle[0] = 0.0f;
        piece->size = 0.6f;
    }
    piece->angle[2] = 0.0f;
    piece->spin[0] = 0.0f;
    piece->spin[1] = 0.0f;
    piece->spin[2] = 0.0f;
    piece->angle[1] = 0.0f;
}

/* A piece flies off. */
void ShotPiece_FirePiece(EftTask *task, NPiece *piece, s32 idx) {
    piece->spin[0] *= RAND_FLOAT() * 0.1f + 1.1f;
    piece->spin[1] *= RAND_FLOAT() * 0.1f + 1.1f;
    piece->spin[2] = 0.0f;
}

void ShotPiece_UpdatePieces(EftTask *task) {
    ShotPieceWork *work = task->work;
    ShotSlot *slot = work->slot;
    s32 i;
    s32 k;

    if (Shot_TestBits(slot->req.side, 2)) {
        work->pieceFlags |= DEBRIS_ALIVE | DEBRIS_SHOW;
    } else if (Shot_TestBits(slot->req.side, 4)) {
        work->pieceFlags |= DEBRIS_FLY;
    }
    if (work->flags & (SHOT_FLAG_OVER | SHOT_FLAG_ENDED)) {
        work->pieceFlags &= ~DEBRIS_SHOW;
    }
    if (work->pieceFlags & DEBRIS_ALIVE) {
        for (i = 0; i < DEBRIS_NUM; i++) {
            NPiece *piece = &work->piece[i];

            if (!(piece->flags & PIECE_READY)) {
                ShotPiece_StartPiece(task, piece);
                piece->flags |= PIECE_READY;
            }
            if (work->pieceFlags & DEBRIS_SHOW) {
                if (!(piece->flags & PIECE_SHOWN)) {
                    EftObj_Show(piece->model, 1);
                    piece->flags |= PIECE_SHOWN;
                }
            } else if (piece->flags & PIECE_SHOWN) {
                EftObj_Show(piece->model, 0);
                piece->flags &= ~PIECE_SHOWN;
            }
            if (!(piece->flags & PIECE_SHOWN)) {
                continue;
            }
            if (work->pieceFlags & DEBRIS_FLY) {
                if (!(piece->flags & PIECE_FLIES)) {
                    ShotPiece_FirePiece(task, piece, i);
                    piece->flags |= PIECE_FLIES;
                }
                Vec4_Copy(piece->pos, work->pos);
            } else {
                Vec4_Copy(piece->pos, work->hold);
                if (slot->def->kind == 0x68) {
                    piece->pos[1] += sinf(piece->swingPhase) * 3.0f;
                    piece->swingPhase += PI * 0.05f;
                    if (piece->swingPhase >= PI) {
                        piece->swingPhase -= TWO_PI;
                    }
                }
            }
            Vec3_Add(piece->angle, piece->angle, piece->spin);
            for (k = 0; k < 3; k++) {
                if (piece->angle[k] > PI) {
                    piece->angle[k] -= TWO_PI;
                } else if (piece->angle[k] < -PI) {
                    piece->angle[k] += TWO_PI;
                }
            }
            Mtx_StoreIdentity(piece->mtx);
            Mtx_ScaleDiagUniform(piece->mtx, piece->mtx, piece->size);
            Mtx_RotateXYZ(piece->mtx, piece->mtx, piece->angle);
            Mtx_Translate(piece->mtx, piece->mtx, piece->pos);
            EftObj_SetMtx(piece->model, piece->mtx);
        }
    }
}

void ShotPiece_AddHit(EftTask *task) {
    ShotPieceWork *work = task->work;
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

void ShotPiece_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group, u8 isBlast) {
    ShotPieceWork *work = task->work;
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

void ShotPiece_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = EftTask_GetOwner(task);
    ShotPieceWork *work = task->work;
    ShotPieceSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotPieceWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->baseSize = state->size;
    work->size = state->size;
    ShotFx_Init(&group->fx, &work->fx);
    ShotPiece_SetModels(task);
}

void ShotPiece_Term(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotPieceWork *work = task->work;
    ShotPieceSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotFx_Term(&group->fx, &work->fx);
    ShotPiece_FreeModels(task);
    if (slot->def->unk4) {
        Shot_SetHeldFlagA(slot->req.side);
    }
}

void ShotPiece_Update(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotPieceWork *work = task->work;
    ShotPieceSlotWork *group = owner->work;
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
            work->charge = Side_GetCharge(slot->req.side);
            work->size = work->baseSize * (work->charge * 0.5f + 1.0f);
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
                Side_GetNodePos(slot->req.side, work->prevPos, NODE_TARGET);
                EftAim_GetDirOnce(slot, work->dir, work->pos, slot->req.side);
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
                        EftAim_TurnTo(work->dir, work->pos, work->dir, slot->req.side, work->speed, work->slot->def->unk18);
                        Vec3_Scale(work->move, work->dir, work->speed);
                    }
                    Vec3_Add(work->pos, work->pos, work->move);
                } else {
                    Vec3_Copy(work->pos, task->pos);
                }
            }
            Side_GetNodePos(slot->req.side, pos, work->fireNode);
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
    ShotPiece_UpdatePieces(task);
    ShotFx_CheckEnd(&work->fx);
    ShotPiece_UpdateFx(slot->req.side, task, &group->fx, 0);
    isShown = ShotFx_IsShown(&group->fx, &work->fx) != 0;
    if (isNext) {
        task->state++;
    }
    if (!isShown && (work->flags & SHOT_FLAG_FREE)) {
        EftTask_End(task);
    } else if (work->flags & SHOT_FLAG_OVER) {
        work->flags |= SHOT_FLAG_FREE;
    } else if ((slot->def->flags & 1) && (work->flags & FLAG_FIRED)) {
        ShotFx_GrowHit(&group->fx, &work->fx);
        ShotPiece_AddHit(task);
    }
}

void ShotPiece_PostUpdate(EftTask *task) {
    ShotPieceWork *work = task->work;

    if (BtlScene_IsSideStopped(work->slot->req.side)) {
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
    if ((u16)task->result & 4) {
        work->flags |= SHOT_FLAG_OVER;
    }
}

void ShotPiece_Reset(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotPieceWork *work = task->work;
    ShotPieceSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (!(work->flags & FLAG_RESET)) {
        work->flags |= FLAG_RESET;
        ShotPiece_UpdateFx(slot->req.side, task, &group->fx, 0);
    }
    EftTask_End(task);
}

void ShotPiece_Draw(EftTask *task) {
}

void ShotPieceSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotPieceSlotWork *group = task->work;
    s32 num;

    Shot_Stub(sizeof(ShotPieceSlotWork));
    memset(group, 0, sizeof(ShotPieceSlotWork));
    num = ShotFx_Load(slot, &group->fx);
    ShotFx_GetFiles(slot, &group->file, 1, num);
    EftTask_MakeGroup(task, 3, sizeof(ShotPieceWork));
}

void ShotPieceSlot_Term(EftTask *task) {
    ShotPieceSlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
    ShotFx_FreeFiles(&group->file, 1);
}

void ShotPieceSlot_Update(EftTask *task) {
    ShotPieceSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotPieceSlot_Reset(EftTask *task) {
}
