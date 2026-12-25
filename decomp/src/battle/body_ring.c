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

s32 func_001EBFD8(void);
void *func_001EBEB8(s32 heap, s32 size);
void func_001EBF50(s32 heap, void *ptr);
void func_001F3FD8(FxTexD *tex, void *file);
EftTask *func_001BC440(RingParam *param);
s32 func_001BC4B8(EftTask *task);
s32 func_001BC598(EftTask *task, f32 *pos);
s32 func_001BC8D0(EftTask *task, f32 time);
s32 func_001BCA90(EftTask *task, s32 kind);
f32 func_00207EE8(s32 side); /* guess: height of the fighter's head */
void func_00208DE8(s32 side, f32 *pos, s32 node);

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
    ring->size = func_00207EE8(ring->side) / HEIGHT_NORMAL;
    ring->time = RING_TIME;
    func_00208DE8(ring->side, ring->pos, NODE_CENTER);
    files = &gBodyRing->files;
    {
        s32 tex = 1;
        RingParam ringParam;

        ringParam = (RingParam){ 0.0f, ring->size, { 0.0f }, { 0.0f }, tex, &files->tex, &files->desc[tex],
                                 &files->color[tex], ring->side };
        Vec4_Copy(ringParam.pos, ring->pos);
        Vec4_Set(ringParam.dir, 0.0f, -1.0f, 0.0f, 1.0f);
        ring->ring = func_001BC440(&ringParam);
        func_001BCA90(ring->ring, 2);
    }
}

void BodyRing_TaskTerm(EftTask *task) {
    BodyRing *ring = task->work;

    func_001BC8D0(ring->ring, 1.0f);
    func_001BC4B8(ring->ring);
    ring->ring = NULL;
}

void BodyRing_TaskUpdate(EftTask *task) {
    BodyRing *ring = task->work;

    if (BtlScene_IsTimeStopped()) {
        return;
    }
    func_00208DE8(ring->side, ring->pos, NODE_CENTER);
    func_001BC598(ring->ring, ring->pos);
    ring->time -= 1.0f;
    if (ring->time <= 0.0f) {
        ring->flags |= RING_OVER;
    }
    if (ring->flags & RING_OVER) {
        func_001F3638(task);
    }
}

void BodyRing_TaskReset(EftTask *task) {
    func_001F3638(task);
}

void BodyRing_TaskPostUpdate(EftTask *task) {
}

void BodyRing_TaskDraw(EftTask *task) {
}

void BodyRing_Init(EftTask *task, void *param) {
    BodyRingFiles *files;

    gBodyRing = func_001EBEB8(func_001EBFD8(), sizeof(BodyRingSet));
    memset(gBodyRing, 0, sizeof(BodyRingSet));
    files = &gBodyRing->files;
    files->texFile = BtlScene_GetCommonEntry(FILE_TEX);
    func_001F3FD8(&files->tex, files->texFile);
    files->desc = (RingDesc *)BtlScene_GetCommonEntry(FILE_DESC);
    files->color = (RingColor *)BtlScene_GetCommonEntry(FILE_COLOR);
    gBodyRing->group = func_001F3048(task, SIDE_NUM, sizeof(BodyRing));
}

void BodyRing_Term(EftTask *task) {
    func_001EBF50(func_001EBFD8(), gBodyRing);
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
        func_001F3398(gBodyRing->group, &gBodyRingTaskClass, &param);
    }
}
