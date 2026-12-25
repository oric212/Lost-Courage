#include "common.h"
#include "battle/battle_scene.h"
#include "battle/eft_task.h"
#include "battle/shot.h"
#include "sys/lib.h"

/* The events of an attack (Shot_TestBits): each fired attack has a task that reads them from the fighter's motion. */

#define EVENT_TASK_NUM 6

/* The events, of this picture. */
#define EVENT_HOLD 2
#define EVENT_FIRE 4
#define EVENT_END 8
#define EVENT_10 0x10
#define EVENT_20 0x20
#define EVENT_HAND 0x40
#define EVENT_STOP 0x80

/* What the attack tells back. */
#define TELL_HIT 2
#define TELL_KEEP 4
#define TELL_DONE 8

#define FLAG_HELD 2
#define FLAG_FIRED 4
#define FLAG_SCENE 8
#define FLAG_DRAWN 0x10

/* The same events in the motion. */
#define MOTION_HOLD 0x200
#define MOTION_FIRE 0x400
#define MOTION_END 0x800
#define MOTION_10 0x1000
#define MOTION_20 0x2000
#define MOTION_HAND 0x4000

typedef struct {
    s32 bits;
    s32 told;
    s32 unk8[2];
} ShotEventSide; /* 0x10 */

typedef struct {
    EftGroup *group;
    ShotEventSide *side;
    s32 num;
} ShotEventWork; /* 0xC */

typedef struct {
    ShotSlot *slot;
    s32 holdTime;
    s32 fireTime;
    s32 fireTimeMax;
} ShotEventParam; /* 0x10 */

typedef struct {
    ShotEventParam param;
    s32 flags; /* 0x10 */
    s32 time;
    u8 isTimed; /* the events come by time, not from the motion */
} ShotEventTask; /* 0x1C */

void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
s32 EftHeap_GetCur(void);
s32 Side_HasMotionMark(s32 side, u64 mask);
s32 Side_IsUsingBlast(s32 side);
s32 Side_IsInHitScene(s32 side);
s32 Side_IsUsingSkill(s32 side);
s32 Side_IsHit(s32 side);
s32 Side_HasBlastHit(s32 side);
void Side_EndGather(s32 side);
s32 BtlScene_IsSideStopped(s32 side);

void ShotEventMain_Init(EftTask *task, void *param);
void ShotEventMain_Term(EftTask *task);
void ShotEventMain_Update(EftTask *task);
void ShotEvent_Init(EftTask *task, void *param);
void ShotEvent_Term(EftTask *task);
void ShotEvent_Update(EftTask *task);
void ShotEvent_Reset(EftTask *task);
void ShotEvent_Draw(EftTask *task);
void ShotEvent_UpdateMotion(EftTask *task);
void ShotEvent_UpdateScene(EftTask *task);
s32 ShotEvent_IsScene(ShotSlot *slot);
u64 ShotEvent_GetBits(ShotEventTask *work);
u64 ShotEvent_IsBroken(s32 side);
u64 ShotEvent_IsGoing(s32 side);
u64 ShotEvent_IsHeld(s32 side);

extern ShotEventWork *gShotEvent;

EftClass gShotEventMainClass = { ShotEventMain_Update, ShotEventMain_Init, ShotEventMain_Term };
EftClass gShotEventClass = { ShotEvent_Update, ShotEvent_Init, ShotEvent_Term, NULL, ShotEvent_Reset, ShotEvent_Draw };

s32 ShotEvent_Get(s32 side) {
    ShotEventSide *event;

    if (gShotEvent == NULL) {
        return 0;
    }
    event = &gShotEvent->side[side];
    return event->bits;
}

EftTask *ShotEvent_Start(ShotSlot *slot, s32 holdTime, s32 fireTime) {
    if (gShotEvent == NULL) {
        return NULL;
    }
    {
        ShotEventParam param = { 0 };

        param.slot = slot;
        param.holdTime = holdTime;
        param.fireTimeMax = param.fireTime = fireTime - 1;
        return EftTask_Add(gShotEvent->group, &gShotEventClass, &param);
    }
}

void ShotEvent_TellHit(s32 side) {
    ShotEventSide *event = &gShotEvent->side[side];

    event->told |= TELL_HIT;
    if (event->bits & EVENT_END) {
        event->bits &= ~EVENT_END;
    }
}

void ShotEvent_TellKeep(s32 side) {
    ShotEventSide *event = &gShotEvent->side[side];

    if (!(event->bits & EVENT_END)) {
        event->told |= TELL_KEEP;
    }
}

void ShotEvent_TellDone(s32 side) {
    ShotEventSide *event = &gShotEvent->side[side];

    if (!(event->bits & EVENT_END)) {
        event->told |= TELL_DONE;
    }
}

void ShotEventMain_Init(EftTask *task, void *param) {
    s32 size;

    gShotEvent = EftHeap_Alloc(EftHeap_GetCur(), sizeof(ShotEventWork));
    memset(gShotEvent, 0, sizeof(ShotEventWork));
    gShotEvent->num = BtlScene_GetCharCount();
    size = gShotEvent->num * sizeof(ShotEventSide);
    gShotEvent->side = EftHeap_Alloc(EftHeap_GetCur(), size);
    memset(gShotEvent->side, 0, size);
    gShotEvent->group = EftTask_MakeGroup(task, EVENT_TASK_NUM, sizeof(ShotEventTask));
}

void ShotEventMain_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gShotEvent->side);
    EftHeap_Free(EftHeap_GetCur(), gShotEvent);
    gShotEvent = NULL;
}

void ShotEventMain_Update(EftTask *task) {
    s32 i;

    for (i = 0; i < gShotEvent->num; i++) {
        ShotEventSide *event = &gShotEvent->side[i];

        event->bits = 0;
    }
}

void ShotEvent_Init(EftTask *task, void *param) {
    ShotEventParam *from = param;
    ShotEventTask *work = task->work;
    ShotSlot *slot = from->slot;
    ShotDef *def = slot->def;
    ShotEventSide *event;
    s32 i;

    memset(work, 0, sizeof(ShotEventTask));
    work->param = *from;
    work->isTimed = 0;
    if (!BtlScene_IsWholeScreen()) {
        if (def->unk4 == 0) {
            for (i = 0; i < 6; i++) {
                if (def->frame[i] != -1) {
                    work->isTimed = 1;
                }
            }
        }
    } else {
        for (i = 0; i < 6; i++) {
            if (def->frame[i] != -1) {
                work->isTimed = 1;
            }
        }
    }
    event = &gShotEvent->side[slot->req.side];
    event->told = 0;
}

void ShotEvent_Term(EftTask *task) {
}

void ShotEvent_Update(EftTask *task) {
    ShotEventTask *work = task->work;
    ShotSlot *slot = work->param.slot;

    work->flags &= ~FLAG_DRAWN;
    if (BtlScene_IsSideStopped(slot->req.side)) {
        return;
    }
    if (ShotEvent_IsScene(slot)) {
        ShotEvent_UpdateScene(task);
    } else {
        ShotEvent_UpdateMotion(task);
    }
}

void ShotEvent_Reset(EftTask *task) {
    EftTask_End(task);
}

/* Counts how long the attack is held and fired, once a picture. */
void ShotEvent_Draw(EftTask *task) {
    ShotEventTask *work = task->work;
    ShotSlot *slot = work->param.slot;
    ShotEventSide *event = &gShotEvent->side[slot->req.side];

    if (work->flags & FLAG_DRAWN) {
        return;
    }
    work->flags |= FLAG_DRAWN;
    if (ShotEvent_IsScene(slot) || BtlScene_IsSideStopped(slot->req.side)) {
        return;
    }
    if (event->told & TELL_HIT) {
        return;
    }
    if (event->told & TELL_KEEP) {
        work->param.fireTime = work->param.fireTimeMax;
        event->told &= ~TELL_KEEP;
    }
    if (event->told & TELL_DONE) {
        work->param.fireTime = 0;
        event->told &= ~TELL_DONE;
    }
    if (work->flags & FLAG_HELD) {
        if (--work->param.holdTime <= 0) {
            Side_EndGather(slot->req.side);
            work->flags &= ~FLAG_HELD;
        }
    }
    if (work->flags & FLAG_FIRED) {
        if (--work->param.fireTime <= 0) {
            work->param.fireTime = 0;
            work->flags &= ~FLAG_FIRED;
        }
    }
}

void ShotEvent_UpdateMotion(EftTask *task) {
    ShotEventTask *work = task->work;
    ShotSlot *slot = work->param.slot;
    ShotEventSide *event = &gShotEvent->side[slot->req.side];
    u64 bits = ShotEvent_GetBits(work);

    work->time++;
    if (bits & MOTION_HOLD) {
        event->bits |= EVENT_HOLD;
        work->flags |= FLAG_HELD;
    }
    if (bits & MOTION_FIRE) {
        event->bits |= EVENT_FIRE;
        if (slot->def->unk4) {
            work->flags |= FLAG_FIRED;
        }
    }
    if (bits & MOTION_END) {
        event->bits |= EVENT_END;
        EftTask_End(task);
        return;
    }
    if (slot->def->unk4 == 0) {
        if (ShotEvent_IsBroken(slot->req.side)) {
            event->bits |= EVENT_STOP;
            EftTask_End(task);
            return;
        }
        if (!ShotEvent_IsGoing(slot->req.side)) {
            event->bits |= EVENT_END;
            EftTask_End(task);
            return;
        }
    } else {
        if (!ShotEvent_IsHeld(slot->req.side)) {
            event->bits |= EVENT_STOP;
            EftTask_End(task);
            return;
        }
        if (ShotEvent_IsBroken(slot->req.side)) {
            event->bits |= EVENT_STOP;
            EftTask_End(task);
            return;
        }
    }
    if (bits & MOTION_10) {
        event->bits |= EVENT_10;
    }
    if (bits & MOTION_20) {
        event->bits |= EVENT_20;
    }
    if (bits & MOTION_HAND) {
        event->bits |= EVENT_HAND;
    }
    if (work->param.fireTime <= 0) {
        event->bits |= EVENT_END;
    }
}

/* In a scene the events of both fighters count. */
void ShotEvent_UpdateScene(EftTask *task) {
    ShotEventTask *work = task->work;
    ShotSlot *slot = work->param.slot;
    ShotEventSide *event;
    s32 i;

    if (Side_HasBlastHit(slot->req.side)) {
        work->flags |= FLAG_SCENE;
    }
    if (work->flags & FLAG_SCENE) {
        work->time++;
    }
    if (!Side_IsUsingBlast(slot->req.side)) {
        event = &gShotEvent->side[slot->req.side];
        event->bits |= EVENT_STOP;
        EftTask_End(task);
        return;
    }
    if ((work->flags & FLAG_SCENE) && !Side_IsInHitScene(slot->req.side)) {
        event = &gShotEvent->side[slot->req.side];
        event->bits |= EVENT_STOP;
        EftTask_End(task);
        return;
    }
    if (Side_HasMotionMark(slot->req.side, MOTION_END)) {
        event = &gShotEvent->side[slot->req.side];
        event->bits |= EVENT_END;
        EftTask_End(task);
        return;
    }
    for (i = 0; i < gShotEvent->num; i++) {
        event = &gShotEvent->side[i];
        if (Side_HasMotionMark(i, MOTION_HOLD)) {
            event->bits |= EVENT_HOLD;
            work->flags |= FLAG_HELD;
        }
        if (Side_HasMotionMark(i, MOTION_FIRE)) {
            event->bits |= EVENT_FIRE;
            work->flags |= FLAG_FIRED;
        }
        if (Side_HasMotionMark(i, MOTION_10)) {
            event->bits |= EVENT_10;
        }
        if (Side_HasMotionMark(i, MOTION_20)) {
            event->bits |= EVENT_20;
        }
        if (Side_HasMotionMark(i, MOTION_HAND)) {
            event->bits |= EVENT_HAND;
        }
    }
}

s32 ShotEvent_IsScene(ShotSlot *slot) {
    ShotDef *def = slot->def;

    if (def != NULL) {
        if (def->unk20 >= 5 && def->unk20 <= 7) {
            return 1;
        }
    }
    return 0;
}

/* The events of this picture, as bits of the motion. */
u64 ShotEvent_GetBits(ShotEventTask *work) {
    ShotSlot *slot = work->param.slot;
    ShotDef *def = slot->def;
    u64 bits = 0;

    if (!work->isTimed) {
        if (Side_HasMotionMark(slot->req.side, MOTION_HOLD)) {
            bits |= MOTION_HOLD;
        }
        if (Side_HasMotionMark(slot->req.side, MOTION_FIRE)) {
            bits |= MOTION_FIRE;
        }
        if (Side_HasMotionMark(slot->req.side, MOTION_END)) {
            bits |= MOTION_END;
        }
        if (Side_HasMotionMark(slot->req.side, MOTION_10)) {
            bits |= MOTION_10;
        }
        if (Side_HasMotionMark(slot->req.side, MOTION_20)) {
            bits |= MOTION_20;
        }
        if (Side_HasMotionMark(slot->req.side, MOTION_HAND)) {
            bits |= MOTION_HAND;
        }
    } else {
        if ((work->time == def->frame[0])) {
            bits |= MOTION_HOLD;
        }
        if ((work->time == def->frame[1])) {
            bits |= MOTION_FIRE;
        }
        if ((work->time == def->frame[2])) {
            bits |= MOTION_END;
        }
        if ((work->time == def->frame[3])) {
            bits |= MOTION_10;
        }
        if ((work->time == def->frame[4])) {
            bits |= MOTION_20;
        }
        if ((work->time == def->frame[5])) {
            bits |= MOTION_HAND;
        }
    }
    return bits;
}

u64 ShotEvent_IsBroken(s32 side) {
    if (BtlScene_IsWholeScreen()) {
        return 0;
    }
    return Side_IsHit(side);
}

u64 ShotEvent_IsGoing(s32 side) {
    if (BtlScene_IsWholeScreen()) {
        return 1;
    }
    return Side_IsUsingSkill(side);
}

u64 ShotEvent_IsHeld(s32 side) {
    if (BtlScene_IsWholeScreen()) {
        return 1;
    }
    return Side_IsUsingBlast(side);
}
