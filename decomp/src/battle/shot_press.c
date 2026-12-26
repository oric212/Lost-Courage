#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "gfx/collision.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/* A long finishing attack: the shot flies to the opponent and presses against them, with rings of particles. */

#define RAND_FLOAT() ((f32)rand() / 2147483647.0f)

#define NODE_START_A 0x14
#define NODE_START_B 0x30
#define NODE_FACING 0x31 /* guess */
#define DIST 70.0f /* from the fighter and from the opponent */
#define PARTICLE_NUM 30

/* Pictures of the flight. */
#define TIME_REACHED 0x136
#define TIME_GROW 0x168
#define TIME_RISE_END 0x17C
#define TIME_GROW_END 0x1D6
#define TIME_SHAKE 0x5C8

#define FLAG_BLOCKED 0x10
#define FLAG_HAND 0x20
#define FLAG_CAMERA 0x80
#define FLAG_FIRED 0x100

typedef struct {
    ShotFxGroup fx;
} ShotPressSlotWork; /* 0x1E80 */

typedef struct {
    s32 flags;
    s32 holdNode;
    s32 fireNode;
    s32 handNode;
    s32 step; /* 0x10: 0: flies, 1: at the opponent */
    s32 time; /* since it was fired */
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
} ShotPressWork; /* 0xAA0 */

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

void StageFx_AddSwirl(f32 *pos, f32 arg1, s32 arg2, f32 arg3, f32 arg4);
void StageFx_AddFastSwirl(f32 *pos, f32 arg1, f32 arg2, f32 arg3, f32 arg4, s32 arg5);
void StageFx_SetColor(f32 *color);
#ifdef BT2_PC
/* Its own order: a PC passes the later arguments in one row, the PS2 numbers and floats apart. */
void StageFx_AddB(s32 arg0, f32 *pos, f32 *dir, f32 *colorA, f32 *colorB, f32 speed, f32 arg6, f32 sizeA, f32 sizeB,
                  f32 arg9, f32 angle, f32 turn, f32 arg12, s32 arg17, s32 arg18, s32 arg19, f32 arg13, f32 arg14,
                  f32 arg15, f32 arg16);
#define StageFx_AddB(a, pos, dir, from, to, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p) \
    StageFx_AddB(a, pos, dir, from, to, b, c, d, e, f, g, h, i, n, o, p, j, k, l, m)
#else
void StageFx_AddB(s32 arg0, f32 *pos, f32 *dir, f32 *colorA, f32 *colorB, f32 speed, f32 arg6, f32 sizeA, f32 sizeB,
                   f32 arg9, f32 angle, f32 turn, f32 arg12, f32 arg13, f32 arg14, f32 arg15, f32 arg16, s32 arg17,
                   s32 arg18, s32 arg19); /* a particle */
#endif
s32 EftDemo_GetTarget(s32 side); /* the target */
void Side_GetShakenPos(s32 side, f32 *pos);
void Side_GetNodeMtx(s32 side, VuMtx mtx, s32 node);

s32 ShotPress_GetNode(s32 side, s32 bits, ShotSlot *slot);
void ShotPress_Fly(EftTask *task);
void ShotPress_AddRing(EftTask *task, f32 *pos, f32 scale, f32 radius, f32 rise, f32 speed, f32 alpha);
void ShotPress_Init(EftTask *task, void *param);
void ShotPress_Term(EftTask *task);
void ShotPress_Update(EftTask *task);
void ShotPress_PostUpdate(EftTask *task);
void ShotPress_Reset(EftTask *task);
void ShotPress_Draw(EftTask *task);
void ShotPressSlot_Init(EftTask *task, void *param);
void ShotPressSlot_Term(EftTask *task);
void ShotPressSlot_Update(EftTask *task);
void ShotPressSlot_Reset(EftTask *task);

EftClass gShotPressSlotClass = { ShotPressSlot_Update, ShotPressSlot_Init, ShotPressSlot_Term, NULL, ShotPressSlot_Reset };
EftClass gShotPressClass = { ShotPress_Update, ShotPress_Init, ShotPress_Term, ShotPress_PostUpdate, ShotPress_Reset, ShotPress_Draw };

/* Not called. */
void ShotPress_AddHit(EftTask *task) {
    ShotPressWork *work = task->work;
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

void ShotPress_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group) {
    ShotPressWork *work = task->work;
    ShotSlot *slot = work->slot;
    ShotFxSort *sort;
    s32 what;
    s32 i;
    s32 j;

    for (i = 0; i < SHOT_FX_SORT_NUM; i++) {
        sort = &group->sort[i];
        for (j = 0; j < sort->num; j++) {
            what = ShotFx_GetAction(side, group, &work->fx, i, j, work->flags & SHOT_FLAG_OVER,
                                 work->flags & SHOT_FLAG_ENDED);
            if (what) {
                ShotFx_UpdatePart(slot, group, &work->fx, &work->nodes, work->pos, work->dir, i, j, work->size, j, what);
            }
        }
    }
}

void ShotPress_Fire(EftTask *task) {
    ShotPressWork *work = task->work;
    ShotSlot *slot = work->slot;
    VuVec start;
    VuVec end;
    VuVec dir;
    VuMtx mtx;

    work->fireNode = ShotPress_GetNode(slot->req.side, 4, slot);
    Side_GetNodePos(slot->req.side, work->from, work->fireNode);
    Side_GetNodePos(slot->req.side, start, NODE_START_A);
    Side_GetNodePos(slot->req.side, end, NODE_START_B);
    sceVu0SubVector(dir, end, start);
    sceVu0Normalize(dir, dir);
    dir[3] = 1.0f;
    Side_GetNodeMtx(slot->req.side, mtx, NODE_FACING);
    dir[0] = -mtx[2][0];
    dir[1] = -0.4f - mtx[2][1];
    dir[2] = -mtx[2][2];
    dir[3] = 1.0f;
    sceVu0CopyVector(work->dir, dir);
    dir[0] *= DIST;
    dir[1] *= DIST;
    dir[2] *= DIST;
    work->from[0] = end[0] + dir[0];
    work->from[1] = end[1] + dir[1];
    work->from[2] = end[2] + dir[2];
    Vec4_Copy(work->path, work->from);
    Vec4_Copy(work->pos, work->path);
    Vec4_Copy(work->prevPos, work->pos);
    Vec3_Scale(work->move, work->dir, work->speed);
    work->flags |= FLAG_FIRED;
}

void ShotPress_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = EftTask_GetOwner(task);
    ShotPressWork *work = task->work;
    ShotPressSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotPressWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->size = state->size;
    ShotFx_Init(&group->fx, &work->fx);
}

void ShotPress_Term(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotPressWork *work = task->work;
    ShotPressSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotFx_Term(&group->fx, &work->fx);
    Shot_SetHeldFlagA(slot->req.side);
    if (work->flags & FLAG_CAMERA) {
        EftCam_Stop();
    }
}

void ShotPress_Update(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotPressWork *work = task->work;
    ShotPressSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isNext = 0;
    s32 isShown;
    VuVec pos;

    if (BtlScene_IsSideStopped(slot->req.side)) {
        return;
    }
    ShotNodes_Update(slot, &work->nodes);
    if (work->nodes.flags & 1) {
        Side_GetNodePos(slot->req.side, pos, NODE_CENTER);
        work->nodes.line[0].at[0].pos.f[0] = pos[0];
        work->nodes.line[0].at[0].pos.f[1] = pos[1] - 50.0f;
        work->nodes.line[0].at[0].pos.f[2] = pos[2];
    }
    switch (task->state) {
    case 0:
        if (Shot_TestBits(slot->req.side, 2)) {
            work->holdNode = ShotPress_GetNode(slot->req.side, 2, slot);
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
            work->handNode = ShotPress_GetNode(slot->req.side, 0x40, slot);
            Side_GetNodePos(slot->req.side, pos, work->handNode);
            Vec4_Copy(work->hand, pos);
            work->flags |= FLAG_HAND;
        }
        if (Shot_TestBits(slot->req.side, 4)) {
            ShotPress_Fire(task);
            task->state = 3;
        }
        break;
    case 3:
        isNext = 1;
        break;
    case 4:
        ShotPress_Fly(task);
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
    ShotFx_CheckEnd(&work->fx);
    ShotPress_UpdateFx(slot->req.side, task, &group->fx);
    isShown = ShotFx_IsShown(&group->fx, &work->fx) != 0;
    if (isNext) {
        task->state++;
    }
    if ((slot->def->flags & 1) && (work->flags & FLAG_FIRED)) {
        ShotFx_GrowHit(&group->fx, &work->fx);
    }
    if (!isShown && (work->flags & SHOT_FLAG_FREE)) {
        EftTask_End(task);
        return;
    }
    if (work->flags & SHOT_FLAG_OVER) {
        work->flags |= SHOT_FLAG_FREE;
    }
}

void ShotPress_PostUpdate(EftTask *task) {
    ShotPressWork *work = task->work;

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

void ShotPress_Reset(EftTask *task) {
    EftTask_End(task);
}

void ShotPress_Draw(EftTask *task) {
}

void ShotPressSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotPressSlotWork *group = task->work;

    Shot_Stub(sizeof(ShotPressSlotWork));
    memset(group, 0, sizeof(ShotPressSlotWork));
    ShotFx_Load(slot, &group->fx);
    EftTask_MakeGroup(task, 1, sizeof(ShotPressWork));
}

void ShotPressSlot_Term(EftTask *task) {
    ShotPressSlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
}

void ShotPressSlot_Update(EftTask *task) {
    ShotPressSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotPressSlot_Reset(EftTask *task) {
}

s32 ShotPress_GetNode(s32 side, s32 bits, ShotSlot *slot) {
    return Shot_GetAttrKind(side, bits);
}

/* One picture after it was fired: the way to the opponent, and what is seen around it. */
void ShotPress_Fly(EftTask *task) {
    ShotPressWork *work = task->work;
    ShotSlot *slot = work->slot;
    VuVec pos;
    VuVec ringPos;
    VuVec target;
    VuVec color = { 120.0f, 133.0f, 130.0f, 128.0f };
    VuVec dir;
    VuVec at;
    VuVec own;
    s32 other = EftDemo_GetTarget(slot->req.side);

    work->time++;
    Side_GetShakenPos(other, target);
    pos[0] = work->pos[0];
    pos[1] = target[1] - 10.0f;
    pos[2] = work->pos[2];
    pos[3] = 1.0f;
    StageFx_SetColor(color);
    if (work->time >= 0 && work->time < TIME_RISE_END && work->time % 4 == 0) {
        f32 a;
        f32 b;

        ShotPress_AddRing(task, pos, 6.0f, 50.0f, 0.5f, 1.0f, 1.0f);
        a = RAND_FLOAT() + 3.0f;
        b = RAND_FLOAT() * 8.0f + 12.0f;
        StageFx_AddSwirl(pos, 2.0f, 8, a, b);
    }
    if (work->time >= TIME_GROW && work->time < TIME_GROW_END) {
        if (work->time % 4 == 0) {
            f32 a = RAND_FLOAT() + 8.0f;
            f32 b = RAND_FLOAT() * 6.0f + 10.0f;

            StageFx_AddSwirl(pos, 2.6f, 8, a, b);
        }
        pos[1] -= 5.0f;
        if (work->time % 2 == 0) {
            ShotPress_AddRing(task, pos, 4.0f, 60.0f, 0.5f, 1.0f, 0.8f);
        }
        ShotPress_AddRing(task, pos, 6.5f, 85.0f, 1.0f, 1.0f, 0.6f);
    }
    if (work->time >= TIME_SHAKE && work->time % 4 == 0) {
        f32 a;
        f32 b;

        Vec4_Copy(ringPos, pos);
        ringPos[1] -= 25.0f;
        a = RAND_FLOAT() + 20.0f;
        b = RAND_FLOAT() * 8.0f + 25.0f;
        StageFx_AddFastSwirl(ringPos, 2.5f, a, b, 2.0f, 0x20);
        ShotPress_AddRing(task, ringPos, 20.0f, 140.0f, 0.5f, 2.0f, 1.0f);
    }
    switch (work->step) {
    case 0:
        Vec4_Copy(work->prevPos, work->pos);
        Vec3_Add(work->pos, work->pos, work->move);
        if (work->time >= TIME_REACHED) {
            Side_GetNodePos(other, at, NODE_FRONT);
            Side_GetNodePos(slot->req.side, own, NODE_FRONT);
            Vec3_Sub(dir, own, at);
            Vec3_Normalize(dir, dir);
            Vec3_Scale(dir, dir, DIST);
            Vec3_Add(at, at, dir);
            Vec4_Copy(work->pos, at);
            work->step = 1;
        }
        break;
    case 1:
        Side_GetNodePos(other, at, NODE_FRONT);
        Side_GetNodePos(slot->req.side, own, NODE_FRONT);
        Vec3_Sub(dir, own, at);
        Vec3_Normalize(dir, dir);
        Vec3_Scale(dir, dir, DIST);
        Vec3_Add(at, at, dir);
        Vec4_Copy(work->pos, at);
        if (work->time == TIME_SHAKE - 1) {
            Vec4_Copy(work->path, work->pos);
        }
        if (work->time >= TIME_SHAKE) {
            work->pos[0] = work->path[0] + (RAND_FLOAT() - 0.5f);
            work->pos[1] = work->path[1] - 30.0f;
            work->pos[2] = work->path[2] + (RAND_FLOAT() - 0.5f);
        }
        break;
    case 2:
        break;
    }
}

/* Particles that leave a circle around a point. */
void ShotPress_AddRing(EftTask *task, f32 *pos, f32 scale, f32 radius, f32 rise, f32 speed, f32 alpha) {
    VuVec at;
    VuVec dir;
    VuVec up = { 0.0f, -1.0f, 0.0f, 1.0f };
    VuVec colorA = { 128.0f, 128.0f, 128.0f, 0.0f };
    VuVec colorB = { 128.0f, 128.0f, 128.0f, 90.0f };
    f32 angle = 0.0f;
    f32 start = 0.0f;
    f32 step = 0.20943949f; /* 2 pi / PARTICLE_NUM */
    s32 i;

    colorB[3] *= alpha;
    for (i = 0; i < PARTICLE_NUM; i++) {
        f32 curSpeed;
        f32 sizeA;
        f32 sizeB;
        f32 fade;
        f32 turn;

        at[0] = pos[0] + sinf(angle) * radius;
        at[1] = pos[1];
        at[2] = pos[2] + cosf(angle) * radius;
        at[3] = 1.0f;
        at[0] += RAND_FLOAT() * 10.0f - 5.0f;
        at[1] += RAND_FLOAT() * 10.0f - 5.0f;
        at[2] += RAND_FLOAT() * 10.0f - 5.0f;
        Vec3_Sub(dir, at, pos);
        Vec3_Normalize(dir, dir);
        Vec3_Normalize(dir, dir);
        Vec3_Lerp(dir, dir, up, rise);
        angle = Mathf_WrapAngle(start + step * i);
        curSpeed = RAND_FLOAT() * 0.5f + 1.0f;
        curSpeed *= speed;
        sizeA = RAND_FLOAT() * 1.5f + 2.0f;
        sizeA *= scale;
        sizeB = RAND_FLOAT() * 0.3f + 0.5f;
        sizeB *= scale;
        fade = RAND_FLOAT() * 0.3f + 0.5f;
        turn = RAND_FLOAT() * 360.0f;
        StageFx_AddB(0, at, dir, colorA, colorB, curSpeed, 0.0f, sizeA, sizeB, sizeA * 1.2f, turn,
                      (rand() & 1) ? 0.3f : -0.3f, -0.07f, 0.0f, fade, 0.0f, 1.0f, 0, 0xB, 0);
    }
}
