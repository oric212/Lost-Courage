#include "include_asm.h"
#include "common.h"
#include "battle/limb_fx.h"
#include "sys/lib.h"

/* The effect of limb_fx.c at two limbs of a fighter at once. Nothing calls `TwinFx_Start`. */

#define FILE_RING 0x104
#define FILE_GLOW 0x109
#define FILE_GLOW_COLOR 0x103

#define TWIN_NUM 2

#define NODE_LEFT 0x14 /* guess */
#define NODE_LEFT_END 0x15
#define NODE_RIGHT 0x22 /* guess */
#define NODE_RIGHT_END 0x23

typedef struct {
    LimbDesc *desc;
    s32 side;
    s32 color;
} TwinFxParam; /* 0xC */

typedef struct {
    LimbDesc *desc;
    EmitTexSet *ringTex;
    LimbRingDesc *ringDesc;
    LimbRingColor *ringColor;
    EftTask *ring[TWIN_NUM][LIMB_RING_NUM]; /* 0x10 */
    EmitTexSet *glowTex; /* 0x28 */
    void *glowDesc;
    LimbGlowColor *glowColor;
    EftTask *glow[TWIN_NUM]; /* 0x34 */
    VuVec pos[TWIN_NUM]; /* 0x40 */
    VuVec dir[TWIN_NUM];
    s32 side; /* 0x80 */
    s32 color;
    u16 flags; /* 0x88 */
} TwinFxWork; /* 0x90 */

/* Only written. */
LimbDesc gTwinFxDescDefault = { { 0.0f }, { 0.0f }, 1.0f, 1.0f, { 0, 0, 0 }, 0, { 0, 0, 0 }, 1 };

void TwinFx_TaskUpdate(EftTask *task);
void TwinFx_TaskInit(EftTask *task, void *param);
void TwinFx_TaskTerm(EftTask *task);
void TwinFx_TaskPostUpdate(EftTask *task);
void TwinFx_TaskReset(EftTask *task);
void TwinFxSet_Update(EftTask *task);
void TwinFxSet_Init(EftTask *task, void *param);
void TwinFxSet_Term(EftTask *task);
void TwinFxSet_Reset(EftTask *task);

EftClass gTwinFxSetClass = { TwinFxSet_Update, TwinFxSet_Init, TwinFxSet_Term, NULL, TwinFxSet_Reset };
EftClass gTwinFxClass = { TwinFx_TaskUpdate, TwinFx_TaskInit, TwinFx_TaskTerm, TwinFx_TaskPostUpdate, TwinFx_TaskReset };

LimbSet *gTwinFx = NULL;

void TwinFx_AddRings(EftTask *task);
void TwinFx_MoveRings(EftTask *task);
s32 TwinFx_HasRings(EftTask *task);
void TwinFx_StopRings(EftTask *task);
void TwinFx_AddGlow(EftTask *task);
void TwinFx_MoveGlow(EftTask *task);
s32 TwinFx_HasGlow(EftTask *task);
void TwinFx_StopGlow(EftTask *task);
s32 TwinFx_FreeSlot(EftTask *task, s32 side);
void TwinFx_LinkSlot(LimbSlot **first, LimbSlot **last, LimbSlot *slot);
void TwinFx_UnlinkSlot(LimbSlot **first, LimbSlot **last, LimbSlot *slot);
void TwinFx_Stop(s32 side);

void TwinFxSet_Init(EftTask *task, void *param) {
    LimbSet *set;
    s32 i;

    gTwinFx = func_001EBEB8(func_001EBFD8(), sizeof(LimbSet));
    memset(gTwinFx, 0, sizeof(LimbSet));
    gTwinFx->first = NULL;
    gTwinFx->last = NULL;
    set = gTwinFx;
    for (i = 0; i < LIMB_RING_NUM; i++) {
        gTwinFxDescDefault.rate[i] = 1.0f;
        gTwinFxDescDefault.size[i] = 1.0f;
        gTwinFxDescDefault.isAhead[i] = 1;
    }
    set->desc = (LimbDesc *)BtlScene_GetCommonEntry(FILE_RING);
    func_001F3FD8(&set->ring.tex, BtlScene_GetCommonEntry(FILE_RING + 1));
    set->ring.desc = (LimbRingDesc *)BtlScene_GetCommonEntry(FILE_RING + 2);
    set->ring.color = (LimbRingColor(*)[LIMB_RING_NUM])BtlScene_GetCommonEntry(FILE_RING + 3);
    func_001F3FD8(&set->glow.tex, BtlScene_GetCommonEntry(FILE_RING + 4));
    set->glow.desc = BtlScene_GetCommonEntry(FILE_GLOW);
    set->glow.color = (LimbGlowColor *)BtlScene_GetCommonEntry(FILE_GLOW_COLOR);
    gTwinFx->group = func_001F3048(task, LIMB_SLOT_NUM, sizeof(TwinFxWork));
}

void TwinFxSet_Update(EftTask *task) {
    LimbSet *set = gTwinFx;

    set->ring.tex.isSent = 0;
    set->glow.tex.isSent = 0;
}

void TwinFxSet_Reset(EftTask *task) {
    TwinFx_Stop(0);
    TwinFx_Stop(0);
}

void TwinFxSet_Term(EftTask *task) {
    func_001EBF50(func_001EBFD8(), gTwinFx);
    gTwinFx = NULL;
}

void TwinFx_TaskInit(EftTask *task, void *arg) {
    TwinFxParam *param = arg;
    LimbSet *set = gTwinFx;
    TwinFxWork *work = task->work;

    memset(work, 0, sizeof(TwinFxWork));
    work->desc = set->desc;
    work->ringTex = &set->ring.tex;
    work->ringDesc = set->ring.desc;
    work->ringColor = set->ring.color[param->color];
    work->glowTex = &set->glow.tex;
    work->glowDesc = set->glow.desc;
    work->glowColor = &set->glow.color[param->color];
    work->side = param->side;
    work->color = param->color;
    work->flags |= LIMB_ON;
}

void TwinFx_TaskUpdate(EftTask *task) {
    TwinFxWork *work = task->work;
    TwinFxWork *self;
    VuVec to;
    VuVec from;
    VuVec dir;
    s32 isOn;

    switch (task->state) {
        case LIMB_BEGIN:
            TwinFx_AddRings(task);
            TwinFx_AddGlow(task);
            task->state++;
            break;
        case LIMB_WAIT:
            task->state++;
            break;
        case LIMB_RUN:
            TwinFx_HasRings(task);
            isOn = TwinFx_HasGlow(task);
            if (!isOn) {
                work->flags |= LIMB_STOP;
            }
            if (work->flags & LIMB_STOP) {
                if (isOn) {
                    TwinFx_StopRings(task);
                    TwinFx_StopGlow(task);
                }
                task->state++;
            }
            break;
    }
    self = task->work;
    func_00208DE8(self->side, to, NODE_LEFT_END);
    func_00208DE8(self->side, from, NODE_LEFT);
    Vec3_Sub(dir, to, from);
    Vec3_Normalize(dir, dir);
    Vec3_Copy(self->dir[0], dir);
    Vec3_Copy(self->pos[0], to);
    func_00208DE8(self->side, to, NODE_RIGHT_END);
    func_00208DE8(self->side, from, NODE_RIGHT);
    Vec3_Sub(dir, to, from);
    Vec3_Normalize(dir, dir);
    Vec3_Copy(self->dir[1], dir);
    Vec3_Copy(self->pos[1], to);
    TwinFx_MoveGlow(task);
    TwinFx_MoveRings(task);
    TwinFx_HasGlow(task);
    TwinFx_HasRings(task);
    if (work->flags & LIMB_FREE) {
        TwinFx_FreeSlot(task, work->side);
        func_001F3638(task);
    }
}

void TwinFx_TaskPostUpdate(EftTask *task) {
    TwinFxWork *work = task->work;

    if (task->state == LIMB_END && !TwinFx_HasRings(task) && !TwinFx_HasGlow(task)) {
        work->flags |= LIMB_FREE;
    }
}

void TwinFx_TaskReset(EftTask *task) {
    TwinFxWork *work = task->work;

    TwinFx_FreeSlot(task, work->side);
    func_001F3638(task);
}

void TwinFx_TaskTerm(EftTask *task) {
}

#ifdef NON_MATCHING
/* Two instructions of the first `memset` call are in another order. */
void TwinFx_AddRings(EftTask *task) {
    TwinFxWork *work = task->work;
    LimbDesc *desc = work->desc;
    s32 i;
    s32 j;

    for (i = 0; i < LIMB_RING_NUM; i++) {
        LimbRingParam param;

        param = (LimbRingParam){ desc->rate[i], desc->size[i], { 0.0f }, { 0.0f }, desc->tex[i], work->ringTex,
                                 &work->ringDesc[i], &work->ringColor[i], work->side };
        for (j = 0; j < TWIN_NUM; j++) {
            Vec4_Copy(param.pos, work->pos[j]);
            Vec4_Copy(param.dir, work->dir[j]);
            if (!desc->isAhead[i]) {
                Vec3_Scale(param.dir, param.dir, -1.0f);
            }
            work->ring[j][i] = func_001BC440(&param);
            func_001BC918(work->ring[j][i], work->ringTex, desc->tex[i], desc->tex[i] + work->color);
        }
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/twin_fx", TwinFx_AddRings);
#endif

void TwinFx_MoveRings(EftTask *task) {
    TwinFxWork *work = task->work;
    s32 i;
    s32 j;

    for (i = 0; i < LIMB_RING_NUM; i++) {
        for (j = 0; j < TWIN_NUM; j++) {
            func_001BC598(work->ring[j][i], work->pos[j]);
            func_001BC778(work->ring[j][i], work->dir[j]);
        }
    }
}

s32 TwinFx_HasRings(EftTask *task) {
    TwinFxWork *work = task->work;
    s32 isOn = 0;
    s32 i;
    s32 j;

    for (i = 0; i < LIMB_RING_NUM; i++) {
        for (j = 0; j < TWIN_NUM; j++) {
            if (func_001BC558(work->ring[j][i])) {
                isOn = 1;
            } else {
                work->ring[j][i] = NULL;
            }
        }
    }
    return isOn;
}

void TwinFx_StopRings(EftTask *task) {
    TwinFxWork *work = task->work;
    s32 i;
    s32 j;

    for (i = 0; i < LIMB_RING_NUM; i++) {
        for (j = 0; j < TWIN_NUM; j++) {
            func_001BC4B8(work->ring[j][i]);
        }
    }
}

void TwinFx_AddGlow(EftTask *task) {
    TwinFxWork *work = task->work;
    LimbDesc *desc = work->desc;
    LimbGlowParam param;
    s32 i;

    param = (LimbGlowParam){ work->side, desc->glowTex, desc->glowRate, desc->glowSize, { 0.0f }, { 0.0f },
                             work->glowTex, work->glowDesc, work->glowColor };
    for (i = 0; i < TWIN_NUM; i++) {
        Vec3_Copy(param.pos, work->pos[i]);
        Vec3_Copy(param.dir, work->dir[i]);
        if (!desc->isGlowAhead) {
            Vec3_Scale(param.dir, param.dir, -1.0f);
        }
        work->glow[i] = func_001CC978(&param);
        func_001CCC68(work->glow[i], work->glowTex, desc->glowTex, desc->glowTex + work->color);
    }
}

void TwinFx_MoveGlow(EftTask *task) {
    TwinFxWork *work = task->work;
    s32 i;

    for (i = 0; i < TWIN_NUM; i++) {
        func_001CCAC8(work->glow[i], work->pos[i]);
        func_001CCB20(work->glow[i], work->dir[i]);
    }
}

s32 TwinFx_HasGlow(EftTask *task) {
    TwinFxWork *work = task->work;
    s32 isOn = 0;
    s32 i;

    for (i = 0; i < TWIN_NUM; i++) {
        if (func_001CCA88(work->glow[i])) {
            isOn = 1;
        } else {
            work->glow[i] = NULL;
        }
    }
    return isOn;
}

void TwinFx_StopGlow(EftTask *task) {
    TwinFxWork *work = task->work;
    s32 i;

    for (i = 0; i < TWIN_NUM; i++) {
        func_001CC9E8(work->glow[i]);
    }
}

/* 1 when the task had a slot. */
s32 TwinFx_FreeSlot(EftTask *task, s32 side) {
    LimbSlot *slot;

    for (slot = gTwinFx->first; slot != NULL; slot = slot->next) {
        if (slot->task == task) {
            slot->task = NULL;
            slot->flags = 0;
            TwinFx_UnlinkSlot(&gTwinFx->first, &gTwinFx->last, slot);
            return 1;
        }
    }
    return 0;
}

void TwinFx_LinkSlot(LimbSlot **first, LimbSlot **last, LimbSlot *slot) {
    if (*first == NULL) {
        *first = slot;
        *last = slot;
    } else {
        slot->prev = *last;
        (*last)->next = slot;
        *last = slot;
    }
}

void TwinFx_UnlinkSlot(LimbSlot **first, LimbSlot **last, LimbSlot *slot) {
    LimbSlot *prev;
    LimbSlot *next;
    LimbSlot *n = NULL;
    LimbSlot *p = NULL;

    if (*first == NULL) {
        return;
    }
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
        return;
    }
    next = slot->next;
    if (next == NULL) {
        *last = prev;
        prev->next = NULL;
    } else {
        n = next;
        p = prev;
        do {
            n->prev = p;
            p->next = n;
        } while (0);
    }
}

LimbSlot *TwinFx_AllocSlot(EftTask *task, s32 side) {
    LimbSlot *slot = gTwinFx->slot;
    s32 i;

    for (i = 0; i < LIMB_SLOT_NUM; i++, slot++) {
        if (!(slot->flags & 1)) {
            slot->task = task;
            slot->side = side;
            slot->flags = 1;
            slot->next = NULL;
            slot->prev = NULL;
            return slot;
        }
    }
    return NULL;
}

void TwinFx_Start(s32 side, s32 color) {
    TwinFxParam param = { NULL, side, color };
    LimbSlot *slot;

    if (gTwinFx != NULL) {
        param.desc = gTwinFx->desc;
        slot = TwinFx_AllocSlot(func_001F3398(gTwinFx->group, &gTwinFxClass, &param), side);
        if (slot != NULL) {
            TwinFx_LinkSlot(&gTwinFx->first, &gTwinFx->last, slot);
        }
    }
}

void TwinFx_Stop(s32 side) {
    LimbSlot *slot;
    TwinFxWork *work;

    for (slot = gTwinFx->first; slot != NULL; slot = slot->next) {
        if (slot->side == side) {
            if (slot->task != NULL) {
                work = slot->task->work;
                if (work != NULL) {
                    work->flags |= LIMB_STOP;
                    slot->task = NULL;
                    slot->flags = 0;
                    TwinFx_UnlinkSlot(&gTwinFx->first, &gTwinFx->last, slot);
                }
                return;
            }
            slot->task = NULL;
            slot->flags = 0;
            TwinFx_UnlinkSlot(&gTwinFx->first, &gTwinFx->last, slot);
        }
    }
}

LimbSet *TwinFx_GetSet(void) {
    return gTwinFx;
}
