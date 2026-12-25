#include "common.h"
#include "battle/battle_scene.h"
#include "battle/eft_task.h"
#include "battle/swirl.h"
#include "gfx/poly.h"
#include "sys/file.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/* Makes new swirls at intervals and moves them with a place. */

#define FRAMES 30.0f /* in a second */
#define SWIRL_SLOT_MAX 32
#define SWIRL_SET_MAX 10

/* SwirlSetWork.flags */
#define SWIRL_SET_READY 0x1
#define SWIRL_SET_STOPS 0x2
#define SWIRL_SET_OVER 0x4
#define SWIRL_SET_FLAG_8 0x8 /* set from the start, nothing reads it */

typedef struct {
    EmitTexSet *tex;
    SwirlDesc *desc;
    EmitColor *color;
    EmitVec pos; /* 0x10 */
    EmitVec dir;
    f32 time; /* 0x30: in seconds, 0: no end */
    f32 scale;
    s32 texIdx;
    s32 side;
    u8 kind; /* 0x40 */
} SwirlSetParam; /* 0x50 */

typedef struct SwirlSlot {
    EftTask *task;
    s32 isUsed;
    struct SwirlSlot *next;
    struct SwirlSlot *prev;
} SwirlSlot; /* 0x10 */

typedef struct {
    SwirlSlot slot[SWIRL_SLOT_MAX];
    s32 cur; /* 0x200 */
    EftGroup *group;
} SwirlSetMain; /* 0x208 */

typedef struct {
    SwirlSetParam param;
    f32 delay; /* 0x50 */
    f32 rest; /* after the last swirl */
    f32 age;
    f32 life;
    u16 flags; /* 0x60 */
    SwirlSlot *first;
    SwirlSlot *last;
} SwirlSetWork; /* 0x70 */

void SwirlSetMain_Init(EftTask *task, void *param);
void SwirlSetMain_Update(EftTask *task);
void SwirlSetMain_Reset(EftTask *task);
void SwirlSetMain_Term(EftTask *task);
void SwirlSet_Init(EftTask *task, void *arg);
void SwirlSet_Update(EftTask *task);
void SwirlSet_Reset(EftTask *task);
void SwirlSet_Term(EftTask *task);
void SwirlSet_AddSwirl(SwirlSetWork *work);
void SwirlSet_MoveSwirls(SwirlSetWork *work);
SwirlSlot *SwirlSlot_New(void);
void SwirlSlot_Add(SwirlSlot **first, SwirlSlot **last, SwirlSlot *slot);
void SwirlSlot_Remove(SwirlSlot **first, SwirlSlot **last, SwirlSlot *slot);

EftClass gSwirlSetMainClass = {
    SwirlSetMain_Update, SwirlSetMain_Init, SwirlSetMain_Term, NULL, SwirlSetMain_Reset, NULL,
};
EftClass gSwirlSetClass = {
    SwirlSet_Update, SwirlSet_Init, SwirlSet_Term, NULL, SwirlSet_Reset, NULL,
};

SwirlSetMain *gSwirlSet = NULL;

void SwirlSetMain_Init(EftTask *task, void *param) {
    gSwirlSet = EftHeap_Alloc(EftHeap_GetCur(), sizeof(SwirlSetMain));
    memset(gSwirlSet, 0, sizeof(SwirlSetMain));
    gSwirlSet->group = func_001F3048(task, SWIRL_SET_MAX, sizeof(SwirlSetWork));
}

void SwirlSetMain_Update(EftTask *task) {
}

void SwirlSetMain_Reset(EftTask *task) {
    memset(gSwirlSet->slot, 0, sizeof(gSwirlSet->slot));
    gSwirlSet->cur = 0;
}

void SwirlSetMain_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gSwirlSet);
    gSwirlSet = NULL;
}

void SwirlSet_Init(EftTask *task, void *arg) {
    SwirlSetParam *param = arg;
    SwirlSetWork *work = task->work;

    memset(work, 0, sizeof(SwirlSetWork));
    work->param = *param;
    work->life = param->time * FRAMES;
    work->first = NULL;
    work->last = NULL;
    work->flags |= SWIRL_SET_READY | SWIRL_SET_FLAG_8;
}

void SwirlSet_Update(EftTask *task) {
    SwirlSetWork *work = task->work;
    SwirlDesc *desc = work->param.desc;
    s32 i;

    if (BtlScene_IsEffectStopped(work->param.side, work->param.kind)) {
        return;
    }
    if (work->delay >= 0.0f) {
        work->delay -= 1.0f;
        return;
    }
    if (!(work->flags & SWIRL_SET_STOPS) && (s32)work->age % desc->interval == 0) {
        for (i = 0; i < desc->count; i++) {
            SwirlSet_AddSwirl(work);
        }
    }
    switch (task->state) {
    case 0:
        task->state = 1;
        break;
    case 1:
        if (work->flags & SWIRL_SET_STOPS) {
            task->state = 2;
        }
        break;
    case 2:
        if (work->first == NULL) {
            if (work->rest >= 0.0f) {
                work->rest -= 1.0f;
            } else {
                work->flags |= SWIRL_SET_OVER;
            }
        }
        break;
    }
    if (!(work->flags & SWIRL_SET_OVER)) {
        SwirlSet_MoveSwirls(work);
    }
    work->age += 1.0f;
    if (work->life > 0.0f && work->age >= work->life) {
        work->flags |= SWIRL_SET_STOPS;
    }
    if (work->flags & SWIRL_SET_OVER) {
        func_001F3638(task);
    }
}

void SwirlSet_Reset(EftTask *task) {
    func_001F3638(task);
}

void SwirlSet_Term(EftTask *task) {
    SwirlSetWork *work = task->work;
    SwirlSlot *slot;

    for (slot = work->first; slot != NULL; slot = slot->next) {
        if (Swirl_IsReady(slot->task)) {
            Swirl_End(slot->task);
        }
        slot->isUsed = 0;
        SwirlSlot_Remove(&work->first, &work->last, slot);
    }
}

void SwirlSet_AddSwirl(SwirlSetWork *work) {
    SwirlSlot *slot = SwirlSlot_New();
    SwirlParam param;

    if (slot == NULL) {
        return;
    }
    param = (SwirlParam){ work->param.desc,  work->param.color,  work->param.tex,  work->param.dir, work->param.pos,
                          work->param.scale, work->param.texIdx, work->param.side, work->param.kind };
    slot->task = Swirl_Create(&param);
    slot->isUsed = 1;
    slot->next = NULL;
    slot->prev = NULL;
    SwirlSlot_Add(&work->first, &work->last, slot);
}

void SwirlSet_MoveSwirls(SwirlSetWork *work) {
    VuVec pos;
    SwirlDesc *desc = work->param.desc;
    VuVec ahead;
    SwirlSlot *slot;

    memset(pos, 0, sizeof(pos));
    memset(ahead, 0, sizeof(ahead));
    if (desc->ahead != 0.0f) {
        Vec3_Normalize(ahead, &work->param.dir.x);
        Vec3_Scale(ahead, ahead, desc->ahead);
        Vec4_Add(pos, &work->param.pos.x, ahead);
    } else {
        Vec4_Copy(pos, &work->param.pos.x);
    }
    for (slot = work->first; slot != NULL; slot = slot->next) {
        if (!Swirl_IsReady(slot->task)) {
            slot->isUsed = 0;
            SwirlSlot_Remove(&work->first, &work->last, slot);
        } else {
            Swirl_SetScale(slot->task, work->param.scale);
            Swirl_SetDir(slot->task, work->param.dir);
            Swirl_SetPos(slot->task, *(EmitVec *)pos);
        }
        if (work->flags & SWIRL_SET_STOPS) {
            Swirl_Fade(slot->task);
        }
    }
}

SwirlSlot *SwirlSlot_New(void) {
    s32 i;
    s32 idx = gSwirlSet->cur;

    for (i = 0; i < SWIRL_SLOT_MAX; i++) {
        SwirlSlot *slot = &gSwirlSet->slot[idx];

        if (!slot->isUsed) {
            gSwirlSet->cur = idx + 1;
            if (gSwirlSet->cur >= SWIRL_SLOT_MAX) {
                gSwirlSet->cur = 0;
            }
            return slot;
        }
        idx++;
        if (idx >= SWIRL_SLOT_MAX) {
            idx = 0;
        }
    }
    return NULL;
}

void SwirlSlot_Add(SwirlSlot **first, SwirlSlot **last, SwirlSlot *slot) {
    if (*first == NULL) {
        *first = slot;
        *last = slot;
    } else {
        slot->prev = *last;
        (*last)->next = slot;
        *last = slot;
    }
}

void SwirlSlot_Remove(SwirlSlot **first, SwirlSlot **last, SwirlSlot *slot) {
    SwirlSlot *next = NULL;
    SwirlSlot *prev = NULL;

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

EftTask *SwirlSet_Create(SwirlSetParam *param) {
    if (gSwirlSet == NULL) {
        return NULL;
    }
    return func_001F3398(gSwirlSet->group, &gSwirlSetClass, param);
}

static __inline__ u16 SwirlSet_HasFlag(SwirlSetWork *work, u16 flag) {
    return work->flags & flag;
}

/* Makes no more swirls and lets the others fade. */
void SwirlSet_Stop(EftTask *task) {
    SwirlSetWork *work;

    if (task != NULL && task->cls->update == SwirlSet_Update) {
        work = task->work;
        if (work != NULL && SwirlSet_HasFlag(work, SWIRL_SET_READY)) {
            work->flags |= SWIRL_SET_STOPS;
        }
    }
}

void SwirlSet_End(EftTask *task) {
    SwirlSetWork *work;

    if (task != NULL && task->cls->update == SwirlSet_Update) {
        work = task->work;
        if (work != NULL && SwirlSet_HasFlag(work, SWIRL_SET_READY)) {
            work->flags |= SWIRL_SET_OVER;
        }
    }
}

void SwirlSet_SetPos(EftTask *task, f32 *pos) {
    SwirlSetWork *work;

    if (task != NULL && task->cls->update == SwirlSet_Update) {
        work = task->work;
        if (work != NULL && SwirlSet_HasFlag(work, SWIRL_SET_READY)) {
            Vec4_Copy(&work->param.pos.x, pos);
        }
    }
}

/* Only the swirls that are there. */
void SwirlSet_JumpTo(EftTask *task, f32 *pos) {
    SwirlSetWork *work;
    SwirlSlot *slot;

    if (task != NULL && task->cls->update == SwirlSet_Update) {
        work = task->work;
        if (work != NULL && SwirlSet_HasFlag(work, SWIRL_SET_READY)) {
            for (slot = work->first; slot != NULL; slot = slot->next) {
                Swirl_JumpTo(slot->task, *(EmitVec *)pos);
            }
        }
    }
}

void SwirlSet_SetDir(EftTask *task, f32 *dir) {
    SwirlSetWork *work;

    if (task != NULL && task->cls->update == SwirlSet_Update) {
        work = task->work;
        if (work != NULL && SwirlSet_HasFlag(work, SWIRL_SET_READY)) {
            Vec4_Copy(&work->param.dir.x, dir);
        }
    }
}

void SwirlSet_SetScale(EftTask *task, f32 scale) {
    SwirlSetWork *work;

    if (task != NULL && task->cls->update == SwirlSet_Update) {
        work = task->work;
        if (work != NULL && SwirlSet_HasFlag(work, SWIRL_SET_READY)) {
            work->param.scale = scale;
        }
    }
}

void SwirlSet_SetTex(EftTask *task, EmitTexSet *tex, s32 texIdx) {
    SwirlSetWork *work;

    if (task != NULL && task->cls->update == SwirlSet_Update) {
        work = task->work;
        if (work != NULL && SwirlSet_HasFlag(work, SWIRL_SET_READY)) {
            work->param.tex = tex;
            work->param.texIdx = texIdx;
        }
    }
}

void SwirlSet_SetDelay(EftTask *task, f32 delay) {
    SwirlSetWork *work;

    if (task != NULL && task->cls->update == SwirlSet_Update) {
        work = task->work;
        if (work != NULL && SwirlSet_HasFlag(work, SWIRL_SET_READY)) {
            work->delay = delay;
        }
    }
}

void SwirlSet_SetRest(EftTask *task, f32 rest) {
    SwirlSetWork *work;

    if (task != NULL && task->cls->update == SwirlSet_Update) {
        work = task->work;
        if (work != NULL && SwirlSet_HasFlag(work, SWIRL_SET_READY)) {
            work->rest = rest;
        }
    }
}

/* Shows the swirls that are there only where the fighter is in view. */
void SwirlSet_SetOneView(EftTask *task) {
    SwirlSetWork *work;
    SwirlSlot *slot;

    if (task != NULL && task->cls->update == SwirlSet_Update) {
        work = task->work;
        if (work != NULL && SwirlSet_HasFlag(work, SWIRL_SET_READY)) {
            for (slot = work->first; slot != NULL; slot = slot->next) {
                Swirl_SetOneView(slot->task);
            }
        }
    }
}

void SwirlSet_SetFlag8(EftTask *task, u8 isOn) {
    SwirlSetWork *work;

    if (task != NULL && task->cls->update == SwirlSet_Update) {
        work = task->work;
        if (work != NULL && SwirlSet_HasFlag(work, SWIRL_SET_READY)) {
            if (isOn) {
                work->flags |= SWIRL_SET_FLAG_8;
            } else {
                work->flags &= ~SWIRL_SET_FLAG_8;
            }
        }
    }
}

s32 SwirlSet_IsReady(EftTask *task) {
    SwirlSetWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != SwirlSet_Update) {
        return 0;
    }
    work = task->work;
    if (work == NULL) {
        return 0;
    }
    return SwirlSet_HasFlag(work, SWIRL_SET_READY);
}
