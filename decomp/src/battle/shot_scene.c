#include "common.h"
#include "battle/battle_scene.h"
#include "battle/shot_fx.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/*
 * The attacks that are shown as a scene, with a camera of their own: used by over seventy kinds, some of which have
 * their own steps in here. They do not add a hit themselves.
 */

#define BLUR_STEP 0.1f
#define HIT_DIST 21.49999f /* from the opponent's point (guess) */
#define GROW_STEP 0.05f
#define SIZE_MAX 2.0f

/* From 0x10 on (the lower ones: SHOT_FLAG_*). */
#define FLAG_BLOCKED 0x10
#define FLAG_HAND 0x20
#define FLAG_CAMERA 0x80
#define FLAG_FIRED 0x100
#define FLAG_GROW 0x200
#define FLAG_MOVE 0x400 /* the special movement of the kind has begun */
#define FLAG_AT_OTHER 0x800
#define FLAG_BLUR 0x1000
#define FLAG_RAY 0x2000
#define FLAG_LESS_FX 0x4000 /* some parts of the picture are left out */
#define FLAG_LONG_FLASH 0x8000

typedef struct {
    ShotFxGroup fx;
    u8 hasFx; /* 0x1E80 */
    s32 unk1E84;
} ShotSceneSlotWork; /* 0x1E88 */

typedef struct {
    VuVec unk0;
    VuVec unk10;
    EftTask *task; /* 0x20 */
} ShotRay; /* 0x30 */

typedef struct {
    s32 flags;
    s32 holdNode;
    s32 fireNode;
    s32 handNode;
    s32 step; /* 0x10: of the movement */
    s32 num; /* of the events with a ray */
    s32 time; /* of the camera */
    f32 speed;
    f32 size; /* 0x20 */
    f32 blur; /* 0 to 1 */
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
    ShotNodes rayNodes; /* 0xAB0 */
    s32 rayNum; /* 0xD00: how many were made */
    ShotRay ray; /* 0xD10 */
} ShotSceneWork; /* 0xD40 */

typedef struct {
    f32 color[4];
    f32 unk10[4];
} __attribute__((aligned(16))) FlashParam; /* 0x20 */

typedef union {
    f32 f[4];
    s64 d[2];
} __attribute__((aligned(16))) ParamVec;

typedef struct {
    ParamVec pos;
    s32 side;
    s32 unk14;
    s32 unk18;
    s32 unk1C;
    s32 kind; /* 0x20 */
} BurstParam; /* 0x30 */

typedef struct {
    s32 side;
    s32 unk4;
    f32 unk8;
    f32 unkC;
    f32 unk10;
    f32 unk14;
    ParamVec pos; /* 0x20 */
    ParamVec dir;
} BeamParam; /* 0x40 */

extern VuMtx *gCamera; /* the camera: from the world to the view */

void ShotEvent_TellKeep(s32 side);
s32 DashAura_Command(s32 side, s32 command);
EftTask *ScreenFlash_Add(FlashParam *param);
s32 StageFx_AddCloud(VuPoint *pos, f32 scale, f32 time, s32 way);
s32 StageFx_AddRingsScaled(VuPoint *pos, VuPoint *dir, s32 side, f32 light, f32 sizeRate, f32 stepRate);
void SeRepeat_Add(BurstParam *param);
void *FlatBeam_Create(BeamParam *param);
s32 Side_GetCharaId(s32 side); /* who the fighter is (guess) */
s32 Side_GetAuraBits(s32 side); /* bits about the fighter */
void Side_GetNodeMtx(s32 side, VuMtx out, s32 node);
s32 Side_IsInHitScene(s32 side);
s32 Side_HasBlastHit(s32 side);
s32 Side_GetOther(s32 side); /* the other side */
void Side_PushModel(s32 side, f32 *dir, f32 value);
void FxFade_Start(s32 arg0, s32 arg1, f32 arg2);

ShotRay *ShotScene_GetFreeRay(ShotSceneWork *work);
s32 ShotScene_UpdateRay(EftTask *task);
void ShotScene_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group);
void ShotScene_Fire(EftTask *task);
void ShotScene_UpdateFlash(EftTask *task);
void ShotScene_UpdateBursts(EftTask *task);
void ShotScene_UpdateBlur(EftTask *task);
void ShotScene_UpdateSparks(EftTask *task);
void ShotScene_StartCam(EftTask *task);
void ShotScene_UpdateKind(EftTask *task);
void ShotScene_Init(EftTask *task, void *param);
void ShotScene_Term(EftTask *task);
void ShotScene_Update(EftTask *task);
void ShotScene_PostUpdate(EftTask *task);
void ShotScene_Reset(EftTask *task);
void ShotScene_Draw(EftTask *task);
void ShotSceneSlot_Init(EftTask *task, void *param);
void ShotSceneSlot_Term(EftTask *task);
void ShotSceneSlot_Update(EftTask *task);
void ShotSceneSlot_Reset(EftTask *task);
s32 ShotScene_GetNode(s32 side, s32 bits, ShotSlot *slot);
s32 ShotScene_GetEvents(s32 side);
void ShotScene_Move(EftTask *task, u8 isAtOther);
void ShotScene_MoveTwoSteps(EftTask *task);
void ShotScene_MoveToOther(EftTask *task);
void ShotScene_MoveGrow(EftTask *task);
void *ShotScene_GetCamFile(ShotSlot *slot);

EftClass gShotSceneSlotClass = { ShotSceneSlot_Update, ShotSceneSlot_Init, ShotSceneSlot_Term, NULL, ShotSceneSlot_Reset };
EftClass gShotSceneClass = { ShotScene_Update, ShotScene_Init, ShotScene_Term, ShotScene_PostUpdate, ShotScene_Reset, ShotScene_Draw };

/* The ray, if it is free. */
ShotRay *ShotScene_GetFreeRay(ShotSceneWork *work) {
    ShotRay *ray = &work->ray;

    if (ray->task) {
        return NULL;
    }
    return ray;
}

/* Kind 0x15A only: a ray with the second event. */
s32 ShotScene_UpdateRay(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotSceneWork *work = task->work;
    ShotSceneSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isAlive = 0;
    ShotRay *ray;
    ShotNodes *nodes;
    VuVec pos;
    VuVec dir;

    if (slot->def->kind != 0x15A) {
        return 0;
    }
    if (Shot_TestBits(slot->req.side, 2)) {
        work->num++;
        if (slot->def->kind == 0x15A && work->num < 2) {
            return 0;
        }
        nodes = &work->rayNodes;
        *nodes = work->nodes;
        Vec4_Copy(pos, work->hold);
        Vec4_Copy(dir, work->dir);
        if (slot->def->kind == 0x15A) {
            Side_GetNodePos(2, pos, work->holdNode);
            Vec4_Copy(work->rayNodes.line[0].at[0].pos.f, pos);
        }
        ray = ShotScene_GetFreeRay(work);
        if (ray) {
            ShotRayParam param;

            param = (ShotRayParam){ slot, &group->fx, nodes, pos, dir, work->rayNum, 1, 0, 0, 0.0f, work->size, work->speed };
            ray->task = ShotRay_Create(&param);
            ShotRay_SetNoHit(ray->task, 1);
            work->rayNum++;
            work->flags |= FLAG_RAY;
        }
        ShotEvent_TellKeep(slot->req.side);
    }
    ray = &work->ray;
    if (ShotRay_IsReady(ray->task)) {
        isAlive = 1;
    } else {
        ray->task = NULL;
    }
    return isAlive;
}

void ShotScene_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group) {
    ShotSceneWork *work = task->work;
    ShotSlot *slot = work->slot;
    ShotFxSort *sort;
    s32 what;
    s32 i;
    s32 j;

    for (i = 0; i < SHOT_FX_SORT_NUM; i++) {
        sort = &group->sort[i];
        for (j = 0; j < sort->num; j++) {
            if (slot->def->kind == 0x97 && (work->flags & FLAG_LESS_FX) && sort->part[j].start == 4) {
                continue;
            }
            if ((slot->def->kind == 0x62 || slot->def->kind == 0x98) && (work->flags & FLAG_LESS_FX) &&
                sort->part[j].start == 1) {
                continue;
            }
            what = ShotFx_GetAction(side, group, &work->fx, i, j, work->flags & SHOT_FLAG_OVER,
                                    work->flags & SHOT_FLAG_ENDED);
            if (what) {
                if (slot->def->kind == 0x134) {
                    what |= 0x40;
                }
                ShotFx_UpdatePart(slot, group, &work->fx, &work->nodes, work->pos, work->dir, i, j, work->size, j, what);
            }
        }
    }
}

void ShotScene_Fire(EftTask *task) {
    ShotSceneWork *work = task->work;
    ShotSlot *slot = work->slot;
    s32 other = Side_GetOther(slot->req.side);
    VuVec pos;

    work->fireNode = ShotScene_GetNode(slot->req.side, 4, slot);
    Side_GetNodePos(slot->req.side, work->from, work->fireNode);
    Vec4_Copy(work->path, work->from);
    Vec4_Copy(work->pos, work->path);
    Vec4_Copy(work->prevPos, work->pos);
    switch (slot->def->kind) {
    case 0x84:
    case 0x132:
    case 0x165:
        EftAim_GetDir(work->dir, work->pos, slot->req.side);
        break;
    case 0x97:
        Side_GetNodePos(slot->req.side, work->dir, 0x22);
        Side_GetNodePos(slot->req.side, pos, 0x23);
        Vec3_Sub(work->dir, pos, work->dir);
        work->dir[3] = 1.0f;
        Vec3_Normalize(work->dir, work->dir);
        break;
    case 0xA3:
        Side_GetNodePos(slot->req.side, work->dir, 0x14);
        Side_GetNodePos(slot->req.side, pos, 0x15);
        Vec3_Sub(work->dir, pos, work->dir);
        work->dir[3] = 1.0f;
        Vec3_Normalize(work->dir, work->dir);
        break;
    case 0x134:
        Side_GetNodePos(slot->req.side, work->dir, 0x2E);
        Side_GetNodePos(slot->req.side, pos, NODE_CENTER);
        Vec3_Sub(work->dir, pos, work->dir);
        work->dir[3] = 1.0f;
        Vec3_Normalize(work->dir, work->dir);
        break;
    default:
        Side_GetNodePos(other, pos, NODE_CENTER);
        Vec3_Sub(work->dir, pos, work->pos);
        work->dir[3] = 1.0f;
        Vec3_Normalize(work->dir, work->dir);
        break;
    }
    Vec3_Scale(work->move, work->dir, work->speed);
    work->flags |= FLAG_FIRED;
}

/* A flash of the screen when the opponent is hit. */
void ShotScene_UpdateFlash(EftTask *task) {
    ShotSceneWork *work = task->work;
    ShotSlot *slot = work->slot;
    s32 other = Side_GetOther(slot->req.side);

    if (Shot_TestBits(other, 0x40)) {
        FlashParam flash = { { 255.0f, 255.0f, 255.0f, 255.0f }, { 0.5f, 0.0f, 1.0f, 0.0f } };

        if (work->flags & FLAG_LONG_FLASH) {
            flash.unk10[0] = 1.0f;
            flash.unk10[1] = 0.0f;
            flash.unk10[2] = 0.0f;
        }
        ScreenFlash_Add(&flash);
    }
}

void ShotScene_UpdateBursts(EftTask *task) {
    ShotSceneWork *work = task->work;
    ShotSlot *slot = work->slot;
    s32 other = Side_GetOther(slot->req.side);

    if (slot->def->kind == 0x132) {
        VuMtx view;

        Mtx_InverseRT(view, *gCamera);
        if (Shot_TestBits(other, 0x10)) {
            BurstParam burst;

            burst = (BurstParam){ { { view[3][0], view[3][1], view[3][2], 1.0f } }, slot->req.side, 0, 1, 1, 0 };
            burst.kind = 0x30;
            burst.unk14 = 0x2C;
            SeRepeat_Add(&burst);
        }
    }
    if (Shot_TestBits(other, 0x40)) {
        BurstParam burst;

        burst = (BurstParam){ { { work->from[0], work->from[1], work->from[2], 1.0f } }, slot->req.side, 0x47, 1, 1, 0 };
        burst.kind = 0;
        SeRepeat_Add(&burst);
        burst.kind = 3;
        SeRepeat_Add(&burst);
        burst.kind = 10;
        SeRepeat_Add(&burst);
        burst.kind = 14;
        SeRepeat_Add(&burst);
        if (slot->def->kind == 0x159) {
            burst.unk14 = 0x4A;
        }
        burst.kind = 21;
        SeRepeat_Add(&burst);
    }
}

/* Blurs the picture along the shot. */
void ShotScene_UpdateBlur(EftTask *task) {
    ShotSceneWork *work = task->work;
    ShotSlot *slot = work->slot;
    s32 other = Side_GetOther(slot->req.side);
    f32 blur;

    if (slot->def->flags & 0x200) {
        if (Shot_TestBits(other, 0x10)) {
            VuVec pos;

            work->flags |= FLAG_BLUR;
            Side_GetNodePos(slot->req.side, pos, NODE_FRONT);
            EftAim_GetDir(work->dir, pos, slot->req.side);
        }
        if (Shot_TestBits(other, 0x20)) {
            work->flags &= ~FLAG_BLUR;
            work->blur = 0.0f;
        }
        if (work->flags & FLAG_BLUR) {
            work->blur += BLUR_STEP;
            if (work->blur > 1.0f) {
                work->blur = 1.0f;
            }
        }
    }
    blur = work->blur;
    {
        s32 a = blur * 8.0f;
        s32 b = blur * 32.0f;
        s32 c = blur * 128.0f;

        DashBlur_SetColorMiddle(0, 0x80, 0x80, 0x80, (u8)a);
        DashBlur_SetColorRing(0, 0x80, 0x80, 0x80, (u8)b);
        DashBlur_SetColorEdge(0, 0x80, 0x80, 0x80, (u8)c);
    }
    DashBlur_SetDir(0, work->dir, 0);
}

void ShotScene_UpdateSparks(EftTask *task) {
    ShotSceneWork *work = task->work;
    ShotSlot *slot = work->slot;
    VuVec pos;
    VuVec up = { 0.0f, -1.0f, 0.0f, 1.0f };
    f32 size = 1.0f;
    s32 other = Side_GetOther(slot->req.side);

    if ((slot->def->flags & 0x400) && Shot_TestBits(other, 4)) {
        if (slot->def->kind == 0x122) {
            Side_GetNodePos(slot->req.side, pos, NODE_HAND);
            StageFx_AddCloud(pos, 5.0f, 2.0f, 0);
        } else {
            Side_GetNodePos(other, pos, NODE_CENTER);
            if (slot->def->kind == 0x9A) {
                size = 2.0f;
            }
            StageFx_AddRingsScaled(pos, up, other, 1.0f, size, size);
        }
    }
}

void ShotScene_StartCam(EftTask *task) {
    ShotSceneWork *work = task->work;
    ShotSlot *slot = work->slot;

    if (Side_HasBlastHit(slot->req.side) && ShotScene_GetCamFile(slot)) {
        EftCamArg arg = { (s32)ShotScene_GetCamFile(slot), slot->req.side, slot->def->kind };

        EftCam_Start(&arg);
        work->flags |= FLAG_CAMERA;
    }
}

/* What only some of the kinds do. */
void ShotScene_UpdateKind(EftTask *task) {
    ShotSceneWork *work = task->work;
    ShotSlot *slot = work->slot;
    s32 other = Side_GetOther(slot->req.side);
    ParamVec pos;

    switch (slot->def->kind) {
    case 0x9A:
        if (Shot_TestBits(slot->req.side, 0x10)) {
            DashAura_Command(slot->req.side, 0);
        }
        if (Shot_TestBits(slot->req.side, 0x20)) {
            DashAura_Command(slot->req.side, 1);
        }
        break;
    case 0x124:
        if (Shot_TestBits(slot->req.side, 4)) {
            DashAura_Command(slot->req.side, 0);
        }
        if (Shot_TestBits(other, 4)) {
            DashAura_Command(slot->req.side, 1);
        }
        break;
    case 0x116:
        if (Shot_TestBits(other, 0x10)) {
            FxFade_Start(0, 0, 0.1f);
        }
        if (Shot_TestBits(other, 0x20)) {
            FxFade_Start(0, 1, 0.2f);
        }
        break;
    case 0x133:
        if (Shot_TestBits(slot->req.side, 4)) {
            work->flags |= FLAG_MOVE;
        }
        if (work->flags & FLAG_MOVE) {
            ShotScene_Move(task, 1);
        }
        break;
    case 0x134:
        if (Shot_TestBits(slot->req.side, 2)) {
            work->flags |= FLAG_MOVE;
        }
        if (work->flags & FLAG_MOVE) {
            Side_GetNodePos(slot->req.side, work->dir, 0x2E);
            Side_GetNodePos(slot->req.side, pos.f, NODE_CENTER);
            Vec3_Sub(work->dir, pos.f, work->dir);
            work->dir[3] = 1.0f;
            Vec3_Normalize(work->dir, work->dir);
        }
        break;
    case 0x15C:
        work->flags |= FLAG_LONG_FLASH;
        if (Shot_TestBits(slot->req.side, 0x10)) {
            work->flags |= FLAG_MOVE;
        }
        if (work->flags & FLAG_MOVE) {
            ShotScene_Move(task, 1);
        }
        break;
    case 0x161:
        break;
    case 0x162:
    case 0x163:
        if (Shot_TestBits(slot->req.side, 4)) {
            work->flags |= FLAG_AT_OTHER;
        }
        if (work->flags & FLAG_AT_OTHER) {
            Side_GetNodePos(Side_GetOther(slot->req.side), work->pos, NODE_CENTER);
        } else {
            Side_GetNodePos(slot->req.side, work->pos, NODE_FRONT);
        }
        break;
    }
    switch (slot->def->kind) {
    case 0x9C:
    case 0x9D:
    case 0x163:
        if (Shot_TestBits(slot->req.side, 0x20)) {
            ParamVec dir;
            VuMtx mtx;
            VuVec ofs;
            BeamParam param;

            Side_GetNodeMtx(slot->req.side, mtx, 0x36);
            Vec4_Set(dir.f, -mtx[2][0], -mtx[2][1], -mtx[2][2], 1.0f);
            Vec3_Normalize(dir.f, dir.f);
            Vec4_Set(pos.f, mtx[3][0], mtx[3][1], mtx[3][2], 1.0f);
            Vec3_Scale(ofs, dir.f, 19.2f);
            Vec3_Sub(pos.f, pos.f, ofs);
            param = (BeamParam){ slot->req.side, slot->def->unkC, 0.25f, 1.0f, 64.0f, 1.0f, pos, dir };
            FlatBeam_Create(&param);
        }
        break;
    }
}

void ShotScene_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = EftTask_GetOwner(task);
    ShotSceneWork *work = task->work;
    ShotSceneSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotSceneWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->size = state->size;
    if (slot->def->kind == 0x134) {
        work->speed = 0.0f;
    }
    if (group->hasFx) {
        ShotFx_Init(&group->fx, &work->fx);
    }
    if (Side_GetAuraBits(Side_GetOther(work->slot->req.side)) & 0x80) {
        work->flags |= FLAG_LESS_FX;
    }
}

void ShotScene_Term(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotSceneWork *work = task->work;
    ShotSceneSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (group->hasFx) {
        ShotFx_Term(&group->fx, &work->fx);
    }
    Shot_SetHeldFlagA(slot->req.side);
}

void ShotScene_Update(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotSceneWork *work = task->work;
    ShotSceneSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isNext = 0;
    s32 isShown = 0;
    s32 isAlive;

    if (BtlScene_IsSideStopped(slot->req.side)) {
        return;
    }
    ShotScene_StartCam(task);
    if (work->flags & FLAG_CAMERA) {
        work->time++;
    }
    ShotNodes_Update(slot, &work->nodes);
    switch (task->state) {
    case 0:
        if (Shot_TestBits(slot->req.side, 2)) {
            work->holdNode = ShotScene_GetNode(slot->req.side, 2, slot);
            Side_GetNodePos(slot->req.side, work->hold, work->holdNode);
            EftAim_GetDir(work->dir, work->hold, slot->req.side);
            task->state = 1;
        }
        break;
    case 1:
        isNext = 1;
        break;
    case 2:
        Side_GetNodePos(slot->req.side, work->hold, work->holdNode);
        if (Shot_TestBits(slot->req.side, 0x40)) {
            work->handNode = ShotScene_GetNode(slot->req.side, 0x40, slot);
            Side_GetNodePos(slot->req.side, work->hand, work->handNode);
            work->flags |= FLAG_HAND;
        }
        if (Shot_TestBits(slot->req.side, 4)) {
            ShotScene_Fire(task);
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
        switch (slot->def->kind) {
        case 0x84:
        case 0x165:
            ShotScene_MoveTwoSteps(task);
            break;
        case 0x132:
            ShotScene_MoveToOther(task);
            break;
        case 0x159:
            ShotScene_MoveGrow(task);
            break;
        case 0x15A:
            ShotScene_MoveGrow(task);
            break;
        case 0x161:
            ShotScene_MoveGrow(task);
            break;
        case 0x3E:
        case 0x97:
        case 0x9B:
        case 0x9C:
        case 0x9D:
        case 0x9E:
        case 0xA3:
        case 0xB8:
        case 0x135:
        case 0x156:
        case 0x158:
        case 0x164:
            ShotScene_Move(task, 0);
            break;
        }
        if (Shot_TestBits(slot->req.side, 8)) {
            work->flags |= SHOT_FLAG_OVER | SHOT_FLAG_HIT;
            task->state = 5;
        }
        break;
    case 5:
        isNext = 1;
        break;
    }
    if (Shot_TestBits(slot->req.side, 0x80)) {
        if (!(work->flags & SHOT_FLAG_HIT)) {
            work->flags |= SHOT_FLAG_ENDED;
        }
        work->flags |= SHOT_FLAG_OVER;
    }
    isAlive = ShotScene_UpdateRay(task);
    ShotScene_UpdateKind(task);
    if (group->hasFx) {
        ShotFx_CheckEnd(&work->fx);
        ShotScene_UpdateFx(slot->req.side, task, &group->fx);
        isShown = ShotFx_IsShown(&group->fx, &work->fx) != 0;
    }
    if (Side_IsInHitScene(slot->req.side)) {
        ShotScene_UpdateFlash(task);
        ShotScene_UpdateBursts(task);
        ShotScene_UpdateBlur(task);
        ShotScene_UpdateSparks(task);
    }
    if (isNext) {
        task->state++;
    }
    if (!isAlive && !isShown && (work->flags & SHOT_FLAG_FREE)) {
        EftTask_End(task);
        return;
    }
    if (work->flags & SHOT_FLAG_OVER) {
        if (work->flags & FLAG_CAMERA) {
            EftCam_Stop();
            work->flags &= ~FLAG_CAMERA;
        }
        work->flags |= SHOT_FLAG_FREE;
    }
}

void ShotScene_PostUpdate(EftTask *task) {
    ShotSceneWork *work = task->work;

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

void ShotScene_Reset(EftTask *task) {
    EftTask_End(task);
}

void ShotScene_Draw(EftTask *task) {
}

void ShotSceneSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotSceneSlotWork *group = task->work;

    Shot_Stub(sizeof(ShotSceneSlotWork));
    memset(group, 0, sizeof(ShotSceneSlotWork));
    if (slot->def->flags & 0x4000) {
        group->hasFx = 1;
        ShotFx_Load(slot, &group->fx);
    }
    EftTask_MakeGroup(task, 2, sizeof(ShotSceneWork));
}

void ShotSceneSlot_Term(EftTask *task) {
    ShotSceneSlotWork *group = task->work;

    if (group->hasFx) {
        ShotFx_Unload(&group->fx);
    }
}

void ShotSceneSlot_Update(EftTask *task) {
    ShotSceneSlotWork *group = task->work;

    if (group->hasFx) {
        ShotFx_ResetTex(&group->fx);
    }
}

void ShotSceneSlot_Reset(EftTask *task) {
}

s32 ShotScene_GetNode(s32 side, s32 bits, ShotSlot *slot) {
    return Shot_GetAttrKind(side, bits);
}

s32 ShotScene_GetEvents(s32 side) {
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

/* The shot flies on, or stays at the opponent, until that one is hit. */
void ShotScene_Move(EftTask *task, u8 isAtOther) {
    ShotSceneWork *work = task->work;
    ShotSlot *slot = work->slot;
    s32 other = Side_GetOther(slot->req.side);
    s32 otherEvents = ShotScene_GetEvents(other);
    s32 events = ShotScene_GetEvents(slot->req.side);

    switch (work->step) {
    case 0:
        Side_GetNodePos(slot->req.side, work->from, work->fireNode);
        Vec4_Copy(work->prevPos, work->pos);
        if (!isAtOther) {
            Vec3_Add(work->pos, work->pos, work->move);
        } else {
            Side_GetNodePos(other, work->pos, NODE_CENTER);
        }
        if (otherEvents & 0x40) {
            work->step = 1;
        }
        break;
    }
}

/* The shot flies on, then stays in front of the opponent. */
void ShotScene_MoveTwoSteps(EftTask *task) {
    ShotSceneWork *work = task->work;
    ShotSlot *slot = work->slot;
    s32 other = Side_GetOther(slot->req.side);
    s32 otherEvents = ShotScene_GetEvents(other);
    s32 events = ShotScene_GetEvents(slot->req.side);
    VuVec diff;
    VuVec to;
    VuVec front;

    switch (work->step) {
    case 0:
        Side_GetNodePos(slot->req.side, work->from, work->fireNode);
        Vec4_Copy(work->prevPos, work->pos);
        Vec3_Add(work->pos, work->pos, work->move);
        if (events & 0x10) {
            Side_GetNodePos(other, to, NODE_FRONT);
            Side_GetNodePos(slot->req.side, front, NODE_FRONT);
            Vec3_Sub(diff, front, to);
            Vec3_Normalize(diff, diff);
            Vec3_Scale(diff, diff, HIT_DIST);
            Vec3_Add(to, to, diff);
            Vec4_Copy(work->pos, to);
            work->step = 1;
        }
        break;
    case 1:
        Side_GetNodePos(other, to, NODE_FRONT);
        Side_GetNodePos(slot->req.side, front, NODE_FRONT);
        Vec3_Sub(diff, front, to);
        Vec3_Normalize(diff, diff);
        Vec3_Scale(diff, diff, HIT_DIST);
        Vec3_Add(to, to, diff);
        Vec4_Copy(work->pos, to);
        if (otherEvents & 0x40) {
            work->step = 2;
        }
        break;
    case 2:
        break;
    }
}

/* The shot is at the opponent at once. */
void ShotScene_MoveToOther(EftTask *task) {
    ShotSceneWork *work = task->work;
    ShotSlot *slot = work->slot;
    s32 other = Side_GetOther(slot->req.side);
    s32 otherEvents = ShotScene_GetEvents(other);
    s32 events = ShotScene_GetEvents(slot->req.side);
    VuMtx view;
    VuVec diff;
    VuVec to;
    VuVec front;

    Mtx_InverseRT(view, *gCamera);
    switch (work->step) {
    case 0:
        Side_GetNodePos(slot->req.side, work->from, work->fireNode);
        Vec4_Copy(work->prevPos, work->pos);
        Vec3_Add(work->pos, work->pos, work->move);
        Side_GetNodePos(other, to, NODE_FRONT);
        Side_GetNodePos(slot->req.side, front, NODE_FRONT);
        Vec3_Sub(diff, front, to);
        Vec3_Normalize(diff, diff);
        Vec3_Scale(diff, diff, 0.0f);
        Vec3_Add(to, to, diff);
        Vec4_Copy(work->pos, to);
        break;
    }
}

/* The shot stays in front of the opponent and grows from an event on. */
void ShotScene_MoveGrow(EftTask *task) {
    f32 dist = HIT_DIST;
    ShotSceneWork *work = task->work;
    ShotSlot *slot = work->slot;
    s32 other = Side_GetOther(slot->req.side);
    s32 otherEvents;
    s32 events;
    VuVec diff;
    VuVec to;
    VuVec front;

    if (slot->def->kind == 0x161) {
        dist = 30.0f;
    }
    otherEvents = ShotScene_GetEvents(other);
    events = ShotScene_GetEvents(slot->req.side);
    switch (work->step) {
    case 0:
        Side_GetNodePos(slot->req.side, work->from, work->fireNode);
        Vec4_Copy(work->prevPos, work->pos);
        Vec3_Add(work->pos, work->pos, work->move);
        Side_GetNodePos(other, to, NODE_FRONT);
        Side_GetNodePos(slot->req.side, front, NODE_FRONT);
        Vec3_Sub(diff, front, to);
        Vec3_Normalize(diff, diff);
        Vec3_Scale(diff, diff, dist);
        Vec3_Add(to, to, diff);
        Vec4_Copy(work->pos, to);
        work->step = 1;
        break;
    case 1:
        Side_GetNodePos(other, to, NODE_FRONT);
        Side_GetNodePos(slot->req.side, front, NODE_FRONT);
        Vec3_Sub(diff, front, to);
        Vec3_Normalize(diff, diff);
        Vec3_Scale(diff, diff, dist);
        Vec3_Add(to, to, diff);
        Vec4_Copy(work->pos, to);
        work->step = 1;
        if (events & 0x20) {
            work->flags |= FLAG_GROW;
        }
        if (work->flags & FLAG_GROW) {
            work->size += GROW_STEP;
            if (work->size > SIZE_MAX) {
                work->size = SIZE_MAX;
            }
        }
        if (otherEvents & 0x40) {
            work->step = 2;
        }
        break;
    case 2:
        break;
    }
}

/* The file of the camera; for some kinds it depends on the fighter. */
void *ShotScene_GetCamFile(ShotSlot *slot) {
    void *file = NULL;

    switch (slot->def->kind) {
    case 0x66:
        if (Side_GetCharaId(slot->req.side) == 0xE) {
            file = BtlScene_GetPackEntry(slot->file, 0x4);
        }
        if (Side_GetCharaId(slot->req.side) == 0x18) {
            file = BtlScene_GetPackEntry(slot->file, 0x5);
        }
        if (Side_GetCharaId(slot->req.side) == 0x1D) {
            file = BtlScene_GetPackEntry(slot->file, 0x6);
        }
        if (Side_GetCharaId(slot->req.side) == 0x2D) {
            file = BtlScene_GetPackEntry(slot->file, 0x7);
        }
        if (Side_GetCharaId(slot->req.side) == 0x36) {
            file = BtlScene_GetPackEntry(slot->file, 0x8);
        }
        if (Side_GetCharaId(slot->req.side) == 0x37) {
            file = BtlScene_GetPackEntry(slot->file, 0x9);
        }
        if (Side_GetCharaId(slot->req.side) == 0x38) {
            file = BtlScene_GetPackEntry(slot->file, 0xA);
        }
        if (Side_GetCharaId(slot->req.side) == 0x3B) {
            file = BtlScene_GetPackEntry(slot->file, 0xB);
        }
        if (Side_GetCharaId(slot->req.side) == 0x51) {
            file = BtlScene_GetPackEntry(slot->file, 0xC);
        }
        if (Side_GetCharaId(slot->req.side) == 0x58) {
            file = BtlScene_GetPackEntry(slot->file, 0xD);
        }
        if (Side_GetCharaId(slot->req.side) == 0x5A) {
            file = BtlScene_GetPackEntry(slot->file, 0xE);
        }
        break;
    case 0x67:
        if (Side_GetCharaId(slot->req.side) == 0xD) {
            file = BtlScene_GetPackEntry(slot->file, 0x4);
        }
        if (Side_GetCharaId(slot->req.side) == 0x14) {
            file = BtlScene_GetPackEntry(slot->file, 0x5);
        }
        if (Side_GetCharaId(slot->req.side) == 0x27) {
            file = BtlScene_GetPackEntry(slot->file, 0x6);
        }
        if (Side_GetCharaId(slot->req.side) == 0x52) {
            file = BtlScene_GetPackEntry(slot->file, 0x7);
        }
        break;
    case 0x11A:
        if (Side_GetCharaId(slot->req.side) == 0x7A) {
            file = BtlScene_GetPackEntry(slot->file, 0x4);
        }
        if (Side_GetCharaId(slot->req.side) == 0x7B) {
            file = BtlScene_GetPackEntry(slot->file, 0x5);
        }
        break;
    case 0x11C:
        if (Side_GetCharaId(slot->req.side) == 0x6) {
            file = BtlScene_GetPackEntry(slot->file, 0x4);
        }
        if (Side_GetCharaId(slot->req.side) == 0x76) {
            file = BtlScene_GetPackEntry(slot->file, 0x5);
        }
        break;
    case 0x11D:
        if (Side_GetCharaId(slot->req.side) == 0x32) {
            file = BtlScene_GetPackEntry(slot->file, 0x4);
        }
        if (Side_GetCharaId(slot->req.side) == 0x6E) {
            file = BtlScene_GetPackEntry(slot->file, 0x5);
        }
        break;
    case 0x121:
        if (Side_GetCharaId(slot->req.side) == 0x25) {
            file = BtlScene_GetPackEntry(slot->file, 0x4);
        }
        if (Side_GetCharaId(slot->req.side) == 0x65) {
            file = BtlScene_GetPackEntry(slot->file, 0x5);
        }
        break;
    case 0x122:
        if (Side_GetCharaId(slot->req.side) == 0x34) {
            file = BtlScene_GetPackEntry(slot->file, 0x4);
        }
        if (Side_GetCharaId(slot->req.side) == 0x35) {
            file = BtlScene_GetPackEntry(slot->file, 0x5);
        }
        break;
    case 0x123:
        if (Side_GetCharaId(slot->req.side) == 0x12) {
            file = BtlScene_GetPackEntry(slot->file, 0x4);
        }
        if (Side_GetCharaId(slot->req.side) == 0x4C) {
            file = BtlScene_GetPackEntry(slot->file, 0x5);
        }
        if (Side_GetCharaId(slot->req.side) == 0x4F) {
            file = BtlScene_GetPackEntry(slot->file, 0x6);
        }
        break;
    case 0x128:
        if (Side_GetCharaId(slot->req.side) == 0x1) {
            file = BtlScene_GetPackEntry(slot->file, 0x4);
        }
        if (Side_GetCharaId(slot->req.side) == 0x2) {
            file = BtlScene_GetPackEntry(slot->file, 0x5);
        }
        if (Side_GetCharaId(slot->req.side) == 0x4B) {
            file = BtlScene_GetPackEntry(slot->file, 0x6);
        }
        break;
    case 0x132:
        if (Side_GetCharaId(slot->req.side) == 0x3D) {
            file = BtlScene_GetPackEntry(slot->file, 0x1D);
        }
        if (Side_GetCharaId(slot->req.side) == 0x3F) {
            file = BtlScene_GetPackEntry(slot->file, 0x1E);
        }
        if (Side_GetCharaId(slot->req.side) == 0x57) {
            file = BtlScene_GetPackEntry(slot->file, 0x1F);
        }
        if (Side_GetCharaId(slot->req.side) == 0x73) {
            file = BtlScene_GetPackEntry(slot->file, 0x20);
        }
        break;
    case 0x15A:
        if (Side_GetCharaId(slot->req.side) == 0x30) {
            file = BtlScene_GetPackEntry(slot->file, 0x3B);
        }
        if (Side_GetCharaId(slot->req.side) == 0x35) {
            file = BtlScene_GetPackEntry(slot->file, 0x3C);
        }
        break;
    case 0x15E:
        if (Side_GetCharaId(slot->req.side) == 0x32) {
            file = BtlScene_GetPackEntry(slot->file, 0x18);
        }
        if (Side_GetCharaId(slot->req.side) == 0x6E) {
            file = BtlScene_GetPackEntry(slot->file, 0x19);
        }
        break;
    case 0x166:
        if (Side_GetCharaId(slot->req.side) == 0x3) {
            file = BtlScene_GetPackEntry(slot->file, 0x23);
        }
        if (Side_GetCharaId(slot->req.side) == 0x4B) {
            file = BtlScene_GetPackEntry(slot->file, 0x24);
        }
        break;
    default:
        if (slot->file[3] != slot->file[2]) {
            file = BtlScene_GetPackEntry(slot->file, 2);
        }
        break;
    }
    return file;
}
