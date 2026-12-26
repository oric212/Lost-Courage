#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/effect.h"
#include "battle/eft_task.h"
#include "battle/shot_fx.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/*
 * Two attacks that meet and push against each other: the point between them moves from one fighter to the other.
 * There is only one at a time. In a scene that fills the whole screen the point is set from outside.
 */

#define KIND_NUM 1
#define JET_NUM 1
#define RING_NUM 4
#define MODEL_NUM 4

#define FILE_SIZE 0xF5
#define FILE_JET_TEX 0x3E
#define FILE_JET_DESC 0xFC
#define FILE_JET_COLOR 0xFD
#define FILE_RING_TEX 0xF9
#define FILE_RING_DESC 0xFA
#define FILE_RING_COLOR 0xFB
#define FILE_MODEL_TEX 0x101
#define FILE_MODEL 0x102
#define FILE_SCENE_MODEL_TEX 0xB
#define FILE_SCENE_MODEL 0x15
#define FILE_LIGHT_TEX 0xF6
#define FILE_LIGHT_DESC 0xF7
#define FILE_LIGHT_COLOR 0xF8
#define FILE_GLOW_TEX 0xFE
#define FILE_GLOW_DESC 0xFF
#define FILE_GLOW_COLOR 0x100

#define BATTLE_FLAG_100 0x100

/* StruggleWork.flags */
#define STRUGGLE_ENDS 1

#define SPREAD 0.7f

#define RAND_RANGE 2147483600.0f
#define RAND_AROUND(range) (rand() / RAND_RANGE * ((range) * 2.0f) - (range))

typedef struct {
    u8 unk0[0xB4];
} JetDesc;

typedef struct {
    u8 unk0[0x40];
} JetColor;

typedef struct {
    u8 unk0[0x164];
} RingDesc;

typedef struct {
    u8 unk0[0x50];
} RingColor;

/* The files of a kind. */
typedef struct {
    ShotFxTexB jet;
    JetDesc *jetDesc; /* 0x98 */
    JetColor *jetColor;
    ShotFxTexD ring; /* 0xA0 */
    RingDesc *ringDesc; /* 0x1B8 */
    RingColor *ringColor;
    ShotFxTexC model; /* 0x1C0 */
    void *modelFile; /* 0x3D8 */
    ShotFxTexD light; /* 0x3E0 */
    void *lightDesc; /* 0x4F8 */
    void *lightColor;
    ShotFxTexD glow; /* 0x500 */
    void *glowDesc; /* 0x618 */
    void *glowColor;
} StruggleKind; /* 0x620 */

typedef struct {
    f32 *size;
    StruggleKind kind[KIND_NUM]; /* 0x8 */
} StruggleFiles;

typedef struct {
    EftGroup *group;
    StruggleFiles files; /* 0x8 */
    f32 radius; /* 0x630: of the larger of the two attacks */
} StruggleSet; /* 0x638 */

typedef struct {
    VuVec pos;
    f32 rate; /* 0x10: where the point is, from the first fighter to the second */
    Effect effect[2]; /* 0x20 */
} StruggleParam; /* 0x320 */

typedef struct {
    VuVec pos;
    VuVec dir; /* 0x10 */
    f32 rate; /* 0x20 */
    s32 time;
    s32 flags; /* 0x28 */
    s32 kind;
    f32 scale; /* 0x30 */
    StruggleParam param; /* 0x40 */
    void *jet[JET_NUM]; /* 0x360 */
    void *ring[RING_NUM];
    s32 model[MODEL_NUM]; /* 0x374 */
    void *light; /* 0x384 */
    void *glow;
} StruggleWork; /* 0x390 */

typedef struct {
    s64 color[2]; /* four f32, 0 to 255 */
    f32 timeIn; /* 0x10 */
    f32 timeHold;
    f32 timeOut;
    f32 unk1C;
} FlashParam;

typedef struct {
    f32 color[4];
    f32 time[4];
} __attribute__((aligned(8))) FlashInit;

typedef struct {
    JetDesc *desc;
    JetColor *color;
    void *tex;
    VuPoint pos; /* 0x10 */
    VuPoint dir;
    f32 size; /* 0x30 */
    f32 time;
    s32 side;
} JetParam; /* 0x40 */

typedef struct {
    f32 rate;
    f32 size;
    VuPoint pos; /* 0x10 */
    VuPoint dir;
    s32 texIdx; /* 0x30 */
    void *tex;
    RingDesc *desc;
    RingColor *color;
    s32 side; /* 0x40 */
} RingParam; /* 0x50 */

typedef struct {
    s32 side;
    s32 unk4;
    f32 rate;
    f32 size;
    VuVec pos; /* 0x10 */
    VuVec dir;
    s32 unk30;
    void *tex;
    void *desc;
    void *color;
} LightParam; /* 0x40 */

typedef struct {
    s32 side;
    s32 texIdx;
    f32 rate;
    f32 size;
    VuVec pos; /* 0x10 */
    VuVec dir;
    void *tex; /* 0x30 */
    void *desc;
    void *color;
} GlowParam; /* 0x40 */

s32 rand(void);
s32 EftHeap_GetCur(void);
void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
void TexSet_Read8(FxTexB *tex, void *file);
void TexSet_Read16(FxTexD *tex, void *file);
f32 Side_GetBeamShift(void); /* who pushes harder, -1 to 1 (guess) */
s32 Side_IsInBeamStruggle(s32 side); /* the fighter still pushes (guess) */
void ShotEvent_TellDone(s32 side);
EftTask *ScreenFlash_Add(FlashParam *param);
void *Jet_Create(JetParam *param);
void Jet_Stop(void *task);
void Jet_SetPos(void *task, f32 *pos);
void Jet_SetKind(void *task, s32 kind);
void *Swarm_Create(RingParam *param);
s32 Swarm_Stop(EftTask *task);
s32 Swarm_SetPos(EftTask *task, f32 *pos);
s32 Swarm_SetKind(void *task, s32 kind);
void *ArcFx_Add(LightParam *param);
s32 ArcFx_Stop(EftTask *task);
s32 ArcFx_SetPos(EftTask *task, f32 *pos);
s32 ArcFx_SetKind(EftTask *task, s32 kind);
void *Glow_Create(GlowParam *param);
s32 Glow_Stop(EftTask *task);
s32 Glow_SetPos(EftTask *task, f32 *pos);
s32 Glow_SetDir(EftTask *task, f32 *dir);
s32 Glow_SetKind(EftTask *task, s32 kind);
void PicRef_Init(s32 *model);
void PicRef_Free(s32 *model);
void PicRef_Create(s32 *model, void *file, f32 scale, s32 arg2, s32 arg3, s32 type, f32 *pos, FxTexC *tex, s32 side);
s32 PicRef_Update(s32 *model);
void PicRef_SetRest(s32 *model, s32 time);
void PicRef_SetStopKind(s32 *model, s32 kind);
void PicRef_Nothing(s32 *model, f32 *color);
void PicRef_SetDir(s32 *model, f32 *dir);

void StruggleSet_Update(EftTask *task);
void StruggleSet_Init(EftTask *task, void *param);
void StruggleSet_Term(EftTask *task);
void Struggle_Update(EftTask *task);
void Struggle_Init(EftTask *task, void *param);
void Struggle_Term(EftTask *task);
void Struggle_Reset(EftTask *task);
void Struggle_Draw(EftTask *task);
f32 Struggle_GetEffectRadius(Effect *effect);
void Struggle_UpdateBeams(EftTask *task);
void Struggle_UpdateScene(EftTask *task);
void Struggle_ClearSent(void);
void Struggle_InitFiles(void);
s32 Struggle_FindModel(EftTask *task);
void Struggle_AddFx(EftTask *task);
void Struggle_EndFx(EftTask *task);
void Struggle_MoveFx(EftTask *task);
void Struggle_MoveSceneFx(EftTask *task);

EftClass gStruggleSetClass = { StruggleSet_Update, StruggleSet_Init, StruggleSet_Term };
EftClass gStruggleClass = {
    Struggle_Update, Struggle_Init, Struggle_Term, NULL, Struggle_Reset, Struggle_Draw,
};

StruggleSet *gStruggle = NULL;

static inline u8 EftTask_IsEnding(EftTask *task) {
    return task->flags & 1;
}

f32 Struggle_DistSq(f32 *a, f32 *b) {
    f32 dist;

    __asm__ volatile("lqc2 $vf4, 0(%1)\n"
                     "lqc2 $vf5, 0(%2)\n"
                     "vsub.xyzw $vf6, $vf4, $vf5\n"
                     "vmul.xyz $vf7, $vf6, $vf6\n"
                     "vaddy.x $vf7, $vf7, $vf7y\n"
                     "vaddz.x $vf7, $vf7, $vf7z\n"
                     "qmfc2 $2, $vf7\n"
                     "mtc1 $2, %0\n"
                     : "=f"(dist)
                     : "r"(a), "r"(b)
                     : "$2");
    return dist;
}

/* The attack of the first fighter comes first. */
f32 Struggle_Start(f32 *pos, Effect *a, Effect *b) {
    StruggleParam param;
    f32 dist;

    memset(&param, 0, sizeof(StruggleParam));
    Vec4_Copy(param.pos, pos);
    if (a->side == 0) {
        param.effect[0] = *a;
        param.effect[1] = *b;
    } else {
        param.effect[0] = *b;
        param.effect[1] = *a;
    }
    param.effect[1].from[3] = 1.0f;
    param.effect[0].from[3] = 1.0f;
    dist = sqrtf(Struggle_DistSq(param.effect[1].from, param.effect[0].from));
    param.rate = sqrtf(Struggle_DistSq(param.effect[0].from, param.effect[0].pos)) / dist;
    EftTask_Add(gStruggle->group, &gStruggleClass, &param);
    return param.rate;
}

/* In a scene, without attacks. */
f32 Struggle_StartAt(f32 *pos) {
    StruggleParam param;

    memset(&param, 0, sizeof(StruggleParam));
    Vec4_Copy(param.pos, pos);
    EftTask_Add(gStruggle->group, &gStruggleClass, &param);
    return param.rate;
}

s32 Struggle_IsOn(void) {
    if (gStruggle == NULL) {
        return 0;
    }
    return gStruggle->group->first != NULL;
}

void Struggle_End(void) {
    if (gStruggle != NULL) {
        EftTask *task = gStruggle->group->first;

        if (task != NULL && !EftTask_IsEnding(task) && task->cls->update == Struggle_Update) {
            StruggleWork *work = task->work;

            if (!(work->flags & STRUGGLE_ENDS)) {
                work->flags |= STRUGGLE_ENDS;
                if (!BtlScene_IsWholeScreen()) {
                    ShotEvent_TellDone(0);
                    ShotEvent_TellDone(1);
                    {
                        FlashInit flash = { { 255.0f, 255.0f, 255.0f, 128.0f }, { 0.5f, 0.7f, 0.5f, 0.0f } };

                        ScreenFlash_Add(&flash);
                    }
                }
            }
        }
    }
}

void Struggle_SetRate(f32 rate) {
    if (gStruggle != NULL) {
        EftTask *task = gStruggle->group->first;

        if (task != NULL && !EftTask_IsEnding(task) && task->cls->update == Struggle_Update) {
            StruggleWork *work = task->work;

            work->rate = rate;
            if (work->rate > 1.0f) {
                work->rate = 1.0f;
            }
            if (work->rate < 0.0f) {
                work->rate = 0.0f;
            }
        }
    }
}

f32 Struggle_GetRate(void) {
    f32 rate = 0.0f;

    if (gStruggle != NULL) {
        EftTask *task = gStruggle->group->first;

        if (task != NULL && !EftTask_IsEnding(task) && task->cls->update == Struggle_Update) {
            StruggleWork *work = task->work;

            rate = work->rate;
        }
    }
    return rate;
}

void Struggle_GetPos(f32 *pos) {
    if (gStruggle != NULL) {
        EftTask *task = gStruggle->group->first;

        if (task != NULL && !EftTask_IsEnding(task) && task->cls->update == Struggle_Update) {
            StruggleWork *work = task->work;

            Vec4_Copy(pos, work->pos);
        }
    }
}

void Struggle_SetPos(f32 *pos) {
    if (gStruggle != NULL) {
        EftTask *task = gStruggle->group->first;

        if (task != NULL && !EftTask_IsEnding(task) && task->cls->update == Struggle_Update) {
            StruggleWork *work = task->work;

            Vec4_Copy(work->pos, pos);
        }
    }
}

f32 Struggle_GetRadius(s32 side, s32 kind) {
    f32 radius = 0.0f;

    switch (kind) {
    case 0:
        if (gStruggle != NULL) {
            radius = gStruggle->radius + 15.0f;
        } else {
            radius = 25.0f;
        }
        break;
    case 1:
        radius = 0.0f;
        break;
    case 2:
        return 0.0f;
    default:
        radius = 0.0f;
        break;
    }
    return radius;
}

f32 Struggle_GetNearDist(void) {
    f32 dist = 0.0f;

    if (gStruggle != NULL) {
        dist = gStruggle->radius + 10.0f;
    }
    return dist;
}

void StruggleSet_Init(EftTask *task, void *param) {
    gStruggle = EftHeap_Alloc(EftHeap_GetCur(), sizeof(StruggleSet));
    memset(gStruggle, 0, sizeof(StruggleSet));
    gStruggle->group = EftTask_MakeGroup(task, 1, sizeof(StruggleWork));
    Struggle_InitFiles();
}

void StruggleSet_Term(EftTask *task) {
    if (gStruggle != NULL) {
        EftHeap_Free(EftHeap_GetCur(), gStruggle);
        gStruggle = NULL;
    }
}

void StruggleSet_Update(EftTask *task) {
    Struggle_ClearSent();
}

void Struggle_Init(EftTask *task, void *param) {
    StruggleWork *work = task->work;

    memset(work, 0, sizeof(StruggleWork));
    work->param = *(StruggleParam *)param;
    Struggle_AddFx(task);
    work->rate = work->param.rate;
    if (BtlScene_IsWholeScreen()) {
        Vec4_Copy(work->pos, work->param.pos);
    }
    if (!BtlScene_IsWholeScreen()) {
        Effect *a = &work->param.effect[0];
        Effect *b = &work->param.effect[1];
        f32 radius = Struggle_GetEffectRadius(a);
        f32 other = Struggle_GetEffectRadius(b);

        if (!(other < radius)) {
            radius = other;
        }
        if (radius < 0.0f) {
            radius = 0.0f;
        }
        gStruggle->radius = radius;
    }
}

void Struggle_Term(EftTask *task) {
    Struggle_EndFx(task);
}

void Struggle_Update(EftTask *task) {
    if (gBattle->flags & BATTLE_FLAG_100) {
        return;
    }
    if (BtlScene_IsWholeScreen()) {
        Struggle_UpdateScene(task);
    } else {
        Struggle_UpdateBeams(task);
    }
}

void Struggle_Reset(EftTask *task) {
    EftTask_End(task);
}

void Struggle_Draw(EftTask *task) {
}

f32 Struggle_GetEffectRadius(Effect *effect) {
    switch (effect->hit.shape) {
    case 0:
        return effect->hit.cur.sphere->radius;
    case 1:
        return effect->hit.cur.beam->radius;
    }
    return 0.0f;
}

void Struggle_UpdateBeams(EftTask *task) {
    StruggleWork *work = task->work;
    Effect *a;
    Effect *b;
    VuVec move;
    f32 radius;

    work->time++;
    if (!Side_IsInBeamStruggle(0) || !Side_IsInBeamStruggle(1)) {
        work->flags |= STRUGGLE_ENDS;
    }
    if (work->flags & STRUGGLE_ENDS) {
        ShotEvent_TellDone(0);
        ShotEvent_TellDone(1);
        EftTask_End(task);
        return;
    }
    a = &work->param.effect[0];
    b = &work->param.effect[1];
    work->rate = (Side_GetBeamShift() + 1.0f) * 0.5f;
    if (work->rate < 0.0f) {
        work->rate = 0.0f;
    }
    if (work->rate > 1.0f) {
        work->rate = 1.0f;
    }
    Vec3_Lerp(work->pos, b->from, a->from, work->rate);
    work->pos[3] = 1.0f;
    radius = Struggle_GetEffectRadius(a);
    Vec4_Sub(move, a->from, work->pos);
    Vec3_Normalize(move, move);
    Vec3_Scale(move, move, radius);
    Vec3_Add(a->task->pos, work->pos, move);
    radius = Struggle_GetEffectRadius(b);
    Vec4_Sub(move, b->from, work->pos);
    Vec3_Normalize(move, move);
    Vec3_Scale(move, move, radius);
    Vec3_Add(b->task->pos, work->pos, move);
    Struggle_MoveFx(task);
}

void Struggle_UpdateScene(EftTask *task) {
    StruggleWork *work = task->work;

    work->time++;
    if (work->flags & STRUGGLE_ENDS) {
        EftTask_End(task);
        return;
    }
    Struggle_MoveSceneFx(task);
}

void Struggle_ClearSent(void) {
    StruggleKind *kind = &gStruggle->files.kind[0];

    kind->jet.tex.isSent = 0;
    kind->ring.tex.isSent = 0;
    kind->light.tex.isSent = 0;
    kind->glow.tex.isSent = 0;
}

void Struggle_InitFiles(void) {
    StruggleFiles *files = &gStruggle->files;
    StruggleKind *kind;

    files->size = (f32 *)BtlScene_GetCommonEntry(FILE_SIZE);
    kind = &files->kind[0];
    kind->jet.texFile = BtlScene_GetCommonEntry(FILE_JET_TEX);
    TexSet_Read8(&kind->jet.tex, kind->jet.texFile);
    kind->jetDesc = (JetDesc *)BtlScene_GetCommonEntry(FILE_JET_DESC);
    kind->jetColor = (JetColor *)BtlScene_GetCommonEntry(FILE_JET_COLOR);
    kind->ring.texFile = BtlScene_GetCommonEntry(FILE_RING_TEX);
    TexSet_Read16(&kind->ring.tex, kind->ring.texFile);
    kind->ringDesc = (RingDesc *)BtlScene_GetCommonEntry(FILE_RING_DESC);
    kind->ringColor = (RingColor *)BtlScene_GetCommonEntry(FILE_RING_COLOR);
    if (BtlScene_IsWholeScreen()) {
        kind->model.texFile = BtlScene_GetCommonEntry(FILE_SCENE_MODEL_TEX);
        TexSet_Read((TexSet *)&kind->model.tex, kind->model.texFile);
        kind->modelFile = BtlScene_GetCommonEntry(FILE_SCENE_MODEL);
    } else {
        kind->model.texFile = BtlScene_GetCommonEntry(FILE_MODEL_TEX);
        TexSet_Read((TexSet *)&kind->model.tex, kind->model.texFile);
        kind->modelFile = BtlScene_GetCommonEntry(FILE_MODEL);
    }
    kind->light.texFile = BtlScene_GetCommonEntry(FILE_LIGHT_TEX);
    TexSet_Read16(&kind->light.tex, kind->light.texFile);
    kind->lightDesc = BtlScene_GetCommonEntry(FILE_LIGHT_DESC);
    kind->lightColor = BtlScene_GetCommonEntry(FILE_LIGHT_COLOR);
    kind->glow.texFile = BtlScene_GetCommonEntry(FILE_GLOW_TEX);
    TexSet_Read16(&kind->glow.tex, kind->glow.texFile);
    kind->glowDesc = BtlScene_GetCommonEntry(FILE_GLOW_DESC);
    kind->glowColor = BtlScene_GetCommonEntry(FILE_GLOW_COLOR);
}

s32 Struggle_FindModel(EftTask *task) {
    StruggleWork *work = task->work;
    s32 i;

    for (i = 0; i < MODEL_NUM; i++) {
        if (work->model[i] == 0) {
            return i;
        }
    }
    return 0;
}

void Struggle_AddFx(EftTask *task) {
    StruggleFiles *files = &gStruggle->files;
    StruggleWork *work = task->work;
    Effect *effect = &work->param.effect[0];
    f32 *size = files->size;
    StruggleKind *kind;
    s32 i;

    Vec3_Sub(work->dir, work->param.effect[1].from, effect->from);
    Vec3_Normalize(work->dir, work->dir);
    work->scale = 1.0f;
    if (BtlScene_IsWholeScreen()) {
        work->scale = 1.5f;
    }
    kind = &files->kind[work->kind];
    for (i = 0; i < MODEL_NUM; i++) {
        PicRef_Init(&work->model[i]);
    }
    for (i = 0; i < JET_NUM; i++) {
        JetParam param;

        param = (JetParam){ &kind->jetDesc[i], &kind->jetColor[i], &kind->jet.tex, { { 0.0f } }, { { 0.0f } }, work->scale, 0,
                            effect->side };
        Vec4_Set(param.dir.f, 0.0f, 1.0f, 0.0f, 1.0f);
        Vec4_Copy(param.pos.f, work->pos);
        work->jet[i] = Jet_Create(&param);
        Jet_SetKind(work->jet[i], 2);
    }
    for (i = 0; i < RING_NUM; i++) {
        RingParam param;

        param = (RingParam){ 0.0f, work->scale, { { 0.0f } }, { { 0.0f } }, i, &kind->ring.tex, &kind->ringDesc[i],
                             &kind->ringColor[i], effect->side };
        Vec4_Copy(param.pos.f, work->pos);
        Vec4_Set(param.dir.f, 0.0f, -1.0f, 0.0f, 1.0f);
        work->ring[i] = Swarm_Create(&param);
        Swarm_SetKind(work->ring[i], 2);
    }
    {
        s32 idx = Struggle_FindModel(task);
        f32 scale = size[0] * work->scale;
        VuVec pos;

        Vec4_Copy(pos, work->pos);
        PicRef_Create(&work->model[idx], kind->modelFile, scale, 0, 0, 0, pos, &kind->model.tex, 0);
        PicRef_SetStopKind(&work->model[idx], 2);
    }
    {
        LightParam param;

        param = (LightParam){ 0, 0, 0.0f, work->scale, { 0.0f }, { 0.0f }, 0, &kind->light.tex, kind->lightDesc,
                              kind->lightColor };
        Vec4_Copy(param.pos, work->pos);
        Vec4_Set(param.dir, 0.0f, -1.0f, 0.0f, 1.0f);
        work->light = ArcFx_Add(&param);
        ArcFx_SetKind(work->light, 2);
    }
    {
        GlowParam param;

        param = (GlowParam){ 0, 0, 0.0f, work->scale, { 0.0f }, { 0.0f }, &kind->glow.tex, kind->glowDesc,
                             kind->glowColor };
        Vec4_Copy(param.pos, work->pos);
        Vec4_Copy(param.dir, work->dir);
        work->glow = Glow_Create(&param);
        Glow_SetKind(work->glow, 2);
    }
}

void Struggle_EndFx(EftTask *task) {
    StruggleWork *work = task->work;
    s32 i;

    for (i = 0; i < JET_NUM; i++) {
        if (work->jet[i] != NULL) {
            Jet_Stop(work->jet[i]);
            work->jet[i] = NULL;
        }
    }
    for (i = 0; i < RING_NUM; i++) {
        if (work->ring[i] != NULL) {
            Swarm_Stop(work->ring[i]);
            work->ring[i] = NULL;
        }
    }
    for (i = 0; i < MODEL_NUM; i++) {
        PicRef_SetRest(&work->model[i], 15);
    }
    for (i = 0; i < MODEL_NUM; i++) {
        PicRef_Free(&work->model[i]);
    }
    if (work->light != NULL) {
        ArcFx_Stop(work->light);
        work->light = NULL;
    }
    if (work->glow != NULL) {
        Glow_Stop(work->glow);
        work->glow = NULL;
    }
}

void Struggle_MoveFx(EftTask *task) {
    StruggleFiles *files = &gStruggle->files;
    StruggleWork *work = task->work;
    f32 *size = files->size;
    StruggleKind *kind;
    VuVec pos;
    s32 i;

    if (BtlScene_IsTimeStopped()) {
        return;
    }
    kind = &files->kind[work->kind];
    for (i = 0; i < JET_NUM; i++) {
        Vec4_Copy(pos, work->pos);
        Jet_SetPos(work->jet[i], pos);
    }
    for (i = 0; i < RING_NUM; i++) {
        Vec4_Copy(pos, work->pos);
        Swarm_SetPos(work->ring[i], pos);
    }
    if (work->time % 10 == 0) {
        s32 idx = Struggle_FindModel(task);
        f32 scale = size[0] * work->scale;
        VuVec at;
        VuVec dir;
        VuVec to;

        Vec4_Copy(at, work->pos);
        PicRef_Create(&work->model[idx], kind->modelFile, scale, 0, 0, 4, at, &kind->model.tex, 0);
        Vec4_Sub(dir, work->param.effect[0].from, work->param.effect[0].pos);
        Vec3_Normalize(dir, dir);
        to[0] = dir[0] + RAND_AROUND(SPREAD);
        to[1] = dir[1] + RAND_AROUND(SPREAD);
        to[2] = dir[2] + RAND_AROUND(SPREAD);
        to[3] = 1.0f;
        Vec3_Normalize(to, to);
        PicRef_SetDir(&work->model[idx], to);
        PicRef_SetStopKind(&work->model[idx], 2);
    }
    Vec4_Copy(pos, work->pos);
    ArcFx_SetPos(work->light, pos);
    Glow_SetPos(work->glow, work->pos);
    Glow_SetDir(work->glow, work->dir);
    for (i = 0; i < MODEL_NUM; i++) {
        PicRef_Update(&work->model[i]);
    }
}

void Struggle_MoveSceneFx(EftTask *task) {
    StruggleFiles *files = &gStruggle->files;
    StruggleWork *work = task->work;
    f32 *size = files->size;
    StruggleKind *kind;
    VuVec pos;
    s32 i;

    if (BtlScene_IsTimeStopped()) {
        return;
    }
    kind = &files->kind[work->kind];
    for (i = 0; i < JET_NUM; i++) {
        Vec4_Copy(pos, work->pos);
        Jet_SetPos(work->jet[i], pos);
    }
    for (i = 0; i < RING_NUM; i++) {
        Vec4_Copy(pos, work->pos);
        Swarm_SetPos(work->ring[i], pos);
    }
    if (work->time % 6 == 0) {
        s32 idx = Struggle_FindModel(task);
        f32 scale = size[0] * work->scale * 3.0f;
        VuVec at;
        VuVec dir;
        VuVec to;

        Vec4_Copy(at, work->pos);
        PicRef_Create(&work->model[idx], kind->modelFile, scale, 0, 0, 5, at, &kind->model.tex, 0);
        Vec4_Sub(dir, work->param.effect[0].from, work->param.effect[0].pos);
        Vec3_Normalize(dir, dir);
        to[0] = dir[0] + RAND_AROUND(SPREAD);
        to[1] = dir[1] + RAND_AROUND(SPREAD);
        to[2] = dir[2] + RAND_AROUND(SPREAD);
        to[3] = 1.0f;
        Vec3_Normalize(to, to);
        PicRef_SetDir(&work->model[idx], to);
        {
            VuVec color = { 64.0f, 64.0f, 64.0f, 32.0f };

            PicRef_Nothing(&work->model[idx], color);
        }
        PicRef_SetStopKind(&work->model[idx], 2);
    }
    Vec4_Copy(pos, work->pos);
    ArcFx_SetPos(work->light, pos);
    Glow_SetPos(work->glow, work->pos);
    Glow_SetDir(work->glow, work->dir);
    for (i = 0; i < MODEL_NUM; i++) {
        PicRef_Update(&work->model[i]);
    }
}
