#include "include_asm.h"
#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/focus_lines.h"
#include "battle/shot_fx.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* A kind of attack that is shown as a scene with a camera of its own. */

#define KIND_BY_FIGHTER 0x166 /* the scene depends on who fires it */
#define HIT_TIME 0x125 /* of the scene */
#define BLUR_STEP 0.1f

#define FLAG_BLOCKED 0x8
#define FLAG_HAND 0x10
#define FLAG_CAMERA 0x40
#define FLAG_FIRED 0x80
#define FLAG_HIT_SHOWN 0x100
#define FLAG_BLUR 0x200

typedef struct {
    ShotFxGroup fx;
} ShotCineSlotWork; /* 0x1E80 */

typedef struct {
    s32 flags;
    s32 holdNode;
    s32 fireNode;
    s32 handNode;
    s32 unk10;
    s32 time; /* of the camera */
    f32 speed;
    f32 size;
    f32 blur; /* 0x20: 0 to 1 */
    VuVec dir; /* 0x30 */
    VuVec hold;
    VuVec from; /* 0x50 */
    VuVec hand;
    VuVec path; /* 0x70 */
    VuVec pos;
    VuVec prevPos; /* 0x90 */
    VuVec move;
    ShotSlot *slot; /* 0xB0 */
    ShotFx fx;
    ShotNodes nodes; /* 0x860 */
} ShotCineWork; /* 0xAB0 */

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

typedef struct {
    f32 color[4];
    f32 unk10[4];
} __attribute__((aligned(16))) FlashParam; /* 0x20 */

typedef union {
    f32 f[4];
    s64 d[2];
} __attribute__((aligned(16))) ParamVec;

typedef struct {
    ParamVec pos;
    s32 side;
    s32 unk14;
    s32 unk18;
    s32 unk1C;
    s32 kind; /* 0x20 */
} BurstParam; /* 0x30 */

EftTask *ScreenFlash_Add(FlashParam *param);
void SeRepeat_Add(BurstParam *param);
s32 Side_GetCharaId(s32 side); /* who the fighter is (guess) */
s32 Side_IsInHitScene(s32 side);
s32 Side_HasBlastHit(s32 side);
s32 Side_GetOther(s32 side); /* the other side */

s32 ShotCine_GetNode(s32 side, s32 bits, ShotSlot *slot);
void *ShotCine_GetCamFile(ShotSlot *slot);
void ShotCine_Flash(EftTask *task, u8 hasBurst, f32 fadeIn, f32 hold, f32 fadeOut);
void ShotCine_UpdateFlashes(EftTask *task);
void ShotCine_Init(EftTask *task, void *param);
void ShotCine_Term(EftTask *task);
void ShotCine_Update(EftTask *task);
void ShotCine_PostUpdate(EftTask *task);
void ShotCine_Reset(EftTask *task);
void ShotCine_Draw(EftTask *task);
void ShotCineSlot_Init(EftTask *task, void *param);
void ShotCineSlot_Term(EftTask *task);
void ShotCineSlot_Update(EftTask *task);
void ShotCineSlot_Reset(EftTask *task);

EftClass gShotCineSlotClass = { ShotCineSlot_Update, ShotCineSlot_Init, ShotCineSlot_Term, NULL, ShotCineSlot_Reset };
EftClass gShotCineClass = { ShotCine_Update, ShotCine_Init, ShotCine_Term, ShotCine_PostUpdate, ShotCine_Reset, ShotCine_Draw };
void ShotCine_AddHit(EftTask *task) {
    ShotCineWork *work = task->work;
    Effect *effect = EftHit_GetNew();
    f32 radius = work->size * ShotFx_GetHitScale(&work->fx);

    *(EffectPath *)effect->from = *(EffectPath *)work->path;
    effect->task = task;
    effect->data = (EffectData *)work->slot;
}

void ShotCine_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group) {
    ShotCineWork *work = task->work;
    ShotSlot *slot = work->slot;
    ShotFxSort *sort;
    s32 what;
    s32 i;
    s32 j;

    for (i = 0; i < SHOT_FX_SORT_NUM; i++) {
        sort = &group->sort[i];
        for (j = 0; j < sort->num; j++) {
            what = ShotFx_GetAction(side, group, &work->fx, i, j, work->flags & SHOT_FLAG_OVER,
                                 work->flags & SHOT_FLAG_ENDED);
            if (what) {
                ShotFx_UpdatePart(slot, group, &work->fx, &work->nodes, work->pos, work->dir, i, j, work->size, j, what);
            }
        }
    }
}
/* Blurs the picture along the shot. */
void ShotCine_UpdateBlur(EftTask *task) {
    ShotCineWork *work = task->work;
    ShotSlot *slot = work->slot;
    s32 other = Side_GetOther(slot->req.side);
    f32 blur;

    if (slot->def->flags & 0x200) {
        if (Shot_TestBits(other, 0x10)) {
            work->flags |= FLAG_BLUR;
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

#ifdef NON_MATCHING
void ShotCine_Flash(EftTask *task, u8 hasBurst, f32 fadeIn, f32 hold, f32 fadeOut) {
    ShotCineWork *work = task->work;
    ShotSlot *slot = work->slot;
    FlashParam flash;

    flash.color[0] = 255.0f;
    flash.color[1] = 255.0f;
    flash.color[2] = 255.0f;
    flash.color[3] = 255.0f;
    flash.unk10[0] = fadeIn;
    flash.unk10[1] = hold;
    flash.unk10[2] = fadeOut;
    if (hasBurst) {
        BurstParam burst;

        burst = (BurstParam){ { { work->pos[0], work->pos[1], work->pos[2], 1.0f } }, slot->req.side, 0, 1, 1, 0 };
        burst.unk14 = 0x47;
        SeRepeat_Add(&burst);
    }
    ScreenFlash_Add(&flash);
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/shot_cine", ShotCine_Flash);
#endif

void ShotCine_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = EftTask_GetOwner(task);
    ShotCineWork *work = task->work;
    ShotCineSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotCineWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->size = state->size;
    ShotFx_Init(&group->fx, &work->fx);
}

void ShotCine_Term(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotCineWork *work = task->work;
    ShotCineSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotFx_Term(&group->fx, &work->fx);
    Shot_SetHeldFlagA(slot->req.side);
    if (work->flags & FLAG_CAMERA) {
        EftCam_Stop();
    }
}

void ShotCine_Update(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotCineWork *work = task->work;
    ShotCineSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isNext = 0;
    s32 other = Side_GetOther(slot->req.side);
    s32 isShown;
    VuVec pos;

    if (BtlScene_IsSideStopped(slot->req.side)) {
        return;
    }
    if (Side_HasBlastHit(slot->req.side) && ShotCine_GetCamFile(slot)) {
        EftCamArg arg = { (s32)ShotCine_GetCamFile(slot), slot->req.side, slot->def->kind };

        EftCam_Start(&arg);
        work->flags |= FLAG_CAMERA;
    }
    if (work->flags & FLAG_CAMERA) {
        work->time++;
    }
    if (work->time == HIT_TIME && !(work->flags & FLAG_HIT_SHOWN)) {
        Side_GetNodePos(other, pos, NODE_CENTER);
        FocusLines_AddFlash(other, pos, 0, 0, 1, 0.3f);
        work->flags |= FLAG_HIT_SHOWN;
    }
    switch (task->state) {
    case 0:
        if (Shot_TestBits(slot->req.side, 2)) {
            work->holdNode = ShotCine_GetNode(slot->req.side, 2, slot);
            Side_GetNodePos(slot->req.side, pos, work->holdNode);
            Vec4_Copy(work->hold, pos);
            EftAim_GetDir(work->dir, work->hold, slot->req.side);
            task->state = 1;
        }
        break;
    case 1:
        isNext = 1;
        break;
    case 2:
        Side_GetNodePos(slot->req.side, pos, work->holdNode);
        Vec4_Copy(work->hold, pos);
        if (Shot_TestBits(slot->req.side, 0x40)) {
            work->handNode = ShotCine_GetNode(slot->req.side, 0x40, slot);
            Side_GetNodePos(slot->req.side, pos, work->handNode);
            Vec4_Copy(work->hand, pos);
            work->flags |= FLAG_HAND;
        }
        if (Shot_TestBits(slot->req.side, 4)) {
            work->fireNode = ShotCine_GetNode(slot->req.side, 4, slot);
            Side_GetNodePos(slot->req.side, pos, work->fireNode);
            Vec4_Copy(work->from, pos);
            Vec4_Copy(work->path, work->from);
            Vec4_Copy(work->pos, work->path);
            Vec4_Copy(work->prevPos, work->pos);
            EftAim_GetDir(work->dir, work->pos, slot->req.side);
            Vec3_Scale(work->move, work->dir, work->speed);
            work->flags |= FLAG_FIRED;
            task->state = 3;
        }
        break;
    case 3:
        isNext = 1;
        break;
    case 4:
        break;
    case 5:
        isNext = 1;
        break;
    }
    if (Shot_TestBits(slot->req.side, 0x20)) {
        Side_GetNodePos(slot->req.side, work->pos, NODE_AIM);
    }
    if (Shot_TestBits(slot->req.side, 0x80)) {
        work->flags |= SHOT_FLAG_OVER | SHOT_FLAG_ENDED;
    }
    ShotNodes_UpdateSide(slot->req.side, &work->nodes);
    ShotFx_CheckEnd(&work->fx);
    ShotCine_UpdateFx(slot->req.side, task, &group->fx);
    isShown = ShotFx_IsShown(&group->fx, &work->fx) != 0;
    if (Side_IsInHitScene(slot->req.side)) {
        ShotCine_UpdateFlashes(task);
        ShotCine_UpdateBlur(task);
    }
    if (isNext) {
        task->state++;
    }
    if ((slot->def->flags & 1) && (work->flags & FLAG_FIRED)) {
        ShotFx_GrowHit(&group->fx, &work->fx);
        ShotCine_AddHit(task);
    }
    if (!isShown && (work->flags & SHOT_FLAG_FREE)) {
        EftTask_End(task);
        return;
    }
    if (work->flags & SHOT_FLAG_OVER) {
        work->flags |= SHOT_FLAG_FREE;
    }
}

void ShotCine_PostUpdate(EftTask *task) {
    ShotCineWork *work = task->work;

    if (BtlScene_IsSideStopped(work->slot->req.side)) {
        return;
    }
    work->flags &= ~FLAG_BLOCKED;
    if ((u16)task->result & 1) {
        Vec3_Copy(work->pos, task->pos);
        work->flags |= FLAG_BLOCKED;
    }
    if ((u16)task->result & 4) {
        work->flags |= SHOT_FLAG_OVER;
    }
}

void ShotCine_Reset(EftTask *task) {
    EftTask_End(task);
}

void ShotCine_Draw(EftTask *task) {
}

void ShotCineSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotCineSlotWork *group = task->work;

    Shot_Stub(sizeof(ShotCineSlotWork));
    memset(group, 0, sizeof(ShotCineSlotWork));
    ShotFx_Load(slot, &group->fx);
    EftTask_MakeGroup(task, 2, sizeof(ShotCineWork));
}

void ShotCineSlot_Term(EftTask *task) {
    ShotCineSlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
}

void ShotCineSlot_Update(EftTask *task) {
    ShotCineSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotCineSlot_Reset(EftTask *task) {
}

s32 ShotCine_GetNode(s32 side, s32 bits, ShotSlot *slot) {
    return Shot_GetAttrKind(side, bits);
}

void *ShotCine_GetCamFile(ShotSlot *slot) {
    void *file = NULL;

    if (slot->def->kind == KIND_BY_FIGHTER) {
        if (Side_GetCharaId(slot->req.side) == 3) {
            file = BtlScene_GetPackEntry(slot->file, 0x23);
        }
        if (Side_GetCharaId(slot->req.side) == 0x4B) {
            file = BtlScene_GetPackEntry(slot->file, 0x24);
        }
        return file;
    }
    if (slot->file[3] != slot->file[2]) {
            file = BtlScene_GetPackEntry(slot->file, 2);
        }
    return file;
}

void ShotCine_UpdateFlashes(EftTask *task) {
    ShotCineWork *work = task->work;
    ShotSlot *slot = work->slot;
    s32 other = Side_GetOther(slot->req.side);
    BurstParam burst;

    burst = (BurstParam){ { { work->pos[0], work->pos[1], work->pos[2], 1.0f } }, slot->req.side, 0, 1, 1, 0 };
    if (Shot_TestBits(slot->req.side, 2)) {
        burst.unk14 = 0x37;
        SeRepeat_Add(&burst);
    }
    if (Shot_TestBits(slot->req.side, 0x10)) {
        burst.unk14 = 0x4A;
        SeRepeat_Add(&burst);
    }
    if (Shot_TestBits(slot->req.side, 4)) {
        burst.unk14 = 0x52;
        SeRepeat_Add(&burst);
        burst.unk14 = 0x1C;
        burst.unk18 = 1;
        burst.unk1C = 1;
        burst.kind = 0x5D;
        SeRepeat_Add(&burst);
    }
    if (Shot_TestBits(slot->req.side, 0x40)) {
        ShotCine_Flash(task, 0, 0.3f, 0.0f, 0.4f);
    }
    if (Shot_TestBits(slot->req.side, 0x20)) {
        burst.unk14 = 0x36;
        burst.unk18 = 3;
        burst.unk1C = 4;
        SeRepeat_Add(&burst);
    }
    if (Shot_TestBits(other, 0x40)) {
        ShotCine_Flash(task, 1, 0.5f, 0.0f, 1.0f);
    }
}
