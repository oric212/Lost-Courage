#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* Kinds of attacks 0xA7, 0x157, 0x167 and 0x168: up to fourteen beams, one after another. */

#define RAY_NUM 14
#define RAY_TIME 8.0f /* for which a beam is fed, in pictures (guess) */
#define FLY_TIME 6.0f
#define FLY_DIST 80.0f
#define BLUR_STEP 0.1f
#define RAND_FLOAT() ((f32)rand() / 2147483647.0f)

/* From 0x10 on (the lower ones: SHOT_FLAG_*). */
#define FLAG_BLOCKED 0x10
#define FLAG_HAND 0x20
#define FLAG_FIRED 0x80
#define FLAG_CAMERA 0x100
#define FLAG_FOLLOW 0x200 /* kind 0x167: the beams come down on the opponent */
#define FLAG_PLACED 0x400
#define FLAG_BLUR 0x800

#define RAY_HELD 1
#define RAY_FLIES 2
#define RAY_OVER 4

typedef struct {
    ShotFxGroup fx;
    void *camFile; /* 0x1E80 */
    s32 unk1E84;
} ShotBeamsSlotWork; /* 0x1E88 */

typedef struct {
    s32 flags;
    f32 heldTime;
    f32 time;
    f32 height; /* where it hits, from the opponent's middle */
    VuVec pos; /* 0x10 */
    EftTask *task; /* 0x20 */
} ShotRay; /* 0x30 */

typedef struct {
    s32 flags;
    s32 holdNode;
    s32 fireNode;
    s32 handNode;
    s32 unk10[2];
    f32 speed; /* 0x18 */
    f32 size;
    f32 blur; /* 0x20: 0 to 1 */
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
    s32 rayNum; /* 0xAB0 */
    ShotRay ray[RAY_NUM]; /* 0xAC0 */
    f32 time; /* 0xD60 */
} ShotBeamsWork; /* 0xD70 */

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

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

void ShotEvent_TellKeep(s32 side);
void func_00191688(EftTask *ray); /* ends it (guess) */
s32 func_001917B0(EftTask *ray, u8 isHeld, f32 *pos);
s32 func_00191838(EftTask *ray, f32 *dir);
s32 func_00191890(EftTask *ray, u8 isHeld);
s32 func_001918F8(EftTask *ray, s32 arg1);
void func_0019F3B0(f32 *pos, s32 arg1);
void func_0019F8D0(FlashParam *param);
void func_001DBF28(BurstParam *param);
f32 func_00207EE8(s32 side); /* guess: height of the fighter */
void func_00208F18(s32 side, VuMtx out, s32 node);
s32 func_0020A758(s32 side);
s32 func_0020AB90(s32 side);
s32 func_0020B3D0(s32 side); /* the other side */
void func_0020D3B0(s32 side, f32 *dir, f32 value);

void ShotBeams_AddHit(EftTask *task);
void ShotBeams_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group);
void ShotBeams_AddRay(EftTask *task, s32 bits, s32 start, s32 mode, f32 arg5, f32 size, f32 speed, f32 *dir);
void ShotBeams_UpdateRain(EftTask *task);
void ShotBeams_UpdateWide(EftTask *task);
void ShotBeams_UpdateFlat(EftTask *task);
void ShotBeams_UpdatePoint(EftTask *task);
s32 ShotBeams_UpdateRays(EftTask *task);
void ShotBeams_UpdateBlur(EftTask *task);
void ShotBeams_Init(EftTask *task, void *param);
void ShotBeams_Term(EftTask *task);
void ShotBeams_Update(EftTask *task);
void ShotBeams_PostUpdate(EftTask *task);
void ShotBeams_Reset(EftTask *task);
void ShotBeams_Draw(EftTask *task);
void ShotBeamsSlot_Init(EftTask *task, void *param);
void ShotBeamsSlot_Term(EftTask *task);
void ShotBeamsSlot_Update(EftTask *task);
void ShotBeamsSlot_Reset(EftTask *task);

EftClass gShotBeamsSlotClass = { ShotBeamsSlot_Update, ShotBeamsSlot_Init, ShotBeamsSlot_Term, NULL, ShotBeamsSlot_Reset };
EftClass gShotBeamsClass = { ShotBeams_Update, ShotBeams_Init, ShotBeams_Term, ShotBeams_PostUpdate, ShotBeams_Reset, ShotBeams_Draw };

void ShotBeams_AddHit(EftTask *task) {
    ShotBeamsWork *work = task->work;
    Effect *effect = EftHit_GetNew();
    f32 radius = work->size * ShotFx_GetHitScale(&work->fx);

    *(EffectPath *)effect->unk10 = *(EffectPath *)work->path;
    effect->task = task;
    effect->data = (EffectData *)work->slot;
    switch (work->slot->def->shape) {
    case 1: {
        ColCapsule *cur = EftHitArena_AllocBeam();
        ColCapsule *prev = EftHitArena_AllocBeam();

        func_00295988(cur, work->from, work->pos, radius);
        func_00295988(prev, work->from, work->prevPos, radius);
        EftHit_SetShapeBeams(effect, cur, prev);
        break;
    }
    case 0: {
        ColSphere *cur = EftHitArena_AllocSphere();
        ColSphere *prev = EftHitArena_AllocSphere();

        func_00295D70(cur, work->pos, radius);
        func_00295D70(prev, work->prevPos, radius);
        EftHit_SetShapeSpheres(effect, cur, prev);
        break;
    }
    default: {
        ColCapsule *cur = EftHitArena_AllocBeam();
        ColCapsule *prev = EftHitArena_AllocBeam();

        func_00295988(cur, work->from, work->pos, radius);
        func_00295988(prev, work->from, work->prevPos, radius);
        EftHit_SetShapeBeams(effect, cur, prev);
        break;
    }
    }
    EftHit_Add(effect);
}

void ShotBeams_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group) {
    ShotBeamsWork *work = task->work;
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
            if (slot->def->kind == 0x157 && sort->part[j].start == 4 &&
                (sort->part[j].kind == 2 || sort->part[j].kind == 4)) {
                continue;
            }
            if (slot->def->kind == 0x168 && sort->part[j].start == 1 &&
                (sort->part[j].kind == 2 || sort->part[j].kind == 3)) {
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

/* One more beam; `dir` 0: to the opponent. */
void ShotBeams_AddRay(EftTask *task, s32 bits, s32 start, s32 mode, f32 arg5, f32 size, f32 speed, f32 *dir) {
    EftTask *owner = func_001F3758(task);
    ShotBeamsWork *work = task->work;
    ShotBeamsSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 other = func_0020B3D0(slot->req.side);
    ShotRay *ray = &work->ray[work->rayNum];
    VuVec front;
    VuVec center;
    VuVec from;
    VuVec rayDir;
    ShotRayParam param;

    func_00208DE8(slot->req.side, from, Shot_GetAttrKind(slot->req.side, bits));
    if (dir) {
        Vec4_Copy(rayDir, work->dir);
    } else {
        func_00208DE8(slot->req.side, front, NODE_FRONT);
        func_00208DE8(other, center, NODE_CENTER);
        Vec3_Sub(rayDir, center, front);
        if (slot->def->kind == 0xA7) {
            rayDir[1] = 0.0f;
        }
        Vec3_Normalize(rayDir, rayDir);
        rayDir[3] = 1.0f;
    }
    param = (ShotRayParam){ slot, &group->fx, &work->nodes, from, rayDir, work->rayNum, RAY_NUM, start, mode, arg5, size, speed };
    ray->task = func_00191600(&param);
    func_001918F8(ray->task, 1);
    work->rayNum++;
}

/* Kind 0x167: the beams stop in the air, then all come down on the opponent. */
void ShotBeams_UpdateRain(EftTask *task) {
    ShotBeamsWork *work = task->work;
    ShotSlot *slot = work->slot;
    s32 other = func_0020B3D0(slot->req.side);
    ShotRay *ray;
    VuVec pos;
    VuVec front;
    VuVec center;
    VuVec dir;
    s32 i;

    if (Shot_TestBits(slot->req.side, 4)) {
        ShotBeams_AddRay(task, 4, 2, 1, 0.0f, work->size, work->speed, NULL);
    }
    for (i = 0; i < RAY_NUM; i++) {
        ray = &work->ray[i];
        if (ray->task && !(ray->flags & RAY_HELD)) {
            if (ray->heldTime >= RAY_TIME) {
                func_00191890(ray->task, 1);
                ray->flags |= RAY_HELD;
            } else {
                ray->heldTime += 1.0f;
            }
        }
    }
    if (!(work->flags & FLAG_FOLLOW)) {
        if (Shot_TestBits(slot->req.side, 0x40)) {
            work->flags |= FLAG_FOLLOW;
        }
        return;
    }
    func_00208DE8(slot->req.side, front, NODE_FRONT);
    func_00208DE8(other, center, NODE_CENTER);
    for (i = 0; i < RAY_NUM; i++) {
        ray = &work->ray[i];
        if ((ray->flags & RAY_FLIES) ? !(ray->flags & RAY_OVER) : 0) {
            if (ray->time >= FLY_TIME) {
                func_00191688(ray->task);
                Vec4_Copy(pos, center);
                pos[1] += ray->height;
                if (!(i & 1)) {
                    func_0019F3B0(pos, slot->def->unkC);
                }
                ray->flags |= RAY_OVER;
            } else {
                Vec4_Copy(pos, center);
                pos[1] += ray->height;
                Vec3_Sub(pos, pos, ray->pos);
                Vec3_ScaleAdd(pos, pos, ray->time / FLY_TIME, ray->pos);
                func_001917B0(ray->task, 1, pos);
            }
            ray->time += 1.0f;
        }
    }
    if (work->rayNum < RAY_NUM) {
        f32 scale;

        ray = &work->ray[work->rayNum];
        scale = func_00207EE8(other) / 19.35f;
        ray->height = (RAND_FLOAT() - RAND_FLOAT()) * scale * 10.0f;
        ray->flags |= RAY_FLIES;
        work->rayNum++;
    }
    if (!(work->flags & FLAG_PLACED)) {
        if (Shot_TestBits(slot->req.side, 0x40)) {
            work->rayNum = 0;
            Vec4_Copy(pos, front);
            pos[1] = center[1];
            Vec3_Sub(dir, center, pos);
            Vec3_Normalize(dir, dir);
            center[1] += ray->height;
            for (i = 0; i < RAY_NUM; i++) {
                ShotRay *cur = &work->ray[i];

                func_00191838(cur->task, dir);
                func_00191890(cur->task, 0);
                Vec3_Scale(pos, dir, FLY_DIST);
                Vec3_Sub(pos, center, pos);
                pos[3] = 1.0f;
                func_001917B0(cur->task, 1, pos);
                Vec4_Copy(cur->pos, pos);
            }
            work->flags |= FLAG_PLACED;
        }
        work->time += 1.0f;
    }
}

/* Kind 0x168. */
void ShotBeams_UpdateWide(EftTask *task) {
    ShotBeamsWork *work = task->work;
    ShotSlot *slot = work->slot;
    s32 i;

    if (Shot_TestBits(slot->req.side, 0x40)) {
        if (Shot_TestBits(slot->req.side, 4)) {
            ShotBeams_AddRay(task, 4, 2, 1, 0.0f, work->size * 1.2f, work->speed * 0.8f, NULL);
        }
    } else if (Shot_TestBits(slot->req.side, 4)) {
        ShotBeams_AddRay(task, 4, 2, 1, 0.0f, work->size, work->speed, NULL);
    }
    for (i = 0; i < RAY_NUM; i++) {
        ShotRay *ray = &work->ray[i];

        if (ray->task && !(ray->flags & RAY_OVER)) {
            if (ray->time >= RAY_TIME) {
                ray->flags |= RAY_OVER;
                func_00191688(ray->task);
            } else {
                ray->time += 1.0f;
            }
        }
    }
}

/* Kind 0xA7. */
void ShotBeams_UpdateFlat(EftTask *task) {
    ShotBeamsWork *work = task->work;
    s32 i;

    if (Shot_TestBits(work->slot->req.side, 4)) {
        ShotBeams_AddRay(task, 4, 2, 1, 1.0f, work->size, work->speed, NULL);
    }
    for (i = 0; i < RAY_NUM; i++) {
        ShotRay *ray = &work->ray[i];

        if (ray->task && !(ray->flags & RAY_OVER)) {
            if (ray->time >= RAY_TIME) {
                ray->flags |= RAY_OVER;
                func_00191688(ray->task);
            } else {
                ray->time += 1.0f;
            }
        }
    }
}

/* Kind 0x157: the beams go where the fighter's hand points. */
void ShotBeams_UpdatePoint(EftTask *task) {
    ShotBeamsWork *work = task->work;
    ShotSlot *slot = work->slot;
    s32 bits = 4;
    s32 start = 2;
    s32 mode = 1;
    s32 isFired = 0;
    s32 i;

    if (Shot_TestBits(slot->req.side, 4)) {
        isFired = 1;
    }
    if (Shot_TestBits(slot->req.side, 0x10)) {
        isFired = 1;
        bits = 0x10;
        start = 4;
        mode = 4;
    }
    if (isFired) {
        VuMtx mtx;

        func_00208F18(slot->req.side, mtx, 0x36);
        Vec4_Set(work->dir, -mtx[2][0], -mtx[2][1], -mtx[2][2], 1.0f);
        Vec3_Normalize(work->dir, work->dir);
        ShotBeams_AddRay(task, bits, start, mode, 1.0f, work->size, work->speed, work->dir);
    }
    for (i = 0; i < RAY_NUM; i++) {
        ShotRay *ray = &work->ray[i];

        if (ray->task && !(ray->flags & RAY_OVER)) {
            if (ray->time >= RAY_TIME) {
                ray->flags |= RAY_OVER;
                func_00191688(ray->task);
            } else {
                ray->time += 1.0f;
            }
        }
    }
}

s32 ShotBeams_UpdateRays(EftTask *task) {
    ShotBeamsWork *work = task->work;
    s32 isAlive = 0;
    s32 i;

    switch (work->slot->def->kind) {
    case 0xA7:
        ShotBeams_UpdateFlat(task);
        break;
    case 0x157:
        ShotBeams_UpdatePoint(task);
        break;
    case 0x167:
        ShotBeams_UpdateRain(task);
        break;
    case 0x168:
        ShotBeams_UpdateWide(task);
        break;
    }
    for (i = 0; i < RAY_NUM; i++) {
        ShotRay *ray = &work->ray[i];

        if (func_00191728(ray->task)) {
            isAlive = 1;
        } else {
            ray->task = NULL;
        }
    }
    return isAlive;
}

/* Blurs the picture along the shot. */
void ShotBeams_UpdateBlur(EftTask *task) {
    ShotBeamsWork *work = task->work;
    ShotSlot *slot = work->slot;
    s32 other = func_0020B3D0(slot->req.side);
    f32 blur;

    if (slot->def->flags & 0x200) {
        if (Shot_TestBits(other, 0x10)) {
            VuVec pos;

            work->flags |= FLAG_BLUR;
            func_00208DE8(slot->req.side, pos, NODE_FRONT);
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

        func_002837C0(0, 0x80, 0x80, 0x80, (u8)a);
        func_00283800(0, 0x80, 0x80, 0x80, (u8)b);
        func_00283840(0, 0x80, 0x80, 0x80, (u8)c);
    }
    func_00283770(0, work->dir, 0);
}

void ShotBeams_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = func_001F3758(task);
    ShotBeamsWork *work = task->work;
    ShotBeamsSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotBeamsWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->size = state->size;
    ShotFx_Init(&group->fx, &work->fx);
}

void ShotBeams_Term(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotBeamsWork *work = task->work;
    ShotBeamsSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotFx_Term(&group->fx, &work->fx);
    Shot_SetHeldFlagA(slot->req.side);
}

void ShotBeams_Update(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotBeamsWork *work = task->work;
    ShotBeamsSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isNext = 0;
    s32 isAlive;
    s32 isShown;
    VuVec pos;

    if (func_001264F0(slot->req.side)) {
        return;
    }
    if (func_0020AB90(slot->req.side) && !(work->flags & FLAG_CAMERA)) {
        EftCamArg arg = { (s32)group->camFile, slot->req.side, slot->def->kind };

        EftCam_Start(&arg);
        work->flags |= FLAG_CAMERA;
    }
    switch (task->state) {
    case 0:
        if (Shot_TestBits(slot->req.side, 2)) {
            work->holdNode = work->nodes.line[0].at[0].node;
            func_00208DE8(slot->req.side, pos, work->holdNode);
            Vec4_Copy(work->hold, pos);
            EftAim_GetDir(work->dir, work->hold, slot->req.side);
            task->state = 1;
        }
        break;
    case 1:
        isNext = 1;
        break;
    case 2:
        func_00208DE8(slot->req.side, pos, work->holdNode);
        Vec4_Copy(work->hold, pos);
        if (Shot_TestBits(slot->req.side, 0x40)) {
            work->handNode = work->nodes.line[5].at[0].node;
            func_00208DE8(slot->req.side, pos, work->handNode);
            Vec4_Copy(work->hand, pos);
            work->flags |= FLAG_HAND;
        }
        if (Shot_TestBits(slot->req.side, 4)) {
            work->fireNode = work->nodes.line[1].at[0].node;
            func_00208DE8(slot->req.side, pos, work->fireNode);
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
            func_0020D3B0(slot->req.side, push, 4.0f);
        }
        func_00208DE8(slot->req.side, pos, work->fireNode);
        Vec4_Copy(work->from, pos);
        Vec4_Copy(work->prevPos, work->pos);
        if (Shot_TestBits(func_0020B3D0(slot->req.side), 0x40)) {
            FlashParam flash = { { 255.0f, 255.0f, 255.0f, 255.0f }, { 0.5f, 0.0f, 1.0f, 0.0f } };
            BurstParam burst;

            func_0019F8D0(&flash);
            burst = (BurstParam){ { { work->from[0], work->from[1], work->from[2], 1.0f } }, slot->req.side, 0x47, 1, 1, 0 };
            burst.kind = 0;
            func_001DBF28(&burst);
            burst.kind = 3;
            func_001DBF28(&burst);
            burst.kind = 10;
            func_001DBF28(&burst);
            burst.kind = 14;
            func_001DBF28(&burst);
            burst.kind = 21;
            func_001DBF28(&burst);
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
    isAlive = ShotBeams_UpdateRays(task);
    if (Shot_TestBits(slot->req.side, 0x80)) {
        if (!(work->flags & SHOT_FLAG_HIT)) {
            work->flags |= SHOT_FLAG_ENDED;
        }
        work->flags |= SHOT_FLAG_OVER;
    }
    ShotNodes_UpdateSide(slot->req.side, &work->nodes);
    ShotFx_CheckEnd(&work->fx);
    ShotBeams_UpdateFx(slot->req.side, task, &group->fx);
    isShown = ShotFx_IsShown(&group->fx, &work->fx) != 0;
    if (func_0020A758(slot->req.side)) {
        ShotBeams_UpdateBlur(task);
    }
    if (isNext) {
        task->state++;
    }
    if ((slot->def->flags & 1) && (work->flags & FLAG_FIRED)) {
        ShotFx_GrowHit(&group->fx, &work->fx);
    }
    if (!isAlive && !isShown && (work->flags & SHOT_FLAG_FREE)) {
        func_001F3638(task);
        return;
    }
    if (work->flags & SHOT_FLAG_OVER) {
        if (work->flags & FLAG_CAMERA) {
            EftCam_Stop();
        }
        work->flags |= SHOT_FLAG_FREE;
    }
}

void ShotBeams_PostUpdate(EftTask *task) {
    ShotBeamsWork *work = task->work;

    if (func_001264F0(work->slot->req.side)) {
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

void ShotBeams_Reset(EftTask *task) {
    func_001F3638(task);
}

void ShotBeams_Draw(EftTask *task) {
}

void ShotBeamsSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotBeamsSlotWork *group = task->work;

    Shot_Stub(sizeof(ShotBeamsSlotWork));
    memset(group, 0, sizeof(ShotBeamsSlotWork));
    ShotFx_Load(slot, &group->fx);
    group->camFile = BtlScene_GetPackEntry(slot->file, 2);
    func_001F3048(task, 2, sizeof(ShotBeamsWork));
}

void ShotBeamsSlot_Term(EftTask *task) {
    ShotBeamsSlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
}

void ShotBeamsSlot_Update(EftTask *task) {
    ShotBeamsSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotBeamsSlot_Reset(EftTask *task) {
}
