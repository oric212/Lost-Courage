#include "common.h"
#include "battle/limb_fx.h"
#include "sys/lib.h"

/* An effect at one arm or leg of a fighter, started by an event of the motion: three rings (guess) and a glow. */

#define FILE_RING 0xF0
#define FILE_GLOW 0xEE
#define FILE_GLOW_COLOR 0xEF

#define NODE_LEFT 6 /* guess */
#define NODE_LEFT_END 7
#define NODE_RIGHT 0x22 /* guess */
#define NODE_RIGHT_END 0x23

typedef struct {
    LimbDesc *desc;
    VuVec pos; /* 0x10 */
    VuVec dir;
    s32 color; /* 0x30: also which limb */
    s32 side;
} LimbFxParam; /* 0x40 */

typedef struct {
    LimbDesc *desc;
    EmitTexSet *ringTex;
    LimbRingDesc *ringDesc;
    LimbRingColor *ringColor;
    EftTask *ring[LIMB_RING_NUM]; /* 0x10 */
    EmitTexSet *glowTex; /* 0x1C */
    void *glowDesc;
    LimbGlowColor *glowColor;
    EftTask *glow; /* 0x28 */
    VuVec pos; /* 0x30 */
    VuVec dir;
    s32 side; /* 0x50 */
    s32 color;
    u16 flags; /* 0x58 */
} LimbFxWork; /* 0x60 */

/* Only written. */
LimbDesc gLimbFxDescDefault = { { 0.0f }, { 0.0f }, 1.0f, 1.0f, { 0, 0, 0 }, 0, { 0, 0, 0 }, 1 };

void LimbFx_TaskUpdate(EftTask *task);
void LimbFx_TaskInit(EftTask *task, void *param);
void LimbFx_TaskTerm(EftTask *task);
void LimbFx_TaskPostUpdate(EftTask *task);
void LimbFx_TaskReset(EftTask *task);
void LimbFxSet_Update(EftTask *task);
void LimbFxSet_Init(EftTask *task, void *param);
void LimbFxSet_Term(EftTask *task);
void LimbFxSet_Reset(EftTask *task);

EftClass gLimbFxSetClass = { LimbFxSet_Update, LimbFxSet_Init, LimbFxSet_Term, NULL, LimbFxSet_Reset };
EftClass gLimbFxClass = { LimbFx_TaskUpdate, LimbFx_TaskInit, LimbFx_TaskTerm, LimbFx_TaskPostUpdate, LimbFx_TaskReset };

LimbSet *gLimbFx = NULL;

void LimbFx_AddRings(EftTask *task);
void LimbFx_MoveRings(EftTask *task);
s32 LimbFx_HasRings(EftTask *task);
void LimbFx_StopRings(EftTask *task);
void LimbFx_AddGlow(EftTask *task);
void LimbFx_MoveGlow(EftTask *task);
s32 LimbFx_HasGlow(EftTask *task);
void LimbFx_StopGlow(EftTask *task);
s32 LimbFx_FreeSlot(EftTask *task, s32 side);
void LimbFx_LinkSlot(LimbSlot **first, LimbSlot **last, LimbSlot *slot);
void LimbFx_UnlinkSlot(LimbSlot **first, LimbSlot **last, LimbSlot *slot);
void LimbFx_Stop(s32 side);

void LimbFxSet_Init(EftTask *task, void *param) {
    LimbSet *set;
    s32 i;

    gLimbFx = func_001EBEB8(func_001EBFD8(), sizeof(LimbSet));
    memset(gLimbFx, 0, sizeof(LimbSet));
    gLimbFx->first = NULL;
    gLimbFx->last = NULL;
    set = gLimbFx;
    for (i = 0; i < LIMB_RING_NUM; i++) {
        gLimbFxDescDefault.rate[i] = 1.0f;
        gLimbFxDescDefault.size[i] = 1.0f;
        gLimbFxDescDefault.isAhead[i] = 1;
    }
    set->desc = (LimbDesc *)BtlScene_GetCommonEntry(FILE_RING);
    func_001F3FD8(&set->ring.tex, BtlScene_GetCommonEntry(FILE_RING + 1));
    set->ring.desc = (LimbRingDesc *)BtlScene_GetCommonEntry(FILE_RING + 2);
    set->ring.color = (LimbRingColor(*)[LIMB_RING_NUM])BtlScene_GetCommonEntry(FILE_RING + 3);
    func_001F3FD8(&set->glow.tex, BtlScene_GetCommonEntry(FILE_RING + 4));
    set->glow.desc = BtlScene_GetCommonEntry(FILE_GLOW);
    set->glow.color = (LimbGlowColor *)BtlScene_GetCommonEntry(FILE_GLOW_COLOR);
    gLimbFx->group = func_001F3048(task, LIMB_SLOT_NUM, sizeof(LimbFxWork));
}

void LimbFxSet_Update(EftTask *task) {
    LimbSet *set = gLimbFx;

    set->ring.tex.isSent = 0;
    set->glow.tex.isSent = 0;
}

void LimbFxSet_Reset(EftTask *task) {
    LimbFx_Stop(0);
    LimbFx_Stop(1);
}

void LimbFxSet_Term(EftTask *task) {
    func_001EBF50(func_001EBFD8(), gLimbFx);
    gLimbFx = NULL;
}

void LimbFx_TaskInit(EftTask *task, void *arg) {
    LimbFxParam *param = arg;
    LimbSet *set = gLimbFx;
    LimbFxWork *work = task->work;

    memset(work, 0, sizeof(LimbFxWork));
    work->desc = set->desc;
    Vec4_Copy(work->pos, param->pos);
    Vec4_Copy(work->dir, param->dir);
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

void LimbFx_TaskUpdate(EftTask *task) {
    LimbFxWork *work = task->work;
    LimbFxWork *self;
    VuVec to;
    VuVec from;
    VuVec dir;
    s32 isOn;

    switch (task->state) {
        case LIMB_BEGIN:
            LimbFx_AddRings(task);
            LimbFx_AddGlow(task);
            task->state++;
            break;
        case LIMB_WAIT:
            task->state++;
            break;
        case LIMB_RUN:
            LimbFx_HasRings(task);
            isOn = LimbFx_HasGlow(task);
            if (!isOn) {
                work->flags |= LIMB_STOP;
            }
            if (work->flags & LIMB_STOP) {
                if (isOn) {
                    LimbFx_StopRings(task);
                    LimbFx_StopGlow(task);
                }
                task->state++;
            }
            break;
    }
    self = task->work;
    if (self->color == 1) {
        func_00208DE8(self->side, to, NODE_LEFT_END);
        func_00208DE8(self->side, from, NODE_LEFT);
    } else {
        func_00208DE8(self->side, to, NODE_RIGHT_END);
        func_00208DE8(self->side, from, NODE_RIGHT);
    }
    Vec3_Sub(dir, to, from);
    Vec3_Normalize(dir, dir);
    Vec3_Copy(self->dir, dir);
    Vec3_Copy(self->pos, to);
    LimbFx_MoveGlow(task);
    LimbFx_MoveRings(task);
    LimbFx_HasGlow(task);
    LimbFx_HasRings(task);
    if (work->flags & LIMB_FREE) {
        LimbFx_FreeSlot(task, work->side);
        func_001F3638(task);
    }
}

void LimbFx_TaskPostUpdate(EftTask *task) {
    LimbFxWork *work = task->work;

    if (task->state == LIMB_END && !LimbFx_HasRings(task) && !LimbFx_HasGlow(task)) {
        work->flags |= LIMB_FREE;
    }
}

void LimbFx_TaskReset(EftTask *task) {
    LimbFxWork *work = task->work;

    LimbFx_FreeSlot(task, work->side);
    func_001F3638(task);
}

void LimbFx_TaskTerm(EftTask *task) {
}

void LimbFx_AddRings(EftTask *task) {
    LimbFxWork *work = task->work;
    LimbDesc *desc = work->desc;
    s32 i;

    for (i = 0; i < LIMB_RING_NUM; i++) {
        LimbRingParam param;

        param = (LimbRingParam){ desc->rate[i], desc->size[i], { { 0.0f } }, { { 0.0f } }, desc->tex[i], work->ringTex,
                                 &work->ringDesc[i], &work->ringColor[i], work->side };
        Vec4_Copy(param.pos.f, work->pos);
        Vec4_Copy(param.dir.f, work->dir);
        if (!desc->isAhead[i]) {
            Vec3_Scale(param.dir.f, param.dir.f, -1.0f);
        }
        work->ring[i] = func_001BC440(&param);
        func_001BC918(work->ring[i], work->ringTex, desc->tex[i], desc->tex[i] + work->color);
        func_001BCA90(work->ring[i], 2);
    }
}

void LimbFx_MoveRings(EftTask *task) {
    LimbFxWork *work = task->work;
    s32 i;

    for (i = 0; i < LIMB_RING_NUM; i++) {
        func_001BC598(work->ring[i], work->pos);
        func_001BC778(work->ring[i], work->dir);
    }
}

s32 LimbFx_HasRings(EftTask *task) {
    LimbFxWork *work = task->work;
    s32 isOn = 0;
    s32 i;

    for (i = 0; i < LIMB_RING_NUM; i++) {
        if (func_001BC558(work->ring[i])) {
            isOn = 1;
        } else {
            work->ring[i] = NULL;
        }
    }
    return isOn;
}

void LimbFx_StopRings(EftTask *task) {
    LimbFxWork *work = task->work;
    s32 i;

    for (i = 0; i < LIMB_RING_NUM; i++) {
        func_001BC4B8(work->ring[i]);
    }
}

void LimbFx_AddGlow(EftTask *task) {
    LimbFxWork *work = task->work;
    LimbDesc *desc = work->desc;
    LimbGlowParam param;

    param = (LimbGlowParam){ work->side, desc->glowTex, desc->glowRate, desc->glowSize, { 0.0f }, { 0.0f },
                             work->glowTex, work->glowDesc, work->glowColor };
    Vec3_Copy(param.pos, work->pos);
    Vec3_Copy(param.dir, work->dir);
    if (!desc->isGlowAhead) {
        Vec3_Scale(param.dir, param.dir, -1.0f);
    }
    work->glow = func_001CC978(&param);
    func_001CCC68(work->glow, work->glowTex, desc->glowTex, desc->glowTex + work->color);
    func_001CCD10(work->glow, 2);
}

void LimbFx_MoveGlow(EftTask *task) {
    LimbFxWork *work = task->work;

    func_001CCAC8(work->glow, work->pos);
    func_001CCB20(work->glow, work->dir);
}

s32 LimbFx_HasGlow(EftTask *task) {
    LimbFxWork *work = task->work;
    s32 isOn = 0;

    isOn |= func_001CCA88(work->glow);
    return isOn;
}

void LimbFx_StopGlow(EftTask *task) {
    LimbFxWork *work = task->work;

    func_001CC9E8(work->glow);
}

/* 1 when the task had a slot. */
s32 LimbFx_FreeSlot(EftTask *task, s32 side) {
    LimbSlot *slot;

    for (slot = gLimbFx->first; slot != NULL; slot = slot->next) {
        if (slot->task == task) {
            slot->task = NULL;
            slot->flags = 0;
            LimbFx_UnlinkSlot(&gLimbFx->first, &gLimbFx->last, slot);
            return 1;
        }
    }
    return 0;
}

void LimbFx_LinkSlot(LimbSlot **first, LimbSlot **last, LimbSlot *slot) {
    if (*first == NULL) {
        *first = slot;
        *last = slot;
    } else {
        slot->prev = *last;
        (*last)->next = slot;
        *last = slot;
    }
}

void LimbFx_UnlinkSlot(LimbSlot **first, LimbSlot **last, LimbSlot *slot) {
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

LimbSlot *LimbFx_AllocSlot(EftTask *task, s32 side) {
    LimbSlot *slot = gLimbFx->slot;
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

void LimbFx_Start(f32 *pos, f32 *dir, s32 color, s32 side) {
    LimbFxParam param = { NULL, { 0.0f }, { 0.0f }, color, side };
    LimbSlot *slot;

    if (gLimbFx != NULL) {
        param.desc = gLimbFx->desc;
        param.pos[0] = pos[0];
        param.pos[1] = pos[1];
        param.pos[2] = pos[2];
        param.pos[3] = pos[3];
        param.dir[0] = dir[0];
        param.dir[1] = dir[1];
        param.dir[2] = dir[2];
        param.dir[3] = dir[3];
        slot = LimbFx_AllocSlot(func_001F3398(gLimbFx->group, &gLimbFxClass, &param), side);
        if (slot != NULL) {
            LimbFx_LinkSlot(&gLimbFx->first, &gLimbFx->last, slot);
        }
    }
}

void LimbFx_Stop(s32 side) {
    LimbSlot *slot;
    LimbFxWork *work;

    for (slot = gLimbFx->first; slot != NULL; slot = slot->next) {
        if (slot->side == side) {
            if (slot->task != NULL) {
                work = slot->task->work;
                if (work != NULL) {
                    work->flags |= LIMB_STOP;
                    slot->task = NULL;
                    slot->flags = 0;
                    LimbFx_UnlinkSlot(&gLimbFx->first, &gLimbFx->last, slot);
                }
                return;
            }
            slot->task = NULL;
            slot->flags = 0;
            LimbFx_UnlinkSlot(&gLimbFx->first, &gLimbFx->last, slot);
        }
    }
}

LimbSet *LimbFx_GetSet(void) {
    return gLimbFx;
}
