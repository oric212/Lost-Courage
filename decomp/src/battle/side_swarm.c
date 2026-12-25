#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/eft_task.h"
#include "battle/emitter.h"
#include "gfx/poly.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/*
 * Six swarms that fly out at both sides of a fighter, three at each, and follow the body.
 * The set is created, but nothing calls SideSwarm_Start.
 */

/* The numbers of a swarm, see swarm.c. */
typedef struct {
    u8 unk0[0x164];
} SwarmDesc;

typedef struct {
    u8 unk0[0x50];
} SwarmColor;

typedef struct {
    f32 time; /* in seconds, 0: no end */
    f32 size;
    VuVec pos; /* 0x10 */
    VuVec dir;
    s32 texIdx; /* 0x30 */
    EmitTexSet *tex;
    SwarmDesc *desc;
    SwarmColor *color;
    s32 side; /* 0x40 */
} SwarmParam; /* 0x50 */

void Side_GetNodePos(s32 side, f32 *pos, s32 node);
void TexSet_Read16(EmitTexSet *tex, void *file);
EftTask *Swarm_Create(SwarmParam *param);
s32 Swarm_Stop(EftTask *task);
s32 Swarm_IsReady(EftTask *task);
s32 Swarm_SetPos(EftTask *task, f32 *pos);
s32 Swarm_SetDir(EftTask *task, f32 *dir);
s32 Swarm_SetKind(EftTask *task, s32 kind);

#define SIDE_SWARM_MAX 3
#define SIDE_NUM 2
#define KIND_NUM 3

/* The places of the body they are measured from. */
#define NODE_LEFT 0x13
#define NODE_RIGHT 0x21
#define NODE_FROM 0x37
#define NODE_TO 0x38

/* SideSwarmWork.flags */
#define SIDE_READY 0x1
#define SIDE_STOPS 0x2
#define SIDE_OVER 0x4

#define SLOT_USED 0x1

typedef struct {
    f32 time[KIND_NUM];
    f32 size[KIND_NUM]; /* 0xC */
    u8 tex[KIND_NUM];   /* 0x18 */
    u8 isAhead[KIND_NUM]; /* 0: flies the other way */
    f32 across; /* 0x20: the distances from the place */
    f32 along;
    f32 ahead;
    f32 angle; /* in half turns */
} SideDesc; /* 0x30 */

typedef struct {
    SideDesc *desc;
    VuVec unk10;
    VuVec unk20;
    s32 side; /* 0x30 */
} SideParam; /* 0x40 */

typedef struct {
    SideDesc *desc;
    EmitTexSet *tex;
    SwarmDesc *swarmDesc;
    SwarmColor *color;
    EftTask *task[SIDE_NUM][KIND_NUM]; /* 0x10 */
    VuVec across; /* 0x30: the directions of the body */
    VuVec along;
    VuVec ahead;
    VuVec pos[SIDE_NUM]; /* 0x60 */
    VuVec dir; /* 0x80 */
    s32 side; /* 0x90 */
    s32 flags;
} SideSwarmWork; /* 0xA0 */

/* One for each fighter that has them. */
typedef struct SideSlot {
    EftTask *task;
    s32 side;
    s32 flags;
    struct SideSlot *next;
    struct SideSlot *prev;
} SideSlot; /* 0x14 */

typedef struct {
    SideDesc *desc;
    EmitTexSet tex; /* 0x8 */
    s32 unk110;
    SwarmDesc *swarmDesc;
    SwarmColor *color;
    s32 unk11C;
    SideSlot *first; /* 0x120 */
    SideSlot *last;
    SideSlot slot[SIDE_SWARM_MAX]; /* 0x128 */
    EftGroup *group; /* 0x164 */
} SideSwarmSet; /* 0x168 */

void SideSwarmSet_Init(EftTask *task, void *param);
void SideSwarmSet_Update(EftTask *task);
void SideSwarmSet_Reset(EftTask *task);
void SideSwarmSet_Term(EftTask *task);
void SideSwarmFx_Init(EftTask *task, void *param);
void SideSwarmFx_Update(EftTask *task);
void SideSwarmFx_PostUpdate(EftTask *task);
void SideSwarmFx_Draw(EftTask *task);
void SideSwarmFx_Reset(EftTask *task);
void SideSwarmFx_Term(EftTask *task);
void SideSwarm_FindPlaces(EftTask *task);
void SideSwarm_CreateAll(EftTask *task);
void SideSwarm_MoveAll(EftTask *task);
s32 SideSwarm_IsAnyReady(EftTask *task);
void SideSwarm_StopAll(EftTask *task);
s32 SideSwarm_FreeSlot(EftTask *task, s32 side);
void SideSlot_Add(SideSlot **first, SideSlot **last, SideSlot *slot);
void SideSlot_Remove(SideSlot **first, SideSlot **last, SideSlot *slot);
SideSlot *SideSlot_Take(EftTask *task, s32 side);
void SideSwarm_Start(s32 side);
void SideSwarm_Stop(s32 side);

EftClass gSideSwarmSetClass = { SideSwarmSet_Update, SideSwarmSet_Init, SideSwarmSet_Term, NULL, SideSwarmSet_Reset };
EftClass gSideSwarmFxClass = {
    SideSwarmFx_Update, SideSwarmFx_Init, SideSwarmFx_Term, SideSwarmFx_PostUpdate, SideSwarmFx_Reset, SideSwarmFx_Draw,
};

SideSwarmSet *gSideSwarm = NULL;

void SideSwarmSet_Init(EftTask *task, void *param) {
    SideSwarmSet *set;

    gSideSwarm = EftHeap_Alloc(EftHeap_GetCur(), sizeof(SideSwarmSet));
    memset(gSideSwarm, 0, sizeof(SideSwarmSet));
    gSideSwarm->first = NULL;
    gSideSwarm->last = NULL;
    set = gSideSwarm;
    set->desc = (SideDesc *)BtlScene_GetCommonEntry(0x10B);
    TexSet_Read16(&set->tex, BtlScene_GetCommonEntry(0x10C));
    set->swarmDesc = (SwarmDesc *)BtlScene_GetCommonEntry(0x10D);
    set->color = (SwarmColor *)BtlScene_GetCommonEntry(0x10A);
    gSideSwarm->group = EftTask_MakeGroup(task, SIDE_SWARM_MAX, sizeof(SideSwarmWork));
}

void SideSwarmSet_Update(EftTask *task) {
    gSideSwarm->tex.isSent = 0;
}

void SideSwarmSet_Reset(EftTask *task) {
    SideSwarm_Stop(0);
    SideSwarm_Stop(1);
}

void SideSwarmSet_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gSideSwarm);
    gSideSwarm = NULL;
}

void SideSwarmFx_Init(EftTask *task, void *param) {
    SideParam *start = param;
    SideSwarmWork *work = task->work;
    SideSwarmSet *set = gSideSwarm;
    SideDesc *desc = set->desc;

    memset(work, 0, sizeof(SideSwarmWork));
    work->desc = set->desc;
    Side_GetNodePos(start->side, work->pos[0], NODE_FROM);
    Side_GetNodePos(start->side, work->pos[1], NODE_FROM);
    work->dir[0] = 0.0f;
    work->dir[1] = cosf(desc->angle * PI);
    work->dir[2] = sinf(desc->angle * PI);
    work->dir[3] = 0.0f;
    work->tex = &set->tex;
    work->swarmDesc = set->swarmDesc;
    work->color = set->color;
    work->side = start->side;
    work->flags |= SIDE_READY;
}

void SideSwarmFx_Update(EftTask *task) {
    SideSwarmWork *work = task->work;
    s32 isReady = 1;

    switch (task->state) {
    case 0:
        SideSwarm_CreateAll(task);
        task->state++;
        break;
    case 1:
        task->state++;
        break;
    case 2:
        isReady = SideSwarm_IsAnyReady(task);
        if (!isReady) {
            work->flags |= SIDE_STOPS;
        }
        if (work->flags & SIDE_STOPS) {
            if (isReady) {
                SideSwarm_StopAll(task);
            }
            task->state++;
        }
        break;
    }
    if (!(work->flags & SIDE_OVER)) {
        SideSwarm_FindPlaces(task);
        SideSwarm_MoveAll(task);
        if (!SideSwarm_IsAnyReady(task) && !(work->flags & SIDE_STOPS)) {
            work->flags |= SIDE_STOPS;
        }
    }
    if (work->flags & SIDE_OVER) {
        SideSwarm_FreeSlot(task, work->side);
        EftTask_End(task);
    }
}

void SideSwarmFx_PostUpdate(EftTask *task) {
    SideSwarmWork *work = task->work;

    switch (task->state) {
    case 3:
        if (!SideSwarm_IsAnyReady(task)) {
            work->flags |= SIDE_OVER;
        }
        break;
    }
}

void SideSwarmFx_Draw(EftTask *task) {
}

void SideSwarmFx_Reset(EftTask *task) {
    SideSwarmWork *work = task->work;

    SideSwarm_StopAll(task);
    SideSwarm_FreeSlot(task, work->side);
    EftTask_End(task);
}

void SideSwarmFx_Term(EftTask *task) {
}

/* Where they come out, and which way they fly. */
void SideSwarm_FindPlaces(EftTask *task) {
    VuVec to;
    VuVec from;
    VuVec move;
    VuMtx mtx;
    SideSwarmWork *work = task->work;
    SideDesc *desc = work->desc;

    Side_GetNodePos(work->side, to, NODE_RIGHT);
    Side_GetNodePos(work->side, from, NODE_LEFT);
    Vec3_Sub(work->across, from, to);
    Vec3_Normalize(work->across, work->across);
    Side_GetNodePos(work->side, to, NODE_TO);
    Side_GetNodePos(work->side, from, NODE_FROM);
    Vec3_Sub(work->along, from, to);
    Vec3_Normalize(work->along, work->along);
    Vec3_Cross(work->ahead, work->across, work->along);
    Vec3_Cross(work->along, work->across, work->ahead);
    Mtx_StoreIdentity(mtx);
    Vec3_Copy(mtx[0], work->across);
    Vec3_Copy(mtx[1], work->along);
    Vec3_Copy(mtx[2], work->ahead);
    work->dir[0] = 0.0f;
    work->dir[1] = cosf(desc->angle * PI);
    work->dir[2] = sinf(desc->angle * PI);
    work->dir[3] = 0.0f;
    Mtx_MulVec4(work->dir, mtx, work->dir);
    Vec4_Copy(work->pos[0], from);
    Vec4_Copy(work->pos[1], from);
    Vec3_Scale(move, work->across, desc->across);
    Vec3_Add(work->pos[0], work->pos[0], move);
    Vec3_Scale(move, move, -1.0f);
    Vec3_Add(work->pos[1], work->pos[1], move);
    Vec3_Scale(move, work->along, desc->along);
    Vec3_Add(work->pos[0], work->pos[0], move);
    Vec3_Add(work->pos[1], work->pos[1], move);
    Vec3_Scale(move, work->ahead, desc->ahead);
    Vec3_Add(work->pos[0], work->pos[0], move);
    Vec3_Add(work->pos[1], work->pos[1], move);
}

void SideSwarm_CreateAll(EftTask *task) {
    SideSwarmWork *work = task->work;
    SideDesc *desc = work->desc;
    SwarmParam param;
    s32 i;
    s32 j;

    for (i = 0; i < KIND_NUM; i++) {
        param = (SwarmParam){ desc->time[i], desc->size[i], { 0.0f }, { 0.0f }, desc->tex[i], work->tex,
                              &work->swarmDesc[i], &work->color[i], work->side };
        Vec4_Copy(param.dir, work->dir);
        if (!desc->isAhead[i]) {
            Vec3_Scale(param.dir, param.dir, -1.0f);
        }
        for (j = 0; j < SIDE_NUM; j++) {
            Vec4_Copy(param.pos, work->pos[j]);
            work->task[j][i] = Swarm_Create(&param);
            Swarm_SetKind(work->task[j][i], 3);
        }
    }
}

void SideSwarm_MoveAll(EftTask *task) {
    VuVec dir;
    SideSwarmWork *work = task->work;
    SideDesc *desc = work->desc;
    s32 i;
    s32 j;

    Vec3_Copy(dir, work->dir);
    for (i = 0; i < KIND_NUM; i++) {
        for (j = 0; j < SIDE_NUM; j++) {
            Swarm_SetPos(work->task[j][i], work->pos[j]);
            if (!desc->isAhead[i]) {
                Vec3_Scale(dir, work->dir, -1.0f);
            }
            Swarm_SetDir(work->task[j][i], dir);
        }
    }
}

s32 SideSwarm_IsAnyReady(EftTask *task) {
    SideSwarmWork *work = task->work;
    s32 isReady = 0;
    s32 i;
    s32 j;

    for (i = 0; i < KIND_NUM; i++) {
        for (j = 0; j < SIDE_NUM; j++) {
            if (Swarm_IsReady(work->task[j][i])) {
                isReady = 1;
            } else {
                work->task[j][i] = NULL;
            }
        }
    }
    return isReady;
}

void SideSwarm_StopAll(EftTask *task) {
    SideSwarmWork *work = task->work;
    s32 i;
    s32 j;

    for (i = 0; i < KIND_NUM; i++) {
        for (j = 0; j < SIDE_NUM; j++) {
            Swarm_Stop(work->task[j][i]);
        }
    }
}

s32 SideSwarm_FreeSlot(EftTask *task, s32 side) {
    SideSlot *slot;

    for (slot = gSideSwarm->first; slot != NULL; slot = slot->next) {
        if (slot->side == side && slot->task == task) {
            slot->task = NULL;
            slot->flags = 0;
            SideSlot_Remove(&gSideSwarm->first, &gSideSwarm->last, slot);
            return 1;
        }
    }
    return 0;
}

void SideSlot_Add(SideSlot **first, SideSlot **last, SideSlot *slot) {
    if (*first == NULL) {
        *first = slot;
        *last = slot;
    } else {
        slot->prev = *last;
        (*last)->next = slot;
        *last = slot;
    }
}

/* Not matching yet: the next slot sits in $a0 in the original, here in $a2. */
#ifdef NON_MATCHING
void SideSlot_Remove(SideSlot **first, SideSlot **last, SideSlot *slot) {
    SideSlot *prev;
    SideSlot *next;

    if (*first != NULL) {
        prev = slot->prev;
        if (prev == NULL) {
            slot = slot->next;
            if (slot == NULL) {
                *first = NULL;
                *last = NULL;
            } else {
                *first = slot;
                slot->prev = NULL;
            }
        } else {
            next = slot->next;
            if (next == NULL) {
                *last = prev;
                prev->next = NULL;
            } else {
                slot = next;
                next = prev;
                slot->prev = next;
                next->next = slot;
            }
        }
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/side_swarm", SideSlot_Remove);
#endif

SideSlot *SideSlot_Take(EftTask *task, s32 side) {
    s32 i;

    for (i = 0; i < SIDE_SWARM_MAX; i++) {
        SideSlot *slot = &gSideSwarm->slot[i];

        if (!(slot->flags & SLOT_USED)) {
            slot->task = task;
            slot->side = side;
            slot->flags = SLOT_USED;
            slot->next = NULL;
            slot->prev = NULL;
            return slot;
        }
    }
    return NULL;
}

void SideSwarm_Start(s32 side) {
    SideParam param;
    SideSlot *slot;
    SideSwarmSet *set;

    memset(&param, 0, sizeof(SideParam));
    param.side = side;
    if (gSideSwarm != NULL) {
        set = gSideSwarm;
        if (set->first != NULL) {
            slot = set->first;
            do {
                if (slot->task != NULL && slot->side == side) {
                    return;
                }
                slot = slot->next;
            } while (slot != NULL);
        }
        set = gSideSwarm;
        param.desc = set->desc;
        slot = SideSlot_Take(EftTask_Add(set->group, &gSideSwarmFxClass, &param), side);
        if (slot != NULL) {
            SideSlot_Add(&gSideSwarm->first, &gSideSwarm->last, slot);
        }
    }
}

void SideSwarm_Stop(s32 side) {
    SideSlot *slot;

    for (slot = gSideSwarm->first; slot != NULL; slot = slot->next) {
        if (slot->side == side) {
            if (slot->task != NULL) {
                SideSwarmWork *work = slot->task->work;

                if (work != NULL) {
                    work->flags |= SIDE_STOPS;
                    slot->task = NULL;
                    slot->flags = 0;
                    SideSlot_Remove(&gSideSwarm->first, &gSideSwarm->last, slot);
                }
                return;
            }
            slot->task = NULL;
            slot->flags = 0;
            SideSlot_Remove(&gSideSwarm->first, &gSideSwarm->last, slot);
        }
    }
}

SideSwarmSet *SideSwarm_GetSet(void) {
    return gSideSwarm;
}
