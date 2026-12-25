#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "gfx/eft_model.h"
#include "sys/math3d.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* Two kinds of attacks that throw ropes at the opponent and hold them. */

#define KIND_ONE_ROPE 0x6A
#define KIND_FOUR_ROPES 0x6B

#define FLAG_FIRED 0x8
#define FLAG_BLOCKED 0x10
#define FLAG_HAND 0x20
#define FLAG_STARTED 0x40
#define FLAG_CAUGHT 0x80

typedef struct {
    ShotFxGroup fx;
    EftModel *model; /* 0x1E80 */
    TexSet *tex;
    void *modelFile;
    void *texFile;
} ShotRopeSlotWork; /* 0x1E90 */

typedef struct Rope Rope;

typedef struct {
    s32 flags;
    s32 holdNode;
    s32 fireNode;
    s32 handNode;
    f32 speed; /* 0x10 */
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
    s32 ropeNum; /* 0xAA0 */
    Rope *rope[7];
} ShotRopeWork; /* 0xAC0 */

typedef union {
    f32 f[4];
    s64 d[2];
} __attribute__((aligned(16))) ParamVec;

typedef struct {
    ParamVec pos;
    ParamVec dir;
    ShotSlot *slot; /* 0x20 */
    ShotFxGroup *group;
    EftModel *model;
    s32 side;
    s32 time; /* 0x30: in pictures */
    s32 idx;
    s32 unk38;
    f32 unk3C;
    f32 unk40;
    f32 unk44;
    f32 unk48;
} RopeParam; /* 0x50 */

void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
s32 EftHeap_GetCur(void);
void EftModel_SetLayer(EftModel *model, s32 value);
Rope *Rope_Create(RopeParam *param);
void Rope_End(Rope *rope);
void Rope_Start(Rope *rope);
void Rope_SetTumbles(Rope *rope);
void Rope_Free(Rope *rope);
s32 Rope_HasHit(Rope *rope);
void Rope_Hold(Rope *rope);
void Rope_Open(Rope *rope);
s32 Rope_IsShown(Rope *rope);
void Side_GetShakenPos(s32 side, f32 *pos);
void Side_GetNodeParentMtx(s32 side, VuMtx out, s32 node);
s32 Side_GetOther(s32 side); /* the other side */
void Vec_TurnAround(f32 *out, f32 *vec, f32 *axis, f32 angle); /* turns a vector around an axis */
s32 EftAim_GetDirOnce(ShotSlot *slot, f32 *dir, f32 *pos, s32 side);

static inline s32 ShotNodes_Has(ShotNodes *nodes, s32 bit) {
    return nodes->flags & (1 << bit);
}

void ShotRope_AddRope(EftTask *task);
void ShotRope_FreeRopes(EftTask *task);
u8 ShotRope_UpdateRopes(EftTask *task);
u8 ShotRope_HasCaught(EftTask *task);
u8 ShotRope_HoldRopes(EftTask *task);
u8 ShotRope_PullRopes(EftTask *task);
void ShotRope_EndRopes(EftTask *task);
void ShotRope_ThrowRopes(EftTask *task);
void ShotRope_ShowRopes(EftTask *task);
void ShotRope_Init(EftTask *task, void *param);
void ShotRope_Term(EftTask *task);
void ShotRope_Update(EftTask *task);
void ShotRope_PostUpdate(EftTask *task);
void ShotRope_Reset(EftTask *task);
void ShotRope_Draw(EftTask *task);
void ShotRopeSlot_Init(EftTask *task, void *param);
void ShotRopeSlot_Term(EftTask *task);
void ShotRopeSlot_Update(EftTask *task);
void ShotRopeSlot_Reset(EftTask *task);

EftClass gShotRopeSlotClass = { ShotRopeSlot_Update, ShotRopeSlot_Init, ShotRopeSlot_Term, NULL, ShotRopeSlot_Reset };
EftClass gShotRopeClass = { ShotRope_Update, ShotRope_Init, ShotRope_Term, ShotRope_PostUpdate, ShotRope_Reset, ShotRope_Draw };
void ShotRope_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group) {
    ShotRopeWork *work = task->work;
    ShotSlot *slot = work->slot;
    ShotFxSort *sort;
    s32 what;
    s32 i;
    s32 j;

    for (i = 0; i < SHOT_FX_SORT_NUM; i++) {
        sort = &group->sort[i];
        for (j = 0; j < sort->num; j++) {
            if (i == 6 && j == 1) {
                continue;
            }
            if (i == 3) {
                continue;
            }
            if (i == 10 && j == 0) {
                continue;
            }
            if (i == 7 && j == 0) {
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
void ShotRope_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = EftTask_GetOwner(task);
    ShotRopeWork *work = task->work;
    ShotRopeSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotRopeWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->size = state->size;
    ShotFx_Init(&group->fx, &work->fx);
}

void ShotRope_Term(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotRopeWork *work = task->work;
    ShotRopeSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotFx_Term(&group->fx, &work->fx);
    Shot_SetHeldFlagA(slot->req.side);
}
void ShotRope_Update(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotRopeWork *work = task->work;
    ShotRopeSlotWork *group = owner->work;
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
                if (slot->def->kind == KIND_ONE_ROPE) {
                    Side_GetNodePos(slot->req.side, pos, work->holdNode);
                    Vec4_Copy(work->from, pos);
                    ShotRope_AddRope(task);
                    ShotRope_ShowRopes(task);
                }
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
                if (slot->def->kind == KIND_FOUR_ROPES) {
                    ShotRope_AddRope(task);
                    ShotRope_AddRope(task);
                    ShotRope_AddRope(task);
                }
                ShotRope_ThrowRopes(task);
                task->state = 3;
            }
            break;
        case 3:
            isNext = 1;
            break;
        case 4:
            if (ShotRope_HasCaught(task)) {
                ShotRope_HoldRopes(task);
                work->flags |= FLAG_CAUGHT;
            }
            if (Shot_TestBits(slot->req.side, 0x10)) {
                ShotRope_PullRopes(task);
            }
            if (Shot_TestBits(slot->req.side, 0x20)) {
                ShotRope_EndRopes(task);
            }
            if (!ShotRope_UpdateRopes(task)) {
                work->flags |= SHOT_FLAG_OVER;
                task->state = 5;
            }
            Side_GetNodePos(Side_GetOther(slot->req.side), pos, NODE_CENTER);
            Vec4_Copy(work->pos, pos);
            Vec4_Copy(work->prevPos, pos);
            Side_GetNodePos(slot->req.side, pos, work->fireNode);
            Vec4_Copy(work->from, pos);
            if (!(work->flags & FLAG_CAUGHT)) {
                if (Shot_TestBits(slot->req.side, 8)) {
                    ShotRope_EndRopes(task);
                    work->flags |= SHOT_FLAG_OVER;
                    task->state = 5;
                }
            }
            break;
        case 5:
            isNext = 1;
            break;
        }
    }
    if (Shot_TestBits(slot->req.side, 0x80)) {
        work->flags |= SHOT_FLAG_OVER | SHOT_FLAG_ENDED;
    }
    ShotFx_CheckEnd(&work->fx);
    ShotRope_UpdateFx(slot->req.side, task, &group->fx);
    isShown = ShotFx_IsShown(&group->fx, &work->fx) != 0;
    if (isNext) {
        task->state++;
    }
    if (!isShown && (work->flags & SHOT_FLAG_FREE)) {
        ShotRope_FreeRopes(task);
        EftTask_End(task);
        return;
    }
    if (work->flags & SHOT_FLAG_OVER) {
        work->flags |= SHOT_FLAG_FREE;
    }
}

void ShotRope_PostUpdate(EftTask *task) {
    ShotRopeWork *work = task->work;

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

void ShotRope_Reset(EftTask *task) {
    EftTask_End(task);
}

void ShotRope_Draw(EftTask *task) {
}

void ShotRopeSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotRopeSlotWork *group = task->work;

    Shot_Stub(sizeof(ShotRopeSlotWork));
    memset(group, 0, sizeof(ShotRopeSlotWork));
    group->model = EftHeap_Alloc(EftHeap_GetCur(), sizeof(EftModel));
    memset(group->model, 0, sizeof(EftModel));
    group->tex = EftHeap_Alloc(EftHeap_GetCur(), sizeof(TexSet));
    memset(group->tex, 0, sizeof(TexSet));
    switch (slot->def->kind) {
    case KIND_ONE_ROPE:
        group->modelFile = BtlScene_GetPackEntry(slot->file, 0x2D);
        group->texFile = BtlScene_GetPackEntry(slot->file, 0x2E);
        break;
    case KIND_FOUR_ROPES:
        group->modelFile = BtlScene_GetPackEntry(slot->file, 0x2A);
        group->texFile = BtlScene_GetPackEntry(slot->file, 0x2B);
        break;
    }
    TexSet_Read(group->tex, group->texFile);
    EftModel_Init(group->model, group->modelFile);
    EftModel_SetTex(group->model, group->tex);
    EftModel_SetLayer(group->model, 1);
    EftModel_SetFrame(group->model, 0);
    ShotFx_Load(slot, &group->fx);
    EftTask_MakeGroup(task, 2, sizeof(ShotRopeWork));
}

void ShotRopeSlot_Term(EftTask *task) {
    ShotRopeSlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
    if (group->tex != NULL) {
        EftHeap_Free(EftHeap_GetCur(), group->tex);
        group->tex = NULL;
    }
    if (group->model != NULL) {
        EftHeap_Free(EftHeap_GetCur(), group->model);
        group->model = NULL;
    }
}

void ShotRopeSlot_Update(EftTask *task) {
    ShotRopeSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
    if (task->group->first != NULL) {
        TexSet_Send(group->tex, 1, 0);
    }
}

void ShotRopeSlot_Reset(EftTask *task) {
}

void ShotRope_AddRope(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotRopeWork *work = task->work;
    ShotRopeSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    RopeParam param;

    param = (RopeParam){
        { { 0.0f, 0.0f, 0.0f, 1.0f } }, { { 0.0f, 0.0f, 0.0f, 1.0f } }, slot, &group->fx, group->model, slot->req.side,
        slot->req.time * 30.0f, work->ropeNum, work->ropeNum * 2 + 1, 10.0f, slot->state->unk10, 0.9f, 6.0f
    };
    Vec4_Copy(param.pos.f, work->from);
    Vec4_Copy(param.dir.f, work->dir);
    if (slot->def->kind == KIND_ONE_ROPE) {
        VuVec to;
        VuVec from;
        VuVec diff;
        VuMtx m;
        VuMtx nodeMtx;
        f32 dist;

        Side_GetNodePos(Side_GetOther(slot->req.side), to, NODE_CENTER);
        Side_GetShakenPos(slot->req.side, from);
        Vec3_Sub(diff, to, from);
        Vec3_Normalize(param.dir.f, diff);
        diff[1] = 0.0f;
        dist = Vec3_Length(diff) * 0.0025f;
        if (dist > 1.5f) {
            dist = 1.5f;
        }
        Mtx_StoreIdentity(m);
        Mtx_StoreIdentity(nodeMtx);
        Side_GetNodeParentMtx(slot->req.side, nodeMtx, 0x30);
        Vec_TurnAround(param.dir.f, param.dir.f, nodeMtx[0], Mathf_WrapAngle(dist * -0.34906584f));
        Mtx_MulVec4(param.dir.f, m, param.dir.f);
        param.unk40 = 0.3f;
    }
    work->rope[work->ropeNum] = Rope_Create(&param);
    work->ropeNum++;
}

void ShotRope_FreeRopes(EftTask *task) {
    ShotRopeWork *work = task->work;
    s32 i;

    for (i = 0; i < work->ropeNum; i++) {
        if (work->rope[i] != NULL) {
            Rope_Free(work->rope[i]);
            work->rope[i] = NULL;
        }
    }
}

/* Is one of them still there? */
u8 ShotRope_UpdateRopes(EftTask *task) {
    ShotRopeWork *work = task->work;
    s32 isAny = 0;
    s32 i;

    for (i = 0; i < work->ropeNum; i++) {
        if (work->rope[i] != NULL) {
            if (Rope_IsShown(work->rope[i])) {
                isAny = 1;
            }
        }
    }
    return isAny;
}

u8 ShotRope_HasCaught(EftTask *task) {
    ShotRopeWork *work = task->work;
    s32 isAny = 0;
    s32 i;

    for (i = 0; i < work->ropeNum; i++) {
        if (work->rope[i] != NULL) {
            if (Rope_HasHit(work->rope[i])) {
                isAny = 1;
            }
        }
    }
    return isAny;
}

u8 ShotRope_HoldRopes(EftTask *task) {
    ShotRopeWork *work = task->work;
    s32 isAny = 0;
    s32 i;

    for (i = 0; i < work->ropeNum; i++) {
        if (work->rope[i] != NULL) {
            Rope_Hold(work->rope[i]);
        }
    }
    return isAny;
}

u8 ShotRope_PullRopes(EftTask *task) {
    ShotRopeWork *work = task->work;
    s32 isAny = 0;
    s32 i;

    for (i = 0; i < work->ropeNum; i++) {
        if (work->rope[i] != NULL) {
            Rope_Open(work->rope[i]);
        }
    }
    return isAny;
}

void ShotRope_EndRopes(EftTask *task) {
    ShotRopeWork *work = task->work;
    s32 i;

    for (i = 0; i < work->ropeNum; i++) {
        if (work->rope[i] != NULL) {
            Rope_End(work->rope[i]);
        }
    }
}

void ShotRope_ThrowRopes(EftTask *task) {
    ShotRopeWork *work = task->work;
    s32 i;

    for (i = 0; i < work->ropeNum; i++) {
        if (work->rope[i] != NULL) {
            Rope_Start(work->rope[i]);
        }
    }
}

void ShotRope_ShowRopes(EftTask *task) {
    ShotRopeWork *work = task->work;
    s32 i;

    for (i = 0; i < work->ropeNum; i++) {
        if (work->rope[i] != NULL) {
            Rope_SetTumbles(work->rope[i]);
        }
    }
}

/* Not called from anywhere. */
void ShotRope_FollowNodes(s32 side, ShotNodes *nodes) {
    s32 bits[6] = { 2, 4, 8, 0x10, 0x20, 0x40 };
    s32 i;

    for (i = 0; i < 6; i++) {
        s32 mask = 1 << (i * 2);

        if (!(nodes->flags & mask)) {
            if (Shot_TestBits(side, bits[i])) {
                nodes->flags |= mask;
                nodes->line[i].at[0].node = 0x23;
            }
        }
        if (nodes->flags & mask) {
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
