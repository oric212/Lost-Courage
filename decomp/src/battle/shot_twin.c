#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* A kind of attack that fires a beam from each side of its middle. */

#define RAY_NUM 2
#define NODES_ENDED 0x1000 /* flag of ShotNodes */
#define NODE_SIDE 0x31 /* guess */
#define NODE_RAY 0x36 /* guess */

#define FLAG_BLOCKED 0x8
#define FLAG_HAND 0x10
#define FLAG_CAMERA 0x40
#define FLAG_FIRED 0x80
#define FLAG_NO_HIT_FX 0x100

typedef struct {
    ShotFxGroup fx;
} ShotTwinSlotWork; /* 0x1E80 */

typedef struct {
    s32 unk0;
    EftTask *task;
} TwinRay;

typedef struct {
    s32 flags;
    s32 holdNode;
    s32 fireNode;
    s32 handNode;
    s32 isHitShown; /* 0x10 */
    s32 time; /* of the camera */
    f32 speed;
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
    ShotNodes rayNodes[RAY_NUM]; /* 0xAA0 */
    TwinRay ray[RAY_NUM]; /* 0xF40 */
} ShotTwinWork; /* 0xF50 */

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

typedef struct {
    f32 color[4];
    f32 unk10[4];
} __attribute__((aligned(16))) FlashParam; /* 0x20 */

typedef struct {
    VuVec pos;
    s32 side;
    s32 unk14;
    s32 unk18;
    s32 unk1C;
    s32 kind; /* 0x20 */
} BurstParam; /* 0x30 */

EftTask *ScreenFlash_Add(FlashParam *param);
void SeRepeat_Add(BurstParam *param);
s32 Side_GetAuraBits(s32 side);
void Side_GetNodeMtx(s32 side, f32 *dir, s32 node);
s32 Side_HasBlastHit(s32 side);
s32 Side_GetOther(s32 side); /* the other side */
void Side_PushModel(s32 side, f32 *dir, f32 value);

static inline s32 ShotNodes_Has(ShotNodes *nodes, s32 bit) {
    return nodes->flags & (1 << bit);
}

s32 ShotTwin_GetNode(s32 side, s32 bits, ShotSlot *slot);
s32 ShotTwin_GetEvents(s32 side);
void ShotTwin_UpdateHit(EftTask *task);
void *ShotTwin_GetCamFile(ShotSlot *slot);
void ShotTwin_AddRays(EftTask *task);
void ShotTwin_UpdateNodes(s32 side, ShotNodes *nodes, f32 *pos);
void ShotTwin_FollowNodes(s32 side, ShotNodes *nodes, s32 events, f32 *pos);
void ShotTwin_Init(EftTask *task, void *param);
void ShotTwin_Term(EftTask *task);
void ShotTwin_Update(EftTask *task);
void ShotTwin_PostUpdate(EftTask *task);
void ShotTwin_Reset(EftTask *task);
void ShotTwin_Draw(EftTask *task);
void ShotTwinSlot_Init(EftTask *task, void *param);
void ShotTwinSlot_Term(EftTask *task);
void ShotTwinSlot_Update(EftTask *task);
void ShotTwinSlot_Reset(EftTask *task);

EftClass gShotTwinSlotClass = { ShotTwinSlot_Update, ShotTwinSlot_Init, ShotTwinSlot_Term, NULL, ShotTwinSlot_Reset };
EftClass gShotTwinClass = { ShotTwin_Update, ShotTwin_Init, ShotTwin_Term, ShotTwin_PostUpdate, ShotTwin_Reset, ShotTwin_Draw };
void ShotTwin_AddHit(EftTask *task) {
    ShotTwinWork *work = task->work;
    Effect *effect = EftHit_GetNew();
    f32 radius = work->size * ShotFx_GetHitScale(&work->fx);

    *(EffectPath *)effect->from = *(EffectPath *)work->path;
    effect->task = task;
    effect->data = (EffectData *)work->slot;
}

void ShotTwin_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group) {
    ShotTwinWork *work = task->work;
    ShotSlot *slot = work->slot;
    ShotFxSort *sort;
    s32 what;
    s32 i;
    s32 j;

    for (i = 0; i < SHOT_FX_SORT_NUM; i++) {
        sort = &group->sort[i];
        for (j = 0; j < sort->num; j++) {
            if (sort->part[j].start == 2 && (sort->part[j].kind == 1 || sort->part[j].kind == 2)) {
                continue;
            }
            if ((work->flags & FLAG_NO_HIT_FX) && sort->part[j].start == 4) {
                continue;
            }
            what = ShotFx_GetAction(side, group, &work->fx, i, j, work->flags & SHOT_FLAG_OVER,
                                 work->flags & SHOT_FLAG_ENDED);
            if (what) {
                ShotFx_UpdatePart(slot, group, &work->fx, &work->nodes, work->pos, work->dir, i, j, work->size, j, what);
            }
        }
    }
}

TwinRay *ShotTwin_FindRay(ShotTwinWork *work) {
    TwinRay *freeRay = NULL;
    s32 i;

    for (i = 0; i < RAY_NUM; i++) {
        TwinRay *ray = &work->ray[i];

        if (ray->task == NULL) {
            freeRay = ray;
        }
    }
    return freeRay;
}

void ShotTwin_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = EftTask_GetOwner(task);
    ShotTwinWork *work = task->work;
    ShotTwinSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotTwinWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->size = state->size;
    ShotFx_Init(&group->fx, &work->fx);
    if (Side_GetAuraBits(Side_GetOther(work->slot->req.side)) & 0x80) {
        work->flags |= FLAG_NO_HIT_FX;
    }
}

void ShotTwin_Term(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotTwinWork *work = task->work;
    ShotTwinSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotFx_Term(&group->fx, &work->fx);
    Shot_SetHeldFlagA(slot->req.side);
    if (work->flags & FLAG_CAMERA) {
        EftCam_Stop();
    }
}

void ShotTwin_Update(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotTwinWork *work = task->work;
    ShotTwinSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isNext = 0;
    s32 isAny = 0;
    s32 isShown;
    TwinRay *ray;
    s32 i;
    VuVec pos;

    if (BtlScene_IsSideStopped(slot->req.side)) {
        return;
    }
    if (Side_HasBlastHit(slot->req.side) && ShotTwin_GetCamFile(slot)) {
        EftCamArg arg = { (s32)ShotTwin_GetCamFile(slot), slot->req.side, slot->def->kind };

        EftCam_Start(&arg);
        work->flags |= FLAG_CAMERA;
    }
    if (work->flags & FLAG_CAMERA) {
        work->time++;
    }
    switch (task->state) {
    case 0:
        if (Shot_TestBits(slot->req.side, 2)) {
            work->holdNode = ShotTwin_GetNode(slot->req.side, 2, slot);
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
            work->handNode = ShotTwin_GetNode(slot->req.side, 0x40, slot);
            Side_GetNodePos(slot->req.side, pos, work->handNode);
            Vec4_Copy(work->hand, pos);
            work->flags |= FLAG_HAND;
        }
        if (Shot_TestBits(slot->req.side, 4)) {
            work->fireNode = ShotTwin_GetNode(slot->req.side, 4, slot);
            Side_GetNodePos(slot->req.side, pos, work->fireNode);
            Vec4_Copy(work->from, pos);
            Vec4_Copy(work->path, work->from);
            Vec4_Copy(work->pos, work->path);
            Vec4_Copy(work->prevPos, work->pos);
            EftAim_GetDir(work->dir, work->pos, slot->req.side);
            Vec3_Scale(work->move, work->dir, work->speed);
            work->flags |= FLAG_FIRED;
            task->state = 3;
        }
        break;
    case 3:
        isNext = 1;
        break;
    case 4:
        if (slot->def->flags & 0x10) {
            VuVec push;

            Vec4_Scale(push, work->dir, -1.0f);
            Side_PushModel(slot->req.side, push, 4.0f);
        }
        ShotTwin_UpdateHit(task);
        break;
    case 5:
        isNext = 1;
        break;
    }
    if (Shot_TestBits(slot->req.side, 4)) {
        EftAim_GetDir(work->dir, work->path, slot->req.side);
        ShotTwin_AddRays(task);
    }
    for (i = 0; i < RAY_NUM; i++) {
        ray = &work->ray[i];
        if (ShotRay_IsReady(ray->task)) {
            isAny = 1;
        } else {
            ray->task = NULL;
        }
    }
    if (Shot_TestBits(slot->req.side, 0x80)) {
        work->flags |= SHOT_FLAG_OVER | SHOT_FLAG_ENDED;
        for (i = 0; i < RAY_NUM; i++) {
            ray = &work->ray[i];
            ShotRay_Finish(ray->task);
            ray->task = NULL;
        }
    }
    ShotNodes_UpdateSide(slot->req.side, &work->nodes);
    {
        VuVec left;
        VuVec right;
        VuVec ofs;
        VuVec dir;
        ShotRayParam unused; /* takes room on the stack */

        Side_GetNodeMtx(slot->req.side, dir, NODE_SIDE);
        Vec3_Scale(ofs, dir, 1.0f);
        Vec3_Add(left, work->path, ofs);
        Vec3_Scale(ofs, dir, -1.0f);
        Vec3_Add(right, work->path, ofs);
        ShotTwin_UpdateNodes(slot->req.side, &work->rayNodes[0], left);
        ShotTwin_UpdateNodes(slot->req.side, &work->rayNodes[1], right);
    }
    ShotFx_CheckEnd(&work->fx);
    ShotTwin_UpdateFx(slot->req.side, task, &group->fx);
    isShown = ShotFx_IsShown(&group->fx, &work->fx) != 0;
    if (isNext) {
        task->state++;
    }
    if ((slot->def->flags & 1) && (work->flags & FLAG_FIRED)) {
        ShotFx_GrowHit(&group->fx, &work->fx);
        ShotTwin_AddHit(task);
    }
    if (!isAny && !isShown && (work->flags & SHOT_FLAG_FREE)) {
        EftTask_End(task);
        return;
    }
    if (work->flags & SHOT_FLAG_OVER) {
        work->flags |= SHOT_FLAG_FREE;
    }
}

void ShotTwin_PostUpdate(EftTask *task) {
    ShotTwinWork *work = task->work;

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

void ShotTwin_Reset(EftTask *task) {
    EftTask_End(task);
}

void ShotTwin_Draw(EftTask *task) {
}

void ShotTwinSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotTwinSlotWork *group = task->work;

    Shot_Stub(sizeof(ShotTwinSlotWork));
    memset(group, 0, sizeof(ShotTwinSlotWork));
    ShotFx_Load(slot, &group->fx);
    EftTask_MakeGroup(task, 2, sizeof(ShotTwinWork));
}

void ShotTwinSlot_Term(EftTask *task) {
    ShotTwinSlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
}

void ShotTwinSlot_Update(EftTask *task) {
    ShotTwinSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotTwinSlot_Reset(EftTask *task) {
}

s32 ShotTwin_GetNode(s32 side, s32 bits, ShotSlot *slot) {
    return Shot_GetAttrKind(side, bits);
}

s32 ShotTwin_GetEvents(s32 side) {
    s32 bits[6] = { 2, 4, 8, 0x10, 0x20, 0x40 };
    s32 events = 0;
    s32 i;

    for (i = 0; i < 6; i++) {
        if (Shot_TestBits(side, bits[i])) {
            events |= bits[i];
        }
    }
    return events;
}

void ShotTwin_UpdateHit(EftTask *task) {
    ShotTwinWork *work = task->work;
    ShotSlot *slot = work->slot;
    s32 other = Side_GetOther(slot->req.side);
    s32 otherEvents = ShotTwin_GetEvents(other);
    s32 events = ShotTwin_GetEvents(slot->req.side);

    if (!work->isHitShown) {
        VuVec pos;

        Side_GetNodePos(slot->req.side, pos, work->fireNode);
        Vec4_Copy(work->from, pos);
        Vec4_Copy(work->prevPos, work->pos);
        Vec3_Add(work->pos, work->pos, work->move);
        if (otherEvents & 0x40) {
            FlashParam flash = { { 255.0f, 255.0f, 255.0f, 255.0f }, { 0.5f, 0.0f, 1.0f, 0.0f } };
            BurstParam burst;

            ScreenFlash_Add(&flash);
            burst = (BurstParam){ { work->from[0], work->from[1], work->from[2], 1.0f }, slot->req.side, 0x47, 1, 1, 0 };
            burst.kind = 0;
            SeRepeat_Add(&burst);
            burst.kind = 4;
            SeRepeat_Add(&burst);
            burst.kind = 10;
            SeRepeat_Add(&burst);
            burst.kind = 14;
            SeRepeat_Add(&burst);
            burst.kind = 21;
            SeRepeat_Add(&burst);
            work->isHitShown = 1;
        }
    }
    if (events & 8) {
        work->flags |= SHOT_FLAG_OVER;
        task->state = 5;
    }
}

void *ShotTwin_GetCamFile(ShotSlot *slot) {
    void *file = NULL;

    if (slot->file[3] != slot->file[2]) {
        file = BtlScene_GetPackEntry(slot->file, 2);
    }
    return file;
}

void ShotTwin_AddRays(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotTwinWork *work = task->work;
    ShotTwinSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    TwinRay *ray;
    VuVec left;
    VuVec right;
    VuVec ofs;
    VuVec dir;
    ShotRayParam unused; /* takes room on the stack */

    EftAim_GetDir(work->dir, work->path, slot->req.side);
    Side_GetNodeMtx(slot->req.side, dir, NODE_SIDE);
    Vec3_Scale(ofs, dir, 1.0f);
    Vec3_Add(left, work->path, ofs);
    Vec3_Scale(ofs, dir, -1.0f);
    Vec3_Add(right, work->path, ofs);
    ray = ShotTwin_FindRay(work);
    if (ray != NULL) {
        ShotRayParam param = {
            slot, &group->fx, &work->rayNodes[0], left, work->dir, 0, 2, 2, 1, 0.0f, work->size, slot->state->speed
        };

        ray->task = ShotRay_Create(&param);
        ShotRay_SetNoHit(ray->task, 1);
    }
    ray = ShotTwin_FindRay(work);
    if (ray != NULL) {
        ShotRayParam param = {
            slot, &group->fx, &work->rayNodes[1], right, work->dir, 0, 2, 2, 1, 0.0f, work->size, slot->state->speed
        };

        ray->task = ShotRay_Create(&param);
        ShotRay_SetNoHit(ray->task, 1);
    }
}

void ShotTwin_UpdateNodes(s32 side, ShotNodes *nodes, f32 *pos) {
    s32 events = 0;

    if (Shot_TestBits(side, 0x2)) {
        events |= 0x2;
    }
    if (Shot_TestBits(side, 0x4)) {
        events |= 0x4;
    }
    if (Shot_TestBits(side, 0x8)) {
        events |= 0x8;
    }
    if (Shot_TestBits(side, 0x10)) {
        events |= 0x10;
    }
    if (Shot_TestBits(side, 0x20)) {
        events |= 0x20;
    }
    if (Shot_TestBits(side, 0x40)) {
        events |= 0x40;
    }
    if (Shot_TestBits(side, 0x80)) {
        events |= 0x80;
    }
    ShotTwin_FollowNodes(side, nodes, events, pos);
}

/* As ShotNodes_Follow, but the second point is the given one. */
void ShotTwin_FollowNodes(s32 side, ShotNodes *nodes, s32 events, f32 *pos) {
    s32 bits[6] = { 2, 4, 8, 0x10, 0x20, 0x40 };
    s32 i;

    if (events & 0x80) {
        nodes->flags |= NODES_ENDED;
    }
    if (nodes->flags & NODES_ENDED) {
        return;
    }
    for (i = 0; i < 6; i++) {
        if (!ShotNodes_Has(nodes, i * 2)) {
            if (events & bits[i]) {
                nodes->flags |= 1 << (i * 2);
                if (Shot_HasTwoAttrs(side, bits[i])) {
                    nodes->flags |= 1 << (i * 2 + 1);
                    Shot_GetAttrPair(side, bits[i], &nodes->line[i].at[0].node, &nodes->line[i].at[1].node);
                } else {
                    nodes->line[i].at[0].node = Shot_GetAttrKind(side, bits[i]);
                }
            }
        }
        if (i == 1) {
            if (events & 4) {
                nodes->flags |= 4;
                nodes->line[i].at[0].node = NODE_RAY;
            }
            if (nodes->flags & 4) {
                Vec4_Copy(nodes->line[i].at[0].pos.f, pos);
            }
        } else {
            if (ShotNodes_Has(nodes, i * 2)) {
                Side_GetNodePos(side, nodes->line[i].at[0].pos.f, nodes->line[i].at[0].node);
            } else if (nodes->flags & 1) {
                Side_GetNodePos(side, nodes->line[i].at[0].pos.f, nodes->line[0].at[0].node);
            }
            if (ShotNodes_Has(nodes, i * 2 + 1)) {
                Side_GetNodePos(side, nodes->line[i].at[1].pos.f, nodes->line[i].at[1].node);
            } else if (nodes->flags & 1) {
                Side_GetNodePos(side, nodes->line[i].at[1].pos.f, nodes->line[0].at[0].node);
            }
        }
    }
}
