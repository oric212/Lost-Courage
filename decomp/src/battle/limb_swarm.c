#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/eft_task.h"
#include "battle/emitter.h"
#include "gfx/poly.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/*
 * Swarms along the limbs of a fighter, in the colour of its aura. Four at a time, each
 * at a random place between two joints in every picture. Not used by the game: its class is not among the sets
 * (eft_sets.c), and nothing calls LimbSwarm_Begin.
 */

void TexSet_Read16(EmitTexSet *tex, void *file);

#define LIMB_TASK_MAX 3
#define LIMB_NUM 10
#define LIMB_POINT_MAX 15
#define LIMB_POINT_USED 4 /* by one fighter */
#define LIMB_KIND_NUM 2   /* of swarms */
#define LIMB_EACH_NUM 2   /* swarms of a kind */
#define NODE_CENTER 0x2F

/* LimbSwarmWork.flags */
#define LIMB_READY 0x1
#define LIMB_STOPS 0x2
#define LIMB_OVER 0x4
#define LIMB_ENDS_ITSELF 0x8 /* the swarms are gone already */

enum { LIMB_STATE_START, LIMB_STATE_RUN, LIMB_STATE_END };

typedef struct {
    f32 time[LIMB_KIND_NUM];
    f32 size[LIMB_KIND_NUM];
    u8 unk10[LIMB_KIND_NUM];
    u8 texIdx[LIMB_KIND_NUM];
    s32 step; /* 0x14 */
    u8 unk18[0x80];
} LimbSwarmDesc; /* 0x98 */

typedef struct {
    u8 unk0[0x164];
} LimbSwarmLook;

typedef struct {
    u8 unk0[0x50];
} LimbSwarmColor;

typedef struct {
    LimbSwarmDesc *desc;
    EmitTexSet tex; /* 0x8 */
    s32 unk110;
    LimbSwarmLook *look; /* 0x114: for each kind */
    LimbSwarmColor *color;
} LimbSwarmFiles; /* 0x120 */

/* A limb in use. */
typedef struct LimbPoint {
    s32 limb;
    u16 isUsed;
    struct LimbPoint *next; /* 0x8 */
    struct LimbPoint *prev;
} LimbPoint; /* 0x10 */

typedef struct LimbSlot {
    EftTask *task;
    s32 side;
    s32 isUsed;
    struct LimbSlot *next; /* 0xC */
    struct LimbSlot *prev;
} LimbSlot; /* 0x14 */

typedef struct {
    LimbSwarmFiles files;
    LimbPoint point[LIMB_POINT_MAX]; /* 0x120 */
    LimbSlot *first; /* 0x210 */
    LimbSlot *last;
    LimbSlot slot[LIMB_TASK_MAX]; /* 0x218 */
    EftGroup *group; /* 0x254 */
} LimbSwarmMain; /* 0x258 */

typedef struct {
    LimbSwarmDesc *desc;
    VuVec pos; /* 0x10 */
    VuVec dir;
    s32 color; /* 0x30 */
    s32 side;
} LimbSwarmParam; /* 0x40 */

/* Two joints and how many places there are between them. */
typedef struct {
    s32 from;
    s32 to;
    s32 num;
    u16 flags;
} Limb; /* 0x10 */

typedef struct {
    s32 from;
    s32 to;
} LimbNodes;

typedef struct {
    LimbSwarmDesc *desc;
    EmitTexSet *tex;
    LimbSwarmLook *look;
    LimbSwarmColor *colors;
    EftTask *swarm[LIMB_KIND_NUM][LIMB_EACH_NUM]; /* 0x10 */
    Limb limb[LIMB_NUM]; /* 0x20 */
    VuVec pos[LIMB_KIND_NUM][LIMB_EACH_NUM]; /* 0xC0 */
    VuVec dir; /* 0x100 */
    s32 side; /* 0x110 */
    s32 color;
    s32 num; /* of points */
    f32 age;
    f32 scale; /* 0x120 */
    LimbPoint *first;
    LimbPoint *last;
    u16 flags; /* 0x12C */
} LimbSwarmWork; /* 0x130 */

/* The parameter of a swarm (swarm.c). */
typedef struct {
    f32 time;
    f32 size;
    VuVec pos; /* 0x10 */
    VuVec dir;
    s32 texIdx; /* 0x30 */
    EmitTexSet *tex;
    LimbSwarmLook *desc;
    LimbSwarmColor *color;
    s32 side; /* 0x40 */
} SwarmParam; /* 0x50 */

EftTask *Swarm_Create(SwarmParam *param);
s32 Swarm_Stop(EftTask *task);
s32 Swarm_IsReady(EftTask *task);
s32 Swarm_SetPos(EftTask *task, f32 *pos);
s32 Swarm_SetDir(EftTask *task, f32 *dir);
s32 Swarm_SetTex(EftTask *task, EmitTexSet *tex, s32 image, s32 clut);
s32 Swarm_SetLeaves(EftTask *task, u8 isOn);
s32 Swarm_SetKind(EftTask *task, s32 kind);
f32 Side_GetHeight(s32 side); /* guess: height of the fighter's head */
s32 Side_GetAuraColor(s32 side); /* the aura's colour */
void Side_GetAngles(s32 side, f32 *angles);
void Side_GetNodePos(s32 side, f32 *pos, s32 node);

void LimbSwarmMain_Update(EftTask *task);
void LimbSwarmMain_Init(EftTask *task, void *param);
void LimbSwarmMain_Term(EftTask *task);
void LimbSwarmMain_Reset(EftTask *task);
void LimbSwarm_Update(EftTask *task);
void LimbSwarm_Init(EftTask *task, void *param);
void LimbSwarm_Term(EftTask *task);
void LimbSwarm_PostUpdate(EftTask *task);
void LimbSwarm_Reset(EftTask *task);
void LimbSwarm_Move(EftTask *task);
void Limb_Set(Limb *limb, s32 from, s32 to, s32 num);
void Limb_GetPlace(Limb *limb, f32 *out, s32 side);
void LimbSwarm_AddSwarms(EftTask *task);
void LimbSwarm_PlaceSwarms(EftTask *task);
s32 LimbSwarm_IsActive(EftTask *task);
void LimbSwarm_StopSwarms(EftTask *task);
s32 LimbSwarm_AddPoints(EftTask *task);
s32 LimbSwarm_ChooseLimb(LimbSwarmWork *work);
void LimbPoint_Add(LimbPoint **first, LimbPoint **last, LimbPoint *point);
void LimbPoint_Remove(LimbPoint **first, LimbPoint **last, LimbPoint *point);
LimbPoint *LimbPoint_New(void);
s32 LimbSlot_Free(EftTask *task, s32 side);
void LimbSlot_Add(LimbSlot **first, LimbSlot **last, LimbSlot *slot);
void LimbSlot_Remove(LimbSlot **first, LimbSlot **last, LimbSlot *slot);
LimbSlot *LimbSlot_New(EftTask *task, s32 side);

/* Replaced by a file's at once. */
LimbSwarmDesc gLimbSwarmDesc = { { 1.0f, 1.0f }, { 1.0f, 1.0f }, { 1, 1 }, { 0, 0 }, 1 };

LimbNodes gLimbNodes[LIMB_NUM] = {
    { 0x23, 0x22 }, { 0x22, 0x20 }, { 0xF, 0xE }, { 0xE, 0xD }, { 0x15, 0x14 },
    { 0x14, 0x12 }, { 0xB, 0xA }, { 0xA, 9 }, { 3, 0x2E }, { 0x2E, 0x30 },
};

EftClass gLimbSwarmMainClass = {
    LimbSwarmMain_Update, LimbSwarmMain_Init, LimbSwarmMain_Term, NULL, LimbSwarmMain_Reset, NULL,
};
EftClass gLimbSwarmClass = {
    LimbSwarm_Update, LimbSwarm_Init, LimbSwarm_Term, LimbSwarm_PostUpdate, LimbSwarm_Reset, NULL,
};

LimbSwarmMain *gLimbSwarm = NULL;

void LimbSwarmMain_Init(EftTask *task, void *param) {
    LimbSwarmFiles *files;

    gLimbSwarm = EftHeap_Alloc(EftHeap_GetCur(), sizeof(LimbSwarmMain));
    memset(gLimbSwarm, 0, sizeof(LimbSwarmMain));
    gLimbSwarm->first = NULL;
    gLimbSwarm->last = NULL;
    files = &gLimbSwarm->files;
    files->desc = &gLimbSwarmDesc;
    files->desc = (LimbSwarmDesc *)BtlScene_GetCommonEntry(0x114);
    TexSet_Read16(&files->tex, BtlScene_GetCommonEntry(0x115));
    files->look = (LimbSwarmLook *)BtlScene_GetCommonEntry(0x116);
    files->color = (LimbSwarmColor *)BtlScene_GetCommonEntry(0x113);
    gLimbSwarm->group = EftTask_MakeGroup(task, LIMB_TASK_MAX, sizeof(LimbSwarmWork));
}

void LimbSwarmMain_Update(EftTask *task) {
    gLimbSwarm->files.tex.isSent = 0;
}

void LimbSwarmMain_Reset(EftTask *task) {
    LimbSlot *slot;

    if (gLimbSwarm == NULL) {
        return;
    }
    slot = gLimbSwarm->first;
    if (slot == NULL) {
        return;
    }
    for (; slot != NULL; slot = slot->next) {
        slot->task = NULL;
        slot->isUsed = 0;
        LimbSlot_Remove(&gLimbSwarm->first, &gLimbSwarm->last, slot);
    }
    memset(gLimbSwarm->slot, 0, sizeof(gLimbSwarm->slot));
    memset(gLimbSwarm->point, 0, sizeof(gLimbSwarm->point));
}

void LimbSwarmMain_Term(EftTask *task) {
    LimbSwarmMain_Reset(task);
    EftHeap_Free(EftHeap_GetCur(), gLimbSwarm);
    gLimbSwarm = NULL;
}

void LimbSwarm_Init(EftTask *task, void *arg) {
    LimbSwarmWork *work = task->work;
    LimbSwarmParam *param = arg;
    LimbSwarmFiles *files = &gLimbSwarm->files;
    s32 i;
    s32 j;

    memset(work, 0, sizeof(LimbSwarmWork));
    work->color = param->color;
    work->desc = files->desc;
    work->tex = &files->tex;
    work->look = files->look;
    work->colors = &files->color[work->color];
    work->side = param->side;
    work->scale = Side_GetHeight(param->side) / 19.35f;
    work->first = NULL;
    work->last = NULL;
    for (i = 0; i < LIMB_KIND_NUM; i++) {
        for (j = 0; j < LIMB_EACH_NUM; j++) {
            Side_GetNodePos(param->side, work->pos[i][j], NODE_CENTER);
        }
    }
    Vec4_Set(work->dir, 0.0f, 0.0f, 1.0f, 1.0f);
    for (i = 0; i < LIMB_NUM; i++) {
        Limb_Set(&work->limb[i], gLimbNodes[i].from, gLimbNodes[i].to, Rand_IntRange(3, 5));
    }
    LimbSwarm_AddPoints(task);
    for (i = 0; i < LIMB_KIND_NUM; i++) {
        for (j = 0; j < LIMB_EACH_NUM; j++) {
            work->swarm[i][j] = NULL;
        }
    }
    work->flags |= LIMB_READY;
}

void LimbSwarm_Update(EftTask *task) {
    LimbSwarmWork *work = task->work;

    if (gBattle->flags & BATTLE_FLAG_100) {
        return;
    }
    switch (task->state) {
    case LIMB_STATE_START:
        LimbSwarm_AddSwarms(task);
        task->state++;
        break;
    case LIMB_STATE_RUN:
        if (!LimbSwarm_IsActive(task)) {
            work->flags |= LIMB_STOPS | LIMB_ENDS_ITSELF;
        }
        if (work->flags & LIMB_STOPS) {
            if (!(work->flags & LIMB_ENDS_ITSELF)) {
                LimbSwarm_StopSwarms(task);
            }
            task->state++;
        }
        break;
    }
    if (!(work->flags & LIMB_OVER)) {
        LimbSwarm_Move(task);
        if (!LimbSwarm_IsActive(task) && !(work->flags & LIMB_STOPS)) {
            work->flags |= LIMB_STOPS | LIMB_ENDS_ITSELF;
        }
    }
    if (work->flags & LIMB_OVER) {
        LimbSlot_Free(task, work->side);
        EftTask_End(task);
    }
}

void LimbSwarm_PostUpdate(EftTask *task) {
    LimbSwarmWork *work = task->work;

    if (task->state == LIMB_STATE_END && !LimbSwarm_IsActive(task)) {
        work->flags |= LIMB_OVER;
    }
}

void LimbSwarm_Reset(EftTask *task) {
    LimbSwarmWork *work = task->work;

    LimbSwarm_StopSwarms(task);
    LimbSlot_Free(task, work->side);
    EftTask_End(task);
}

void LimbSwarm_Term(EftTask *task) {
    LimbSwarmWork *work = task->work;
    LimbPoint *point;
    s32 i;
    s32 j;

    for (i = 0; i < LIMB_KIND_NUM; i++) {
        for (j = 0; j < LIMB_EACH_NUM; j++) {
            work->swarm[i][j] = NULL;
        }
    }
    if (work->first == NULL) {
        return;
    }
    for (point = work->first; point != NULL; point = point->next) {
        point->isUsed = 0;
        LimbPoint_Remove(&work->first, &work->last, point);
        work->num--;
    }
}

/* Every swarm takes the limb at the head of the list, which is then given back. */
void LimbSwarm_Move(EftTask *task) {
    VuMtx turn;
    VuVec angles;
    LimbSwarmWork *work = task->work;
    LimbSwarmDesc *desc = work->desc;
    LimbPoint *point;
    s32 i;
    s32 j;

    Mtx_StoreIdentity(turn);
    Side_GetAngles(work->side, angles);
    Mtx_RotateZXY(turn, turn, angles);
    Mtx_MulVec4(work->dir, turn, work->dir);
    for (i = 0; i < LIMB_KIND_NUM; i++) {
        for (j = 0; j < LIMB_EACH_NUM; j++) {
            s32 limb;

            point = work->first;
            limb = 0;
            if (point != NULL) {
                limb = point->limb;
            }
            Limb_GetPlace(&work->limb[limb], work->pos[i][j], work->side);
            if (point != NULL) {
                point->isUsed = 0;
                LimbPoint_Remove(&work->first, &work->last, point);
                work->num--;
            }
        }
    }
    if ((s32)work->age % desc->step == 0) {
        /* nothing: the original has only the check of the division left */
    }
    LimbSwarm_AddPoints(task);
    LimbSwarm_PlaceSwarms(task);
    work->age += 1.0f;
}

void Limb_Set(Limb *limb, s32 from, s32 to, s32 num) {
    limb->from = from;
    limb->to = to;
    limb->num = num;
    limb->flags |= 1;
}

/* A random place between the two joints. */
void Limb_GetPlace(Limb *limb, f32 *out, s32 side) {
    VuVec from;
    VuVec to;
    VuVec step;
    VuVec move;

    Side_GetNodePos(side, from, limb->from);
    Side_GetNodePos(side, to, limb->to);
    Vec3_Sub(step, to, from);
    Vec3_Div(step, step, limb->num);
    Vec3_Scale(move, step, Rand_FloatRange(0.0f, limb->num));
    Vec3_Add(out, from, move);
}

void LimbSwarm_AddSwarms(EftTask *task) {
    SwarmParam param;
    LimbSwarmWork *work = task->work;
    LimbSwarmDesc *desc = work->desc;
    s32 i;
    s32 j;

    for (i = 0; i < LIMB_KIND_NUM; i++) {
        param = (SwarmParam){ desc->time[i], desc->size[i], { 0.0f }, { 0.0f }, desc->texIdx[i], work->tex,
                              &work->look[i], &work->colors[i], work->side };
        param.size = desc->size[i] * work->scale;
        Vec3_Copy(param.dir, work->dir);
        if (desc->unk10 == NULL) { /* never: the address, not the value */
            Vec3_Scale(param.dir, param.dir, -1.0f);
        }
        for (j = 0; j < LIMB_EACH_NUM; j++) {
            Vec3_Copy(param.pos, work->pos[i][j]);
            work->swarm[i][j] = Swarm_Create(&param);
            Swarm_SetTex(work->swarm[i][j], work->tex, desc->texIdx[i], desc->texIdx[i] + work->color);
            Swarm_SetLeaves(work->swarm[i][j], 0);
            Swarm_SetKind(work->swarm[i][j], 2);
        }
    }
}

void LimbSwarm_PlaceSwarms(EftTask *task) {
    LimbSwarmWork *work = task->work;
    s32 i;
    s32 j;

    for (i = 0; i < LIMB_KIND_NUM; i++) {
        for (j = 0; j < LIMB_EACH_NUM; j++) {
            Swarm_SetPos(work->swarm[i][j], work->pos[i][j]);
            Swarm_SetDir(work->swarm[i][j], work->dir);
        }
    }
}

s32 LimbSwarm_IsActive(EftTask *task) {
    LimbSwarmWork *work = task->work;
    s32 isActive = 0;
    s32 i;
    s32 j;

    for (i = 0; i < LIMB_KIND_NUM; i++) {
        for (j = 0; j < LIMB_EACH_NUM; j++) {
            if (Swarm_IsReady(work->swarm[i][j])) {
                isActive = 1;
            } else {
                work->swarm[i][j] = NULL;
            }
        }
    }
    return isActive;
}

void LimbSwarm_StopSwarms(EftTask *task) {
    LimbSwarmWork *work = task->work;
    s32 i;
    s32 j;

    for (i = 0; i < LIMB_KIND_NUM; i++) {
        for (j = 0; j < LIMB_EACH_NUM; j++) {
            Swarm_Stop(work->swarm[i][j]);
        }
    }
}

/* Chooses limbs that are not in the list yet. */
s32 LimbSwarm_AddPoints(EftTask *task) {
    LimbSwarmWork *work = task->work;
    s32 limb = -1;

    while (work->num < LIMB_POINT_USED) {
        limb = LimbSwarm_ChooseLimb(work);
        if (limb >= 0) {
            LimbPoint *point = LimbPoint_New();

            if (point == NULL) {
                return -1;
            }
            point->next = NULL;
            point->prev = NULL;
            point->limb = limb;
            point->isUsed = 1;
            LimbPoint_Add(&work->first, &work->last, point);
            work->num++;
        }
    }
    return limb;
}

/* -1: the chosen one is taken. */
s32 LimbSwarm_ChooseLimb(LimbSwarmWork *work) {
    LimbPoint *point = work->first;
    s32 limb = Rand_IntRange(0, LIMB_NUM - 1);

    for (; point != NULL; point = point->next) {
        if (point->limb == limb) {
            return -1;
        }
    }
    return limb;
}

void LimbPoint_Add(LimbPoint **first, LimbPoint **last, LimbPoint *point) {
    if (*first == NULL) {
        *first = point;
        *last = point;
    } else {
        point->prev = *last;
        (*last)->next = point;
        *last = point;
    }
}

void LimbPoint_Remove(LimbPoint **first, LimbPoint **last, LimbPoint *point) {
    LimbPoint *next = NULL;
    LimbPoint *prev = NULL;

    if (*first == NULL) {
        return;
    }
    if (point->prev == NULL) {
        if (point->next == NULL) {
            *first = NULL;
            *last = NULL;
        } else {
            *first = point->next;
            (*first)->prev = NULL;
        }
    } else if (point->next == NULL) {
        *last = point->prev;
        (*last)->next = NULL;
    } else {
        next = point->next;
        prev = point->prev;
        next->prev = prev;
        prev->next = next;
    }
}

LimbPoint *LimbPoint_New(void) {
    LimbPoint *point = gLimbSwarm->point;
    s32 i;

    for (i = 0; i < LIMB_POINT_MAX; i++, point++) {
        if (point->isUsed == 0) {
            return point;
        }
    }
    return NULL;
}

s32 LimbSlot_Free(EftTask *task, s32 side) {
    LimbSlot *slot;

    for (slot = gLimbSwarm->first; slot != NULL; slot = slot->next) {
        if (slot->task == task) {
            slot->task = NULL;
            slot->isUsed = 0;
            LimbSlot_Remove(&gLimbSwarm->first, &gLimbSwarm->last, slot);
            return 1;
        }
    }
    return 0;
}

void LimbSlot_Add(LimbSlot **first, LimbSlot **last, LimbSlot *slot) {
    if (*first == NULL) {
        *first = slot;
        *last = slot;
    } else {
        slot->prev = *last;
        (*last)->next = slot;
        *last = slot;
    }
}

void LimbSlot_Remove(LimbSlot **first, LimbSlot **last, LimbSlot *slot) {
    LimbSlot *next = NULL;
    LimbSlot *prev = NULL;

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

LimbSlot *LimbSlot_New(EftTask *task, s32 side) {
    LimbSlot *slot = gLimbSwarm->slot;
    s32 i;

    for (i = 0; i < LIMB_TASK_MAX; i++, slot++) {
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

/* `color` is not used: the colour of the aura takes its place. */
void LimbSwarm_Begin(s32 side, s32 color) {
    LimbSwarmParam param = { NULL, { 0.0f }, { 0.0f }, color, side };
    LimbSwarmFiles *files = &gLimbSwarm->files;
    LimbSlot *slot;
    LimbSlot *newSlot;

    if (gLimbSwarm == NULL) {
        return;
    }
    for (slot = gLimbSwarm->first; slot != NULL; slot = slot->next) {
        if (slot->side == side && slot->task != NULL) {
            return;
        }
    }
    param.color = Side_GetAuraColor(side);
    if (param.color == 7) {
        param.color = 0;
    }
    if (param.color == 8) {
        param.color = 2;
    }
    param.desc = files->desc;
    newSlot = LimbSlot_New(EftTask_Add(gLimbSwarm->group, &gLimbSwarmClass, &param), side);
    if (newSlot != NULL) {
        LimbSlot_Add(&gLimbSwarm->first, &gLimbSwarm->last, newSlot);
    }
}

void LimbSwarm_End(s32 side) {
    LimbSlot *slot;

    if (gLimbSwarm == NULL) {
        return;
    }
    for (slot = gLimbSwarm->first; slot != NULL; slot = slot->next) {
        if (slot->side == side) {
            if (slot->task != NULL) {
                LimbSwarmWork *work = slot->task->work;

                if (work != NULL) {
                    work->flags |= LIMB_STOPS;
                }
                return;
            }
            slot->task = NULL;
            slot->isUsed = 0;
            LimbSlot_Remove(&gLimbSwarm->first, &gLimbSwarm->last, slot);
        }
    }
}

LimbSwarmMain *LimbSwarm_GetMain(void) {
    return gLimbSwarm;
}
