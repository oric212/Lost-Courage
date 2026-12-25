#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/* Kind of attack 0x10D: seven pieces float around the fighter and fly at the opponent (guess). */

#define DEBRIS_NUM 7
#define PI 3.1415927f
#define TWO_PI 6.2831853f
#define RAND_FLOAT() ((f32)rand() / 2147483647.0f)

#define FLAG_FIRED 0x10
#define FLAG_BLOCKED 0x20
#define FLAG_HAND 0x40
#define FLAG_STARTED 0x80
#define FLAG_ALL_OVER 0x100
#define FLAG_HIT_FX 0x200 /* the pictures are at the opponent from now on */
#define FLAG_CAM 0x400
#define FLAG_HIT_FX_SEEN 0x800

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
    void *camFile;
} ShotDebrisSlotWork; /* 0x1E88 */

typedef struct {
    ModelBuf buf;
    void *model; /* 0x30 */
    s32 flags;
    f32 showDelay;
    f32 flyDelay;
    f32 size; /* 0x40 */
    f32 swing; /* how far it goes up and down */
    f32 swingPhase;
    f32 swingSpeed;
    f32 sink; /* 0x50 */
    f32 speed;
    VuVec pos; /* 0x60 */
    VuVec ofs;
    VuVec ofsMove; /* 0x80 */
    VuVec angle;
    VuVec spin; /* 0xA0 */
    VuMtx mtx;
} NPiece; /* 0xF0 */

typedef struct {
    s32 flags;
    s32 pieceFlags;
    s32 other; /* the opponent's side */
    s32 holdNode;
    s32 fireNode; /* 0x10 */
    s32 handNode;
    f32 speed;
    f32 size;
    f32 otherSize; /* 0x20 */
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
} ShotDebrisWork; /* 0x1140 */

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

s32 Side_HasBlastHit(s32 side);
s32 Side_GetOther(s32 side); /* the other side */
f32 Side_GetHeight(s32 side); /* guess: height of the fighter */
void ShotEvent_TellHit(s32 side);
void *EftObj_Create(ModelBuf *buf, void *file);
void EftObj_Delete(void *model);
void EftObj_Show(void *model, s32 isShown);
void EftObj_SetFlag10(void *model, s32 arg1);
void EftObj_SetMtx(void *model, VuMtx mtx);
s32 EftAim_GetDirOnce(ShotSlot *slot, f32 *dir, f32 *pos, s32 side);
void EftAim_TurnTo(f32 *out, f32 *pos, f32 *dir, s32 side, f32 speed, f32 maxTurn);

void ShotDebris_Init(EftTask *task, void *param);
void ShotDebris_Term(EftTask *task);
void ShotDebris_Update(EftTask *task);
void ShotDebris_PostUpdate(EftTask *task);
void ShotDebris_Reset(EftTask *task);
void ShotDebris_Draw(EftTask *task);
void ShotDebrisSlot_Init(EftTask *task, void *param);
void ShotDebrisSlot_Term(EftTask *task);
void ShotDebrisSlot_Update(EftTask *task);
void ShotDebrisSlot_Reset(EftTask *task);

EftClass gShotDebrisSlotClass = { ShotDebrisSlot_Update, ShotDebrisSlot_Init, ShotDebrisSlot_Term, NULL, ShotDebrisSlot_Reset };
EftClass gShotDebrisClass = { ShotDebris_Update, ShotDebris_Init, ShotDebris_Term, ShotDebris_PostUpdate, ShotDebris_Reset, ShotDebris_Draw };

void ShotDebris_SetModels(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotDebrisSlotWork *group = owner->work;
    ShotDebrisWork *work = task->work;
    void **file = &group->file;
    s32 i;

    for (i = 0; i < DEBRIS_NUM; i++) {
        NPiece *piece = &work->piece[i];

        piece->model = EftObj_Create(&piece->buf, *file);
        EftObj_Show(piece->model, 0);
        EftObj_SetFlag10(piece->model, 0);
    }
}

void ShotDebris_FreeModels(EftTask *task) {
    ShotDebrisWork *work = task->work;
    s32 i;

    for (i = 0; i < DEBRIS_NUM; i++) {
        EftObj_Delete(work->piece[i].model);
    }
}

/* Places a piece around the fighter. */
void ShotDebris_StartPiece(EftTask *task, NPiece *piece, s32 idx) {
    ShotDebrisWork *work = task->work;
    f32 angle = idx / 7.0f * TWO_PI;
    VuMtx m;

    if (angle > PI) {
        angle -= TWO_PI;
    }
    Mtx_StoreIdentity(m);
    Mtx_RotateY(m, m, angle);
    Vec4_Copy(piece->pos, work->hold);
    Vec4_Set(piece->ofs, 0.0f, (RAND_FLOAT() * 8.0f + 3.0f) * work->size, (RAND_FLOAT() * 4.0f + 6.0f) * work->size, 1.0f);
    Mtx_MulVec4(piece->ofs, m, piece->ofs);
    Vec4_Set(piece->ofsMove, 0.0f, 0.0f, 0.0f, 0.0f);
    piece->angle[0] = RAND_FLOAT() * PI;
    piece->angle[1] = RAND_FLOAT() * PI;
    piece->angle[2] = 0.0f;
    piece->spin[0] = (RAND_FLOAT() - RAND_FLOAT()) * 0.08f * PI;
    piece->spin[1] = (RAND_FLOAT() - RAND_FLOAT()) * 0.08f * PI;
    piece->spin[2] = 0.0f;
    if (!(idx & 3)) {
        piece->showDelay = 0.0f;
    } else {
        piece->showDelay = RAND_FLOAT() * 4.0f;
    }
    if (!(idx & 3)) {
        piece->flyDelay = 0.0f;
    } else {
        piece->flyDelay = RAND_FLOAT() * 3.0f;
    }
    if (!(idx & 1)) {
        piece->size = RAND_FLOAT() * 0.4f + 0.5f;
    } else {
        piece->size = RAND_FLOAT() * 0.25f + 0.25f;
    }
    piece->swing = RAND_FLOAT() * 0.2f + 0.3f;
    piece->swingPhase = RAND_FLOAT() * PI;
    piece->swingSpeed = (RAND_FLOAT() * 0.05f + 0.05f) * PI;
    piece->sink = (RAND_FLOAT() * 0.5f + 1.0f) * 0.2f;
    piece->speed = 1.0f;
}

/* A piece flies off. */
void ShotDebris_FirePiece(EftTask *task, NPiece *piece, s32 idx) {
    Vec3_Scale(piece->ofs, piece->ofs, 3.0f);
    piece->spin[0] *= RAND_FLOAT() * 0.1f + 1.1f;
    piece->spin[1] *= RAND_FLOAT() * 0.1f + 1.1f;
    piece->spin[2] = 0.0f;
    piece->swing = RAND_FLOAT() * 0.4f + 0.4f;
    piece->swingSpeed = (RAND_FLOAT() * 0.1f + 0.05f) * PI;
}

void ShotDebris_UpdatePieces(EftTask *task) {
    ShotDebrisWork *work = task->work;
    ShotSlot *slot = work->slot;
    VuVec pos;
    VuVec ofs;
    VuVec step;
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
                ShotDebris_StartPiece(task, piece, i);
                piece->flags |= PIECE_READY;
            }
            if (work->pieceFlags & DEBRIS_SHOW) {
                if (!(piece->flags & PIECE_SHOWN)) {
                    if (!(piece->showDelay <= 0.0f)) {
                        piece->showDelay -= 1.0f;
                    } else {
                        EftObj_Show(piece->model, 1);
                        piece->flags |= PIECE_SHOWN;
                    }
                }
            } else if (piece->flags & PIECE_SHOWN) {
                EftObj_Show(piece->model, 0);
                piece->flags &= ~PIECE_SHOWN;
            }
            if (!(piece->flags & PIECE_SHOWN)) {
                continue;
            }
            if (work->pieceFlags & DEBRIS_FLY) {
                if (!(piece->flyDelay <= 0.0f)) {
                    piece->flyDelay -= 1.0f;
                } else {
                    if (!(piece->flags & PIECE_FLIES)) {
                        ShotDebris_FirePiece(task, piece, i);
                        piece->flags |= PIECE_FLIES;
                    }
                    Vec3_Scale(step, work->move, piece->speed);
                    Vec3_Add(piece->pos, piece->pos, step);
                }
            } else {
                piece->ofs[1] -= piece->sink;
            }
            Vec4_Copy(ofs, piece->ofs);
            ofs[1] += sinf(piece->swingPhase) * piece->swing;
            piece->swingPhase += piece->swingSpeed;
            if (piece->swingPhase > PI) {
                piece->swingPhase -= TWO_PI;
            }
            Vec3_Add(piece->ofs, piece->ofs, piece->ofsMove);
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
            Vec3_Add(pos, piece->pos, ofs);
            pos[3] = 1.0f;
            Mtx_Translate(piece->mtx, piece->mtx, pos);
            EftObj_SetMtx(piece->model, piece->mtx);
        }
    }
}

void ShotDebris_AddHit(EftTask *task) {
    ShotDebrisWork *work = task->work;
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

/* When the shot has hit, its pictures go on at the opponent, but for those that began with the attack. */
void ShotDebris_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group) {
    ShotDebrisWork *work = task->work;
    ShotSlot *slot = work->slot;
    ShotFxSort *sort;
    s32 isOther = 0;
    s32 isHitOver = 0;
    s32 isOver;
    s32 isEnded;
    s32 what;
    s32 i;
    s32 j;
    f32 size;
    VuVec node;
    VuVec pos;

    Vec4_Copy(pos, work->pos);
    if (!(work->flags & FLAG_HIT_FX)) {
        isOver = work->flags & SHOT_FLAG_OVER;
    } else if (!(work->flags & FLAG_HIT_FX_SEEN)) {
        isOver = work->flags & SHOT_FLAG_OVER;
        work->flags |= FLAG_HIT_FX_SEEN;
    } else {
        Side_GetNodePos(work->other, node, 3);
        isOther = 1;
        Vec4_Copy(pos, node);
        isOver = isHitOver = work->flags & FLAG_ALL_OVER;
    }
    for (i = 0; i < SHOT_FX_SORT_NUM; i++) {
        sort = &group->sort[i];
        for (j = 0; j < sort->num; j++) {
            isEnded = work->flags & SHOT_FLAG_ENDED;
            if (isOther) {
                isOver = isHitOver;
                if (sort->part[j].end == 0 && sort->part[j].rate > 0.0f) {
                    isOver = 0;
                    isEnded = 0;
                }
            }
            what = ShotFx_GetAction(side, group, &work->fx, i, j, isOver, isEnded);
            size = work->size;
            if (isOther && sort->part[j].kind == 2) {
                size = work->otherSize;
            }
            if (what) {
                ShotFx_UpdatePart(slot, group, &work->fx, &work->nodes, pos, work->dir, i, j, size, j, what);
            }
        }
    }
}

void ShotDebris_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = EftTask_GetOwner(task);
    ShotDebrisWork *work = task->work;
    ShotDebrisSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotDebrisWork));
    work->slot = slot;
    state = slot->state;
    work->other = Side_GetOther(slot->req.side);
    work->speed = state->speed;
    work->size = state->size;
    work->otherSize = Side_GetHeight(work->other) / 19.35f;
    if (work->otherSize < 0.7f) {
        work->otherSize = 0.7f;
    }
    ShotFx_Init(&group->fx, &work->fx);
    ShotDebris_SetModels(task);
}

void ShotDebris_Term(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotDebrisWork *work = task->work;
    ShotDebrisSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    EftCam_Stop();
    ShotFx_Term(&group->fx, &work->fx);
    ShotDebris_FreeModels(task);
    Shot_SetHeldFlagA(slot->req.side);
}

void ShotDebris_Update(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotDebrisWork *work = task->work;
    ShotDebrisSlotWork *group = owner->work;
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
                work->flags |= FLAG_ALL_OVER | SHOT_FLAG_OVER | SHOT_FLAG_HIT;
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
        work->flags |= FLAG_ALL_OVER;
    }
    ShotDebris_UpdatePieces(task);
    ShotFx_CheckEnd(&work->fx);
    ShotDebris_UpdateFx(slot->req.side, task, &group->fx);
    if (Side_HasBlastHit(slot->req.side) && !(work->flags & FLAG_CAM)) {
        EftCamArg arg = { (s32)group->camFile, slot->req.side, slot->def->kind };

        EftCam_Start(&arg);
        work->flags |= FLAG_CAM;
    }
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
        ShotDebris_AddHit(task);
    }
}

void ShotDebris_PostUpdate(EftTask *task) {
    ShotDebrisWork *work = task->work;
    ShotSlot *slot = work->slot;

    if (BtlScene_IsSideStopped(slot->req.side)) {
        return;
    }
    work->flags &= ~FLAG_BLOCKED;
    if ((u16)task->result & 1) {
        Vec3_Copy(work->pos, task->pos);
        work->pieceFlags &= ~DEBRIS_SHOW;
        work->flags |= FLAG_BLOCKED;
    }
    if (task->hit & 1) {
        if (task->hit & 2) {
            work->flags |= FLAG_ALL_OVER;
            work->flags &= ~FLAG_FIRED;
        } else {
            ShotEvent_TellHit(slot->req.side);
            work->flags &= ~FLAG_FIRED;
            work->flags |= FLAG_HIT_FX;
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
        work->pieceFlags &= ~DEBRIS_SHOW;
        work->flags &= ~FLAG_FIRED;
    }
}

void ShotDebris_Reset(EftTask *task) {
    EftTask_End(task);
}

void ShotDebris_Draw(EftTask *task) {
}

void ShotDebrisSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotDebrisSlotWork *group = task->work;
    s32 num;

    Shot_Stub(sizeof(ShotDebrisSlotWork));
    memset(group, 0, sizeof(ShotDebrisSlotWork));
    num = ShotFx_Load(slot, &group->fx);
    ShotFx_GetFiles(slot, &group->file, 1, num);
    group->camFile = BtlScene_GetPackEntry(slot->file, 2);
    EftTask_MakeGroup(task, 2, sizeof(ShotDebrisWork));
}

void ShotDebrisSlot_Term(EftTask *task) {
    ShotDebrisSlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
    ShotFx_FreeFiles(&group->file, 1);
}

void ShotDebrisSlot_Update(EftTask *task) {
    ShotDebrisSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotDebrisSlot_Reset(EftTask *task) {
}
