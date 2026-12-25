#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/shot_fx.h"
#include "gfx/collision.h"
#include "sys/math3d.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* A kind of attack that shows a model at a point of the fighter, with a camera cut; it does not fly and hits nothing. */

#define PI 3.1415927f
#define TWO_PI 6.2831853f
#define SPEED_PART 0.05f /* of the attack's */
#define BLUR_STEP 0.1f
#define CAM_FILE 2

#define FLAG_BLOCKED 0x10
#define FLAG_CAMERA 0x20
#define FLAG_HELD 0x40
#define FLAG_BLUR 0x80

#define SHOW_MODEL 0x1
#define DRAW_MODEL 0x8

#define MODEL_SET 0x1
#define MODEL_DRAWN 0x2

typedef struct {
    ShotFxGroup fx;
    void *file[1]; /* 0x1E80 */
    void *camFile;
} ShotPropSlotWork; /* 0x1E88 */

typedef struct {
    s64 unk0[6];
} ModelBuf;

typedef struct {
    ModelBuf buf;
    void *model; /* 0x30 */
    s32 flags;
    f32 scale;
    f32 alpha; /* guess */
    VuVec pos; /* 0x40 */
    VuVec angles;
    VuVec turn; /* 0x60 */
    VuMtx mtx;
} PropModel; /* 0xB0 */

typedef struct {
    s32 flags;
    s32 modelFlags;
    s32 time; /* since the camera cut */
    f32 speed;
    f32 size; /* 0x10 */
    f32 blur; /* 0 to 1 */
    VuVec dir; /* 0x20 */
    VuVec unk30;
    VuVec pos; /* 0x40 */
    VuVec unk50;
    VuVec unk60;
    ShotSlot *slot; /* 0x70 */
    ShotFx fx;
    ShotNodes nodes; /* 0x820 */
    PropModel model; /* 0xA70 */
} ShotPropWork; /* 0xB20 */

typedef union {
    f32 f[4];
    s64 d[2];
} __attribute__((aligned(16))) ParamVec;

typedef struct {
    f32 color[4];
    f32 unk10[4];
} __attribute__((aligned(16))) FlashParam; /* 0x20 */

typedef struct {
    ParamVec pos;
    s32 side;
    s32 unk14;
    s32 unk18;
    s32 unk1C;
    s32 kind; /* 0x20 */
} BurstParam; /* 0x30 */

void *EftObj_Create(ModelBuf *buf, void *file);
void EftObj_Delete(void *model);
void EftObj_Show(void *model, s32 isShown);
void EftObj_SetFlag10(void *model, s32 arg1);
void EftObj_SetMtx(void *model, VuMtx mtx);
void ScreenFlash_Add(FlashParam *param);
void SeRepeat_Add(BurstParam *param);
s32 Side_IsInHitScene(s32 side);
s32 Side_HasBlastHit(s32 side);
s32 Side_GetOther(s32 side); /* the other side */

void ShotProp_Init(EftTask *task, void *param);
void ShotProp_Term(EftTask *task);
void ShotProp_Update(EftTask *task);
void ShotProp_PostUpdate(EftTask *task);
void ShotProp_Reset(EftTask *task);
void ShotProp_Draw(EftTask *task);
void ShotPropSlot_Init(EftTask *task, void *param);
void ShotPropSlot_Term(EftTask *task);
void ShotPropSlot_Update(EftTask *task);
void ShotPropSlot_Reset(EftTask *task);

EftClass gShotPropSlotClass = { ShotPropSlot_Update, ShotPropSlot_Init, ShotPropSlot_Term, NULL, ShotPropSlot_Reset };
EftClass gShotPropClass = { ShotProp_Update, ShotProp_Init, ShotProp_Term, ShotProp_PostUpdate, ShotProp_Reset, ShotProp_Draw };

void ShotProp_CreateModel(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotPropWork *work = task->work;
    ShotPropSlotWork *group = owner->work;
    PropModel *model = &work->model;

    model->model = EftObj_Create(&model->buf, group->file[0]);
    EftObj_Show(model->model, 0);
    EftObj_SetFlag10(model->model, 0);
}

void ShotProp_FreeModel(EftTask *task) {
    ShotPropWork *work = task->work;

    EftObj_Delete(work->model.model);
}

void ShotProp_SetModel(EftTask *task, PropModel *model) {
    ShotPropWork *work = task->work;

    Vec4_Copy(model->pos, work->pos);
    model->angles[0] = 0.0f;
    model->angles[1] = 0.0f;
    model->angles[2] = 0.0f;
    model->turn[0] = 0.0f;
    model->turn[1] = 0.0f;
    model->turn[2] = 0.0f;
    model->scale = 1.0f;
}

void ShotProp_UpdateModel(EftTask *task) {
    ShotPropWork *work = task->work;
    s32 i;

    if (work->flags & (SHOT_FLAG_OVER | SHOT_FLAG_ENDED)) {
        work->modelFlags &= ~DRAW_MODEL;
    }
    if (work->modelFlags & SHOW_MODEL) {
        PropModel *model = &work->model;

        if (!(model->flags & MODEL_SET)) {
            ShotProp_SetModel(task, model);
            model->flags |= MODEL_SET;
        }
        if (work->modelFlags & DRAW_MODEL) {
            if (!(model->flags & MODEL_DRAWN)) {
                EftObj_Show(model->model, 1);
                model->flags |= MODEL_DRAWN;
            }
        } else if (model->flags & MODEL_DRAWN) {
            EftObj_Show(model->model, 0);
            model->flags &= ~MODEL_DRAWN;
        }
        if (!(model->flags & MODEL_DRAWN)) {
            return;
        }
        Vec4_Copy(model->pos, work->pos);
        Vec3_Add(model->angles, model->angles, model->turn);
        for (i = 0; i < 3; i++) {
            if (model->angles[i] > PI) {
                model->angles[i] -= TWO_PI;
            } else if (model->angles[i] < -PI) {
                model->angles[i] += TWO_PI;
            }
        }
        Mtx_StoreIdentity(model->mtx);
        Mtx_ScaleDiagUniform(model->mtx, model->mtx, model->scale);
        Mtx_RotateXYZ(model->mtx, model->mtx, model->angles);
        Mtx_Translate(model->mtx, model->mtx, model->pos);
        EftObj_SetMtx(model->model, model->mtx);
    }
}

void ShotProp_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group) {
    ShotPropWork *work = task->work;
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

void ShotProp_Flash(EftTask *task) {
    ShotPropWork *work = task->work;
    ShotSlot *slot = work->slot;

    if (Shot_TestBits(Side_GetOther(slot->req.side), 0x40)) {
        FlashParam flash = { { 255.0f, 255.0f, 255.0f, 255.0f }, { 0.5f, 0.0f, 1.0f, 0.0f } };

        ScreenFlash_Add(&flash);
    }
}

void ShotProp_Burst(EftTask *task) {
    ShotPropWork *work = task->work;
    ShotSlot *slot = work->slot;

    if (Shot_TestBits(Side_GetOther(slot->req.side), 0x40)) {
        BurstParam burst;

        burst = (BurstParam){ { { work->pos[0], work->pos[1], work->pos[2], 1.0f } }, slot->req.side, 0x47, 1, 1, 0 };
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
}

/* Blurs the picture along the shot. */
void ShotProp_UpdateBlur(EftTask *task) {
    ShotPropWork *work = task->work;
    ShotSlot *slot = work->slot;
    s32 other = Side_GetOther(slot->req.side);
    VuVec pos;
    f32 blur;

    if (slot->def->flags & 0x200) {
        if (Shot_TestBits(other, 0x10)) {
            work->flags |= FLAG_BLUR;
            Side_GetNodePos(slot->req.side, pos, NODE_FRONT);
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
    if (task->state >= 4 && work->blur < 0.0f) {
        work->blur = 0.0f;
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

void ShotProp_StartCamera(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotPropWork *work = task->work;
    ShotPropSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (Side_HasBlastHit(slot->req.side) && !(work->flags & FLAG_CAMERA)) {
        EftCamArg arg;

        arg = (EftCamArg){ (s32)group->camFile, slot->req.side, slot->def->kind };
        EftCam_Start(&arg);
        work->flags |= FLAG_CAMERA;
    }
}

void ShotProp_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = EftTask_GetOwner(task);
    ShotPropWork *work = task->work;
    ShotPropSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotPropWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed * SPEED_PART;
    work->size = state->size;
    ShotFx_Init(&group->fx, &work->fx);
    ShotProp_CreateModel(task);
}

void ShotProp_Term(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotPropWork *work = task->work;
    ShotPropSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotFx_Term(&group->fx, &work->fx);
    ShotProp_FreeModel(task);
    Shot_SetHeldFlagA(slot->req.side);
    EftCam_Stop();
}

void ShotProp_Update(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotPropWork *work = task->work;
    ShotPropSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isShown;

    if (BtlScene_IsSideStopped(slot->req.side)) {
        return;
    }
    ShotProp_StartCamera(task);
    if (work->flags & FLAG_CAMERA) {
        work->time++;
    }
    ShotNodes_Update(slot, &work->nodes);
    if (Shot_TestBits(slot->req.side, 0x10)) {
        work->flags |= FLAG_HELD;
        work->modelFlags |= SHOW_MODEL | DRAW_MODEL;
    }
    if (Shot_TestBits(slot->req.side, 0x20)) {
        work->flags &= ~FLAG_HELD;
        work->modelFlags &= ~SHOW_MODEL;
        work->modelFlags &= ~DRAW_MODEL;
    }
    if (work->flags & FLAG_HELD) {
        Side_GetNodePos(slot->req.side, work->pos, Shot_GetAttrKind(slot->req.side, 0x10));
    }
    ShotProp_UpdateModel(task);
    if (Shot_TestBits(slot->req.side, 0x80)) {
        if (!(work->flags & SHOT_FLAG_HIT)) {
            work->flags |= SHOT_FLAG_ENDED;
        }
        work->flags |= SHOT_FLAG_OVER;
    }
    ShotFx_CheckEnd(&work->fx);
    ShotProp_UpdateFx(slot->req.side, task, &group->fx);
    isShown = ShotFx_IsShown(&group->fx, &work->fx) != 0;
    if (Side_IsInHitScene(slot->req.side)) {
        ShotProp_Flash(task);
        ShotProp_Burst(task);
        ShotProp_UpdateBlur(task);
    }
    if (!isShown && (work->flags & SHOT_FLAG_FREE)) {
        EftTask_End(task);
    } else if (work->flags & SHOT_FLAG_OVER) {
        work->flags |= SHOT_FLAG_FREE;
    }
}

void ShotProp_PostUpdate(EftTask *task) {
    ShotPropWork *work = task->work;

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

void ShotProp_Reset(EftTask *task) {
    EftTask_End(task);
}

void ShotProp_Draw(EftTask *task) {
}

void ShotPropSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotPropSlotWork *group = task->work;
    s32 file;

    Shot_Stub(sizeof(ShotPropSlotWork));
    memset(group, 0, sizeof(ShotPropSlotWork));
    file = ShotFx_Load(slot, &group->fx);
    ShotFx_GetFiles(slot, group->file, 1, file);
    group->camFile = BtlScene_GetPackEntry(slot->file, CAM_FILE);
    EftTask_MakeGroup(task, 2, sizeof(ShotPropWork));
}

void ShotPropSlot_Term(EftTask *task) {
    ShotPropSlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
    ShotFx_FreeFiles(group->file, 1);
}

void ShotPropSlot_Update(EftTask *task) {
    ShotPropSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotPropSlot_Reset(EftTask *task) {
}
