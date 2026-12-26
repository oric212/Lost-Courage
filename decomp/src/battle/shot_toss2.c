#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "gfx/collision.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* A kind of attack that takes a thing in each hand and throws both. */

#define PI 3.1415927f
#define THING_NUM 2

#define FLAG_STARTED 0x40

typedef struct {
    ShotFxGroup fx;
} ShotToss2SlotWork; /* 0x1E80 */

typedef struct {
    s32 flags;
    s32 num;
    s32 cur;
    f32 speed;
    f32 size; /* 0x10 */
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
} ShotToss2Work; /* 0xA90 */

void *KiDisc_Create(s32 node, s32 side, s32 kind, f32 size, f32 arg4, u8 isSecond); /* puts a thing at a point */
void KiDisc_Throw(EftTask *task, ShotSlot *slot, f32 *dir, u8 hits, f32 speed, f32 turnMax, f32 time); /* throws it */
s32 KiDisc_IsAlive(void *thing); /* 0: it has ended */
void KiDisc_SetPosOut(void *thing, u8 *mtx); /* follows it (guess) */
void KiDisc_Stop(void *thing);
void KiDisc_SetLast(void *thing);
void *ShotHit_Create(ShotSlot *slot, ShotFxGroup *group, f32 *pos, f32 *dir, f32 size, s32 side); /* what hits */
s32 ShotHit_IsAlive(void *hit); /* 0: it has ended */
void ShotHit_SetEvents(void *hit, s32 event);
u8 *ShotHit_GetPlace(void *hit);
void ShotHit_SetOver(void *hit, s32 arg1);
void ShotHit_SetEnded(void *hit, s32 isOver);
s32 EftAim_GetDirOnce(ShotSlot *slot, f32 *dir, f32 *pos, s32 side);

void ShotToss2_Init(EftTask *task, void *param);
void ShotToss2_Term(EftTask *task);
void ShotToss2_Update(EftTask *task);
void ShotToss2_PostUpdate(EftTask *task);
void ShotToss2_Reset(EftTask *task);
void ShotToss2_Draw(EftTask *task);
void ShotToss2Slot_Init(EftTask *task, void *param);
void ShotToss2Slot_Term(EftTask *task);
void ShotToss2Slot_Update(EftTask *task);
void ShotToss2Slot_Reset(EftTask *task);

EftClass gShotToss2SlotClass = { ShotToss2Slot_Update, ShotToss2Slot_Init, ShotToss2Slot_Term, NULL, ShotToss2Slot_Reset };
EftClass gShotToss2Class = { ShotToss2_Update, ShotToss2_Init, ShotToss2_Term, ShotToss2_PostUpdate, ShotToss2_Reset, ShotToss2_Draw };

void ShotToss2_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group) {
    ShotToss2Work *work = task->work;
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

void ShotToss2_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = EftTask_GetOwner(task);
    ShotToss2Work *work = task->work;
    ShotToss2SlotWork *group = owner->work;
    ShotState *state;
    ShotSlot *owned;
    s32 i;

    memset(work, 0, sizeof(ShotToss2Work));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->size = state->size;
    work->num = THING_NUM;
    ShotFx_Init(&group->fx, &work->fx);
    owned = work->slot;
    for (i = 0; i < work->num; i++) {
        work->hit[i] = ShotHit_Create(work->slot, &group->fx, work->hold, work->dir, state->size, owned->req.side);
    }
}

void ShotToss2_Term(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotToss2Work *work = task->work;
    ShotToss2SlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotFx_Term(&group->fx, &work->fx);
    Shot_SetHeldFlagA(slot->req.side);
}

void ShotToss2_Update(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotToss2Work *work = task->work;
    ShotToss2SlotWork *group = owner->work;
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
                work->thing[work->cur] = KiDisc_Create(Shot_GetAttrKind(slot->req.side, 2), slot->req.side, 0, 9.5f,
                                                       -1.0f, work->cur & 1);
                if (work->cur == work->num - 1) {
                    KiDisc_SetLast(work->thing[work->cur]);
                }
                ShotHit_SetEvents(work->hit[work->cur], 2);
                KiDisc_SetPosOut(work->thing[work->cur], ShotHit_GetPlace(work->hit[work->cur]) + 0x10);
                work->cur++;
                if (work->cur == work->num) {
                    task->state = 1;
                }
            }
            break;
        case 1:
            work->cur = 0;
            isNext = 1;
            break;
        case 2: {
            VuVec pos = { 0.0f };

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
                    ShotHit_SetOver(work->hit[i], 1);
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
        }
    }
    ShotNodes_Update(slot, &work->nodes);
    ShotFx_CheckEnd(&work->fx);
    ShotToss2_UpdateFx(slot->req.side, task, &group->fx);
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

void ShotToss2_PostUpdate(EftTask *task) {
}

void ShotToss2_Reset(EftTask *task) {
    EftTask_End(task);
}

void ShotToss2_Draw(EftTask *task) {
}

void ShotToss2Slot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotToss2SlotWork *group = task->work;

    Shot_Stub(sizeof(ShotToss2SlotWork));
    memset(group, 0, sizeof(ShotToss2SlotWork));
    ShotFx_Load(slot, &group->fx);
    EftTask_MakeGroup(task, 2, sizeof(ShotToss2Work));
}

void ShotToss2Slot_Term(EftTask *task) {
    ShotToss2SlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
}

void ShotToss2Slot_Update(EftTask *task) {
    ShotToss2SlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotToss2Slot_Reset(EftTask *task) {
}
