#include "common.h"
#include "battle/battle_scene.h"
#include "battle/eft_task.h"
#include "battle/shot_fx.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/* A ring at a fighter's body for half a second. */

#define SIDE_NUM 2
#define RING_TIME 15.0f /* pictures */
#define HEIGHT_NORMAL 19.35f

#define FILE_TEX 0x55
#define FILE_DESC 0x56
#define FILE_COLOR 0x57

#define RING_OVER 1 /* BodyRing.flags */

typedef struct {
    s32 side;
} BodyRingParam;

typedef struct {
    s32 side;
    VuVec pos; /* 0x10 */
    f32 time;  /* 0x20 */
    f32 size;
    s32 flags;
    EftTask *ring;
} BodyRing; /* 0x30 */

typedef struct {
    u8 unk0[0x164];
} RingDesc;

typedef struct {
    u8 unk0[0x50];
} RingColor;

typedef struct {
    void *texFile;
    FxTexD tex;      /* 0x8 */
    RingDesc *desc;  /* 0x118 */
    RingColor *color;
} BodyRingFiles; /* 0x120 */

typedef struct {
    EftGroup *group;
    BodyRingFiles files; /* 0x8 */
} BodyRingSet; /* 0x128 */

typedef struct {
    f32 rate;
    f32 size;
    VuVec pos; /* 0x10 */
    VuVec dir;
    s32 tex; /* 0x30 */
    void *texSet;
    void *desc;
    void *color;
    s32 side; /* 0x40 */
} RingParam; /* 0x50: as `Fx4Param` in shot_fx.c */

s32 EftHeap_GetCur(void);
void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
void TexSet_Read16(FxTexD *tex, void *file);
EftTask *Swarm_Create(RingParam *param);
s32 Swarm_Stop(EftTask *task);
s32 Swarm_SetPos(EftTask *task, f32 *pos);
s32 Swarm_SetRest(EftTask *task, f32 time);
s32 Swarm_SetKind(EftTask *task, s32 kind);
f32 Side_GetHeight(s32 side); /* guess: height of the fighter's head */
void Side_GetNodePos(s32 side, f32 *pos, s32 node);

void BodyRing_Update(EftTask *task);
void BodyRing_Init(EftTask *task, void *param);
void BodyRing_Term(EftTask *task);
void BodyRing_TaskUpdate(EftTask *task);
void BodyRing_TaskInit(EftTask *task, void *param);
void BodyRing_TaskTerm(EftTask *task);
void BodyRing_TaskPostUpdate(EftTask *task);
void BodyRing_TaskReset(EftTask *task);
void BodyRing_TaskDraw(EftTask *task);

EftClass gBodyRingClass = { BodyRing_Update, BodyRing_Init, BodyRing_Term };
EftClass gBodyRingTaskClass = {
    BodyRing_TaskUpdate,     BodyRing_TaskInit,  BodyRing_TaskTerm,
    BodyRing_TaskPostUpdate, BodyRing_TaskReset, BodyRing_TaskDraw,
};

BodyRingSet *gBodyRing = NULL;

void BodyRing_TaskInit(EftTask *task, void *param) {
    BodyRing *ring = task->work;
    BodyRingFiles *files;

    memset(ring, 0, sizeof(BodyRing));
    ring->side = ((BodyRingParam *)param)->side;
    ring->size = Side_GetHeight(ring->side) / HEIGHT_NORMAL;
    ring->time = RING_TIME;
    Side_GetNodePos(ring->side, ring->pos, NODE_CENTER);
    files = &gBodyRing->files;
    {
        s32 tex = 1;
        RingParam ringParam;

        ringParam = (RingParam){ 0.0f, ring->size, { 0.0f }, { 0.0f }, tex, &files->tex, &files->desc[tex],
                                 &files->color[tex], ring->side };
        Vec4_Copy(ringParam.pos, ring->pos);
        Vec4_Set(ringParam.dir, 0.0f, -1.0f, 0.0f, 1.0f);
        ring->ring = Swarm_Create(&ringParam);
        Swarm_SetKind(ring->ring, 2);
    }
}

void BodyRing_TaskTerm(EftTask *task) {
    BodyRing *ring = task->work;

    Swarm_SetRest(ring->ring, 1.0f);
    Swarm_Stop(ring->ring);
    ring->ring = NULL;
}

void BodyRing_TaskUpdate(EftTask *task) {
    BodyRing *ring = task->work;

    if (BtlScene_IsTimeStopped()) {
        return;
    }
    Side_GetNodePos(ring->side, ring->pos, NODE_CENTER);
    Swarm_SetPos(ring->ring, ring->pos);
    ring->time -= 1.0f;
    if (ring->time <= 0.0f) {
        ring->flags |= RING_OVER;
    }
    if (ring->flags & RING_OVER) {
        EftTask_End(task);
    }
}

void BodyRing_TaskReset(EftTask *task) {
    EftTask_End(task);
}

void BodyRing_TaskPostUpdate(EftTask *task) {
}

void BodyRing_TaskDraw(EftTask *task) {
}

void BodyRing_Init(EftTask *task, void *param) {
    BodyRingFiles *files;

    gBodyRing = EftHeap_Alloc(EftHeap_GetCur(), sizeof(BodyRingSet));
    memset(gBodyRing, 0, sizeof(BodyRingSet));
    files = &gBodyRing->files;
    files->texFile = BtlScene_GetCommonEntry(FILE_TEX);
    TexSet_Read16(&files->tex, files->texFile);
    files->desc = (RingDesc *)BtlScene_GetCommonEntry(FILE_DESC);
    files->color = (RingColor *)BtlScene_GetCommonEntry(FILE_COLOR);
    gBodyRing->group = EftTask_MakeGroup(task, SIDE_NUM, sizeof(BodyRing));
}

void BodyRing_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gBodyRing);
    gBodyRing = NULL;
}

void BodyRing_Update(EftTask *task) {
    if (gBodyRing != NULL) {
        gBodyRing->files.tex.isSent = 0;
    }
}

void BodyRing_Start(s32 side) {
    if (gBodyRing != NULL) {
        BodyRingParam param;

        param.side = side;
        EftTask_Add(gBodyRing->group, &gBodyRingTaskClass, &param);
    }
}
