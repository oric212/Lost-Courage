#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/eft_task.h"
#include "battle/emitter.h"
#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/*
 * Swarms (swarm.c) at nine places of a fighter's body, which stay with the fighter and point away from the middle.
 * Only for the fighters 0x3D to 0x40, 0x56 and 0x57.
 */

#define NODE_TASK_MAX 3
#define NODE_MAX 15
#define NODE_USED 9
#define NODE_BODY_NUM 7 /* the first ones follow the middle of the body, one more each shoulder (guess) */
#define NODE_KIND_NUM 1 /* of swarms */

/* NodeSwarmWork.flags */
#define NODE_READY 0x1
#define NODE_STOPS 0x2
#define NODE_OVER 0x4

/* EftTask.state */
#define NODE_STATE_START 0
#define NODE_STATE_RUN 1
#define NODE_STATE_STOP 2
#define NODE_STATE_END 3

typedef struct {
    f32 x;
    f32 y;
    f32 z;
    f32 w;
} NodeVec;

typedef struct {
    f32 time[NODE_KIND_NUM];
    f32 size[NODE_KIND_NUM];
    u8 texIdx[NODE_KIND_NUM];
    u8 isOutward[NODE_KIND_NUM];
    u8 unkA[6];
    NodeVec offset[NODE_MAX]; /* 0x10; w of the last ones: the angle */
    VuVec center;           /* 0x100 */
    u8 unk110[0x80];
} NodeSwarmDesc; /* 0x190 */

typedef struct {
    u8 unk0[0x164];
} NodeSwarmLook; /* SwarmDesc in swarm.c */

typedef struct {
    u8 unk0[0x50];
} NodeSwarmColor; /* SwarmColor in swarm.c */

typedef struct {
    f32 time;
    f32 size;
    VuVec pos; /* 0x10 */
    VuVec dir;
    s32 texIdx; /* 0x30 */
    EmitTexSet *tex;
    NodeSwarmLook *desc;
    NodeSwarmColor *color;
    s32 side; /* 0x40 */
} SwarmParam; /* 0x50 */

typedef struct {
    NodeSwarmDesc *desc; /* for each fighter */
    EmitTexSet tex;      /* 0x8 */
    s32 unk110;
    NodeSwarmLook *look; /* 0x114 */
    NodeSwarmColor *color;
} NodeSwarmFiles; /* 0x120 */

typedef struct NodeSlot {
    EftTask *task;
    s32 side;
    s32 isUsed;
    struct NodeSlot *next; /* 0xC */
    struct NodeSlot *prev;
} NodeSlot; /* 0x14 */

typedef struct {
    NodeSwarmFiles files;
    NodeSlot *first; /* 0x120 */
    NodeSlot *last;
    NodeSlot slot[NODE_TASK_MAX]; /* 0x128 */
    EftGroup *group;              /* 0x164 */
} NodeSwarmMain; /* 0x168 */

typedef struct {
    NodeSwarmDesc *desc;
    s32 kind;
    s32 side;
} NodeSwarmParam;

typedef struct {
    NodeSwarmDesc *desc;
    EmitTexSet *tex;
    NodeSwarmLook *look;
    NodeSwarmColor *color;
    EftTask *swarm[NODE_MAX][NODE_KIND_NUM]; /* 0x10 */
    s32 unk4C;
    NodeVec pos[NODE_MAX];                   /* 0x50 */
    NodeVec dir[NODE_MAX];                   /* 0x140 */
    VuVec center;                            /* 0x230 */
    s32 without;                             /* 0x240: the place that is left out, -1: none */
    s32 side;
    f32 scale; /* 0x248 */
    u16 flags;
} NodeSwarmWork; /* 0x250 */

u32 *BtlScene_GetCommonEntry(s32 idx);
void TexSet_Read16(EmitTexSet *tex, void *file);
s32 Side_GetCharaId(s32 side); /* who the fighter is (guess) */
f32 Side_GetHeight(s32 side); /* guess: height of the fighter's head */
void Side_GetNodePos(s32 side, f32 *pos, s32 node);
void Side_GetNodeMtx(s32 side, VuMtx out, s32 node);
s32 Side_IsUsingBlast(s32 side);
s32 Side_IsUsingSkill(s32 side);
s32 Side_IsHit(s32 side);
s32 Side_BreaksWeakObjects(s32 side);
s32 Side_IsChargingKi(s32 side);
s32 Side_IsKiBursting(s32 side);
EftTask *Swarm_Create(SwarmParam *param);
s32 Swarm_Stop(EftTask *task);
s32 Swarm_IsReady(EftTask *task);
s32 Swarm_SetPos(EftTask *task, f32 *pos);
s32 Swarm_SetDir(EftTask *task, f32 *dir);
s32 Swarm_SetKind(EftTask *task, s32 kind);

void NodeSwarmMain_Init(EftTask *task, void *param);
void NodeSwarmMain_Update(EftTask *task);
void NodeSwarmMain_Reset(EftTask *task);
void NodeSwarmMain_Term(EftTask *task);
void NodeSwarm_Init(EftTask *task, void *param);
void NodeSwarm_Update(EftTask *task);
void NodeSwarm_PostUpdate(EftTask *task);
void NodeSwarm_Draw(EftTask *task);
void NodeSwarm_Reset(EftTask *task);
void NodeSwarm_Term(EftTask *task);
void NodeSwarm_Move(EftTask *task);
void NodeSwarm_AddSwarms(EftTask *task);
void NodeSwarm_PlaceSwarms(EftTask *task);
s32 NodeSwarm_IsActive(EftTask *task);
void NodeSwarm_StopSwarms(EftTask *task);
s32 NodeSlot_Free(EftTask *task, s32 side);
void NodeSlot_Add(NodeSlot **first, NodeSlot **last, NodeSlot *slot);
void NodeSlot_Remove(NodeSlot **first, NodeSlot **last, NodeSlot *slot);
NodeSlot *NodeSlot_New(EftTask *task, s32 side);
void NodeSwarm_Begin(s32 side);
void NodeSwarm_End(s32 side);

/* Only until the file is loaded. */
NodeSwarmDesc gNodeSwarmDesc = { { 1.0f }, { 1.0f }, { 0 }, { 1 } };

EftClass gNodeSwarmMainClass = {
    NodeSwarmMain_Update, NodeSwarmMain_Init, NodeSwarmMain_Term, NULL, NodeSwarmMain_Reset,
};
EftClass gNodeSwarmClass = {
    NodeSwarm_Update, NodeSwarm_Init, NodeSwarm_Term, NodeSwarm_PostUpdate, NodeSwarm_Reset, NodeSwarm_Draw,
};

NodeSwarmMain *gNodeSwarm = NULL;

void NodeSwarmMain_Init(EftTask *task, void *param) {
    NodeSwarmFiles *files;

    gNodeSwarm = EftHeap_Alloc(EftHeap_GetCur(), sizeof(NodeSwarmMain));
    memset(gNodeSwarm, 0, sizeof(NodeSwarmMain));
    gNodeSwarm->first = NULL;
    gNodeSwarm->last = NULL;
    files = &gNodeSwarm->files;
    files->desc = &gNodeSwarmDesc;
    files->desc = (NodeSwarmDesc *)BtlScene_GetCommonEntry(0x118);
    TexSet_Read16(&files->tex, BtlScene_GetCommonEntry(0x119));
    files->look = (NodeSwarmLook *)BtlScene_GetCommonEntry(0x11A);
    files->color = (NodeSwarmColor *)BtlScene_GetCommonEntry(0x117);
    gNodeSwarm->group = EftTask_MakeGroup(task, NODE_TASK_MAX, sizeof(NodeSwarmWork));
}

void NodeSwarmMain_Update(EftTask *task) {
    gNodeSwarm->files.tex.isSent = 0;
}

void NodeSwarmMain_Reset(EftTask *task) {
    NodeSwarm_End(0);
    NodeSwarm_End(1);
}

void NodeSwarmMain_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gNodeSwarm);
    gNodeSwarm = NULL;
}

void NodeSwarm_Init(EftTask *task, void *arg) {
    NodeSwarmWork *work = task->work;
    NodeSwarmParam *param = arg;
    NodeSwarmFiles *files = &gNodeSwarm->files;

    memset(work, 0, sizeof(NodeSwarmWork));
    work->desc = param->desc;
    work->tex = &files->tex;
    work->look = files->look;
    work->color = files->color;
    work->side = param->side;
    work->scale = Side_GetHeight(param->side) / 20.173162;
    work->flags |= NODE_READY;
    switch (param->kind) {
    case 2:
    case 4:
    case 5:
        work->without = 6;
        break;
    default:
        work->without = -1;
        break;
    }
    NodeSwarm_Move(task);
}

void NodeSwarm_Update(EftTask *task) {
    NodeSwarmWork *work = task->work;
    s32 isActive;

    if (!Side_IsChargingKi(work->side)) {
        work->flags |= NODE_STOPS;
    }
    if (Side_IsKiBursting(work->side)) {
        work->flags |= NODE_STOPS;
    }
    if (Side_IsUsingBlast(work->side)) {
        work->flags |= NODE_STOPS;
    }
    if (Side_IsUsingSkill(work->side)) {
        work->flags |= NODE_STOPS;
    }
    if (Side_BreaksWeakObjects(work->side)) {
        work->flags |= NODE_STOPS;
    }
    if (Side_IsHit(work->side)) {
        work->flags |= NODE_STOPS;
    }
    switch (task->state) {
    case NODE_STATE_START:
        if (!(work->flags & NODE_STOPS)) {
            NodeSwarm_AddSwarms(task);
        }
        task->state++;
        break;
    case NODE_STATE_RUN:
        task->state++;
        break;
    case NODE_STATE_STOP:
        isActive = NodeSwarm_IsActive(task);
        if (!isActive) {
            work->flags |= NODE_STOPS;
        }
        if (work->flags & NODE_STOPS) {
            if (isActive) {
                NodeSwarm_StopSwarms(task);
            }
            task->state++;
        }
        break;
    }
    NodeSwarm_Move(task);
    NodeSwarm_PlaceSwarms(task);
    NodeSwarm_IsActive(task);
    if (work->flags & NODE_OVER) {
        NodeSlot_Free(task, work->side);
        EftTask_End(task);
    }
}

void NodeSwarm_PostUpdate(EftTask *task) {
    NodeSwarmWork *work = task->work;

    if (task->state == NODE_STATE_END && !NodeSwarm_IsActive(task)) {
        work->flags |= NODE_OVER;
    }
}

void NodeSwarm_Draw(EftTask *task) {
}

void NodeSwarm_Reset(EftTask *task) {
    NodeSwarmWork *work = task->work;

    NodeSwarm_StopSwarms(task);
    NodeSlot_Free(task, work->side);
    EftTask_End(task);
}

void NodeSwarm_Term(EftTask *task) {
}

/* Where the places are now, and where each points. */
void NodeSwarm_Move(EftTask *task) {
    VuVec axisX;
    VuVec axisY;
    VuVec axisZ;
    VuVec move;
    VuVec from;
    VuVec to;
    VuMtx mtx;
    NodeSwarmWork *work = task->work;
    NodeSwarmDesc *desc = work->desc;
    s32 i;

    Side_GetNodeMtx(work->side, mtx, 0x2F);
    work->center[3] = 1.0f;
    Mtx_MulVec4(work->center, mtx, desc->center);
    for (i = 0; i < NODE_BODY_NUM; i++) {
        if (work->without != i) {
            desc->offset[i].w = 1.0f;
            Mtx_MulVec4(&work->pos[i].x, mtx, &desc->offset[i].x);
            Vec3_Sub(&work->dir[i].x, &work->pos[i].x, work->center);
            Vec3_Normalize(&work->dir[i].x, &work->dir[i].x);
        }
    }
    Side_GetNodePos(work->side, from, 0x11);
    Side_GetNodePos(work->side, to, 0x2E);
    Vec3_Sub(axisY, to, from);
    Vec3_Normalize(axisY, axisY);
    Side_GetNodePos(work->side, from, 0x13);
    Side_GetNodePos(work->side, to, 0x21);
    Vec3_Sub(axisX, to, from);
    Vec3_Normalize(axisX, axisX);
    Vec3_Cross(axisZ, axisX, axisY);
    for (i = NODE_BODY_NUM; i < NODE_BODY_NUM + 1; i++) {
        if (work->without != i) {
            Mtx_StoreIdentity(mtx);
            work->dir[i].x = cosf(desc->offset[i].w);
            work->dir[i].y = sinf(desc->offset[i].w);
            work->dir[i].z = 0.0f;
            work->dir[i].w = 1.0f;
            Vec3_Copy(mtx[0], axisX);
            Vec3_Copy(mtx[1], axisY);
            Vec3_Copy(mtx[2], axisZ);
            Mtx_MulVec4(&work->dir[i].x, mtx, &work->dir[i].x);
            Vec3_Scale(move, axisX, desc->offset[i].x);
            Vec3_Add(&work->pos[i].x, from, move);
            Vec3_Scale(move, axisY, desc->offset[i].y);
            Vec3_Add(&work->pos[i].x, &work->pos[i].x, move);
            Vec3_Scale(move, axisZ, desc->offset[i].z);
            Vec3_Add(&work->pos[i].x, &work->pos[i].x, move);
        }
    }
    Side_GetNodePos(work->side, from, 0x21);
    Side_GetNodePos(work->side, to, 0x13);
    Vec3_Sub(axisX, to, from);
    Vec3_Normalize(axisX, axisX);
    Vec3_Cross(axisZ, axisX, axisY);
    for (i = NODE_BODY_NUM + 1; i < NODE_USED; i++) {
        if (work->without != i) {
            Mtx_StoreIdentity(mtx);
            work->dir[i].x = cosf(desc->offset[i].w);
            work->dir[i].y = sinf(desc->offset[i].w);
            work->dir[i].z = 0.0f;
            work->dir[i].w = 1.0f;
            Vec3_Copy(mtx[0], axisX);
            Vec3_Copy(mtx[1], axisY);
            Vec3_Copy(mtx[2], axisZ);
            Mtx_MulVec4(&work->dir[i].x, mtx, &work->dir[i].x);
            Vec3_Scale(move, axisX, desc->offset[i].x);
            Vec3_Add(&work->pos[i].x, from, move);
            Vec3_Scale(move, axisY, desc->offset[i].y);
            Vec3_Add(&work->pos[i].x, &work->pos[i].x, move);
            Vec3_Scale(move, axisZ, desc->offset[i].z);
            Vec3_Add(&work->pos[i].x, &work->pos[i].x, move);
        }
    }
}

void NodeSwarm_AddSwarms(EftTask *task) {
    SwarmParam param;
    NodeSwarmWork *work = task->work;
    NodeSwarmDesc *desc = work->desc;
    s32 i;
    s32 j;

    for (i = 0; i < NODE_KIND_NUM; i++) {
        param = (SwarmParam){ desc->time[i], desc->size[i], { 0.0f }, { 0.0f }, desc->texIdx[i], work->tex,
                              &work->look[i], &work->color[i], work->side };
        for (j = 0; j < NODE_USED; j++) {
            if (work->without != j) {
                param.size = desc->size[i] * work->scale;
                Vec4_Copy(param.pos, &work->pos[j].x);
                Vec4_Copy(param.dir, &work->dir[j].x);
                if (!desc->isOutward[i]) {
                    Vec3_Scale(param.dir, param.dir, -1.0f);
                }
                work->swarm[j][i] = Swarm_Create(&param);
                Swarm_SetKind(work->swarm[j][i], 2);
            }
        }
    }
}

void NodeSwarm_PlaceSwarms(EftTask *task) {
    VuVec dir;
    NodeSwarmWork *work = task->work;
    NodeSwarmDesc *desc = work->desc;
    s32 i;
    s32 j;

    for (i = 0; i < NODE_KIND_NUM; i++) {
        for (j = 0; j < NODE_USED; j++) {
            if (work->without != j) {
                Swarm_SetPos(work->swarm[j][i], &work->pos[j].x);
                Vec3_Copy(dir, &work->dir[j].x);
                if (!desc->isOutward[i]) {
                    Vec3_Scale(dir, &work->dir[j].x, -1.0f);
                }
                Swarm_SetDir(work->swarm[j][i], dir);
            }
        }
    }
}

s32 NodeSwarm_IsActive(EftTask *task) {
    NodeSwarmWork *work = task->work;
    s32 isActive = 0;
    s32 i;
    s32 j;

    for (i = 0; i < NODE_KIND_NUM; i++) {
        for (j = 0; j < NODE_USED; j++) {
            if (work->without != j) {
                if (Swarm_IsReady(work->swarm[j][i])) {
                    isActive = 1;
                } else {
                    work->swarm[j][i] = NULL;
                }
            }
        }
    }
    return isActive;
}

void NodeSwarm_StopSwarms(EftTask *task) {
    NodeSwarmWork *work = task->work;
    s32 i;
    s32 j;

    for (i = 0; i < NODE_KIND_NUM; i++) {
        for (j = 0; j < NODE_USED; j++) {
            if (work->without != j) {
                Swarm_Stop(work->swarm[j][i]);
            }
        }
    }
}

s32 NodeSlot_Free(EftTask *task, s32 side) {
    NodeSlot *slot;

    for (slot = gNodeSwarm->first; slot != NULL; slot = slot->next) {
        if (slot->task == task) {
            slot->task = NULL;
            slot->isUsed = 0;
            NodeSlot_Remove(&gNodeSwarm->first, &gNodeSwarm->last, slot);
            return 1;
        }
    }
    return 0;
}

void NodeSlot_Add(NodeSlot **first, NodeSlot **last, NodeSlot *slot) {
    if (*first == NULL) {
        *first = slot;
        *last = slot;
    } else {
        slot->prev = *last;
        (*last)->next = slot;
        *last = slot;
    }
}

void NodeSlot_Remove(NodeSlot **first, NodeSlot **last, NodeSlot *slot) {
    NodeSlot *next = NULL;
    NodeSlot *prev = NULL;

    if (*first == NULL) {
        return;
    }
    if (slot->prev == NULL) {
        if (slot->next == NULL) {
            *first = NULL;
            *last = NULL;
        } else {
            *first = slot->next;
            (*first)->prev = NULL;
        }
    } else if (slot->next == NULL) {
        *last = slot->prev;
        (*last)->next = NULL;
    } else {
        next = slot->next;
        prev = slot->prev;
        next->prev = prev;
        prev->next = next;
    }
}

NodeSlot *NodeSlot_New(EftTask *task, s32 side) {
    NodeSlot *slot = gNodeSwarm->slot;
    s32 i;

    for (i = 0; i < NODE_TASK_MAX; i++, slot++) {
        if (!(slot->isUsed & 1)) {
            slot->task = task;
            slot->side = side;
            slot->isUsed = 1;
            slot->next = NULL;
            slot->prev = NULL;
            return slot;
        }
    }
    return NULL;
}

void NodeSwarm_Begin(s32 side) {
    NodeSwarmParam param = { NULL, 0, side };
    NodeSwarmFiles *files = &gNodeSwarm->files;
    NodeSlot *slot;

    if (gNodeSwarm == NULL) {
        return;
    }
    switch (Side_GetCharaId(side)) {
    case 0x3D:
    case 0x3E:
    case 0x3F:
    case 0x40:
        param.kind = Side_GetCharaId(side) - 0x3D;
        break;
    case 0x56:
    case 0x57:
        param.kind = Side_GetCharaId(side) - 0x52;
        break;
    default:
        return;
    }
    param.desc = &files->desc[param.kind];
    slot = NodeSlot_New(EftTask_Add(gNodeSwarm->group, &gNodeSwarmClass, &param), side);
    if (slot != NULL) {
        NodeSlot_Add(&gNodeSwarm->first, &gNodeSwarm->last, slot);
    }
}

void NodeSwarm_End(s32 side) {
    NodeSlot *slot;

    for (slot = gNodeSwarm->first; slot != NULL; slot = slot->next) {
        if (slot->side == side) {
            if (slot->task != NULL) {
                NodeSwarmWork *work = slot->task->work;

                if (work != NULL) {
                    work->flags |= NODE_STOPS;
                    slot->task = NULL;
                    slot->isUsed = 0;
                    NodeSlot_Remove(&gNodeSwarm->first, &gNodeSwarm->last, slot);
                }
                return;
            }
            slot->isUsed = 0;
            NodeSlot_Remove(&gNodeSwarm->first, &gNodeSwarm->last, slot);
        }
    }
}

NodeSwarmMain *NodeSwarm_GetMain(void) {
    return gNodeSwarm;
}
