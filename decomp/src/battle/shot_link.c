#include "common.h"
#include "battle/battle_scene.h"
#include "battle/shot_fx.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/*
 * Two kinds of attacks: one that shows nothing, and one that connects the fighter with the opponent and has a camera
 * of its own.
 */

#define KIND_NULL_LONG 0xBE

#define BEHIND 30.0f
#define BLUR_STEP 0.1f

/* From 0x10 on (the lower ones: SHOT_FLAG_*). */
#define FLAG_BLOCKED 0x10
#define FLAG_CAMERA 0x80
#define FLAG_FIRED 0x100
#define FLAG_MISSED 0x400
#define FLAG_BLUR 0x800

typedef struct {
    s32 unk0;
    ShotSlot *slot;
} ShotNullWork;

typedef struct {
    ShotFxGroup fx;
    u32 *camFile; /* 0x1E80 */
    s32 unk1E84;
} ShotLinkSlotWork; /* 0x1E88 */

typedef struct {
    s32 flags;
    s32 holdNode;
    s32 fireNode;
    s32 unkC;
    s32 time; /* 0x10: of the camera */
    f32 speed;
    f32 size;
    f32 blur; /* 0 to 1 */
    VuVec dir; /* 0x20 */
    VuVec hold;
    VuVec from; /* 0x40 */
    VuVec unk50;
    VuVec to; /* 0x60 */
    VuVec prevTo;
    VuVec move; /* 0x80 */
    ShotSlot *slot; /* 0x90 */
    ShotFx fx;
    ShotNodes nodes; /* 0x840 */
} ShotLinkWork; /* 0xA90 */

typedef struct {
    f32 color[4];
    f32 unk10[4];
} __attribute__((aligned(16))) FlashParam; /* 0x20 */

typedef struct {
    VuVec pos;
    s32 side;
    s32 unk14;
    s32 unk18;
    s32 unk1C;
    s32 kind; /* 0x20 */
} BurstParam; /* 0x30 */

EftTask *ScreenFlash_Add(FlashParam *param);
void SeRepeat_Add(BurstParam *param);
s32 Side_IsInHitScene(s32 side);
s32 Side_HasBlastHit(s32 side);
s32 Side_GetOther(s32 side); /* the other side */
void Side_PushModel(s32 side, f32 *dir, f32 value);

void ShotNullSlot_Init(EftTask *task, void *param);
void ShotNullSlot_Term(EftTask *task);
void ShotNullSlot_Update(EftTask *task);
void ShotNull_Init(EftTask *task, void *param);
void ShotNull_Term(EftTask *task);
void ShotNull_Reset(EftTask *task);
void ShotNull_Update(EftTask *task);
void ShotNull_PostUpdate(EftTask *task);
void ShotNull_Draw(EftTask *task);
void ShotLinkSlot_Init(EftTask *task, void *param);
void ShotLinkSlot_Term(EftTask *task);
void ShotLinkSlot_Update(EftTask *task);
void ShotLinkSlot_Reset(EftTask *task);
void ShotLink_Init(EftTask *task, void *param);
void ShotLink_Term(EftTask *task);
void ShotLink_Update(EftTask *task);
void ShotLink_PostUpdate(EftTask *task);
void ShotLink_Reset(EftTask *task);
void ShotLink_Draw(EftTask *task);

EftClass gShotNullSlotClass = { ShotNullSlot_Update, ShotNullSlot_Init, ShotNullSlot_Term };
EftClass gShotNullClass = { ShotNull_Update,     ShotNull_Init,  ShotNull_Term,
                            ShotNull_PostUpdate, ShotNull_Reset, ShotNull_Draw };
EftClass gShotLinkSlotClass = { ShotLinkSlot_Update, ShotLinkSlot_Init, ShotLinkSlot_Term, NULL, ShotLinkSlot_Reset };
EftClass gShotLinkClass = { ShotLink_Update,     ShotLink_Init,  ShotLink_Term,
                            ShotLink_PostUpdate, ShotLink_Reset, ShotLink_Draw };

void ShotNullSlot_Init(EftTask *task, void *param) {
    EftTask_MakeGroup(task, 2, sizeof(ShotNullWork));
}

void ShotNullSlot_Term(EftTask *task) {
}

void ShotNullSlot_Update(EftTask *task) {
}

void ShotNull_Init(EftTask *task, void *param) {
    ShotNullWork *work = task->work;

    memset(work, 0, sizeof(ShotNullWork));
    work->slot = param;
}

void ShotNull_Term(EftTask *task) {
}

void ShotNull_Reset(EftTask *task) {
    EftTask_End(task);
}

void ShotNull_Update(EftTask *task) {
    ShotNullWork *work = task->work;

    if (work->slot == NULL) {
        EftTask_End(task);
        return;
    }
    if (work->slot->def == NULL) {
        EftTask_End(task);
        return;
    }
    if (work->slot->def->kind == KIND_NULL_LONG) {
        Shot_TestBits(work->slot->req.side, 4);
        if (Shot_TestBits(work->slot->req.side, 8) || Shot_TestBits(work->slot->req.side, 0x80)) {
            EftTask_End(task);
        }
    } else {
        EftTask_End(task);
    }
}

void ShotNull_PostUpdate(EftTask *task) {
}

void ShotNull_Draw(EftTask *task) {
}

/* Blurs the picture along the shot. */
void ShotLink_UpdateBlur(EftTask *task) {
    ShotLinkWork *work = task->work;
    ShotSlot *slot = work->slot;
    s32 other = Side_GetOther(slot->req.side);
    f32 blur;
    VuVec pos;

    if (slot->def->flags & 0x200) {
        if (Shot_TestBits(other, 0x10)) {
            work->flags |= FLAG_BLUR;
            Side_GetNodePos(slot->req.side, pos, 0x11);
            EftAim_GetDir(work->dir, pos, slot->req.side);
        }
        if (Shot_TestBits(other, 0x20)) {
            work->flags &= ~FLAG_BLUR;
            work->blur = 0.0f;
        }
        if (work->flags & FLAG_BLUR) {
            work->blur += BLUR_STEP;
            if (work->blur > 1.0f) {
                work->blur = 1.0f;
            }
        }
    }
    if (task->state >= 4) {
        if (work->blur < 0.0f) {
            work->blur = 0.0f;
        }
    }
    blur = work->blur;
    {
        s32 a = blur * 8.0f;
        s32 b = blur * 32.0f;
        s32 c = blur * 128.0f;

        DashBlur_SetColorMiddle(0, 0x80, 0x80, 0x80, (u8)a);
        DashBlur_SetColorRing(0, 0x80, 0x80, 0x80, (u8)b);
        DashBlur_SetColorEdge(0, 0x80, 0x80, 0x80, (u8)c);
    }
    DashBlur_SetDir(0, work->dir, 0);
}

void ShotLink_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group) {
    ShotLinkWork *work = task->work;
    ShotSlot *slot = work->slot;
    VuVec center;
    VuVec pos;
    s32 what;
    s32 i;
    s32 j;

    Side_GetNodePos(Side_GetOther(slot->req.side), center, NODE_CENTER);
    for (i = 0; i < SHOT_FX_SORT_NUM; i++) {
        ShotFxSort *sort = &group->sort[i];

        for (j = 0; j < sort->num; j++) {
            if (sort->part[j].start == SHOT_FX_ON_FLAG_20) {
                Vec4_Copy(pos, center);
            } else {
                Vec4_Copy(pos, work->to);
            }
            what = ShotFx_GetAction(side, group, &work->fx, i, j, work->flags & SHOT_FLAG_OVER, work->flags & SHOT_FLAG_ENDED);
            if (what) {
                what |= 0x40;
                ShotFx_UpdatePart(slot, group, &work->fx, &work->nodes, pos, work->dir, i, j, work->size, j, what);
            }
        }
    }
}

void ShotLink_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = EftTask_GetOwner(task);
    ShotLinkWork *work = task->work;
    ShotLinkSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotLinkWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->size = state->size;
    ShotFx_Init(&group->fx, &work->fx);
    if (work->slot->def->kind == 0x15D) {
        work->flags |= FLAG_MISSED;
    }
}

void ShotLink_Term(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotLinkWork *work = task->work;
    ShotLinkSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotFx_Term(&group->fx, &work->fx);
    Shot_SetHeldFlagA(slot->req.side);
    if (work->flags & FLAG_CAMERA) {
        EftCam_Stop();
    }
}

void ShotLink_Update(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotLinkWork *work = task->work;
    ShotLinkSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isNext = 0;
    s32 other = Side_GetOther(slot->req.side);
    s32 isShown;

    if (BtlScene_IsSideStopped(slot->req.side)) {
        return;
    }
    if (Side_HasBlastHit(slot->req.side) && !(work->flags & FLAG_CAMERA)) {
        EftCamArg arg = { (s32)group->camFile, slot->req.side, slot->def->kind };

        EftCam_Start(&arg);
        work->flags |= FLAG_CAMERA;
    }
    if (work->flags & FLAG_CAMERA) {
        work->time++;
    }
    ShotNodes_Update(slot, &work->nodes);
    switch (task->state) {
    case 0:
        if (Shot_TestBits(slot->req.side, 2)) {
            work->holdNode = NODE_HAND;
            Side_GetNodePos(slot->req.side, work->hold, NODE_HAND);
            EftAim_GetDir(work->dir, work->hold, slot->req.side);
            task->state = 1;
        }
        break;
    case 1:
        isNext = 1;
        break;
    case 2:
        Side_GetNodePos(slot->req.side, work->hold, work->holdNode);
        if (Shot_TestBits(slot->req.side, 4)) {
            work->fireNode = NODE_HAND;
            Side_GetNodePos(slot->req.side, work->from, NODE_HAND);
            Vec4_Copy(work->unk50, work->from);
            Vec4_Copy(work->to, work->unk50);
            Vec4_Copy(work->prevTo, work->to);
            EftAim_GetDir(work->dir, work->to, slot->req.side);
            Vec3_Scale(work->move, work->dir, work->speed);
            work->flags |= FLAG_FIRED;
            task->state = 3;
        }
        break;
    case 3:
        isNext = 1;
        break;
    case 4:
        if (slot->def->flags & 0x10) {
            VuVec push;

            Vec4_Scale(push, work->dir, -1.0f);
            Side_PushModel(slot->req.side, push, 4.0f);
        }
        if (Shot_TestBits(slot->req.side, 0x10)) {
            work->flags |= FLAG_MISSED;
        }
        Side_GetNodePos(slot->req.side, work->from, work->fireNode);
        Vec4_Copy(work->prevTo, work->to);
        {
            VuVec diff;
            f32 dist;

            if (!(work->flags & FLAG_MISSED)) {
                Side_GetNodePos(other, work->to, NODE_CENTER);
                Vec3_Sub(diff, work->to, work->from);
                dist = sqrtf(Vec3_Dot(diff, diff)) + BEHIND;
                Vec3_Normalize(diff, diff);
                Vec3_ScaleAdd(work->to, diff, dist, work->from);
            } else {
                Side_GetNodePos(slot->req.side, work->to, NODE_AIM);
                Vec3_Sub(diff, work->to, work->from);
                Vec3_Normalize(diff, diff);
                Vec3_ScaleAdd(work->to, diff, BEHIND, work->from);
            }
            Vec4_Copy(work->dir, diff);
        }
        if (Shot_TestBits(other, 0x40)) {
            FlashParam flash = { { 255.0f, 255.0f, 255.0f, 255.0f }, { 0.5f, 0.0f, 1.0f, 0.0f } };
            BurstParam burst;

            ScreenFlash_Add(&flash);
            burst = (BurstParam){ { work->from[0], work->from[1], work->from[2], 1.0f }, slot->req.side, 0x47, 1, 1, 0 };
            burst.kind = 0;
            SeRepeat_Add(&burst);
            burst.kind = 3;
            SeRepeat_Add(&burst);
            burst.kind = 10;
            SeRepeat_Add(&burst);
            burst.kind = 14;
            SeRepeat_Add(&burst);
            burst.kind = 21;
            SeRepeat_Add(&burst);
        }
        if (Shot_TestBits(slot->req.side, 8)) {
            work->flags |= SHOT_FLAG_OVER | SHOT_FLAG_HIT;
            task->state = 5;
        }
        break;
    case 5:
        isNext = 1;
        break;
    }
    if (Shot_TestBits(slot->req.side, 0x80)) {
        if (!(work->flags & SHOT_FLAG_HIT)) {
            work->flags |= SHOT_FLAG_ENDED;
        }
        work->flags |= SHOT_FLAG_OVER;
    }
    ShotFx_CheckEnd(&work->fx);
    ShotLink_UpdateFx(slot->req.side, task, &group->fx);
    isShown = ShotFx_IsShown(&group->fx, &work->fx) != 0;
    if (isNext) {
        task->state++;
    }
    if (Side_IsInHitScene(slot->req.side)) {
        ShotLink_UpdateBlur(task);
    }
    if (!isShown && (work->flags & SHOT_FLAG_FREE)) {
        EftTask_End(task);
        return;
    }
    if (work->flags & SHOT_FLAG_OVER) {
        work->flags |= SHOT_FLAG_FREE;
    }
}

void ShotLink_PostUpdate(EftTask *task) {
    ShotLinkWork *work = task->work;

    if (BtlScene_IsSideStopped(work->slot->req.side)) {
        return;
    }
    work->flags &= ~FLAG_BLOCKED;
    if ((u16)task->result & 1) {
        Vec3_Copy(work->to, task->pos);
        work->flags |= FLAG_BLOCKED;
    }
    if ((u16)task->result & 4) {
        work->flags |= SHOT_FLAG_OVER;
    }
}

void ShotLink_Reset(EftTask *task) {
    EftTask_End(task);
}

void ShotLink_Draw(EftTask *task) {
}

void ShotLinkSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotLinkSlotWork *group = task->work;

    Shot_Stub(sizeof(ShotLinkSlotWork));
    memset(group, 0, sizeof(ShotLinkSlotWork));
    ShotFx_Load(slot, &group->fx);
    group->camFile = BtlScene_GetPackEntry(slot->file, 2);
    EftTask_MakeGroup(task, 2, sizeof(ShotLinkWork));
}

void ShotLinkSlot_Term(EftTask *task) {
    ShotLinkSlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
}

void ShotLinkSlot_Update(EftTask *task) {
    ShotLinkSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotLinkSlot_Reset(EftTask *task) {
}
