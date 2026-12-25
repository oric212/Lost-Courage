#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "battle/eft_root.h"
#include "gfx/collision.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* Kinds of attacks with a ball that is gathered above the fighter and thrown when it is large enough. */

#define KIND_GATHER 0xD2 /* the ball grows */
#define KIND_HIT 0x85 /* the one that hits */

#define FLAG_THROWN 0x8
#define FLAG_BLOCKED 0x20

typedef struct {
    ShotFxGroup fx;
} ShotGatherSlotWork; /* 0x1E80 */

typedef struct {
    s32 flags;
    f32 power;
    f32 speed;
    f32 size;
    f32 ballSize; /* 0x10 */
    VuVec dir; /* 0x20 */
    VuVec ballPos;
    VuVec path; /* 0x40 */
    VuVec pos;
    VuVec prevPos; /* 0x60 */
    VuVec move;
    ShotSlot *slot; /* 0x80 */
    ShotFx fx;
    ShotNodes nodes; /* 0x830 */
} ShotGatherWork; /* 0xA80 */

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

typedef struct {
    s32 side;
    VuVec pos; /* 0x10 */
    VuVec dir;
    ShotSlot *slot; /* 0x30 */
    ShotFxGroup *group;
} GatherParam; /* 0x40 */

s32 EftAim_GetDirOnce(ShotSlot *slot, f32 *dir, f32 *pos, s32 side);
void EftAim_TurnTo(f32 *out, f32 *pos, f32 *dir, s32 side, f32 speed, f32 maxTurn);
s32 GatherBall_Start(GatherParam *param);
void GatherBall_Throw(s32 side);
s32 GatherBall_IsActive(s32 side);
void GatherBall_SetPos(s32 side, f32 *pos);
void GatherBall_SetPower(s32 side, f32 power);
f32 GatherBall_GetSize(s32 side); /* the ball's size (guess) */
void GatherBall_GetOffset(s32 side, f32 *pos);
void Side_GetShakenPos(s32 side, f32 *pos);
f32 Side_GetPowerTime(s32 side);
s32 Side_GetOther(s32 side); /* the other side */

void ShotGather_Init(EftTask *task, void *param);
void ShotGather_Term(EftTask *task);
void ShotGather_Update(EftTask *task);
void ShotGather_PostUpdate(EftTask *task);
void ShotGather_Reset(EftTask *task);
void ShotGather_Draw(EftTask *task);
void ShotGatherSlot_Init(EftTask *task, void *param);
void ShotGatherSlot_Term(EftTask *task);
void ShotGatherSlot_Update(EftTask *task);
void ShotGatherSlot_Reset(EftTask *task);

EftClass gShotGatherSlotClass = { ShotGatherSlot_Update, ShotGatherSlot_Init, ShotGatherSlot_Term, NULL, ShotGatherSlot_Reset };
EftClass gShotGatherClass = { ShotGather_Update, ShotGather_Init, ShotGather_Term, ShotGather_PostUpdate, ShotGather_Reset, ShotGather_Draw };
void ShotGather_AddHit(EftTask *task) {
    ShotGatherWork *work = task->work;
    Effect *effect = EftHit_GetNew();
    f32 radius = work->size * ShotFx_GetHitScale(&work->fx) * work->power;
    ColSphere *cur;
    ColSphere *prev;

    *(EffectPath *)effect->from = *(EffectPath *)work->path;
    effect->task = task;
    effect->data = (EffectData *)work->slot;
    cur = EftHitArena_AllocSphere();
    prev = EftHitArena_AllocSphere();
    ColSphere_Set(cur, work->pos, radius);
    ColSphere_Set(prev, work->prevPos, radius);
    EftHit_SetShapeSpheres(effect, cur, prev);
    EftHit_Add(effect);
}

void ShotGather_UpdateFx(u8 isThrown, s32 side, EftTask *task, ShotFxGroup *group) {
    ShotGatherWork *work = task->work;
    ShotSlot *slot = work->slot;
    ShotFxSort *sort;
    VuVec pos;
    f32 size;
    s32 what;
    s32 i;
    s32 j;

    for (i = 0; i < SHOT_FX_SORT_NUM; i++) {
        sort = &group->sort[i];
        for (j = 0; j < sort->num; j++) {
            size = work->size;
            Vec4_Copy(pos, work->pos);
            if (!isThrown && (sort->part[j].flags & 4)) {
                continue;
            }
            if (sort->part[j].kind == 2) {
                size = work->ballSize;
            }
            what = ShotFx_GetAction(side, group, &work->fx, i, j, work->flags & SHOT_FLAG_OVER,
                                    work->flags & SHOT_FLAG_ENDED);
            if (what) {
                ShotFx_UpdatePart(slot, group, &work->fx, &work->nodes, pos, work->dir, i, j, size, j, what);
            }
        }
    }
}

void ShotGather_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = EftTask_GetOwner(task);
    ShotGatherWork *work = task->work;
    ShotGatherSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotGatherWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->size = state->size;
    if (slot->def->kind == KIND_GATHER) {
        VuVec to;
        GatherParam gather;

        work->power = Side_GetPowerTime(slot->req.side);
        Stage_GetStartPos(work->slot->req.side, work->pos);
        Side_GetShakenPos(Side_GetOther(work->slot->req.side), to);
        Vec3_Sub(work->dir, to, work->pos);
        work->dir[3] = 1.0f;
        Vec3_Normalize(work->dir, work->dir);
        gather = (GatherParam){ work->slot->req.side, { 0.0f }, { 0.0f }, work->slot, &group->fx };
        Vec4_Copy(gather.pos, work->pos);
        Vec4_Copy(gather.dir, work->dir);
        GatherBall_Start(&gather);
        GatherBall_SetPower(work->slot->req.side, work->power);
    } else {
        work->power = Side_GetPowerTime(slot->req.side);
        if (!GatherBall_IsActive(work->slot->req.side)) {
            work->ballSize = work->power * 8.0f;
        } else {
            work->ballSize = GatherBall_GetSize(work->slot->req.side);
        }
        Side_GetShakenPos(work->slot->req.side, work->pos);
        work->pos[1] -= work->ballSize * 6.0f + 20.0f;
        EftAim_GetDir(work->dir, work->pos, work->slot->req.side);
        GatherBall_SetPos(work->slot->req.side, work->pos);
    }
    ShotFx_Init(&group->fx, &work->fx);
}

void ShotGather_Term(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotGatherWork *work = task->work;
    ShotGatherSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (slot->def->kind != KIND_GATHER) {
        GatherBall_Throw(slot->req.side);
        Shot_SetHeldFlagA(slot->req.side);
    }
    ShotFx_Term(&group->fx, &work->fx);
}

void ShotGather_Update(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotGatherWork *work = task->work;
    ShotGatherSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isShown = 0;

    if (BtlScene_IsSideStopped(slot->req.side)) {
        return;
    }
    if (slot->def->kind == KIND_GATHER) {
        ShotFx_TellFighter(slot->req.side, slot);
        work->power = Side_GetPowerTime(work->slot->req.side);
        GatherBall_SetPower(work->slot->req.side, work->power);
        work->ballSize = GatherBall_GetSize(slot->req.side);
        GatherBall_GetOffset(slot->req.side, work->ballPos);
        ShotNodes_Update(slot, &work->nodes);
        ShotFx_CheckEnd(&work->fx);
        ShotGather_UpdateFx(0, slot->req.side, task, &group->fx);
        if (ShotFx_IsShown(&group->fx, &work->fx)) {
            isShown = 1;
        }
    } else {
        if (work->flags & FLAG_THROWN) {
            Vec4_Copy(work->prevPos, work->pos);
            if (!(work->slot->def->flags & 2) && !(work->flags & FLAG_BLOCKED)) {
                if (work->slot->def->unk18 > 0.0f) {
                    EftAim_TurnTo(work->dir, work->pos, work->dir, slot->req.side, work->speed, work->slot->def->unk18);
                    Vec3_Scale(work->move, work->dir, work->speed);
                }
                Vec3_Add(work->pos, work->pos, work->move);
            }
        }
        if (Shot_TestBits(slot->req.side, 4)) {
            GatherBall_Throw(slot->req.side);
            Side_GetNodePos(slot->req.side, work->prevPos, NODE_FRONT);
            EftAim_GetDirOnce(slot, work->dir, work->pos, slot->req.side);
            Vec3_Scale(work->move, work->dir, work->speed);
            work->flags |= FLAG_THROWN;
        }
        ShotNodes_Update(slot, &work->nodes);
        ShotFx_CheckEnd(&work->fx);
        ShotGather_UpdateFx(1, slot->req.side, task, &group->fx);
        isShown = ShotFx_IsShown(&group->fx, &work->fx) != 0;
    }
    if (Shot_TestBits(slot->req.side, 8)) {
        work->flags |= SHOT_FLAG_OVER;
    }
    if (Shot_TestBits(slot->req.side, 0x80)) {
        work->flags |= SHOT_FLAG_OVER | SHOT_FLAG_ENDED;
    }
    if (!isShown && (work->flags & SHOT_FLAG_FREE)) {
        EftTask_End(task);
    } else if (work->flags & SHOT_FLAG_OVER) {
        work->flags |= SHOT_FLAG_FREE;
    } else if (slot->def->kind == KIND_HIT && (work->flags & FLAG_THROWN)) {
        ShotFx_GrowHit(&group->fx, &work->fx);
        ShotGather_AddHit(task);
    }
}

void ShotGather_PostUpdate(EftTask *task) {
    ShotGatherWork *work = task->work;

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

void ShotGather_Reset(EftTask *task) {
    EftTask_End(task);
}

void ShotGather_Draw(EftTask *task) {
}

void ShotGatherSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotGatherSlotWork *group = task->work;

    Shot_Stub(sizeof(ShotGatherSlotWork));
    memset(group, 0, sizeof(ShotGatherSlotWork));
    ShotFx_Load(slot, &group->fx);
    EftTask_MakeGroup(task, 2, sizeof(ShotGatherWork));
}

void ShotGatherSlot_Term(EftTask *task) {
    ShotGatherSlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
}

void ShotGatherSlot_Update(EftTask *task) {
    ShotGatherSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotGatherSlot_Reset(EftTask *task) {
}
