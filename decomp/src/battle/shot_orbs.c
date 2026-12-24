#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* A kind of attack that brings out several objects one after the other and lets them go together. */

#define NODE_ORBS 0x2E
#define NODE_BACK 0x31 /* guess */
#define ORB_DELAY 5 /* pictures from one to the next */
#define LAST_ORB 3

#define FLAG_FIRED 0x8
#define FLAG_BLOCKED 0x10
#define FLAG_HAND 0x20
#define FLAG_STARTED 0x40

typedef struct {
    ShotFxGroup fx;
    void *file[1]; /* 0x1E80 */
} ShotOrbsSlotWork; /* 0x1E88 */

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
    s32 orbNum; /* 0xAA0 */
    EftTask *orb[7];
} ShotOrbsWork; /* 0xAC0 */

typedef union {
    f32 f[4];
    s64 d[2];
} __attribute__((aligned(16))) ParamVec;

typedef struct {
    ParamVec pos;
    ParamVec dir;
    f32 unk20;
    f32 unk24;
    f32 unk28;
    f32 unk2C;
    s32 side; /* 0x30 */
    s32 unk34;
    s32 unk38;
    s32 idx;
    ShotOrbsSlotWork *group; /* 0x40 */
    ShotSlot *slot;
    void *file;
    u8 isLast;
} OrbParam; /* 0x50 */

EftTask *func_00182B38(OrbParam *param); /* creates one */
void func_00182B60(EftTask *orb, s32 delay); /* lets it go */
void func_00182BB0(EftTask *orb); /* ends it */
s32 func_00182C00(EftTask *orb); /* is it still there? */
void func_00208F18(s32 side, VuMtx mtx, s32 node);
s32 EftAim_GetDirOnce(ShotSlot *slot, f32 *dir, f32 *pos, s32 side);
void EftAim_TurnTo(f32 *out, f32 *pos, f32 *dir, s32 side, f32 speed, f32 maxTurn);

static inline s32 ShotNodes_Has(ShotNodes *nodes, s32 bit) {
    return nodes->flags & (1 << bit);
}

void ShotOrbs_AddOrb(EftTask *task);
void ShotOrbs_FreeOrbs(EftTask *task);
void ShotOrbs_LetGo(EftTask *task);
void ShotOrbs_FollowNodes(s32 side, ShotNodes *nodes);
void ShotOrbs_Init(EftTask *task, void *param);
void ShotOrbs_Term(EftTask *task);
void ShotOrbs_Update(EftTask *task);
void ShotOrbs_PostUpdate(EftTask *task);
void ShotOrbs_Reset(EftTask *task);
void ShotOrbs_Draw(EftTask *task);
void ShotOrbsSlot_Init(EftTask *task, void *param);
void ShotOrbsSlot_Term(EftTask *task);
void ShotOrbsSlot_Update(EftTask *task);
void ShotOrbsSlot_Reset(EftTask *task);

EftClass gShotOrbsSlotClass = { ShotOrbsSlot_Update, ShotOrbsSlot_Init, ShotOrbsSlot_Term, NULL, ShotOrbsSlot_Reset };
EftClass gShotOrbsClass = { ShotOrbs_Update, ShotOrbs_Init, ShotOrbs_Term, ShotOrbs_PostUpdate, ShotOrbs_Reset, ShotOrbs_Draw };

void ShotOrbs_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group) {
    ShotOrbsWork *work = task->work;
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
            if (i == 2) {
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

void ShotOrbs_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = func_001F3758(task);
    ShotOrbsWork *work = task->work;
    ShotOrbsSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotOrbsWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->size = state->size;
    ShotFx_Init(&group->fx, &work->fx);
}

void ShotOrbs_Term(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotOrbsWork *work = task->work;
    ShotOrbsSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotFx_Term(&group->fx, &work->fx);
    Shot_SetHeldFlagA(slot->req.side);
}

void ShotOrbs_Update(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotOrbsWork *work = task->work;
    ShotOrbsSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isNext = 0;
    s32 isShown;
    VuVec pos;

    if (func_001264F0(slot->req.side)) {
        return;
    }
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
                work->holdNode = NODE_ORBS;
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
            if (Shot_TestBits(slot->req.side, 0x10)) {
                ShotOrbs_AddOrb(task);
            }
            func_00208DE8(slot->req.side, pos, work->holdNode);
            Vec4_Copy(work->hold, pos);
            if (Shot_TestBits(slot->req.side, 0x40)) {
                work->handNode = NODE_ORBS;
                func_00208DE8(slot->req.side, pos, work->handNode);
                Vec4_Copy(work->hand, pos);
                work->flags |= FLAG_HAND;
            }
            if (Shot_TestBits(slot->req.side, 4)) {
                work->fireNode = NODE_ORBS;
                work->flags |= FLAG_FIRED;
                func_00208DE8(slot->req.side, pos, work->fireNode);
                Vec4_Copy(work->from, pos);
                Vec4_Copy(work->path, work->from);
                Vec4_Copy(work->pos, work->path);
                Vec4_Copy(work->prevPos, work->pos);
                EftAim_GetDirOnce(slot, work->dir, work->pos, slot->req.side);
                Vec3_Scale(work->move, work->dir, work->speed);
                ShotOrbs_LetGo(task);
                task->state = 3;
            }
            break;
        case 3:
            isNext = 1;
            break;
        case 4:
            Vec4_Copy(work->prevPos, work->pos);
            if (!(work->slot->def->flags & 2) && !(work->flags & FLAG_BLOCKED)) {
                if (work->slot->state->unk10 > 0.0f) {
                    EftAim_TurnTo(work->dir, work->pos, work->dir, slot->req.side, work->speed, work->slot->state->unk10);
                    Vec3_Scale(work->move, work->dir, work->speed);
                }
                Vec3_Add(work->pos, work->pos, work->move);
            }
            func_00208DE8(slot->req.side, pos, work->fireNode);
            Vec4_Copy(work->from, pos);
            if (Shot_TestBits(slot->req.side, 8)) {
                work->flags |= SHOT_FLAG_OVER;
                task->state = 5;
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
    ShotOrbs_FollowNodes(slot->req.side, &work->nodes);
    ShotFx_CheckEnd(&work->fx);
    ShotOrbs_UpdateFx(slot->req.side, task, &group->fx);
    isShown = ShotFx_IsShown(&group->fx, &work->fx) != 0;
    if (isNext) {
        task->state++;
    }
    if (!isShown && (work->flags & SHOT_FLAG_FREE)) {
        ShotOrbs_FreeOrbs(task);
        func_001F3638(task);
        return;
    }
    if (work->flags & SHOT_FLAG_OVER) {
        work->flags |= SHOT_FLAG_FREE;
    }
}

void ShotOrbs_PostUpdate(EftTask *task) {
    ShotOrbsWork *work = task->work;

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

void ShotOrbs_Reset(EftTask *task) {
    func_001F3638(task);
}

void ShotOrbs_Draw(EftTask *task) {
}

void ShotOrbsSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotOrbsSlotWork *group = task->work;
    s32 file;

    Shot_Stub(sizeof(ShotOrbsSlotWork));
    memset(group, 0, sizeof(ShotOrbsSlotWork));
    file = ShotFx_Load(slot, &group->fx);
    ShotFx_GetFiles(slot, group->file, 1, file);
    func_001F3048(task, 2, sizeof(ShotOrbsWork));
}

void ShotOrbsSlot_Term(EftTask *task) {
    ShotOrbsSlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
    ShotFx_FreeFiles(group->file, 1);
}

void ShotOrbsSlot_Update(EftTask *task) {
    ShotOrbsSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotOrbsSlot_Reset(EftTask *task) {
}

void ShotOrbs_AddOrb(EftTask *task) {
    EftTask *owner = func_001F3758(task);
    ShotOrbsWork *work = task->work;
    ShotOrbsSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    OrbParam param;

    param = (OrbParam){
        { { 0.0f, 0.0f, 0.0f, 1.0f } }, { { 0.0f, 0.0f, 0.0f, 1.0f } }, 10.0f, slot->def->unk18, 0.9f, 6.0f, slot->req.side,
        15, 300, work->orbNum, group, slot, group->file[0], 0
    };
    {
        VuVec pos;
        VuMtx mtx;

        func_00208F18(slot->req.side, mtx, NODE_BACK);
        func_00208DE8(slot->req.side, pos, NODE_BACK);
        param.pos.f[0] = pos[0];
        param.pos.f[1] = pos[1];
        param.pos.f[2] = pos[2];
        mtx[2][0] = -mtx[2][0];
        mtx[2][2] = -mtx[2][2];
        Vec3_Normalize(param.dir.f, mtx[2]);
    }
    if (work->orbNum == LAST_ORB) {
        param.isLast = 1;
    }
    work->orb[work->orbNum] = func_00182B38(&param);
    work->orbNum++;
}

void ShotOrbs_FreeOrbs(EftTask *task) {
    ShotOrbsWork *work = task->work;
    s32 i;

    for (i = 0; i < work->orbNum; i++) {
        if (work->orb[i] != NULL) {
            func_00182BB0(work->orb[i]);
            work->orb[i] = NULL;
        }
    }
}

void ShotOrbs_LetGo(EftTask *task) {
    ShotOrbsWork *work = task->work;
    s32 i;

    for (i = 0; i < work->orbNum; i++) {
        if (work->orb[i] != NULL) {
            func_00182B60(work->orb[i], i * ORB_DELAY);
        }
    }
}

/* Is one of them still there? Not called. */
u8 ShotOrbs_HasOrb(EftTask *task) {
    ShotOrbsWork *work = task->work;
    s32 isAny = 0;
    s32 i;

    for (i = 0; i < work->orbNum; i++) {
        if (work->orb[i] != NULL) {
            if (func_00182C00(work->orb[i])) {
                isAny = 1;
            }
        }
    }
    return isAny;
}

/* As ShotRope_FollowNodes. */
void ShotOrbs_FollowNodes(s32 side, ShotNodes *nodes) {
    s32 bits[6] = { 2, 4, 8, 0x10, 0x20, 0x40 };
    s32 i;

    for (i = 0; i < 6; i++) {
        s32 mask = 1 << (i * 2);

        if (!(nodes->flags & mask)) {
            if (Shot_TestBits(side, bits[i])) {
                nodes->flags |= mask;
                nodes->line[i].at[0].node = NODE_ORBS;
            }
        }
        if (nodes->flags & mask) {
            func_00208DE8(side, nodes->line[i].at[0].pos.f, nodes->line[i].at[0].node);
        } else if (nodes->flags & 1) {
            func_00208DE8(side, nodes->line[i].at[0].pos.f, nodes->line[0].at[0].node);
        }
        if (ShotNodes_Has(nodes, i * 2 + 1)) {
            func_00208DE8(side, nodes->line[i].at[1].pos.f, nodes->line[i].at[1].node);
        } else if (nodes->flags & 1) {
            func_00208DE8(side, nodes->line[i].at[1].pos.f, nodes->line[0].at[0].node);
        }
    }
}
