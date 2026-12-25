#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "gfx/collision.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* Attack kinds that take several things in hand, one after the other, and throw each. */

#define PI 3.1415927f
#define THING_NUM 6

#define FLAG_STARTED 0x40

typedef struct {
    ShotFxGroup fx;
} ShotTossSlotWork; /* 0x1E80 */

typedef struct {
    u8 isSecondA; /* the hand, by turns */
    u8 isSecondB;
    s32 flags;
    s32 num;
    s32 cur;
    s32 thingKind; /* 0x10 */
    f32 thingSize; /* guess */
    f32 speed;
    f32 size;
    VuVec dir; /* 0x20 */
    VuVec unk30;
    VuVec hold; /* 0x40 */
    VuVec pos;
    VuVec unk60;
    VuVec unk70;
    ShotSlot *slot; /* 0x80 */
    ShotFx fx;
    ShotNodes nodes; /* 0x830 */
    void *thing[THING_NUM]; /* 0xA80 */
    void *hit[THING_NUM];
} ShotTossWork; /* 0xAB0 */

void *KiDisc_Create(s32 node, s32 side, s32 kind, f32 size, f32 arg4, u8 isSecond); /* puts a thing at a point */
void KiDisc_Throw(EftTask *task, ShotSlot *slot, f32 *dir, u8 hits, f32 speed, f32 turnMax, f32 time); /* throws it */
s32 KiDisc_IsAlive(void *thing); /* 0: it has ended */
void KiDisc_Stop(void *thing);
void KiDisc_SetLast(void *thing);
void *ShotHit_Create(ShotSlot *slot, ShotFxGroup *group, f32 *pos, f32 *dir, f32 size, s32 side); /* what hits */
s32 ShotHit_IsAlive(void *hit); /* 0: it has ended */
void ShotHit_SetEvents(void *hit, s32 event);
void ShotHit_SetOver(void *hit, s32 arg1);
void ShotHit_SetEnded(void *hit, s32 isOver);
s32 EftAim_GetDirOnce(ShotSlot *slot, f32 *dir, f32 *pos, s32 side);

void ShotToss_Init(EftTask *task, void *param);
void ShotToss_Term(EftTask *task);
void ShotToss_Update(EftTask *task);
void ShotToss_PostUpdate(EftTask *task);
void ShotToss_Reset(EftTask *task);
void ShotToss_Draw(EftTask *task);
void ShotTossSlot_Init(EftTask *task, void *param);
void ShotTossSlot_Term(EftTask *task);
void ShotTossSlot_Update(EftTask *task);
void ShotTossSlot_Reset(EftTask *task);

EftClass gShotTossSlotClass = { ShotTossSlot_Update, ShotTossSlot_Init, ShotTossSlot_Term, NULL, ShotTossSlot_Reset };
EftClass gShotTossClass = { ShotToss_Update, ShotToss_Init, ShotToss_Term, ShotToss_PostUpdate, ShotToss_Reset, ShotToss_Draw };

void ShotToss_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group) {
    ShotTossWork *work = task->work;
    ShotSlot *slot = work->slot;
    ShotFxSort *sort;
    s32 what;
    s32 i;
    s32 j;
    s32 events = i = 0;

    if (Shot_TestBits(slot->req.side, 0x10)) {
        events |= 0x10;
    }
    if (Shot_TestBits(slot->req.side, 0x20)) {
        events |= 0x20;
    }
    if (Shot_TestBits(slot->req.side, 0x40)) {
        events |= 0x40;
    }
    for (i = 0; i < SHOT_FX_SORT_NUM; i++) {
        sort = &group->sort[i];
        for (j = 0; j < sort->num; j++) {
            what = ShotFx_FindAction(side, group, &work->fx, i, j, work->flags & SHOT_FLAG_OVER,
                                     work->flags & SHOT_FLAG_ENDED, events);
            if (what) {
                ShotFx_UpdatePart(slot, group, &work->fx, &work->nodes, work->pos, work->dir, i, j, work->size, j, what);
            }
        }
    }
}

void ShotToss_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = EftTask_GetOwner(task);
    ShotTossWork *work = task->work;
    ShotTossSlotWork *group = owner->work;
    ShotState *state;
    ShotSlot *owned;
    s32 i;

    memset(work, 0, sizeof(ShotTossWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->size = state->size;
    switch (slot->def->kind) {
    case 0x101:
        work->thingSize = 3.0f;
        work->isSecondA = 0;
        work->isSecondB = 1;
        work->thingKind = 2;
        work->num = 4;
        break;
    case 0x102:
        work->thingSize = 3.0f;
        work->isSecondA = 0;
        work->isSecondB = 1;
        work->thingKind = 3;
        work->num = 2;
        break;
    case 0x93:
        work->thingSize = 0.0f;
        work->isSecondA = 1;
        work->isSecondB = 0;
        work->thingKind = 1;
        work->num = 2;
        break;
    case 0x55:
        work->thingSize = 1.5f;
        work->isSecondA = 1;
        work->isSecondB = 0;
        work->thingKind = 1;
        work->num = 6;
        break;
    case 0x56:
        work->thingSize = 0.0f;
        work->isSecondA = 1;
        work->isSecondB = 0;
        work->thingKind = 0;
        work->num = 2;
        break;
    }
    ShotFx_Init(&group->fx, &work->fx);
    owned = work->slot;
    for (i = 0; i < work->num; i++) {
        work->hit[i] = ShotHit_Create(work->slot, &group->fx, work->hold, work->dir, state->size, owned->req.side);
    }
}

void ShotToss_Term(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotTossWork *work = task->work;
    ShotTossSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotFx_Term(&group->fx, &work->fx);
    Shot_SetHeldFlagA(slot->req.side);
}

void ShotToss_Update(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotTossWork *work = task->work;
    ShotTossSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isNext = 0;
    s32 num;
    s32 isShown;
    s32 i;

    i = isShown = 0;
    if (i) { /* never holds, but the original's code shows a test that was dropped here */
        i = 1;
    }
    for (; i < work->num; i++) {
        ShotHit_SetEvents(work->hit[i], 0);
    }
    if (BtlScene_IsSideStopped(slot->req.side)) {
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
                work->thing[0] = KiDisc_Create(Shot_GetAttrKind(slot->req.side, 2), slot->req.side, work->thingKind,
                                               work->thingSize, -1.0f, 1);
                ShotHit_SetEvents(work->hit[0], 2);
                task->state = 1;
            }
            break;
        case 1:
            work->cur = 0;
            isNext = 1;
            break;
        case 2: {
            VuVec pos = { 0.0f };

            if (Shot_TestBits(slot->req.side, 0x40)) {
                ShotHit_SetEvents(work->hit[work->cur], 0x40);
                work->thing[work->cur] =
                    KiDisc_Create(Shot_GetAttrKind(slot->req.side, 0x40), slot->req.side, work->thingKind,
                                  work->thingSize, 0.05f,
                                  work->cur / 2 * 2 == work->cur - 1 ? work->isSecondA : work->isSecondB);
                if (work->cur == work->num - 1) {
                    KiDisc_SetLast(work->thing[work->cur]);
                }
            }
            if (Shot_TestBits(slot->req.side, 4)) {
                Side_GetNodePos(slot->req.side, pos, Shot_GetAttrKind(slot->req.side, 4));
                EftAim_GetDirOnce(slot, work->dir, pos, slot->req.side);
                KiDisc_Throw(work->thing[work->cur], work->slot, work->dir, 1, work->speed, PI,
                              (f32)work->slot->state->time / 30.0f);
                ShotHit_SetEvents(work->hit[work->cur], 4);
                work->cur++;
                if (work->cur == work->num) {
                    task->state = 3;
                }
            }
            break;
        }
        case 3:
            isNext = 1;
            break;
        case 4:
            num = 0;
            for (i = 0; i < work->num; i++) {
                if (!KiDisc_IsAlive(work->thing[i])) {
                    num++;
                }
            }
            if (num == work->num) {
                num = 0;
                for (i = 0; i < work->num; i++) {
                    if (work->hit[i] != NULL) {
                        ShotHit_SetOver(work->hit[i], 1);
                        work->hit[i] = NULL;
                    }
                    if (!ShotHit_IsAlive(work->hit[i])) {
                        num++;
                    }
                }
                if (num == work->num) {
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
    for (i = 0; i < work->num; i++) {
        ShotHit_SetEnded(work->hit[i], work->flags & SHOT_FLAG_ENDED);
        if (work->flags & SHOT_FLAG_ENDED) {
            KiDisc_Stop(work->thing[i]);
            work->thing[i] = NULL;
        }
    }
    ShotNodes_Update(slot, &work->nodes);
    ShotFx_CheckEnd(&work->fx);
    ShotToss_UpdateFx(slot->req.side, task, &group->fx);
    isShown = ShotFx_IsShown(&group->fx, &work->fx) != 0;
    if (isNext) {
        task->state++;
    }
    if (!isShown && (work->flags & SHOT_FLAG_FREE)) {
        EftTask_End(task);
    } else if (work->flags & SHOT_FLAG_OVER) {
        work->flags |= SHOT_FLAG_FREE;
    }
}

void ShotToss_PostUpdate(EftTask *task) {
}

void ShotToss_Reset(EftTask *task) {
    EftTask_End(task);
}

void ShotToss_Draw(EftTask *task) {
}

void ShotTossSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotTossSlotWork *group = task->work;

    Shot_Stub(sizeof(ShotTossSlotWork));
    memset(group, 0, sizeof(ShotTossSlotWork));
    ShotFx_Load(slot, &group->fx);
    EftTask_MakeGroup(task, 2, sizeof(ShotTossWork));
}

void ShotTossSlot_Term(EftTask *task) {
    ShotTossSlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
}

void ShotTossSlot_Update(EftTask *task) {
    ShotTossSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotTossSlot_Reset(EftTask *task) {
}
