#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/effect.h"
#include "battle/orb.h"
#include "gfx/collision.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/* The orbs of `shot_orbs.c`: each has a model, rises behind the fighter, floats there and flies at the opponent. */

#define ORB_MAX 8
#define PI 3.1415927f
#define RAND_FLOAT() (rand() / 2147483647.0f)

/* flags */
#define ORB_RISES 0x2
#define ORB_FLOATS 0x4
#define ORB_SWAYS 0x8
#define ORB_IS_SET 0x10
#define ORB_SHOWN 0x20
#define ORB_LAUNCH 0x40
#define ORB_WAITS 0x80
#define ORB_FLIES 0x100
#define ORB_HAS_FLOWN 0x200
#define ORB_HIT 0x400
#define ORB_ENDED 0x800
#define ORB_OVER 0x1000
#define ORB_FREE 0x2000

/* Its motions. */
enum { ANIM_APPEAR, ANIM_FLOAT, ANIM_LAUNCH, ANIM_FLY, ANIM_FLY_ON };

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

typedef struct {
    u8 unk0[0x60];
    VuMtx mtx;
} OrbModelNode;

typedef struct {
    u8 unk0[0x9A0];
    OrbModelNode node;
    u8 unkA40[0xAC];
    u8 unkAEC;
    s32 flags; /* 0xAF0 */
    u8 unkAF4[0xA2C];
} OrbModel; /* 0x1520: a model as fighters use it */

typedef struct {
    s32 unk0[2];
    OrbModel *model;
} OrbModelWork;

typedef struct {
    s32 unk0[9];
    void *data;
    s32 unk28[2];
} OrbModelDesc; /* 0x30 */

typedef struct {
    OrbModelDesc desc;
    s32 idx; /* 0x30 */
} OrbModelSlot;

typedef struct {
    ShotFx fx;
    ShotNodes nodes; /* 0x7B0 */
    ShotFxGroup *group; /* 0xA00 */
    OrbParam param; /* 0xA10 */
    VuVec from; /* 0xA60 */
    VuVec pos;
    VuVec prevPos; /* 0xA80 */
    VuVec dir;
    VuVec aim; /* 0xAA0 */
    VuVec next;
    VuVec push; /* 0xAC0: away from the fighter */
    s16 frame; /* 0xAD0 */
    s16 delay;
    s16 anim;
    u16 flags;
    OrbModelSlot model; /* 0xAD8 */
    f32 scale;
    f32 bobAngle; /* 0xB10 */
    f32 swayAngle;
    f32 pushGrow;
    f32 pushSpeed;
    f32 height; /* 0xB20: of the model above the orb's place */
} OrbWork; /* 0xB30 */

typedef struct {
    EftGroup *group;
} OrbSet;

extern OrbModelWork *gCharaModels;

void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
s32 EftHeap_GetCur(void);
void Trail_SetPointMax(void *picture, s32 flags);
void EftTask_SetResetKind(EftTask *task, s32 flags);
void Side_GetShakenPos(s32 side, f32 *pos);
void Side_GetAngles(s32 side, f32 *angles);
void Side_GetNodeMtx(s32 side, VuMtx mtx, s32 node);
s32 Side_GetOther(s32 side); /* the other side */
void Sound_PlayAt(f32 *pos, s32 id); /* a sound */
void CharaModel_Load(s32 idx, OrbModel *model, OrbModelDesc *desc);
void CharaModel_Free(OrbModel *model, s32 a);
void SceneModel_PlayB(u16 idx, s32 anim, s32 mode);
void SceneModel_SetMotionMode(u16 idx, s32 a);
s32 SceneModel_IsMoving(u16 idx); /* is the motion still going? */
s32 SceneModel_FindFree(void); /* a free model */
void EftAim_TurnTo(f32 *out, f32 *pos, f32 *dir, f32 speed, f32 maxTurn, s32 side);

void Orb_Init(EftTask *task, void *param);
void Orb_Term(EftTask *task);
void Orb_Update(EftTask *task);
void Orb_PostUpdate(EftTask *task);
void Orb_Reset(EftTask *task);
void Orb_Draw(EftTask *task);
void OrbSet_Init(EftTask *task, void *param);
void OrbSet_Term(EftTask *task);
void OrbSet_Update(EftTask *task);
void Orb_Move(OrbWork *work);
void Orb_AddHit(EftTask *task);
void Orb_FollowNodes(s32 side, ShotNodes *nodes, OrbWork *work);
void Orb_LoadModel(OrbWork *work);
void Orb_FreeModel(OrbWork *work);
void Orb_ShowModel(OrbWork *work, u8 isShown);
void Orb_SetModelFlag10(OrbWork *work, u8 isOn);
void Orb_SetAnim(OrbWork *work, s32 anim, s32 mode);
void Orb_UpdateAnim(OrbWork *work);
void Orb_UpdateModel(OrbWork *work);
void Orb_TurnWithFighter(f32 *dir, s32 side, f32 rate);
void Orb_AimAtOpponent(OrbWork *work);

EftClass gOrbSetClass = { OrbSet_Update, OrbSet_Init, OrbSet_Term };
EftClass gOrbClass = { Orb_Update, Orb_Init, Orb_Term, Orb_PostUpdate, Orb_Reset, Orb_Draw };

OrbSet *gOrb = NULL;

EftTask *Orb_Create(OrbParam *param) {
    return EftTask_Add(gOrb->group, &gOrbClass, param);
}

void Orb_Launch(EftTask *task, s32 delay) {
    OrbWork *work;

    if (task != NULL && task->cls->update == Orb_Update && !(u8)(task->flags & 1)) {
        work = task->work;
        work->delay = delay;
        work->flags |= ORB_LAUNCH;
    }
}

void Orb_End(EftTask *task) {
    OrbWork *work;

    if (task != NULL && task->cls->update == Orb_Update && !(u8)(task->flags & 1)) {
        work = task->work;
        work->flags |= ORB_FREE | ORB_HIT;
    }
}

s32 Orb_IsLeft(EftTask *task) {
    OrbWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Orb_Update) {
        return 0;
    }
    if ((u8)(task->flags & 1)) {
        return 0;
    }
    work = task->work;
    return !(work->flags & ORB_OVER);
}

void Orb_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group) {
    OrbWork *work = task->work;
    ShotSlot *slot = work->param.slot;
    ShotFxSort *sort;
    VuVec pos;
    s32 what;
    s32 i;
    s32 j;

    for (i = 0; i < SHOT_FX_SORT_NUM; i++) {
        if ((gBattle->flags & BATTLE_FLAG_SPLIT) && i == 2) {
            continue;
        }
        sort = &group->sort[i];
        for (j = 0; j < sort->num; j++) {
            s16 isHit;
            s16 isOver;

            if (i == 8 || i == 4 || i == 10 || i == 11 || (i == 6 && j == 0)) {
                continue;
            }
            Vec4_Copy(pos, work->pos);
            if (i == 2 && work->fx.set[0].fx2 != NULL) {
                Vec4_Copy(pos, work->next);
            }
            isHit = work->flags & ORB_HIT;
            isOver = work->flags & ORB_ENDED;
            what = ShotFx_GetAction(side, group, &work->fx, i, j, isHit, isOver);
            if (what) {
                ShotFx_UpdatePart(slot, group, &work->fx, &work->nodes, pos, work->dir, i, j, work->param.size, j, what);
            }
            if (i == 2 && work->fx.set[0].fx2 != NULL) {
                if (!(work->flags & ORB_FLIES)) {
                    Trail_SetPointMax(work->fx.set[0].fx2, 0);
                } else {
                    Trail_SetPointMax(work->fx.set[0].fx2, 0x10);
                }
            }
        }
    }
}

void OrbSet_Init(EftTask *task, void *param) {
    gOrb = EftHeap_Alloc(EftHeap_GetCur(), sizeof(OrbSet));
    gOrb->group = NULL;
    gOrb->group = EftTask_MakeGroup(task, ORB_MAX, sizeof(OrbWork));
}

void OrbSet_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gOrb);
    gOrb = NULL;
}

void OrbSet_Update(EftTask *task) {
}

void Orb_Init(EftTask *task, void *param) {
    OrbWork *work = task->work;
    OrbParam *arg = param;
    VuVec front;
    VuVec center;
    VuMtx mtx;
    VuVec step;
    f32 speed;
    f32 sideways;
    f32 back;
    f32 flat;

    memset(work, 0, sizeof(OrbWork));
    work->param = *arg;
    Vec4_Copy(work->from, arg->pos.f);
    Vec4_Copy(work->pos, arg->pos.f);
    Side_GetNodePos(arg->side, front, NODE_FRONT);
    back = 12.0f;
    Vec4_Set(work->prevPos, front[0], front[1], front[2], 1.0f);
    flat = 0.25f;
    Vec4_Copy(work->prevPos, front);
    Vec4_Copy(work->dir, arg->dir.f);
    Vec4_Copy(work->next, work->pos);
    work->height = 6.5f;
    speed = RAND_FLOAT() * 1.5f + 2.5f;
    Side_GetShakenPos(arg->side, center);
    Side_GetNodeMtx(arg->side, mtx, 0x30);
    Mtx_RotateY(mtx, mtx, PI);
    sideways = (arg->idx - 2) * -5.0f - 2.5f;
    center[0] += mtx[2][0] * back + mtx[0][0] * sideways;
    center[1] += mtx[2][1] * back + mtx[0][1] * sideways;
    center[2] += mtx[2][2] * back + mtx[0][2] * sideways;
    center[3] = 1.0f;
    Vec4_Sub(work->push, center, work->pos);
    work->push[1] *= flat;
    Vec3_Normalize(work->push, work->push);
    Vec4_Copy(work->dir, work->push);
    work->pushSpeed = speed;
    work->anim = -1;
    work->pushGrow = -0.15384615f;
    work->scale = 1.0f;
    Orb_LoadModel(work);
    Orb_SetAnim(work, ANIM_APPEAR, 1);
    work->flags |= ORB_RISES;
    Sound_PlayAt(work->pos, 0x37);
    Vec4_Scale(step, work->dir, 3.0f);
    Vec4_Add(work->aim, work->pos, step);
    work->aim[3] = 1.0f;
    work->group = work->param.group;
    ShotFx_Init(work->group, &work->fx);
    EftTask_SetResetKind(task, arg->side == 0 ? 0x800 : 0x1000);
}

void Orb_Term(EftTask *task) {
    OrbWork *work = task->work;

    Orb_FreeModel(work);
    ShotFx_Term(work->group, &work->fx);
}

void Orb_Reset(EftTask *task) {
    EftTask_End(task);
}

void Orb_Update(EftTask *task) {
    OrbWork *work = task->work;
    ShotSlot *slot = work->param.slot;
    s32 isShown;
    s32 flags;

    if (BtlScene_IsSideStopped(work->param.side)) {
        return;
    }
    work->frame++;
    if (work->frame == 30) {
        work->flags &= ~ORB_RISES;
    }
    if (work->flags & ORB_LAUNCH) {
        work->flags |= ORB_WAITS;
        work->flags &= ~ORB_LAUNCH;
    }
    if (work->flags & ORB_WAITS) {
        work->delay--;
        if (work->delay <= 0) {
            work->delay = 0;
            Orb_SetAnim(work, ANIM_LAUNCH, 1);
            work->flags |= ORB_SWAYS;
            work->flags &= ~ORB_WAITS;
        }
    }
    Orb_FollowNodes(slot->req.side, &work->nodes, work);
    ShotFx_CheckEnd(&work->fx);
    Orb_UpdateFx(slot->req.side, task, work->group);
    isShown = ShotFx_IsShown(work->group, &work->fx) != 0;
    Orb_Move(work);
    Orb_UpdateModel(work);
    Orb_UpdateAnim(work);
    if (!(work->flags & ORB_IS_SET)) {
        work->flags |= ORB_SHOWN | ORB_IS_SET;
    }
    if (!isShown && (work->flags & ORB_HIT)) {
        flags = ~ORB_SHOWN;
        work->flags &= flags;
        work->flags |= ORB_OVER;
    }
    if (work->flags & ORB_FREE) {
        EftTask_End(task);
        return;
    }
    if (work->flags & ORB_FLIES) {
        Orb_AddHit(task);
    }
}

void Orb_PostUpdate(EftTask *task) {
    OrbWork *work = task->work;

    if (task->hit & 0x3F) {
        work->pos[0] = task->pos[0];
        work->pos[1] = task->pos[1];
        work->pos[2] = task->pos[2];
        work->flags |= ORB_HIT;
        work->flags &= ~ORB_FLIES;
        work->param.time = 0;
    }
}

void Orb_Draw(EftTask *task) {
}

void Orb_Move(OrbWork *work) {
    OrbParam *param = &work->param;

    if (!(work->flags & ORB_FLIES)) {
        if (work->flags & ORB_FLOATS) {
            work->pos[1] += sinf(work->bobAngle) * 0.2f;
            work->bobAngle = Mathf_WrapAngle(work->bobAngle + 0.2f);
            Orb_TurnWithFighter(work->dir, param->side, 0.16f);
        }
        if (work->flags & ORB_SWAYS) {
            f32 back = sinf(work->swayAngle) * 0.6f;

            work->pos[0] -= work->dir[0] * back;
            work->pos[1] -= work->dir[1] * back;
            work->pos[2] -= work->dir[2] * back;
            work->swayAngle = Mathf_WrapAngle(work->swayAngle + 0.225f);
        }
        if (work->flags & ORB_RISES) {
            work->pos[0] += work->push[0] * work->pushSpeed;
            work->pos[1] += work->push[1] * work->pushSpeed;
            work->pos[2] += work->push[2] * work->pushSpeed;
            work->pos[1] -= 0.001f;
            work->pushSpeed += work->pushSpeed * work->pushGrow;
            Orb_TurnWithFighter(work->dir, param->side, work->pushSpeed * 0.08f);
        }
        Vec4_Copy(work->next, work->pos);
    } else {
        VuVec dir;
        VuVec step;
        VuVec nextDir;

        EftAim_TurnTo(dir, work->pos, work->dir, param->speed, param->turn, param->side);
        Vec4_Copy(work->dir, dir);
        if (work->flags & ORB_HAS_FLOWN) {
            Vec4_Copy(work->prevPos, work->pos);
        }
        Vec3_Scale(step, work->dir, param->speed);
        Vec3_Add(work->pos, work->pos, step);
        work->flags |= ORB_HAS_FLOWN;
        EftAim_TurnTo(dir, work->pos, work->dir, param->speed, param->turn, param->side);
        Vec4_Copy(nextDir, dir);
        Vec3_Scale(step, nextDir, param->speed);
        Vec3_Add(work->next, work->pos, step);
    }
}

void Orb_AddHit(EftTask *task) {
    OrbWork *work = task->work;
    Effect *effect = EftHit_GetNew();
    OrbParam *param = &work->param;
    f32 radius;
    VuVec pos;
    ColSphere *cur;
    ColSphere *prev;

    effect->task = task;
    *(EffectPath *)effect->from = *(EffectPath *)work->from;
    effect->data = (EffectData *)param->slot;
    if (work->param.isLast) {
        effect->flags |= 0x10;
    }
    radius = param->radius;
    cur = EftHitArena_AllocSphere();
    prev = EftHitArena_AllocSphere();
    pos[0] = work->pos[0];
    pos[1] = work->pos[1] - work->height;
    pos[2] = work->pos[2];
    pos[3] = 1.0f;
    ColSphere_Set(cur, pos, radius);
    pos[0] = work->prevPos[0];
    pos[1] = work->prevPos[1] - work->height;
    pos[2] = work->prevPos[2];
    pos[3] = 1.0f;
    ColSphere_Set(prev, pos, radius);
    EftHit_SetShapeSpheres(effect, cur, prev);
    EftHit_Add(effect);
}

static __inline__ s32 OrbNodes_Has(ShotNodes *nodes, s32 line, s32 end) {
    return nodes->flags & (1 << (line * 2 + end));
}

/* ShotNodes_Follow, but the fourth line begins in front of the orb. */
void Orb_FollowNodes(s32 side, ShotNodes *nodes, OrbWork *work) {
    s32 bits[6] = { 2, 4, 8, 0x10, 0x20, 0x40 };
    s32 i;

    for (i = 0; i < 6; i++) {
        if (i == 3) {
            nodes->flags |= 1 << (i * 2);
            Vec4_Copy(nodes->line[3].at[0].pos.f, work->aim);
            continue;
        }
        if (!OrbNodes_Has(nodes, i, 0)) {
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
        if (OrbNodes_Has(nodes, i, 0)) {
            Side_GetNodePos(side, nodes->line[i].at[0].pos.f, nodes->line[i].at[0].node);
        } else if (nodes->flags & 1) {
            Side_GetNodePos(side, nodes->line[i].at[0].pos.f, nodes->line[0].at[0].node);
        }
        if (OrbNodes_Has(nodes, i, 1)) {
            Side_GetNodePos(side, nodes->line[i].at[1].pos.f, nodes->line[i].at[1].node);
        } else if (nodes->flags & 1) {
            Side_GetNodePos(side, nodes->line[i].at[1].pos.f, nodes->line[0].at[0].node);
        }
    }
}

void Orb_LoadModel(OrbWork *work) {
    OrbModelSlot *slot = &work->model;
    OrbParam *param = &work->param;
    s32 idx;

    memset(slot, 0, sizeof(OrbModelDesc));
    slot->desc.data = param->file;
    idx = SceneModel_FindFree();
    CharaModel_Load(idx, &gCharaModels->model[idx], &slot->desc);
    slot->idx = idx;
    Orb_ShowModel(work, 0);
    SceneModel_SetMotionMode(idx, 0);
    Orb_SetModelFlag10(work, 0);
}

void Orb_FreeModel(OrbWork *work) {
    CharaModel_Free(&gCharaModels->model[work->model.idx], 0);
}

void Orb_ShowModel(OrbWork *work, u8 isShown) {
    OrbModel *model = &gCharaModels->model[work->model.idx];

    if (isShown) {
        model->flags |= 2;
    } else {
        model->flags &= ~2;
    }
}

void Orb_SetModelFlag10(OrbWork *work, u8 isOn) {
    OrbModel *model = &gCharaModels->model[work->model.idx];

    if (isOn) {
        model->flags |= 0x10;
    } else {
        model->flags &= ~0x10;
    }
}

void Orb_SetAnim(OrbWork *work, s32 anim, s32 mode) {
    u16 idx = work->model.idx;

    SceneModel_SetMotionMode(idx, 0);
    SceneModel_PlayB(idx, anim, mode);
    work->anim = anim;
}

void Orb_UpdateAnim(OrbWork *work) {
    if (!SceneModel_IsMoving(work->model.idx)) {
        switch (work->anim) {
        case ANIM_APPEAR:
            Orb_SetAnim(work, ANIM_FLOAT, 2);
            work->flags |= ORB_FLOATS;
            break;
        case ANIM_LAUNCH:
            Orb_SetAnim(work, ANIM_FLY, 1);
            Orb_AimAtOpponent(work);
            work->flags |= ORB_FLIES;
            Sound_PlayAt(work->pos, 0x1C);
            break;
        case ANIM_FLY:
            Orb_SetAnim(work, ANIM_FLY_ON, 2);
            break;
        }
    }
}

void Orb_UpdateModel(OrbWork *work) {
    OrbModel *model = &gCharaModels->model[work->model.idx];
    OrbModelNode *node = &model->node;
    VuMtx turn;
    VuMtx mtx;
    f32 size;

    if (work->flags & ORB_SHOWN) {
        Orb_ShowModel(work, 1);
    } else {
        Orb_ShowModel(work, 0);
    }
    Mtx_StoreIdentity(turn);
    Mtx_StoreIdentity(mtx);
    Mtx_RotateY(turn, turn, PI);
    Mtx_MakeFromDirDown(mtx, work->dir, 0.0f);
    Mtx_Mul(mtx, mtx, turn);
    size = work->param.size * work->scale;
    mtx[0][0] *= size;
    mtx[1][1] *= size;
    mtx[2][2] *= size;
    Mtx_Copy(node->mtx, mtx);
    node->mtx[3][0] = work->pos[0];
    node->mtx[3][1] = work->pos[1] + work->height;
    node->mtx[3][2] = work->pos[2];
    model->unkAEC = 0;
}

void Orb_TurnWithFighter(f32 *dir, s32 side, f32 rate) {
    VuVec front;
    VuVec angles;

    Side_GetAngles(side, angles);
    front[0] = sinf(angles[1]);
    front[1] = 0.0f;
    front[2] = cosf(angles[1]);
    front[3] = 1.0f;
    Vec4_Scale(front, front, rate);
    Vec4_Add(dir, dir, front);
    Vec3_Normalize(dir, dir);
}

/* Not quite: the farther away, the more it misses. */
void Orb_AimAtOpponent(OrbWork *work) {
    VuMtx mtx;
    VuVec target;
    f32 up;
    f32 sideways;
    f32 rate;

    EftAim_GetDir(work->dir, work->pos, work->param.side);
    Side_GetNodeMtx(work->param.side, mtx, 0x30);
    up = RAND_FLOAT() * 0.4f;
    sideways = RAND_FLOAT() * 0.8f - 0.4f;
    Side_GetNodePos(Side_GetOther(work->param.side), target, NODE_FRONT);
    rate = Vec3_Dist(work->pos, target) / 400.0f;
    if (rate > 1.0f) {
        rate = 1.0f;
    }
    up *= rate;
    sideways *= rate;
    work->dir[0] += mtx[1][0] * -up + mtx[0][0] * sideways;
    work->dir[1] += mtx[1][1] * -up + mtx[0][1] * sideways;
    work->dir[2] += mtx[1][2] * -up + mtx[0][2] * sideways;
    Vec3_Normalize(work->dir, work->dir);
}
