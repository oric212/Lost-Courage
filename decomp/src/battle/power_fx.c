#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/eft_task.h"
#include "battle/shot_fx.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/*
 * What is seen around a fighter who gathers power (guess): a jet, three rings, a model and a light, all by the
 * fighter's size; at the end of it another jet, two rings and a model burst out. In a scene that fills the whole
 * screen it is started from outside.
 */

#define KIND_NUM 2
#define CHARA_MAX 4
#define JET_NUM 2
#define RING_NUM 5
#define RING_LOOP_NUM 3
#define MODEL_NUM 2

/* The jet and the model of the burst; its rings are the ones behind RING_LOOP_NUM. */
#define JET_BURST 1
#define MODEL_BURST 1

#define FILE_DATA 0x37

#define NODE_ROOT 0
#define NODE_BODY 3 /* guess */

#define CHARA_SIZE 19.35f /* of a usual fighter (guess) */

#define BATTLE_FLAG_100 0x100

/* PowerFxWork.flags */
#define POWER_STOPPED 1
#define POWER_OVER 2
#define POWER_BURST 4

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

/* From a file. The heights are for a usual fighter. */
typedef struct {
    f32 jetRest; /* how long the parts stay when it ends */
    f32 ringRest;
    f32 burstJetTime; /* 0x8 */
    f32 burstRingRate;
    f32 burstModelSize; /* 0x10 */
    f32 burstModelY;
    f32 ringRest2; /* 0x18 */
    f32 modelTime;
    f32 burstRingRate2; /* 0x20 */
    f32 ringY[4];
    f32 jetY[JET_NUM]; /* 0x34 */
    f32 modelY;
    f32 modelSize; /* 0x40 */
    f32 unk44;
    f32 lightY; /* 0x48 */
    f32 burstRingY2;
} PowerData;

typedef struct {
    ShotFxTexB jet;
    JetDesc *jetDesc; /* 0x98 */
    JetColor *jetColor;
    ShotFxTexD unkA0;
    void *unk1B8[2];
    ShotFxTexD ring; /* 0x1C0 */
    RingDesc *ringDesc; /* 0x2D8 */
    RingColor *ringColor;
    ShotFxTexC model[MODEL_NUM]; /* 0x2E0 */
    void *modelFile[4]; /* 0x710 */
    ShotFxTexD light; /* 0x720 */
    void *lightDesc; /* 0x838 */
    void *lightColor;
} PowerKind; /* 0x840 */

/* Set from outside in a scene. */
typedef union {
    struct {
        u8 isOn;
        u8 isBurst;
    } v;
    u16 all;
} PowerScene;

typedef struct {
    PowerData *data;
    PowerKind kind[KIND_NUM]; /* 0x8 */
} PowerFiles;

typedef struct {
    s32 charNum;
    u8 isOn[CHARA_MAX];
    PowerFiles files; /* 0x8 */
    PowerScene scene; /* 0x1090 */
} PowerFxSet; /* 0x1098 */

typedef struct {
    s32 side;
} PowerParam;

typedef struct {
    s32 side;
    s32 flags;
    s32 kind; /* 0x8: always 1 */
    f32 scale;
    VuVec pos; /* 0x10 */
    VuVec rootPos;
    void *jet[JET_NUM]; /* 0x30 */
    void *ring[RING_NUM];
    s32 model[MODEL_NUM]; /* 0x4C */
    void *light;
} PowerFxWork; /* 0x60 */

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

s32 BtlScene_IsSideStopped(s32 side);
s32 EftHeap_GetCur(void);
void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
void TexSet_Read8(FxTexB *tex, void *file);
void TexSet_Read16(FxTexD *tex, void *file);
f32 Side_GetHeight(s32 side); /* the fighter's size (guess) */
void Side_GetNodePos(s32 side, f32 *pos, s32 node);
s32 Side_IsChargingKi(s32 side);
s32 Side_IsKiBursting(s32 side);
s32 WarpRing_Add(s32 side, f32 *pos, f32 seconds, f32 radius, f32 speed, f32 width, f32 noise);
void *Jet_Create(JetParam *param);
void Jet_Stop(void *task);
void Jet_SetPos(void *task, f32 *pos);
void Jet_SetRest(void *task, s32 time);
void Jet_SetKind(void *task, s32 kind);
void *Swarm_Create(RingParam *param);
s32 Swarm_Stop(void *task);
s32 Swarm_SetPos(void *task, f32 *pos);
s32 Swarm_SetRest(void *task, f32 time);
s32 Swarm_SetKind(void *task, s32 kind);
void *ArcFx_Add(LightParam *param);
s32 ArcFx_Stop(EftTask *task);
s32 ArcFx_SetPos(EftTask *task, f32 *pos);
s32 ArcFx_SetKind(EftTask *task, s32 kind);
void PicRef_Init(s32 *model);
void PicRef_Free(s32 *model);
void PicRef_Create(s32 *model, void *file, f32 scale, s32 arg2, s32 arg3, s32 type, f32 *pos, FxTexC *tex, s32 side);
s32 PicRef_Update(s32 *model);
void PicRef_SetRest(s32 *model, s32 time);
void PicRef_SetStopKind(s32 *model, s32 kind);
void PicRef_SetPos(s32 *model, f32 *pos);

void PowerFx_Update(EftTask *task);
void PowerFx_Init(EftTask *task, void *param);
void PowerFx_Term(EftTask *task);
void PowerFx_PostUpdate(EftTask *task);
void PowerFx_Reset(EftTask *task);
void PowerFx_Draw(EftTask *task);
void PowerFxSet_Update(EftTask *task);
void PowerFxSet_Init(EftTask *task, void *param);
void PowerFxSet_Term(EftTask *task);
s32 PowerFx_Create(PowerParam *param);

EftClass gPowerFxSetClass = { PowerFxSet_Update, PowerFxSet_Init, PowerFxSet_Term };
EftClass gPowerFxClass = {
    PowerFx_Update, PowerFx_Init, PowerFx_Term, PowerFx_PostUpdate, PowerFx_Reset, PowerFx_Draw,
};

PowerFxSet *gPowerFx = NULL;
EftGroup *gPowerFxGroup = NULL;

s32 PowerFx_IsWanted(s32 side) {
    PowerScene *scene = &gPowerFx->scene;
    s32 isWanted;

    if (BtlScene_IsWholeScreen()) {
        isWanted = scene->v.isOn;
    } else {
        isWanted = Side_IsChargingKi(side);
    }
    return isWanted;
}

s32 PowerFx_IsBurstWanted(s32 side) {
    PowerScene *scene = &gPowerFx->scene;
    s32 isWanted;

    if (BtlScene_IsWholeScreen()) {
        isWanted = scene->v.isBurst;
    } else {
        isWanted = Side_IsKiBursting(side);
    }
    return isWanted;
}

/* What is there fades out. */
void PowerFx_Stop(EftTask *task) {
    PowerFxWork *work = task->work;
    PowerData *data = gPowerFx->files.data;
    s32 i;

    Jet_SetRest(work->jet[0], data->jetRest);
    for (i = 0; i < 1; i++) {
        Jet_Stop(work->jet[i]);
        work->jet[i] = NULL;
    }
    Swarm_SetRest(work->ring[0], data->ringRest);
    Swarm_SetRest(work->ring[1], data->ringRest2);
    for (i = 0; i < RING_LOOP_NUM; i++) {
        Swarm_Stop(work->ring[i]);
        work->ring[i] = NULL;
    }
    PicRef_SetRest(&work->model[0], data->modelTime);
    if (work->kind == 1) {
        ArcFx_Stop(work->light);
        work->light = NULL;
    }
}

void PowerFx_Init(EftTask *task, void *arg) {
    PowerParam *param = arg;
    PowerFiles *files = &gPowerFx->files;
    PowerFxWork *work = task->work;
    PowerData *data = files->data;
    PowerKind *kind;
    s32 i;

    memset(work, 0, sizeof(PowerFxWork));
    work->side = param->side;
    work->kind = 1;
    work->scale = Side_GetHeight(work->side) / CHARA_SIZE;
    if (work->scale < 0.5f) {
        work->scale = 0.5f;
    }
    Side_GetNodePos(work->side, work->pos, NODE_BODY);
    Side_GetNodePos(work->side, work->rootPos, NODE_ROOT);
    kind = &files->kind[work->kind];
    for (i = 0; i < MODEL_NUM; i++) {
        PicRef_Init(&work->model[i]);
    }
    for (i = 0; i < 1; i++) {
        JetParam p;

        p = (JetParam){ &kind->jetDesc[i], &kind->jetColor[i], &kind->jet.tex, { { 0.0f } }, { { 0.0f } }, work->scale, 0,
                        param->side };
        Vec4_Set(p.dir.f, 0.0f, 1.0f, 0.0f, 1.0f);
        Vec4_Copy(p.pos.f, work->pos);
        p.pos.f[1] += data->jetY[i] * work->scale;
        work->jet[i] = Jet_Create(&p);
        Jet_SetKind(work->jet[i], 2);
    }
    for (i = 0; i < RING_LOOP_NUM; i++) {
        RingParam p;

        p = (RingParam){ 0.0f, work->scale, { { 0.0f } }, { { 0.0f } }, i, &kind->ring.tex, &kind->ringDesc[i],
                         &kind->ringColor[i], param->side };
        Vec4_Copy(p.pos.f, work->pos);
        p.pos.f[1] += data->ringY[i] * work->scale;
        Vec4_Set(p.dir.f, 0.0f, -1.0f, 0.0f, 1.0f);
        work->ring[i] = Swarm_Create(&p);
        Swarm_SetKind(work->ring[i], 2);
    }
    {
        f32 size = data->modelSize * work->scale;
        VuVec pos;

        Vec4_Copy(pos, work->pos);
        pos[1] += data->modelY * work->scale;
        PicRef_Create(&work->model[0], kind->modelFile[0], size, 0, 0, 0, pos, &kind->model[0].tex, param->side);
        PicRef_SetStopKind(&work->model[0], 2);
    }
    if (work->kind == 1) {
        LightParam p;

        p = (LightParam){ param->side, 0, 0.0f, work->scale, { 0.0f }, { 0.0f }, 0, &kind->light.tex, kind->lightDesc,
                          kind->lightColor };
        Vec4_Copy(p.pos, work->pos);
        p.pos[1] += data->lightY * work->scale;
        Vec4_Set(p.dir, 0.0f, -1.0f, 0.0f, 1.0f);
        work->light = ArcFx_Add(&p);
        ArcFx_SetKind(work->light, 2);
    }
    gPowerFx->scene.all = 0;
}

void PowerFx_Term(EftTask *task) {
    PowerFxWork *work = task->work;
    s32 i;

    for (i = 0; i < MODEL_NUM; i++) {
        PicRef_Free(&work->model[i]);
    }
    if (!BtlScene_IsWholeScreen()) {
        gPowerFx->isOn[work->side] = 0;
    }
    gPowerFx->scene.all = 0;
}

void PowerFx_Update(EftTask *task) {
    PowerFiles *files = &gPowerFx->files;
    PowerFxWork *work = task->work;
    PowerData *data = files->data;
    PowerKind *kind;
    VuVec pos;
    s32 isAlive = 0;
    s32 i;

    if (!BtlScene_IsSideStopped(work->side)) {
        kind = &files->kind[work->kind];
        Side_GetNodePos(work->side, work->pos, NODE_BODY);
        Side_GetNodePos(work->side, work->rootPos, NODE_ROOT);
        for (i = 0; i < JET_NUM; i++) {
            Vec4_Copy(pos, work->pos);
            pos[1] += data->jetY[i] * work->scale;
            Jet_SetPos(work->jet[i], pos);
        }
        for (i = 0; i < RING_LOOP_NUM; i++) {
            Vec4_Copy(pos, work->pos);
            pos[1] += data->ringY[i] * work->scale;
            Swarm_SetPos(work->ring[i], pos);
        }
        Vec4_Copy(pos, work->pos);
        pos[1] += data->modelY * work->scale;
        PicRef_SetPos(&work->model[0], pos);
        if (work->kind == 1) {
            Vec4_Copy(pos, work->pos);
            pos[1] += data->lightY * work->scale;
            ArcFx_SetPos(work->light, pos);
        }
        if (PowerFx_IsBurstWanted(work->side) == 1) {
            if (!(work->flags & POWER_BURST)) {
                {
                    JetParam p;

                    p = (JetParam){ &kind->jetDesc[JET_BURST], &kind->jetColor[JET_BURST], &kind->jet.tex, { { 0.0f } },
                                    { { 0.0f } }, work->scale, data->burstJetTime, work->side };
                    Vec4_Set(p.dir.f, 0.0f, 1.0f, 0.0f, 1.0f);
                    Vec4_Copy(p.pos.f, work->pos);
                    p.pos.f[1] += data->jetY[JET_BURST] * work->scale;
                    work->jet[JET_BURST] = Jet_Create(&p);
                    Jet_SetKind(work->jet[JET_BURST], 2);
                }
                {
                    RingParam p;
                    s32 n = RING_LOOP_NUM;

                    p = (RingParam){ data->burstRingRate, work->scale, { { 0.0f } }, { { 0.0f } }, n,
                                     &kind->ring.tex, &kind->ringDesc[n], &kind->ringColor[n],
                                     work->side };
                    Vec4_Copy(p.pos.f, work->pos);
                    p.pos.f[1] += data->ringY[3] * work->scale;
                    Vec4_Set(p.dir.f, 0.0f, -1.0f, 0.0f, 1.0f);
                    work->ring[n] = Swarm_Create(&p);
                    Swarm_SetKind(work->ring[n], 2);
                    work->ring[n] = NULL;
                }
                {
                    RingParam p;
                    s32 n = RING_LOOP_NUM + 1;

                    p = (RingParam){ data->burstRingRate2, work->scale, { { 0.0f } }, { { 0.0f } }, n,
                                     &kind->ring.tex, &kind->ringDesc[n], &kind->ringColor[n],
                                     work->side };
                    Vec4_Copy(p.pos.f, work->pos);
                    p.pos.f[1] += data->burstRingY2 * work->scale;
                    Vec4_Set(p.dir.f, 0.0f, -1.0f, 0.0f, 1.0f);
                    work->ring[n] = Swarm_Create(&p);
                    Swarm_SetKind(work->ring[n], 2);
                    work->ring[n] = NULL;
                }
                {
                    f32 size = data->burstModelSize * work->scale;
                    VuVec at;

                    Vec4_Copy(at, work->pos);
                    at[1] += data->burstModelY * work->scale;
                    PicRef_Create(&work->model[MODEL_BURST], kind->modelFile[MODEL_BURST], size, 0, 0, 0, at,
                                  &kind->model[MODEL_BURST].tex, work->side);
                    PicRef_SetStopKind(&work->model[MODEL_BURST], 2);
                }
                WarpRing_Add(work->side, work->pos, 0.8f, 10.0f, 50.0f, 10.0f, 0.5f);
                PowerFx_Stop(task);
            }
            work->flags |= POWER_BURST;
        }
        for (i = 0; i < MODEL_NUM; i++) {
            if (PicRef_Update(&work->model[i])) {
                isAlive = 1;
            }
        }
        if (!PowerFx_IsWanted(work->side)) {
            if (!(work->flags & POWER_STOPPED)) {
                PowerFx_Stop(task);
                work->flags |= POWER_STOPPED;
            }
            if (!isAlive) {
                work->flags |= POWER_OVER;
            }
        }
    }
    if (work->flags & POWER_OVER) {
        EftTask_End(task);
    }
}

void PowerFx_Reset(EftTask *task) {
    PowerFxWork *work = task->work;

    if (!BtlScene_IsWholeScreen()) {
        gPowerFx->isOn[work->side] = 0;
    }
    EftTask_End(task);
}

void PowerFx_PostUpdate(EftTask *task) {
}

void PowerFx_Draw(EftTask *task) {
}

void PowerFxSet_Init(EftTask *task, void *param) {
    PowerFxSet *set;
    PowerFiles *files;
    PowerKind *kind;

    gPowerFx = EftHeap_Alloc(EftHeap_GetCur(), sizeof(PowerFxSet));
    memset(gPowerFx, 0, sizeof(PowerFxSet));
    gPowerFx->charNum = BtlScene_GetCharCount();
    set = gPowerFx;
    files = &set->files;
    files->data = (PowerData *)BtlScene_GetCommonEntry(FILE_DATA);
    kind = &files->kind[0];
    kind->jet.texFile = BtlScene_GetCommonEntry(0x3E);
    TexSet_Read8(&kind->jet.tex, kind->jet.texFile);
    kind->jetDesc = (JetDesc *)BtlScene_GetCommonEntry(0x3F);
    kind->jetColor = (JetColor *)BtlScene_GetCommonEntry(0x40);
    kind->ring.texFile = BtlScene_GetCommonEntry(0x3B);
    TexSet_Read16(&kind->ring.tex, kind->ring.texFile);
    kind->ringDesc = (RingDesc *)BtlScene_GetCommonEntry(0x3C);
    kind->ringColor = (RingColor *)BtlScene_GetCommonEntry(0x3D);
    set->files.kind[0].model[0].texFile = BtlScene_GetCommonEntry(0x4E);
    TexSet_Read((TexSet *)&set->files.kind[0].model[0].tex, set->files.kind[0].model[0].texFile);
    set->files.kind[0].modelFile[0] = BtlScene_GetCommonEntry(0x4F);
    set->files.kind[0].model[1].texFile = BtlScene_GetCommonEntry(0x50);
    TexSet_Read((TexSet *)&set->files.kind[0].model[1].tex, set->files.kind[0].model[1].texFile);
    set->files.kind[0].modelFile[1] = BtlScene_GetCommonEntry(0x51);
    kind->light.texFile = BtlScene_GetCommonEntry(0x38);
    TexSet_Read16(&kind->light.tex, kind->light.texFile);
    kind->lightDesc = BtlScene_GetCommonEntry(0x39);
    kind->lightColor = BtlScene_GetCommonEntry(0x3A);
    kind = &files->kind[1];
    kind->jet.texFile = BtlScene_GetCommonEntry(0x47);
    TexSet_Read8(&kind->jet.tex, kind->jet.texFile);
    kind->jetDesc = (JetDesc *)BtlScene_GetCommonEntry(0x48);
    kind->jetColor = (JetColor *)BtlScene_GetCommonEntry(0x49);
    kind->ring.texFile = BtlScene_GetCommonEntry(0x44);
    TexSet_Read16(&kind->ring.tex, kind->ring.texFile);
    kind->ringDesc = (RingDesc *)BtlScene_GetCommonEntry(0x45);
    kind->ringColor = (RingColor *)BtlScene_GetCommonEntry(0x46);
    set->files.kind[1].model[0].texFile = BtlScene_GetCommonEntry(0x4A);
    TexSet_Read((TexSet *)&set->files.kind[1].model[0].tex, set->files.kind[1].model[0].texFile);
    set->files.kind[1].modelFile[0] = BtlScene_GetCommonEntry(0x4B);
    set->files.kind[1].model[1].texFile = BtlScene_GetCommonEntry(0x4C);
    TexSet_Read((TexSet *)&set->files.kind[1].model[1].tex, set->files.kind[1].model[1].texFile);
    set->files.kind[1].modelFile[1] = BtlScene_GetCommonEntry(0x4D);
    kind->light.texFile = BtlScene_GetCommonEntry(0x41);
    TexSet_Read16(&kind->light.tex, kind->light.texFile);
    kind->lightDesc = BtlScene_GetCommonEntry(0x42);
    kind->lightColor = BtlScene_GetCommonEntry(0x43);
    gPowerFxGroup = EftTask_MakeGroup(task, gPowerFx->charNum * 4, sizeof(PowerFxWork));
}

void PowerFxSet_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gPowerFx);
    gPowerFx = NULL;
}

void PowerFxSet_Update(EftTask *task) {
    PowerFiles *files = &gPowerFx->files;
    PowerKind *kind;
    s32 i;

    kind = &files->kind[0];
    kind->jet.tex.isSent = 0;
    kind->ring.tex.isSent = 0;
    kind = &files->kind[1];
    kind->jet.tex.isSent = 0;
    kind->ring.tex.isSent = 0;
    kind->light.tex.isSent = 0;
    if (BtlScene_IsWholeScreen()) {
        return;
    }
    if (gBattle->flags & BATTLE_FLAG_100) {
        return;
    }
    for (i = 0; i < gPowerFx->charNum; i++) {
        if (Side_IsChargingKi(i) == 1 && !gPowerFx->isOn[i]) {
            PowerParam param;

            param.side = i;
            if (PowerFx_Create(&param)) {
                gPowerFx->isOn[i] = 1;
            }
        }
    }
}

s32 PowerFx_Create(PowerParam *param) {
    PowerParam p = *param;

    if (gPowerFx->isOn[p.side]) {
        return 0;
    }
    return EftTask_Add(gPowerFxGroup, &gPowerFxClass, &p) != NULL;
}

void PowerFx_BeginScene(void) {
    if (BtlScene_IsWholeScreen() && gPowerFx != NULL) {
        gPowerFx->scene.v.isOn = 1;
    }
}

void PowerFx_EndScene(void) {
    if (BtlScene_IsWholeScreen() && gPowerFx != NULL) {
        gPowerFx->scene.v.isOn = 0;
    }
}

void PowerFx_BurstScene(void) {
    if (BtlScene_IsWholeScreen() && gPowerFx != NULL) {
        gPowerFx->scene.v.isBurst = 1;
        PowerFx_EndScene();
    }
}

s32 PowerFx_StartScene(s32 side) {
    PowerParam param;

    if (gPowerFx == NULL) {
        return 0;
    }
    param.side = side;
    if (EftTask_Add(gPowerFxGroup, &gPowerFxClass, &param) == NULL) {
        return 0;
    }
    PowerFx_BeginScene();
    return 1;
}
