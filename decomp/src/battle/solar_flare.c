#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/eft_ray.h"
#include "battle/eft_task.h"
#include "battle/shot_fx.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/*
 * The solar flare (guess: it blinds): the picture turns white and stays so while a light with a ring and rays grows
 * halfway between the camera and the fighter. In a scene that fills the whole screen the light stays at the fighter,
 * and the picture does not turn white.
 */

#define MODEL_NUM 2
#define FRAME_NUM 8

#define FILE_MODEL_TEX 0x101
#define FILE_MODEL 0x102
#define FILE_RING_TEX 0x55
#define FILE_RING_DESC 0x56
#define FILE_RING_COLOR 0x57
#define FILE_RAY_TABLE 0x11B
#define FILE_RAY_TEX 0x11C
#define FILE_STAR_TEX 0xB6

#define NODE_FACE 0x36 /* guess */

/* SolarFlare.flags */
#define FLARE_ON 1
#define FLARE_AT_TARGET 2
#define FLARE_RING 4
#define FLARE_RAYS 8
#define FLARE_WHITE 0x10
#define FLARE_ENDS 0x20

#define BIT_FLARE 0x1000 /* of the fighter: the flare begins (guess) */

typedef struct {
    s32 side;
} SolarFlareParam;

typedef struct {
    s32 side;
    VuVec pos;  /* 0x10 */
    f32 unk20;  /* 90: never read */
    f32 scale;  /* 0x24 */
    s32 flags;
    s32 model[MODEL_NUM]; /* 0x2C */
    EftTask *ring;        /* 0x34 */
    EftTask *rays;
    EftTask *white; /* 0x3C */
    s16 frame;      /* 0x40 */
    s16 modelCount;
    s32 time;
    s32 target; /* 0x48 */
} SolarFlare; /* 0x50 */

typedef struct {
    u8 unk0[0x164];
} RingDesc;

typedef struct {
    u8 unk0[0x50];
} RingColor;

typedef struct {
    void *modelTexFile;
    FxTexC modelTex; /* 0x8 */
    void *model;     /* 0x218 */
    s32 unk21C;
    void *ringTexFile; /* 0x220 */
    FxTexD ringTex;       /* 0x228 */
    RingDesc *ringDesc;   /* 0x338 */
    RingColor *ringColor;
    void *rayTexFile;   /* 0x340 */
    FxTexA rayTex;      /* 0x348 */
    RayTable *rayTable; /* 0x398 */
} SolarFlareFiles; /* 0x3A0 */

typedef struct {
    EftGroup *group;
    SolarFlareFiles files; /* 0x8 */
    TexSet star;           /* 0x3A8 */
    EftTask *task;         /* 0x5B0 */
} SolarFlareSet; /* 0x5B8 */

typedef struct {
    f32 rate;
    f32 size;
    VuVec pos; /* 0x10 */
    VuVec dir;
    s32 unk30;
    void *tex;
    void *desc;
    void *color;
    s32 side; /* 0x40 */
} RingParam; /* 0x50: as `Fx4Param` in shot_fx.c */

typedef struct {
    f32 color[4];
    f32 timeIn;
    f32 timeHold;
    f32 timeOut;
    f32 unk1C;
} __attribute__((aligned(16))) FlashParam; /* 0x20 */

extern VuMtx *D_00387A34; /* the camera: from the world to the view */

s32 EftHeap_GetCur(void);
void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
void TexSet_Read16(FxTexD *tex, void *file);
void func_001F3E78(FxTexA *tex, void *file);
EftTask *Swarm_Create(RingParam *param);
s32 Swarm_Stop(EftTask *task);
s32 Swarm_SetRest(EftTask *task, f32 time);
s32 Swarm_SetKind(EftTask *task, s32 kind);
void PicRef_Init(s32 *model);
void PicRef_Free(s32 *model);
void PicRef_Create(s32 *model, void *file, f32 scale, s32 arg2, s32 arg3, s32 type, f32 *pos, FxTexC *tex, s32 side);
s32 PicRef_Update(s32 *model);
void PicRef_SetRest(s32 *model, s32 time);
void PicRef_SetStopKind(s32 *model, s32 isOn);
/* A picture that faces the camera. */
void Prim_DrawFacing(s32 r, s32 g, s32 b, s32 a, f32 x, f32 y, f32 z, s32 width, s32 height, f32 u0, f32 v0, f32 u1,
                   f32 v1, s32 arg13, u32 scale, s32 arg15, f32 angle, s32 layer, TexEntry *tex);
void Side_GetNodePos(s32 side, f32 *pos, s32 node);
s32 func_0020A218(s32 side, u64 mask);
s32 func_0020B498(s32 side); /* the target (guess) */
void func_002822C8(s32 arg0, s32 arg1, f32 arg2);
EftTask *ScreenFlash_Add(FlashParam *param);
s32 ScreenFlash_GetPhase(EftTask *task);
void ScreenFlash_SetPaused(EftTask *task, u8 isPaused);

void SolarFlareSet_Update(EftTask *task);
void SolarFlareSet_Init(EftTask *task, void *param);
void SolarFlareSet_Term(EftTask *task);
void SolarFlare_Update(EftTask *task);
void SolarFlare_Init(EftTask *task, void *param);
void SolarFlare_Term(EftTask *task);
void SolarFlare_PostUpdate(EftTask *task);
void SolarFlare_Reset(EftTask *task);
void SolarFlare_Draw(EftTask *task);
void SolarFlare_AddModel(EftTask *task, s32 idx, f32 scale);
void SolarFlare_UpdateFight(EftTask *task);
void SolarFlare_UpdateScene(EftTask *task);

EftClass gSolarFlareSetClass = { SolarFlareSet_Update, SolarFlareSet_Init, SolarFlareSet_Term };
EftClass gSolarFlareClass = {
    SolarFlare_Update, SolarFlare_Init, SolarFlare_Term, SolarFlare_PostUpdate, SolarFlare_Reset, SolarFlare_Draw,
};

SolarFlareSet *gSolarFlareSet = NULL;

void SolarFlare_Init(EftTask *task, void *param) {
    SolarFlare *flare = task->work;
    VuVec right = { 0.0f, 0.0f, 0.0f, 1.0f };
    VuVec left = { 0.0f, 0.0f, 0.0f, 1.0f };
    VuVec mid = { 0.0f, 0.0f, 0.0f, 1.0f };
    s32 i;

    memset(flare, 0, sizeof(SolarFlare));
    flare->side = ((SolarFlareParam *)param)->side;
    flare->unk20 = 90.0f;
    flare->scale = 1.0f;
    Side_GetNodePos(flare->side, left, 0x17);
    Side_GetNodePos(flare->side, right, 0x25);
    Vec3_Add(mid, left, right);
    Vec3_Scale(mid, mid, 0.5f);
    Vec4_Copy(flare->pos, mid);
    flare->pos[3] = 1.0f;
    for (i = 0; i < MODEL_NUM; i++) {
        PicRef_Init(&flare->model[i]);
    }
    EftRayBundle_Clear(&flare->rays);
}

void SolarFlare_Term(EftTask *task) {
    SolarFlare *flare = task->work;
    s32 i;

    for (i = 0; i < MODEL_NUM; i++) {
        PicRef_SetRest(&flare->model[i], 0);
    }
    for (i = 0; i < MODEL_NUM; i++) {
        PicRef_Free(&flare->model[i]);
    }
    Swarm_SetRest(flare->ring, 1.0f);
    Swarm_Stop(flare->ring);
    flare->ring = NULL;
    EftRayBundle_End(&flare->rays);
    ScreenFlash_SetPaused(flare->white, 0);
}

void SolarFlare_Update(EftTask *task) {
    SolarFlare *flare = task->work;

    if (BtlScene_IsWholeScreen()) {
        SolarFlare_UpdateScene(task);
    } else {
        SolarFlare_UpdateFight(task);
    }
    if (flare->flags & FLARE_ENDS) {
        EftTask_End(task);
    }
}

void SolarFlare_Reset(EftTask *task) {
    EftTask_End(task);
}

void SolarFlare_PostUpdate(EftTask *task) {
}

/* The light: the same picture twice, a large faint one and a smaller one. */
void SolarFlare_Draw(EftTask *task) {
    SolarFlare *flare = task->work;
    f32 uv[4];

    if (flare->flags & FLARE_RAYS) {
        uv[0] = flare->frame % 4 * 0.25f;
        uv[1] = flare->frame / 4 * 0.5f;
        uv[2] = uv[0] + 0.25f;
        uv[3] = uv[1] + 0.5f;
        Prim_DrawFacing(0x80, 0x80, 0x80, 0x60, flare->pos[0], flare->pos[1], flare->pos[2], 0x10, 0x10, uv[0], uv[1], uv[2], uv[3], 0, flare->scale * 4096.0f, 0, 0.0f, 1, gSolarFlareSet->star.entry);
        Prim_DrawFacing(0x80, 0x80, 0x80, 0x20, flare->pos[0], flare->pos[1], flare->pos[2], 0x40, 0x40, uv[0], uv[1], uv[2], uv[3], 0, flare->scale * 4096.0f, 0, 0.0f, 1, gSolarFlareSet->star.entry);
    }
}

void SolarFlareSet_Init(EftTask *task, void *param) {
    SolarFlareFiles *files;

    gSolarFlareSet = EftHeap_Alloc(EftHeap_GetCur(), sizeof(SolarFlareSet));
    memset(gSolarFlareSet, 0, sizeof(SolarFlareSet));
    files = &gSolarFlareSet->files;
    files->modelTexFile = BtlScene_GetCommonEntry(FILE_MODEL_TEX);
    TexSet_Read((TexSet *)&files->modelTex, files->modelTexFile);
    files->model = BtlScene_GetCommonEntry(FILE_MODEL);
    files->ringTexFile = BtlScene_GetCommonEntry(FILE_RING_TEX);
    TexSet_Read16(&files->ringTex, files->ringTexFile);
    files->ringDesc = (RingDesc *)BtlScene_GetCommonEntry(FILE_RING_DESC);
    files->ringColor = (RingColor *)BtlScene_GetCommonEntry(FILE_RING_COLOR);
    files->rayTexFile = BtlScene_GetCommonEntry(FILE_RAY_TEX);
    func_001F3E78(&files->rayTex, files->rayTexFile);
    files->rayTable = (RayTable *)BtlScene_GetCommonEntry(FILE_RAY_TABLE);
    TexSet_Read(&gSolarFlareSet->star, BtlScene_GetCommonEntry(FILE_STAR_TEX));
    gSolarFlareSet->group = EftTask_MakeGroup(task, 1, sizeof(SolarFlare));
}

void SolarFlareSet_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gSolarFlareSet);
    gSolarFlareSet = NULL;
}

void SolarFlareSet_Update(EftTask *task) {
    if (gSolarFlareSet != NULL) {
        gSolarFlareSet->files.ringTex.isSent = 0;
        if (task->group->first != NULL) {
            gSolarFlareSet->star.entry[0].tex0 = EftTex_Add(&gSolarFlareSet->star.entry[0], 1, 0);
        }
    }
}

#ifdef NON_MATCHING
/* The load of the model comes two instructions early. */
void SolarFlare_AddModel(EftTask *task, s32 idx, f32 scale) {
    SolarFlareSet *set = gSolarFlareSet;
    SolarFlare *flare = task->work;
    SolarFlareFiles *files = &set->files;
    VuVec pos;

    Vec4_Copy(pos, flare->pos);
    PicRef_Create(&flare->model[idx], files->model, scale, 0, 0, 1, pos, &files->modelTex, flare->side);
    PicRef_SetStopKind(&flare->model[idx], 2);
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/solar_flare", SolarFlare_AddModel);
#endif

void SolarFlare_UpdateFight(EftTask *task) {
    SolarFlare *flare = task->work;
    SolarFlareFiles *files = &gSolarFlareSet->files;
    s32 target;
    s32 i;

    if (BtlScene_IsTimeStopped()) {
        return;
    }
    target = func_0020B498(flare->side);
    if (target != -1) {
        flare->flags &= ~FLARE_AT_TARGET;
        if (func_0020A218(target, BIT_FLARE)) {
            flare->target = target;
            flare->flags |= FLARE_AT_TARGET;
        }
    }
    if (func_0020A218(flare->side, BIT_FLARE) || (flare->flags & FLARE_AT_TARGET)) {
        VuVec pos;
        VuVec mid;
        VuMtx eye;

        if (flare->flags & FLARE_AT_TARGET) {
            Side_GetNodePos(flare->target, pos, NODE_FACE);
        } else {
            Side_GetNodePos(flare->side, pos, NODE_FACE);
        }
        Mtx_InverseRT(eye, *D_00387A34);
        Vec3_Lerp(mid, pos, eye[3], 0.5f);
        Vec4_Copy(flare->pos, mid);
        flare->flags |= FLARE_ON;
    }
    if (flare->flags & FLARE_ON) {
        flare->time++;
        if (!(flare->flags & FLARE_WHITE)) {
            FlashParam param = { { 255.0f, 255.0f, 255.0f, 128.0f }, 1.0f, 0.1f, 1.0f, 0.0f };

            flare->white = ScreenFlash_Add(&param);
            flare->flags |= FLARE_WHITE;
        }
        if (flare->white != NULL && ScreenFlash_GetPhase(flare->white) == 2) {
            ScreenFlash_SetPaused(flare->white, 1);
        }
        if (flare->time == 1 || flare->time == 33) {
            f32 scale = flare->scale;

            if (flare->modelCount == 1) {
                scale = 1.0f;
            }
            /* The two are the wrong way round: both models come into slot 1, the first one with the size 0. */
            SolarFlare_AddModel(task, scale, flare->modelCount);
            flare->modelCount++;
        }
        if (!(flare->flags & FLARE_RING)) {
            RingParam param;
            s32 tex = 1;

            param = (RingParam){ 0.0f, flare->scale * 1.5f, { 0.0f }, { 0.0f }, tex, &files->ringTex, &files->ringDesc[tex],
                                 &files->ringColor[tex], flare->side };
            Vec4_Copy(param.pos, flare->pos);
            Vec4_Set(param.dir, 0.0f, -1.0f, 0.0f, 1.0f);
            flare->ring = Swarm_Create(&param);
            Swarm_SetKind(flare->ring, 2);
            flare->flags |= FLARE_RING;
        }
        if (!(flare->flags & FLARE_RAYS)) {
            RayBundleParam param;

            param = (RayBundleParam){ 2, flare->side, 0, files->rayTable, files->rayTex.entry };
            for (i = 0; i < files->rayTable->num; i++) {
                RayParam *ray = &files->rayTable->ray[i];

                ray->delay = 10;
                ray->color[3] = 0x60;
                ray->width = 2.0f;
            }
            EftRayBundle_Start(&flare->rays, &param);
            EftRayBundle_SetPos(&flare->rays, flare->pos);
            flare->flags |= FLARE_RAYS;
        }
        EftRayBundle_SetSize(&flare->rays, flare->scale);
        for (i = 0; i < MODEL_NUM; i++) {
            PicRef_Update(&flare->model[i]);
        }
        flare->scale += 0.05f;
        flare->frame = (flare->frame + 1) & (FRAME_NUM - 1);
    }
}

void SolarFlare_UpdateScene(EftTask *task) {
    SolarFlare *flare = task->work;
    SolarFlareFiles *files = &gSolarFlareSet->files;
    s32 i;

    if (BtlScene_IsTimeStopped()) {
        return;
    }
    flare->time++;
    if (flare->time == 1 || flare->time == 33) {
        f32 scale = flare->scale;

        if (flare->modelCount == 1) {
            scale = 1.0f;
        }
        /* The two are the wrong way round: both models come into slot 1, the first one with the size 0. */
        SolarFlare_AddModel(task, scale, flare->modelCount);
        flare->modelCount++;
    }
    if (!(flare->flags & FLARE_RING)) {
        RingParam param;
        s32 tex = 1;

        param = (RingParam){ 0.0f, flare->scale * 1.5f, { 0.0f }, { 0.0f }, tex, &files->ringTex, &files->ringDesc[tex],
                             &files->ringColor[tex], flare->side };
        Vec4_Copy(param.pos, flare->pos);
        Vec4_Set(param.dir, 0.0f, -1.0f, 0.0f, 1.0f);
        flare->ring = Swarm_Create(&param);
        Swarm_SetKind(flare->ring, 2);
        flare->flags |= FLARE_RING;
    }
    if (!(flare->flags & FLARE_RAYS)) {
        RayBundleParam param;

        param = (RayBundleParam){ 2, flare->side, 0, files->rayTable, files->rayTex.entry };
        for (i = 0; i < files->rayTable->num; i++) {
            RayParam *ray = &files->rayTable->ray[i];

            ray->delay = 10;
            ray->color[3] = 0x60;
            ray->width = 2.0f;
        }
        EftRayBundle_Start(&flare->rays, &param);
        EftRayBundle_SetPos(&flare->rays, flare->pos);
        flare->flags |= FLARE_RAYS;
    }
    EftRayBundle_SetSize(&flare->rays, flare->scale);
    for (i = 0; i < MODEL_NUM; i++) {
        PicRef_Update(&flare->model[i]);
    }
    flare->scale += 0.05f;
    flare->frame = (flare->frame + 1) & (FRAME_NUM - 1);
}

void SolarFlare_StartScene(s32 side) {
    if (gSolarFlareSet != NULL) {
        SolarFlareParam param;

        param.side = side;
        gSolarFlareSet->task = EftTask_Add(gSolarFlareSet->group, &gSolarFlareClass, &param);
    }
}

void SolarFlare_EndScene(void) {
    if (gSolarFlareSet != NULL) {
        EftTask *task = gSolarFlareSet->task;

        if (task != NULL && task->cls->update == SolarFlare_Update && !(task->flags & 1)) {
            ((SolarFlare *)task->work)->flags |= FLARE_ENDS;
        }
    }
}

void SolarFlare_Start(s32 side) {
    if (gSolarFlareSet != NULL) {
        SolarFlareParam param;

        param.side = side;
        gSolarFlareSet->task = EftTask_Add(gSolarFlareSet->group, &gSolarFlareClass, &param);
    }
}

void SolarFlare_End(void) {
    if (gSolarFlareSet != NULL) {
        EftTask *task = gSolarFlareSet->task;

        if (task != NULL && task->cls->update == SolarFlare_Update && !(task->flags & 1)) {
            ((SolarFlare *)task->work)->flags |= FLARE_ENDS;
            func_002822C8(2, 1, 1.0f);
        }
    }
}
