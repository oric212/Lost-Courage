#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/effect.h"
#include "battle/eft_task.h"
#include "battle/emitter.h"
#include "battle/shot.h"
#include "gfx/collision.h"
#include "gfx/eft_model.h"
#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/*
 * The spinning disc of energy. It is held over the hand, where it sways, and is thrown as a small blast or by a shot;
 * then it can turn after the opponent, and leans over as it turns. Lights spring from three places of its rim.
 */

#define DISC_MAX 16
#define PUFF_MAX 320
#define SIDE_NUM 2
#define KIND_NUM 4
#define RIM_NUM 3

#define FILE_TEX 0x2B
#define FILE_MODEL 0x2F
#define FILE_LIGHT_DESC 0x2D
#define FILE_LIGHT_COLOR 0x2C
#define FILE_LIGHT_TEX 0x2E

#define NODE_BODY 3 /* guess */
#define NODE_HAND_R 0x15 /* guess */
#define NODE_HAND_L 0x23 /* guess */

/* EftTask.state */
#define DISC_BEGIN 0
#define DISC_HELD 1
#define DISC_FLIES 2
#define DISC_ENDS 3

/* KiDiscWork.flags */
#define DISC_GIVES_POS 0x1
#define DISC_GIVES_DIR 0x2
#define DISC_IS_LAST 0x4 /* guess */
#define DISC_IS_LISTED 0x8 /* held by a fighter outside of a shot */
#define DISC_IS_DROPPED 0x10

/* DiscModel.flags, DiscPuff.flags: the value still runs */
#define PUFF_FADES 0x1
#define MODEL_GROWS 0x2

#define RAND_RANGE 2147483600.0f
#define FRAMES 30.0f

typedef struct DiscPuff {
    VuVec pos; /* from the disc */
    VuVec dir;
    s32 side; /* 0x20 */
    f32 speed;
    f32 accel;
    f32 size;
    s32 unk30[2];
    f32 alpha; /* 0x38 */
    f32 alphaStep;
    f32 alphaTo; /* 0x40 */
    f32 fadeOut; /* in seconds */
    f32 delay;
    s32 texIdx;
    u8 r; /* 0x50 */
    u8 g;
    u8 b;
    u8 state;
    u8 flags; /* 0x54 */
    u8 unk55;
    u8 layer;
    u8 isUsed;
    u8 isShown; /* 0x58 */
    struct DiscPuff *prev; /* 0x5C */
    struct DiscPuff *next;
} DiscPuff; /* 0x70 */

typedef struct DiscNode {
    EftTask *task;
    struct DiscNode *next;
    struct DiscNode *prev;
} DiscNode;

typedef struct {
    EmitTexSet tex;
    void *texFile; /* 0x108 */
    void *desc;
    void *color;
} DiscLight;

typedef struct {
    s32 num;
    s32 puffNum;
    DiscPuff *puff;
    DiscNode node[DISC_MAX]; /* 0xC: the discs that the fighters hold */
    DiscNode *first[SIDE_NUM]; /* 0xCC */
    DiscNode *last[SIDE_NUM];
    s32 heldNum[SIDE_NUM]; /* 0xDC */
    s32 unkE4[3];
    EftModel model; /* 0xF0 */
    TexSet *tex; /* 0x170 */
    void *file[2];
    TexSet texSet[2]; /* 0x180 */
    DiscLight light; /* 0x590 */
} __attribute__((aligned(16))) KiDiscSet; /* 0x6B0 */

typedef struct {
    VuMtx prevMtx;
    EftModel model; /* 0x40 */
    f32 angle; /* 0xC0 */
    f32 spin;
    f32 lean;
    f32 leanBase;
    f32 scale; /* 0xD0 */
    f32 scaleStep;
    f32 scaleTo;
    f32 delay;
    u8 state; /* 0xE0 */
    u8 flags;
    u8 isShown;
} __attribute__((aligned(16))) DiscModel; /* 0xF0 */

typedef struct {
    VuVec pos;
    VuVec prevPos;
    VuVec prevPos2; /* 0x20 */
    VuVec dir;
    s32 kind; /* 0x40 */
    s32 side;
    f32 speed;
    f32 turnMax;
    f32 time; /* 0x50 */
    s32 unk54;
    u8 hits; /* 0x58: that it can hit (guess) */
    u8 isHoming;
    u8 isRight;
    u8 unk5B;
    u8 isOn; /* 0x5C */
    u8 unk5D;
    s32 flags; /* 0x60 */
    s32 node;
    f32 swayAngle;
    f32 sway;
    f32 height; /* 0x70: over the hand */
    f32 growTime;
    f32 *posOut;
    f32 *dirOut;
    DiscModel model; /* 0x80 */
    s32 light; /* 0x170 */
    ShotSlot *slot;
    s32 unk178[2];
    EffectBlast blast; /* 0x180 */
    DiscPuff *first; /* 0x1C0 */
    DiscPuff *last;
} KiDiscWork; /* 0x1D0 */

/* For both: a new disc, and one that is thrown. */
typedef struct {
    VuVec pos;
    VuVec dir;
    s32 side; /* 0x20 */
    s32 kind;
    s32 node;
    f32 height;
    f32 growTime; /* 0x30 */
    f32 spin;
    f32 yaw; /* where it starts to, away from the opponent, in degrees */
    f32 speed;
    f32 turnMax; /* 0x40 */
    f32 time;
    u8 hits;
    u8 isRight;
    EffectBlast *blast; /* 0x4C */
    ShotSlot *slot;
} KiDiscParam; /* 0x60 */

s32 BtlScene_IsSideStopped(s32 side);
void PicRef_Init(s32 *light);
void PicRef_Free(s32 *light);
s32 EftHeap_GetCur(void);
void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
void EftModel_Copy(EftModel *model, EftModel *from); /* a copy (guess) */
void EftModel_SetLayer(EftModel *model, s32 value);
void EftModel_Draw(EftModel *model); /* draws it (guess) */
void TexSet_Read16(EmitTexSet *tex, void *file);
void Side_GetPos(s32 side, f32 *pos);
void Side_GetModelMove(s32 side, f32 *move);
void Side_GetNodePos(s32 side, f32 *pos, s32 node);
s32 Side_IsLockedOn(s32 side); /* sees the other side */
s32 Side_IsCharaChanging(s32 side);
s32 Side_IsHoldingShot(s32 side);
s32 Side_GetOther(s32 side); /* the other side */
f32 Stage_GetInnerRadius(void); /* radius of the stage */
void Vec_TurnAround(f32 *out, f32 *vec, f32 *axis, f32 angle); /* turns a vector around an axis */
void func_00312698(VuMtx out, VuMtx in, f32 *pos); /* sceVu0TransMatrix (guess) */
void sceVu0ApplyMatrix(f32 *out, VuMtx mtx, f32 *in);
void sceVu0RotMatrixZ(VuMtx out, VuMtx in, f32 angle);

void KiDisc_Stop(EftTask *task);
void KiDisc_SetUp(EftTask *task, KiDiscParam *param);
void KiDisc_Start(EftTask *task, KiDiscParam *param);
s32 KiDisc_Fly(KiDiscWork *work);
void KiDisc_DrawParts(KiDiscWork *work);
s32 KiDisc_IsGone(KiDiscWork *work);
DiscPuff *DiscPuff_Alloc(void);
void DiscPuff_Add(DiscPuff **first, DiscPuff **last, s32 side, f32 *pos, f32 *dir, f32 speed, f32 accelTime, f32 size,
                  f32 alpha, f32 life, f32 delay, s32 texIdx, u8 r, u8 g, u8 b, u8 arg15, u8 layer);
void DiscPuff_UpdateAll(DiscPuff **first, DiscPuff **last);
s32 DiscPuff_Update(DiscPuff *puff);
void DiscPuff_DrawAll(DiscPuff *puff, f32 *pos);
void KiDisc_StartModel(KiDiscWork *work, f32 spin, f32 scale, f32 time, f32 delay);
void KiDisc_UpdateModel(KiDiscWork *work);
void KiDisc_DrawModel(KiDiscWork *work);
void KiDisc_Stub0(KiDiscWork *work, s32 kind);
void KiDisc_Stub1(KiDiscWork *work);
s32 KiDisc_Stub2(KiDiscWork *work);
void KiDisc_Stub3(KiDiscWork *work);
void KiDisc_Stub4(KiDiscWork *work);
s32 KiDisc_Stub5(KiDiscWork *work);
void KiDisc_Project(s32 *out, VuMtx mtx, f32 *pos);
s32 KiDisc_IsOnScreen(s32 *pos, s32 mode);
void KiDisc_DrawSprite(f32 *pos, VuMtx mtx, VuMtx view, f32 size, f32 angle, u8 r, u8 g, u8 b, u8 a, u64 *tex0,
                       u8 layer);
void KiDisc_MakeAxisMtx(VuMtx out, f32 *axis, f32 angle);
void KiDisc_SendTex(EftTask *task, s32 arg1, s32 arg2);
void KiDisc_AddHit(EftTask *task);
void KiDisc_AddShotHit(EftTask *task);
void KiDisc_GetHoldPos(f32 *out, s32 side, s32 node, f32 height);
void KiDisc_Sway(KiDiscWork *work, f32 amount);
void KiDisc_GetKinds(EftTask *task, u8 *isUsed);
void KiDisc_Home(KiDiscWork *work);
s32 DiscList_Add(EftTask *task, s32 side);
EftTask *DiscList_GetFirst(s32 side);
void DiscList_StopAll(s32 side);
void DiscList_Remove(EftTask *task);
void KiDiscSet_Update(EftTask *task);
void KiDiscSet_Init(EftTask *task, void *param);
void KiDiscSet_Term(EftTask *task);
void KiDiscSet_Reset(EftTask *task);
void KiDisc_Update(EftTask *task);
void KiDisc_Init(EftTask *task, void *param);
void KiDisc_Term(EftTask *task);
void KiDisc_PostUpdate(EftTask *task);
void KiDisc_Reset(EftTask *task);
void KiDisc_Draw(EftTask *task);

EftClass gKiDiscSetClass = { KiDiscSet_Update, KiDiscSet_Init, KiDiscSet_Term, NULL, KiDiscSet_Reset };
EftClass gKiDiscClass = { KiDisc_Update, KiDisc_Init, KiDisc_Term, KiDisc_PostUpdate, KiDisc_Reset, KiDisc_Draw };

extern VuVec gVecZeroPoint;

KiDiscSet *gKiDisc = NULL;
EftGroup *gKiDiscGroup = NULL;

s32 KiDisc_CreateHeld(s32 side, s32 node, s32 kind, u8 isRight) {
    KiDiscParam param;
    VuVec a;
    VuVec b;
    VuVec diff;
    f32 height = 8.0f;
    EftTask *task;

    if (isRight) {
        Side_GetNodePos(side, a, NODE_HAND_R);
        Side_GetNodePos(side, b, NODE_HAND_L);
        Vec3_Sub(diff, a, b);
    } else {
        Side_GetNodePos(side, a, NODE_HAND_L);
        Side_GetNodePos(side, b, NODE_HAND_R);
        Vec3_Sub(diff, a, b);
    }
    if (diff[1] > 0.0f) {
        height = -1.0f;
    }
    KiDisc_GetHoldPos(param.pos, side, node, height);
    param.kind = kind;
    param.growTime = 0.3f;
    param.node = node;
    param.side = side;
    param.isRight = isRight;
    if (isRight) {
        param.spin = 0.5f;
    } else {
        param.spin = -0.5f;
    }
    param.height = height;
    param.blast = NULL;
    task = EftTask_Add(gKiDiscGroup, &gKiDiscClass, &param);
    if (task == NULL) {
        return -1;
    }
    ((KiDiscWork *)task->work)->flags |= DISC_IS_LISTED;
    return DiscList_Add(task, side);
}

void KiDisc_ThrowHeld(EffectBlast *blast) {
    EftTask *task = DiscList_GetFirst(blast->side);

    if (task != NULL) {
        KiDiscWork *work = task->work;
        KiDiscParam param;

        sceVu0CopyVector(param.dir, (f32 *)blast);
        param.hits = blast->hits;
        param.yaw = work->isRight ? 15.0f : -15.0f;
        param.speed = blast->speed;
        param.turnMax = blast->turn;
        param.time = blast->time * FRAMES;
        param.blast = blast;
        param.slot = NULL;
        KiDisc_Start(task, &param);
        if (work->flags & DISC_IS_LISTED) {
            DiscList_Remove(task);
        }
        task->state = DISC_FLIES;
    }
}

void KiDisc_StopHeld(s32 side) {
    DiscList_StopAll(side);
}

EftTask *KiDisc_Create(s32 node, s32 side, s32 kind, f32 height, f32 growTime, u8 isRight) {
    KiDiscParam param;

    if (growTime < 0.0f) {
        growTime = 0.3f;
    }
    memset(&param, 0, sizeof(param));
    KiDisc_GetHoldPos(param.pos, side, node, height);
    param.side = side;
    param.height = height;
    param.growTime = growTime;
    param.kind = kind;
    param.node = node;
    param.isRight = isRight;
    if (isRight) {
        param.spin = 0.5f;
    } else {
        param.spin = -0.5f;
    }
    param.blast = NULL;
    return EftTask_Add(gKiDiscGroup, &gKiDiscClass, &param);
}

void KiDisc_Throw(EftTask *task, ShotSlot *slot, f32 *dir, u8 hits, f32 speed, f32 turnMax, f32 time) {
    KiDiscParam param;
    KiDiscWork *work;

    memset(&param, 0, sizeof(param));
    work = task->work;
    sceVu0CopyVector(param.dir, dir);
    if (slot == NULL) {
        hits = 0;
    }
    param.hits = hits;
    param.yaw = work->isRight ? 15.0f : -15.0f;
    param.speed = speed;
    param.turnMax = turnMax;
    param.time = time * FRAMES;
    param.slot = slot;
    KiDisc_Start(task, &param);
    task->state = DISC_FLIES;
}

s32 KiDisc_IsAlive(EftTask *task) {
    KiDiscWork *work;

    if (task == NULL) {
        return 0;
    }
    work = task->work;
    if (work == NULL) {
        return 0;
    }
    return !KiDisc_IsGone(work);
}

void KiDisc_GetPos(EftTask *task, f32 *out) {
    if (task != NULL) {
        KiDiscWork *work = task->work;

        COPY_VEC(out, work->pos);
    }
}

void KiDisc_GetDir(EftTask *task, f32 *out) {
    if (task != NULL) {
        KiDiscWork *work = task->work;

        COPY_VEC(out, work->dir);
    }
}

void KiDisc_SetPosOut(EftTask *task, f32 *out) {
    if (task != NULL) {
        KiDiscWork *work = task->work;

        work->posOut = out;
        work->flags |= DISC_GIVES_POS;
    }
}

void KiDisc_SetDirOut(EftTask *task, f32 *out) {
    if (task != NULL) {
        KiDiscWork *work = task->work;

        work->dirOut = out;
        work->flags |= DISC_GIVES_DIR;
    }
}

void KiDisc_Stop(EftTask *task) {
    if (task != NULL) {
        KiDiscWork *work = task->work;

        work->unk5D = 0;
        work->model.isShown = 0;
        task->state = DISC_ENDS;
    }
}

void KiDisc_SetLast(EftTask *task) {
    if (task != NULL) {
        KiDiscWork *work = task->work;

        work->flags |= DISC_IS_LAST;
    }
}

void KiDiscSet_Init(EftTask *task, void *param) {
    DiscLight *light;
    s32 i;

    if (gKiDisc == NULL) {
        gKiDisc = EftHeap_Alloc(EftHeap_GetCur(), sizeof(KiDiscSet));
        memset(gKiDisc, 0, sizeof(KiDiscSet));
    }
    memset(gKiDisc, 0, sizeof(KiDiscSet));
    if (gKiDisc->puff == NULL) {
        gKiDisc->puff = EftHeap_Alloc(EftHeap_GetCur(), PUFF_MAX * sizeof(DiscPuff));
        memset(gKiDisc->puff, 0, PUFF_MAX * sizeof(DiscPuff));
    }
    if (gKiDisc->tex == NULL) {
        gKiDisc->tex = EftHeap_Alloc(EftHeap_GetCur(), sizeof(TexSet));
        memset(gKiDisc->tex, 0, sizeof(TexSet));
    }
    light = &gKiDisc->light;
    for (i = 0; i < DISC_MAX; i++) {
        gKiDisc->node[i].task = NULL;
        gKiDisc->node[i].next = NULL;
        gKiDisc->node[i].prev = NULL;
    }
    for (i = 0; i < SIDE_NUM; i++) {
        gKiDisc->first[i] = NULL;
        gKiDisc->last[i] = NULL;
        gKiDisc->heldNum[i] = 0;
    }
    {
        s32 texFile[2] = { 0x2A, 0x28 };
        s32 file[2] = { 0x29, 0x30 };

        TexSet_Read(gKiDisc->tex, BtlScene_GetCommonEntry(FILE_TEX));
        EftModel_Init(&gKiDisc->model, BtlScene_GetCommonEntry(FILE_MODEL));
        EftModel_SetTex(&gKiDisc->model, gKiDisc->tex);
        EftModel_SetLayer(&gKiDisc->model, 1);
        for (i = 0; i < 2; i++) {
            TexSet_Read(&gKiDisc->texSet[i], BtlScene_GetCommonEntry(texFile[i]));
            gKiDisc->file[i] = BtlScene_GetCommonEntry(file[i]);
        }
    }
    light->desc = BtlScene_GetCommonEntry(FILE_LIGHT_DESC);
    light->color = BtlScene_GetCommonEntry(FILE_LIGHT_COLOR);
    light->texFile = BtlScene_GetCommonEntry(FILE_LIGHT_TEX);
    TexSet_Read16(&light->tex, light->texFile);
    gKiDiscGroup = EftTask_MakeGroup(task, DISC_MAX, sizeof(KiDiscWork));
}

void KiDiscSet_Reset(EftTask *task) {
    s32 i;

    for (i = 0; i < DISC_MAX; i++) {
        gKiDisc->node[i].task = NULL;
        gKiDisc->node[i].next = NULL;
        gKiDisc->node[i].prev = NULL;
    }
    for (i = 0; i < SIDE_NUM; i++) {
        gKiDisc->first[i] = NULL;
        gKiDisc->last[i] = NULL;
        gKiDisc->heldNum[i] = 0;
    }
}

void KiDiscSet_Term(EftTask *task) {
    if (gKiDisc->tex != NULL) {
        EftHeap_Free(EftHeap_GetCur(), gKiDisc->tex);
        gKiDisc->tex = NULL;
    }
    if (gKiDisc->puff != NULL) {
        EftHeap_Free(EftHeap_GetCur(), gKiDisc->puff);
        gKiDisc->puff = NULL;
    }
    if (gKiDisc != NULL) {
        EftHeap_Free(EftHeap_GetCur(), gKiDisc);
        gKiDisc = NULL;
    }
}

void KiDiscSet_Update(EftTask *task) {
    DiscLight *light = &gKiDisc->light;
    s32 i;

    for (i = 0; i < SIDE_NUM; i++) {
        if (gKiDisc->heldNum[i] <= 0) {
            gKiDisc->first[i] = NULL;
            gKiDisc->last[i] = NULL;
        }
    }
    light->tex.isSent = 0;
    if (task->group->first != NULL) {
        KiDisc_SendTex(task->group->first, 1, 0);
    }
}

void KiDisc_Init(EftTask *task, void *param) {
    KiDiscWork *work = task->work;

    KiDisc_SetUp(task, param);
    PicRef_Init(&work->light);
}

void KiDisc_Term(EftTask *task) {
    KiDiscWork *work = task->work;

    PicRef_Free(&work->light);
    memset(work, 0, sizeof(KiDiscWork));
}

void KiDisc_Update(EftTask *task) {
    KiDiscWork *work = task->work;
    s32 isOver = 0;

    if (!work->isOn) {
        return;
    }
    if (work->flags & DISC_IS_LISTED) {
        switch (task->state) {
        case DISC_BEGIN:
        case DISC_HELD:
            isOver = !Side_IsHoldingShot(work->side);
            if (Side_IsCharaChanging(work->side)) {
                isOver = 1;
            }
            break;
        case DISC_FLIES:
            isOver = Side_IsCharaChanging(work->side) != 0;
            break;
        }
        if (isOver && !(work->flags & DISC_IS_DROPPED)) {
            DiscList_Remove(task);
            KiDisc_Stub1(work);
            work->unk5D = 0;
            work->model.isShown = 0;
            task->state = DISC_ENDS;
            work->flags |= DISC_IS_DROPPED;
        }
        if (((s32 (*)(void))BtlScene_IsAnyStopped)()) {
            return;
        }
    } else if (BtlScene_IsSideStopped(work->side)) {
        return;
    }
    switch (task->state) {
    case DISC_BEGIN:
        KiDisc_Stub0(work, work->kind);
        KiDisc_StartModel(work, 0.5f, 2.0f, work->growTime, 0.0f);
        work->unk5D = 1;
        task->state = DISC_HELD;
        break;
    case DISC_HELD:
        KiDisc_GetHoldPos(work->pos, work->side, work->node, work->height);
        KiDisc_Stub2(work);
        KiDisc_Sway(work, 0.4f);
        if (work->model.isShown && (work->model.flags & MODEL_GROWS)) {
            work->model.scale += work->model.scaleStep;
            if (work->model.scaleStep > 0.0f) {
                if (work->model.scale > work->model.scaleTo) {
                    work->model.scale = work->model.scaleTo;
                    work->model.flags &= ~MODEL_GROWS;
                }
            } else {
                if (work->model.scale < work->model.scaleTo) {
                    work->model.scale = work->model.scaleTo;
                    work->model.flags &= ~MODEL_GROWS;
                }
            }
        }
        break;
    case DISC_FLIES:
        if (KiDisc_Fly(work) == 1 || (task->hit & 0x3F)) {
            work->unk5D = 0;
            work->model.isShown = 0;
            task->state = DISC_ENDS;
        }
        break;
    case DISC_ENDS:
        if (KiDisc_IsGone(work)) {
            KiDisc_Stub1(work);
            KiDisc_Stub4(work);
            EftTask_End(task);
            gKiDisc->num--;
        }
        break;
    }
    DiscPuff_UpdateAll(&work->first, &work->last);
    KiDisc_UpdateModel(work);
    KiDisc_Stub5(work);
    if ((work->flags & DISC_GIVES_POS) && work->posOut != NULL) {
        Vec4_Copy(work->posOut, work->pos);
    }
    if ((work->flags & DISC_GIVES_DIR) && work->dirOut != NULL) {
        Vec4_Copy(work->dirOut, work->dir);
    }
    if (work->hits && task->state == DISC_FLIES) {
        if (work->slot != NULL) {
            KiDisc_AddShotHit(task);
        } else {
            KiDisc_AddHit(task);
        }
    }
}

void KiDisc_PostUpdate(EftTask *task) {
    KiDiscWork *work = task->work;

    if (!(gBattle->flags & 0x100)) {
        if (task->hit & 0x3F) {
            do {
                sceVu0CopyVector(work->pos, task->pos);
            } while (0);
        }
    }
}

void KiDisc_Reset(EftTask *task) {
    EftTask_End(task);
}

void KiDisc_Draw(EftTask *task) {
    KiDiscWork *work = task->work;

    if (!BtlScene_IsEffectHidden(work->side, 0)) {
        KiDisc_DrawParts(work);
    }
}

void KiDisc_SetUp(EftTask *task, KiDiscParam *param) {
    KiDiscWork *work = task->work;

    memset(work, 0, sizeof(KiDiscWork));
    work->side = param->side;
    sceVu0CopyVector(work->pos, param->pos);
    sceVu0CopyVector(work->prevPos, param->pos);
    work->dir[0] = 0.0f;
    work->dir[1] = 0.0f;
    work->dir[2] = 1.0f;
    work->dir[3] = 1.0f;
    work->kind = param->kind;
    work->node = param->node;
    work->isRight = param->isRight;
    work->sway = 0.0f;
    work->height = param->height;
    work->growTime = param->growTime;
    work->isOn = 1;
    work->unk54 = 0;
    work->unk5B = 0;
    work->unk5D = 0;
    memset(&work->model, 0, sizeof(DiscModel));
    EftModel_Copy(&work->model.model, &gKiDisc->model);
    gKiDisc->num++;
}

void KiDisc_Start(EftTask *task, KiDiscParam *param) {
    KiDiscWork *work = task->work;
    s32 isHoming;

    sceVu0CopyVector(work->dir, param->dir);
    sceVu0Normalize(work->dir, work->dir);
    work->hits = param->hits;
    isHoming = Side_IsLockedOn(work->side);
    work->isHoming = isHoming;
    if (isHoming) {
        VuVec other;
        VuVec diff;
        VuVec own;
        VuMtx mtx;
        f32 rate;

        Side_GetPos(work->side, own);
        Side_GetNodePos(Side_GetOther(work->side), other, NODE_BODY);
        sceVu0SubVector(diff, own, other);
        rate = sqrtf(sceVu0InnerProduct(diff, diff)) * 0.0025f;
        if (rate > 1.5f) {
            rate = 1.5f;
        }
        sceVu0UnitMatrix(mtx);
        sceVu0RotMatrixY(mtx, mtx, Mathf_WrapAngle(param->yaw / 180.0f * PI * rate));
        sceVu0ApplyMatrix(work->dir, mtx, work->dir);
    }
    if (param->blast != NULL) {
        work->blast = *param->blast;
    }
    work->slot = param->slot;
    work->speed = param->speed;
    work->turnMax = param->turnMax;
    work->time = param->time;
}

/* 1: it has flown long or far enough. */
s32 KiDisc_Fly(KiDiscWork *work) {
    f32 limit = 0.0f;
    f32 radius;

    sceVu0CopyVector(work->prevPos2, work->prevPos);
    sceVu0CopyVector(work->prevPos, work->pos);
    sceVu0CopyMatrix(work->model.prevMtx, (f32(*)[4]) & work->model.model);
    if (work->isHoming) {
        KiDisc_Home(work);
    }
    work->pos[0] += work->dir[0] * work->speed;
    work->pos[1] += work->dir[1] * work->speed;
    work->pos[2] += work->dir[2] * work->speed;
    work->pos[3] = 1.0f;
    work->time -= 1.0f;
    if (work->time <= limit) {
        return 1;
    }
    radius = Stage_GetInnerRadius() + 50.0f;
    limit = radius * radius;
    if (work->pos[0] * work->pos[0] + work->pos[2] * work->pos[2] > limit) {
        return 1;
    }
    return 0;
}

void KiDisc_DrawParts(KiDiscWork *work) {
    KiDisc_DrawModel(work);
    DiscPuff_DrawAll(work->first, work->pos);
}

s32 KiDisc_IsGone(KiDiscWork *work) {
    return work->first == NULL;
}

DiscPuff *DiscPuff_Alloc(void) {
    DiscPuff *puff = gKiDisc->puff;
    s32 i;

    for (i = 0; i < PUFF_MAX; i++, puff++) {
        if (!puff->isUsed) {
            memset(puff, 0, sizeof(DiscPuff));
            return puff;
        }
    }
    return NULL;
}

static __inline__ void DiscPuff_Fade(DiscPuff *puff, f32 to, f32 time) {
    f32 step = to - puff->alpha;

    if (time != 0.0f) {
        step /= time * FRAMES;
    }
    puff->alphaStep = step;
    puff->alphaTo = to;
    puff->flags |= PUFF_FADES;
}

void DiscPuff_Add(DiscPuff **first, DiscPuff **last, s32 side, f32 *pos, f32 *dir, f32 speed, f32 accelTime, f32 size,
                  f32 alpha, f32 life, f32 delay, s32 texIdx, u8 r, u8 g, u8 b, u8 arg15, u8 layer) {
    DiscPuff *puff = DiscPuff_Alloc();
    f32 fadeIn;

    if (puff != NULL) {
        if (*first == NULL) {
            *first = puff;
            puff->prev = NULL;
            puff->next = NULL;
        } else {
            puff->prev = *last;
            puff->next = NULL;
        }
        if (*last != NULL) {
            (*last)->next = puff;
        }
        *last = puff;
        sceVu0CopyVector(puff->pos, pos);
        sceVu0CopyVector(puff->dir, dir);
        puff->side = side;
        puff->speed = speed;
        puff->accel = accelTime == 0.0f ? 0.0f : 1.0f / accelTime;
        puff->fadeOut = life * 0.7f;
        puff->alpha = 0.0f;
        puff->texIdx = texIdx;
        puff->r = r;
        puff->g = g;
        puff->delay = delay * FRAMES;
        puff->b = b;
        puff->unk55 = arg15;
        puff->layer = layer;
        puff->state = 0;
        puff->flags = 0;
        puff->isUsed = 1;
        puff->isShown = 0;
        puff->size = size;
        fadeIn = life * 0.3f;
        puff->alphaStep = alpha - puff->alpha;
        if (fadeIn != 0.0f) {
            puff->alphaStep /= fadeIn * FRAMES;
        }
        puff->alphaTo = alpha;
        puff->flags |= PUFF_FADES;
        gKiDisc->puffNum++;
    }
}

void DiscPuff_UpdateAll(DiscPuff **first, DiscPuff **last) {
    DiscPuff *next;

    if (gKiDisc->puffNum == 0) {
        return;
    }
    next = *first;
    while (next != NULL) {
        DiscPuff *puff = next;

        next = next->next;
        if (!(gBattle->flags & 0x100)) {
            if (DiscPuff_Update(puff)) {
                puff->isUsed = 0;
                puff->isShown = 0;
                if (puff->prev == NULL) {
                    *first = puff->next;
                } else {
                    puff->prev->next = puff->next;
                }
                if (puff->next == NULL) {
                    *last = puff->prev;
                } else {
                    puff->next->prev = puff->prev;
                }
                puff->prev = NULL;
                puff->next = NULL;
                gKiDisc->puffNum--;
            }
        }
    }
}

/* 1: it has faded. */
s32 DiscPuff_Update(DiscPuff *puff) {
    switch (puff->state) {
    case 0:
        puff->delay -= 1.0f;
        if (puff->delay <= 0.0f) {
            puff->delay = 0.0f;
            puff->isShown = 1;
            puff->state++;
        } else {
            break;
        }
        /* fallthrough */
    case 1:
        if (!(puff->flags & PUFF_FADES)) {
            DiscPuff_Fade(puff, 0.0f, puff->fadeOut);
            puff->state++;
        }
        break;
    }
    if (puff->isShown) {
        puff->pos[0] += puff->dir[0] * puff->speed;
        puff->pos[1] += puff->dir[1] * puff->speed;
        puff->pos[2] += puff->dir[2] * puff->speed;
        puff->speed += puff->speed * puff->accel;
        if (puff->flags & PUFF_FADES) {
            puff->alpha += puff->alphaStep;
            if (puff->alphaStep > 0.0f) {
                if (puff->alpha > puff->alphaTo) {
                    puff->alpha = puff->alphaTo;
                    puff->flags &= ~PUFF_FADES;
                }
            } else {
                if (puff->alpha < puff->alphaTo) {
                    puff->alpha = puff->alphaTo;
                    puff->flags &= ~PUFF_FADES;
                }
            }
        }
        if (puff->alpha <= 0.0f) {
            puff->alpha = 0.0f;
            return 1;
        }
    }
    return 0;
}

void DiscPuff_DrawAll(DiscPuff *first, f32 *pos) {
    VuMtx mtx;
    VuMtx view;
    VuVec at;
    DiscPuff *puff;

    Mtx24_Get(mtx);
    sceVu0InversMatrix(view, (f32(*)[4])gCamera);
    view[3][0] = view[3][1] = view[3][2] = 0.0f;
    for (puff = first; puff != NULL; puff = puff->next) {
        if (puff->isShown) {
            sceVu0AddVector(at, puff->pos, pos);
            KiDisc_DrawSprite(at, mtx, view, puff->size, 0.0f, puff->r, puff->g, puff->b, puff->alpha,
                              &gKiDisc->tex->entry[puff->texIdx + KIND_NUM].tex0, puff->layer);
        }
    }
}

static __inline__ void DiscModel_Grow(DiscModel *model, f32 to, f32 time) {
    model->scaleStep = to - model->scale;
    if (time != 0.0f) {
        model->scaleStep /= time * FRAMES;
    }
    model->scaleTo = to;
    model->flags |= MODEL_GROWS;
}

void KiDisc_StartModel(KiDiscWork *work, f32 spin, f32 scale, f32 time, f32 delay) {
    DiscModel *model = &work->model;

    model->angle = (f32)rand() / RAND_RANGE * TWO_PI - PI;
    if (!work->isRight) {
        spin = -spin;
    }
    model->spin = spin;
    model->lean = 0.0f;
    model->leanBase = 0.0f;
    model->state = 0;
    model->flags = 0;
    model->delay = delay * FRAMES;
    model->isShown = 0;
    EftModel_SetFrame(&model->model, work->kind);
    sceVu0UnitMatrix((f32(*)[4]) & model->model);
    sceVu0UnitMatrix(model->prevMtx);
    sceVu0CopyVector((f32 *)&model->model + 12, work->pos);
    sceVu0CopyVector(model->prevMtx[3], work->pos);
    if (time != 0.0f) {
        model->scale = 0.5f;
        DiscModel_Grow(model, scale, time);
    } else {
        model->scale = scale;
    }
}

void KiDisc_UpdateModel(KiDiscWork *work) {
    DiscModel *model = &work->model;

    switch (model->state) {
    case 0:
        model->delay -= 1.0f;
        if (model->delay <= 0.0f) {
            model->delay = 0.0f;
            model->isShown = 1;
            model->state++;
        }
        break;
    }
    if (model->isShown) {
        VuMtx mtx;
        VuMtx turn;
        VuMtx lean;
        f32 step;
        f32 range;
        s32 i;

        sceVu0UnitMatrix(mtx);
        sceVu0UnitMatrix(turn);
        sceVu0UnitMatrix(lean);
        for (i = 0; i < 3; i++) {
            mtx[i][i] *= model->scale;
        }
        model->angle -= model->spin;
        model->angle = Mathf_WrapAngle(model->angle);
        sceVu0RotMatrixY(turn, turn, model->angle);
        if (model->lean != 0.0f) {
            KiDisc_MakeAxisMtx(lean, work->dir, model->lean);
        }
        sceVu0MulMatrix(turn, lean, turn);
        sceVu0MulMatrix(mtx, mtx, turn);
        func_00312698(mtx, mtx, work->pos);
        EftModel_SetMtx(&model->model, mtx);
        step = 2.0943951f;
        range = RAND_RANGE;
        for (i = 0; i < RIM_NUM; i++) {
            VuVec dir = { 0.0f, 0.0f, 1.0f, 1.0f };
            VuMtx rim;

            sceVu0UnitMatrix(rim);
            sceVu0RotMatrixY(rim, rim, Mathf_WrapAngle(model->angle + step * i));
            sceVu0MulMatrix(rim, lean, rim);
            sceVu0ApplyMatrix(dir, rim, dir);
            rand();
            DiscPuff_Add(&work->first, &work->last, work->side, gVecZeroPoint, dir, 5.5f, -4.0f,
                         (f32)rand() / range * 0.5f + 0.5f, 128.0f, 0.2f, 0.0f, work->kind, 0xFF, 0xFF, 0xFF, 0, 1);
        }
    }
}

void KiDisc_DrawModel(KiDiscWork *work) {
    if (work->model.isShown) {
        EftModel_Draw(&work->model.model);
    }
}

void KiDisc_Stub0(KiDiscWork *work, s32 kind) {
}

void KiDisc_Stub1(KiDiscWork *work) {
}

s32 KiDisc_Stub2(KiDiscWork *work) {
    return 0;
}

void KiDisc_Stub3(KiDiscWork *work) {
}

void KiDisc_Stub4(KiDiscWork *work) {
}

s32 KiDisc_Stub5(KiDiscWork *work) {
    return 0;
}

/* From the world to the screen, in sixteenths of a pixel. */
void KiDisc_Project(s32 *out, VuMtx mtx, f32 *pos) {
    __asm__ volatile("lqc2 $vf1, 0(%1)\n"
                     "lqc2 $vf2, 16(%1)\n"
                     "lqc2 $vf3, 32(%1)\n"
                     "lqc2 $vf4, 48(%1)\n"
                     "lqc2 $vf5, 0(%2)\n"
                     "vmulax.xyzw $ACC, $vf1, $vf5x\n"
                     "vmadday.xyzw $ACC, $vf2, $vf5y\n"
                     "vmaddaz.xyzw $ACC, $vf3, $vf5z\n"
                     "vmaddw.xyzw $vf6, $vf4, $vf0w\n"
                     "vdiv $Q, $vf0w, $vf6w\n"
                     "vwaitq\n"
                     "vmulq.xyz $vf6, $vf6, $Q\n"
                     "vftoi4.xy $vf7, $vf6\n"
                     "vftoi0.zw $vf7, $vf6\n"
                     "sqc2 $vf7, 0(%0)\n"
                     :
                     : "r"(out), "r"(mtx), "r"(pos)
                     : "memory");
}

/* `mode`: how far beyond the edges is still allowed. */
s32 KiDisc_IsOnScreen(s32 *pos, s32 mode) {
    switch (mode) {
    case 0:
        if (pos[2] <= 0) {
            return 0;
        }
        if (pos[0] > 0x8FFF) {
            return 0;
        }
        if (pos[0] <= 0x7000) {
            return 0;
        }
        if (pos[1] > 0x8DFF) {
            return 0;
        }
        if (pos[1] <= 0x7200) {
            return 0;
        }
        break;
    case 1:
        if (pos[2] <= 0) {
            return 0;
        }
        if (pos[0] > 0x93FF) {
            return 0;
        }
        if (pos[0] <= 0x6C00) {
            return 0;
        }
        if (pos[1] > 0x917F) {
            return 0;
        }
        if (pos[1] <= 0x6E80) {
            return 0;
        }
        break;
    case 2:
        if (pos[2] <= 0) {
            return 0;
        }
        if (pos[0] > 0x97FF) {
            return 0;
        }
        if (pos[0] <= 0x6800) {
            return 0;
        }
        if (pos[1] > 0x94FF) {
            return 0;
        }
        if (pos[1] <= 0x6B00) {
            return 0;
        }
        break;
    case 3:
        if (pos[2] <= 0) {
            return 0;
        }
        if (pos[0] > 0x9FFF) {
            return 0;
        }
        if (pos[0] <= 0x6000) {
            return 0;
        }
        if (pos[1] > 0x9BFF) {
            return 0;
        }
        if (pos[1] <= 0x6400) {
            return 0;
        }
        break;
    default:
        if (pos[2] <= 0) {
            return 0;
        }
        if (pos[0] > 0xFFEF) {
            return 0;
        }
        if (pos[0] <= 0x0) {
            return 0;
        }
        if (pos[1] > 0xFFEF) {
            return 0;
        }
        if (pos[1] <= 0x0) {
            return 0;
        }
        break;
    }
    return 1;
}

void KiDisc_DrawSprite(f32 *pos, VuMtx mtx, VuMtx view, f32 size, f32 angle, u8 r, u8 g, u8 b, u8 a, u64 *tex0,
                       u8 layer) {
    VuMtx m;
    VuVec corner[4];
    s32 out[4][4] __attribute__((aligned(16)));
    PacketSprite *packet;
    f32 half;
    s32 z;
    s32 i;

    sceVu0CopyMatrix(m, view);
    if (angle != 0.0f) {
        VuMtx turn;

        sceVu0UnitMatrix(turn);
        sceVu0RotMatrixZ(turn, turn, Mathf_WrapAngle(angle / 180.0f * PI));
        sceVu0MulMatrix(m, m, turn);
    }
    sceVu0CopyVector(m[3], pos);
    half = size * 0.5f;
    corner[0][0] = -half;
    corner[0][1] = -half;
    corner[0][2] = 0.0f;
    corner[0][3] = 1.0f;
    corner[1][0] = half;
    corner[1][1] = -half;
    corner[1][2] = 0.0f;
    corner[1][3] = 1.0f;
    corner[2][0] = -half;
    corner[2][1] = half;
    corner[2][2] = 0.0f;
    corner[2][3] = 1.0f;
    corner[3][0] = half;
    corner[3][1] = half;
    corner[3][2] = 0.0f;
    corner[3][3] = 1.0f;
    for (i = 0; i < 4; i++) {
        sceVu0ApplyMatrix(corner[i], m, corner[i]);
        KiDisc_Project(out[i], mtx, corner[i]);
        if (!KiDisc_IsOnScreen(out[i], 2)) {
            return;
        }
    }
    packet = (PacketSprite *)gPacketCur;
    gPacketCur += sizeof(PacketSprite);
    if (packet != NULL) {
        packet->prim = 0x54;
        packet->tag = PACKET_TAG(7);
        packet->gifTag = PACKET_GIF_TRI;
        packet->gifRegs = PACKET_SPRITE_REGS;
        packet->r = r;
        packet->g = g;
        packet->b = b;
        packet->a = a;
        packet->q = 1.0f;
        packet->vtx[0].s = 0.0f;
        packet->vtx[0].t = 0.0f;
        packet->vtx[1].s = 1.0f;
        packet->vtx[1].t = 0.0f;
        packet->vtx[2].s = 0.0f;
        packet->vtx[2].t = 1.0f;
        packet->vtx[3].s = 1.0f;
        packet->vtx[3].t = 1.0f;
        packet->vtx[0].x = out[0][0];
        packet->vtx[0].y = out[0][1];
        packet->vtx[0].z = out[0][2];
        packet->vtx[0].f = 0xFF;
        packet->vtx[1].x = out[1][0];
        packet->vtx[1].y = out[1][1];
        packet->vtx[1].z = out[1][2];
        packet->vtx[1].f = 0xFF;
        packet->vtx[2].x = out[2][0];
        packet->vtx[2].y = out[2][1];
        packet->vtx[2].z = out[2][2];
        packet->vtx[2].f = 0xFF;
        packet->vtx[3].x = out[3][0];
        packet->vtx[3].y = out[3][1];
        packet->vtx[3].z = out[3][2];
        packet->vtx[3].f = 0xFF;
        z = (out[0][2] + out[2][2] + (out[3][2] + out[1][2])) >> 10;
        packet->tex0 = *tex0;
        Packet_Add(packet, z, layer);
    }
}

void KiDisc_MakeAxisMtx(VuMtx out, f32 *axis, f32 angle) {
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

void KiDisc_SendTex(EftTask *task, s32 arg1, s32 arg2) {
    TexEntry *entry = gKiDisc->tex->entry;
    u8 isUsed[KIND_NUM];
    u64 model;
    u64 puff;
    s32 i;

    *(s32 *)isUsed = 0;
    model = EftTex_AddImage(&entry[0], arg1, arg2);
    puff = EftTex_AddImage(&entry[KIND_NUM], arg1, arg2);
    KiDisc_GetKinds(task, isUsed);
    for (i = 0; i < KIND_NUM; i++) {
        if (isUsed[i]) {
            entry[i].tex0 = model | (EftTex_AddClut(&entry[i]) << 37);
            entry[i + KIND_NUM].tex0 = puff | (EftTex_AddClut(&entry[i + KIND_NUM]) << 37);
        }
    }
}

void KiDisc_AddHit(EftTask *task) {
    Effect *effect = EftHit_GetNew();
    KiDiscWork *work = task->work;
    ColCapsule *cur;
    ColCapsule *prev;
    f32 radius;

    COPY_VEC(effect->from, work->pos);
    COPY_VEC(effect->pos, work->pos);
    COPY_VEC(effect->prevPos, work->prevPos);
    effect->task = task;
    effect->unk54 = 0;
    effect->blast = &work->blast;
    radius = effect->blast->size;
    cur = EftHitArena_AllocBeam();
    prev = EftHitArena_AllocBeam();
    ColCapsule_Set(cur, work->prevPos, work->pos, radius);
    ColCapsule_Set(prev, work->prevPos2, work->prevPos, radius);
    EftHit_SetShapeBeams(effect, cur, prev);
    EftHit_Add(effect);
}

static __inline__ void KiDisc_SetBeam(ColCapsule *beam, f32 *from, f32 *to) {
    ColCapsule_Set(beam, from, to, 1.0f);
}

void KiDisc_AddShotHit(EftTask *task) {
    Effect *effect = EftHit_GetNew();
    KiDiscWork *work = task->work;
    ColCapsule *cur;
    ColCapsule *prev;

    COPY_VEC(effect->from, work->pos);
    COPY_VEC(effect->pos, work->pos);
    COPY_VEC(effect->prevPos, work->prevPos);
    effect->task = task;
    effect->data = (EffectData *)work->slot;
    if (work->flags & DISC_IS_LAST) {
        effect->flags |= 0x10;
    }
    cur = EftHitArena_AllocBeam();
    prev = EftHitArena_AllocBeam();
    KiDisc_SetBeam(cur, work->prevPos, work->pos);
    KiDisc_SetBeam(prev, work->prevPos2, work->prevPos);
    EftHit_SetShapeBeams(effect, cur, prev);
    EftHit_Add(effect);
}

/* Over the hand. */
void KiDisc_GetHoldPos(f32 *out, s32 side, s32 node, f32 height) {
    Side_GetNodePos(side, out, node);
    out[1] = out[1] - height - 0.0f;
    out[3] = 1.0f;
}

void KiDisc_Sway(KiDiscWork *work, f32 amount) {
    work->sway += sinf(work->swayAngle) * amount;
    work->swayAngle = Mathf_WrapAngle(work->swayAngle + 0.25f);
    work->pos[1] += work->sway;
}

void KiDisc_GetKinds(EftTask *task, u8 *isUsed) {
    for (; task != NULL; task = task->next) {
        KiDiscWork *work = task->work;

        isUsed[work->kind] = 1;
    }
}

/* Turns after the opponent, at most by `turnMax`. */
void KiDisc_Home(KiDiscWork *work) {
    DiscModel *model = &work->model;
    s32 side;

    if (Side_IsLockedOn(work->side)) {
        side = Side_GetOther(work->side);
    } else {
        side = -1;
    }
    if (side >= 0) {
        VuVec diff;
        VuVec ahead;
        VuVec axis;
        VuVec at;
        VuVec dir;
        VuVec move;
        f32 time;
        f32 dot;

        Side_GetNodePos(side, at, NODE_BODY);
        sceVu0SubVector(diff, at, work->pos);
        time = sqrtf(sceVu0InnerProduct(diff, diff)) / work->speed;
        if (time > 15.0f) {
            time = 15.0f;
        }
        Side_GetModelMove(side, move);
        sceVu0ScaleVector(ahead, move, time * 0.5f);
        sceVu0AddVector(at, at, ahead);
        sceVu0SubVector(diff, at, work->pos);
        sceVu0Normalize(diff, diff);
        sceVu0Normalize(work->dir, work->dir);
        dot = sceVu0InnerProduct(diff, work->dir);
        if (dot > 0.0f) {
            f32 angle;
            f32 turn;
            f32 lean;

            if (dot > 1.0f) {
                dot = 1.0f;
            }
            angle = acosf(dot);
            turn = work->turnMax < angle ? work->turnMax : angle;
            sceVu0OuterProduct(axis, work->dir, diff);
            sceVu0Normalize(axis, axis);
            Vec_TurnAround(dir, work->dir, axis, turn);
            sceVu0Normalize(dir, dir);
            if (angle > 0.4f) {
                angle = 0.4f;
            }
            if (model->leanBase == 0.0f) {
                model->leanBase = angle * 2.0f;
            }
            lean = model->leanBase - angle * 2.0f;
            if (work->isRight) {
                model->lean = lean;
            } else {
                model->lean = -lean;
            }
        } else {
            sceVu0CopyVector(dir, work->dir);
        }
        sceVu0CopyVector(work->dir, dir);
    }
}

s32 DiscList_Add(EftTask *task, s32 side) {
    DiscNode *node = gKiDisc->node;
    s32 i;

    for (i = 0; i < DISC_MAX; i++, node++) {
        if (node->task == NULL) {
            node->task = task;
            node->next = NULL;
            node->prev = NULL;
            if (gKiDisc->first[side] == NULL) {
                gKiDisc->first[side] = node;
                node->prev = NULL;
                node->next = NULL;
            } else {
                node->prev = gKiDisc->last[side];
                node->next = NULL;
            }
            if (gKiDisc->last[side] != NULL) {
                gKiDisc->last[side]->next = node;
            }
            gKiDisc->last[side] = node;
            gKiDisc->heldNum[side]++;
            return i;
        }
    }
    return -1;
}

EftTask *DiscList_GetFirst(s32 side) {
    DiscNode *node = gKiDisc->first[side];

    if (node == NULL) {
        return NULL;
    }
    return node->task;
}

void DiscList_StopAll(s32 side) {
    DiscNode *node = gKiDisc->first[side];

    while (node != NULL) {
        DiscNode *next = node->next;

        KiDisc_Stop(node->task);
        if (node->prev == NULL) {
            gKiDisc->first[side] = node->next;
        } else {
            node->prev->next = node->next;
        }
        if (node->next == NULL) {
            gKiDisc->last[side] = node->prev;
        } else {
            node->next->prev = node->prev;
        }
        node->task = NULL;
        node->next = NULL;
        node->prev = NULL;
        gKiDisc->heldNum[side]--;
        node = next;
    }
}

void DiscList_Remove(EftTask *task) {
    KiDiscWork *work = task->work;
    DiscNode *node = gKiDisc->first[work->side];
    s32 i;

    for (i = 0; i < DISC_MAX; i++) {
        if (node == NULL) {
            return;
        }
        if (node->task == task) {
            if (node->prev == NULL) {
                gKiDisc->first[work->side] = node->next;
            } else {
                node->prev->next = node->next;
            }
            if (node->next == NULL) {
                gKiDisc->last[work->side] = node->prev;
            } else {
                node->next->prev = node->prev;
            }
            node->task = NULL;
            node->next = NULL;
            node->prev = NULL;
            gKiDisc->heldNum[work->side]--;
            return;
        }
        node = node->next;
    }
}
