#include "common.h"
#include "battle/battle_scene.h"
#include "battle/eft_task.h"
#include "battle/shot_fx.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/*
 * What bursts out at a fighter: a model that grows and up to three rings, all by the fighter's size. There are 19
 * kinds, each with its files; and a single ring where an effect hits a guard (guess).
 */

#define BURST_NUM 20
#define KIND_NUM 19
#define RING_NUM 3
#define FILE_NONE (-1)

#define FILE_GUARD_DESC 0x23
#define FILE_GUARD_TEX 0x24
#define FILE_GUARD_COLOR 0x25
#define FILE_DATA 0x52

#define CHARA_SIZE 19.35f /* of a usual fighter (guess) */

#define KIND_GUARD 14
#define KIND_TILTED 15 /* guess: turned up by 50 degrees */
#define KIND_16 16

#define MODE_KIND 0
#define MODE_GUARD 1

/* CharaBurst.flags */
#define BURST_ON 1
#define BURST_ENDS 4
#define BURST_GUARD 8
#define BURST_10 0x10

/* What the kinds look like, from a file. */
typedef struct {
    u8 texIdx[KIND_NUM][RING_NUM];
    u8 unk39[KIND_NUM];
    f32 size[KIND_NUM][RING_NUM]; /* 0x4C */
    f32 unk130[KIND_NUM];
    f32 modelScale[KIND_NUM]; /* 0x17C */
    f32 guardSize;            /* 0x1C8 */
    f32 guardModelScale;
    f32 rate[KIND_NUM][RING_NUM]; /* 0x1D0 */
    f32 guardRate;                /* 0x2B4 */
    f32 unk2B8[KIND_NUM];
    u8 isTurned[KIND_NUM][RING_NUM]; /* 0x304 */
    u8 unk33D[KIND_NUM];
    u8 isGuardTurned; /* 0x350 */
} BurstData;          /* 0x354 */

#define OLD_KIND_NUM 23

/* An older form of it, with four kinds more. */
typedef struct {
    u8 texIdx[OLD_KIND_NUM][RING_NUM];
    u8 unk45[OLD_KIND_NUM];
    f32 size[OLD_KIND_NUM][RING_NUM]; /* 0x5C */
    f32 unk170[OLD_KIND_NUM];
    f32 modelScale[OLD_KIND_NUM]; /* 0x1CC */
    f32 guardSize;                /* 0x228 */
    f32 guardModelScale;
    f32 rate[OLD_KIND_NUM][RING_NUM]; /* 0x230 */
    f32 guardRate;                    /* 0x344 */
    f32 unk348[OLD_KIND_NUM];
    u8 isTurned[OLD_KIND_NUM][RING_NUM]; /* 0x3A4 */
    u8 unk3E9[OLD_KIND_NUM];
    u8 isGuardTurned; /* 0x400 */
} OldBurstData;       /* 0x404 */

typedef struct {
    u8 unk0[0x164];
} RingDesc;

typedef struct {
    u8 unk0[0x50];
} RingColor;

typedef struct {
    TexEntry entry[16];
    s32 num;
    s32 isSent;
} RingTex; /* 0x108 */

typedef struct {
    TexSet modelTex;
    void *modelTexFile; /* 0x208 */
    void *model[KIND_NUM];
    RingTex ringTex;             /* 0x258 */
    void *ringTexFile;           /* 0x360 */
    RingDesc *desc[KIND_NUM];    /* 0x364 */
    RingColor *color[KIND_NUM];  /* 0x3B0 */
} BurstFiles;                    /* 0x400 */

typedef struct {
    RingColor *guardColor;
    RingDesc *guardDesc;
    RingTex guardTex; /* 0x8 */
    u8 unk110[0x230];
    BurstFiles files; /* 0x340 */
    BurstData *data;  /* 0x740 */
    s32 unk744;
    f32 scale; /* 0x748 */
    EftGroup *group;
} CharaBurstSet; /* 0x750 */

typedef struct {
    VuVec pos;
    VuVec dir; /* 0x10 */
    s32 side;  /* 0x20 */
    s32 colorIdx;
    s32 kind; /* 0x28 */
    s32 mode;
} BurstParam; /* 0x30 */

typedef struct {
    EftTask *ring[RING_NUM];
    RingTex *ringTex; /* 0xC */
    RingDesc *desc;   /* 0x10 */
    RingColor *color;
    s32 model; /* 0x18 */
    void *modelFile;
    TexSet *modelTex;       /* 0x20 */
    VuVec pos;              /* 0x30 */
    VuVec dir;              /* 0x40 */
    f32 size[RING_NUM];     /* 0x50 */
    f32 rate[RING_NUM];     /* 0x5C */
    s32 ringNum;            /* 0x68 */
    u8 isTurned[RING_NUM];  /* 0x6C */
    u8 texIdx[RING_NUM];    /* 0x6F */
    f32 modelScale;         /* 0x74 */
    s32 kind;
    s32 mode; /* 0x7C */
    s32 side; /* 0x80 */
    s32 colorIdx;
    u16 flags; /* 0x88 */
} CharaBurst;  /* 0x90 */

typedef struct {
    f32 rate;
    f32 size;
    VuVec pos; /* 0x10 */
    VuVec dir;
    s32 texIdx; /* 0x30 */
    RingTex *tex;
    RingDesc *desc;
    RingColor *color;
    s32 side; /* 0x40 */
} RingParam;  /* 0x50 */

void *func_001EBEB8(s32 heap, s32 size);
void func_001EBF50(s32 heap, void *ptr);
s32 func_001EBFD8(void);
void func_001F3FD8(RingTex *tex, void *file);
EftTask *func_001BC440(RingParam *param);
s32 func_001BC4B8(EftTask *task);
s32 func_001BC558(EftTask *task);
s32 func_001BC918(EftTask *task, RingTex *tex, s32 texIdx, s32 colorIdx);
s32 func_001BC970(EftTask *task);
s32 func_001BCA90(EftTask *task, s32 kind);
void func_001E7070(s32 *model);
void func_001E7078(s32 *model);
void func_001E70B0(s32 *model, void *file, f32 scale, s32 arg2, s32 arg3, s32 type, f32 *pos, TexSet *tex, s32 side);
s32 func_001E7178(s32 *model);
void func_001E71D8(s32 *model, s32 time);
f32 func_00207EE8(s32 side); /* the fighter's size (guess) */
void func_002088F0(s32 side, f32 *angles);
void func_003129D8(VuMtx out, VuMtx in, f32 *angles);

void CharaBurstSet_Update(EftTask *task);
void CharaBurstSet_Init(EftTask *task, void *param);
void CharaBurstSet_Term(EftTask *task);
void CharaBurst_Update(EftTask *task);
void CharaBurst_Init(EftTask *task, void *param);
void CharaBurst_Term(EftTask *task);
void CharaBurst_PostUpdate(EftTask *task);
void CharaBurst_Reset(EftTask *task);
void CharaBurst_InitModel(CharaBurst *burst);
void CharaBurst_AddModel(CharaBurst *burst);
void CharaBurst_EndModel(CharaBurst *burst);
s32 CharaBurst_MoveModel(CharaBurst *burst);
void CharaBurst_InitRings(CharaBurst *burst);
s32 CharaBurst_AddRings(CharaBurst *burst);
void CharaBurst_EndRings(CharaBurst *burst);
s32 CharaBurst_MoveRings(CharaBurst *burst);

EftClass gCharaBurstSetClass = { CharaBurstSet_Update, CharaBurstSet_Init, CharaBurstSet_Term };
EftClass gCharaBurstClass = {
    CharaBurst_Update, CharaBurst_Init, CharaBurst_Term, CharaBurst_PostUpdate, CharaBurst_Reset,
};

s32 gCharaBurstModelFile[KIND_NUM] = {
    0x16, 0x10, 0x12, 0x17, 0x1A, 0x1B, 0x19, 0x18, 0x10E, 0xD, 0x13, 0x15, 0xE, 0x11, FILE_NONE, 0x63, 0x61, 0x62, 0x120,
};
s32 gCharaBurstDescFile[KIND_NUM] = {
    0x84, 0x7B, 0x7F, 0x85, 0x88, 0x89, 0x87, 0x86, 0x78, 0x8B, 0x81, 0x82, 0x8C, 0x7C, FILE_NONE, 0x7A, 0x7D, 0x79, 0x11F,
};
s32 gCharaBurstColorFile[KIND_NUM] = {
    0x71, 0x68, 0x6C, 0x72, 0x75, 0x76, 0x74, 0x73, 0x65, 0x8D, 0x6E, 0x6F, 0x8E, 0x69, FILE_NONE, 0x67, 0x6A, 0x66, 0x11E,
};

s32 gCharaBurstModelTexFile = 0xB;
s32 gCharaBurstRingTexFile = 0x8A;
CharaBurstSet *gCharaBurst = NULL;

void CharaBurstSet_Init(EftTask *task, void *param) {
    CharaBurstSet *set;
    BurstFiles *files;
    s32 i;

    gCharaBurst = func_001EBEB8(func_001EBFD8(), sizeof(CharaBurstSet));
    memset(gCharaBurst, 0, sizeof(CharaBurstSet));
    gCharaBurst->scale = 1.0f;
    set = gCharaBurst;
    files = &set->files;
    for (i = 0; i < KIND_NUM; i++) {
        s32 desc = gCharaBurstDescFile[i];
        s32 color = gCharaBurstColorFile[i];

        if (desc >= 0) {
            files->desc[i] = (RingDesc *)BtlScene_GetCommonEntry(desc);
        } else {
            files->desc[i] = NULL;
        }
        if (color >= 0) {
            files->color[i] = (RingColor *)BtlScene_GetCommonEntry(color);
        } else {
            files->color[i] = NULL;
        }
    }
    if (gCharaBurstRingTexFile >= 0) {
        files->ringTexFile = BtlScene_GetCommonEntry(gCharaBurstRingTexFile);
        func_001F3FD8(&files->ringTex, files->ringTexFile);
    }
    {
        void **file = &files->modelTexFile;

    if (gCharaBurstModelTexFile >= 0) {
        *file = BtlScene_GetCommonEntry(gCharaBurstModelTexFile);
        func_001F3DC8(&files->modelTex, *file);
    } else {
        *file = NULL;
    }
    }
    for (i = 0; i < KIND_NUM; i++) {
        s32 model = gCharaBurstModelFile[i];

        if (model >= 0) {
            files->model[i] = BtlScene_GetCommonEntry(model);
        } else {
            files->model[i] = NULL;
        }
    }
    gCharaBurst->data = (BurstData *)BtlScene_GetCommonEntry(FILE_DATA);
    set->guardColor = (RingColor *)BtlScene_GetCommonEntry(FILE_GUARD_COLOR);
    set->guardDesc = (RingDesc *)BtlScene_GetCommonEntry(FILE_GUARD_DESC);
    func_001F3FD8(&set->guardTex, BtlScene_GetCommonEntry(FILE_GUARD_TEX));
    gCharaBurst->group = func_001F3048(task, BURST_NUM, sizeof(CharaBurst));
}

void CharaBurstSet_Update(EftTask *task) {
    CharaBurstSet *set = gCharaBurst;
    BurstFiles *files = &set->files;
    s32 i;

    i = KIND_NUM - 1;
loop: /* over nothing */
    i--;
    if (i >= 0) {
        goto loop;
    }
    files->ringTex.isSent = 0;
    set->guardTex.isSent = 0;
}

void CharaBurstSet_Term(EftTask *task) {
    func_001EBF50(func_001EBFD8(), gCharaBurst);
    gCharaBurst = NULL;
}

void CharaBurst_Init(EftTask *task, void *arg) {
    BurstParam *param = arg;
    CharaBurst *burst = task->work;
    CharaBurstSet *set;
    BurstFiles *files;
    BurstData *data;
    f32 scale;

    memset(burst, 0, sizeof(CharaBurst));
    scale = func_00207EE8(param->side) / CHARA_SIZE;
    set = gCharaBurst;
    files = &set->files;
    data = set->data;
    switch (param->mode) {
    case MODE_KIND:
        burst->modelFile = files->model[param->kind];
        burst->modelTex = &files->modelTex;
        burst->modelScale = data->modelScale[param->kind] * scale * gCharaBurst->scale;
        burst->ringTex = &files->ringTex;
        burst->color = files->color[param->kind];
        burst->desc = files->desc[param->kind];
        burst->size[0] = data->size[param->kind][0] * scale * gCharaBurst->scale;
        burst->size[1] = data->size[param->kind][1] * scale * gCharaBurst->scale;
        burst->size[2] = data->size[param->kind][2] * scale * gCharaBurst->scale;
        burst->texIdx[0] = data->texIdx[param->kind][0];
        burst->texIdx[1] = data->texIdx[param->kind][1];
        burst->texIdx[2] = data->texIdx[param->kind][2];
        burst->isTurned[0] = data->isTurned[param->kind][0];
        burst->isTurned[1] = data->isTurned[param->kind][1];
        burst->isTurned[2] = data->isTurned[param->kind][2];
        burst->rate[0] = data->rate[param->kind][0];
        burst->rate[1] = data->rate[param->kind][1];
        burst->rate[2] = data->rate[param->kind][2];
        burst->ringNum = RING_NUM;
        if (param->kind == KIND_16) {
            burst->flags |= BURST_10;
        }
        break;
    case MODE_GUARD:
        burst->modelFile = NULL;
        burst->modelTex = NULL;
        burst->modelScale = data->guardModelScale * scale;
        burst->ringTex = &set->guardTex;
        burst->color = &set->guardColor[param->colorIdx];
        burst->desc = set->guardDesc;
        burst->size[0] = data->guardSize * scale;
        burst->isTurned[0] = data->isGuardTurned;
        burst->texIdx[0] = 0;
        burst->rate[0] = data->guardRate;
        burst->ringNum = 1;
        burst->flags |= BURST_GUARD;
        break;
    }
    burst->kind = param->kind;
    burst->colorIdx = param->colorIdx;
    burst->side = param->side;
    burst->mode = param->mode;
    burst->flags |= BURST_ON;
    Vec4_Copy(burst->pos, param->pos);
    Vec4_Copy(burst->dir, param->dir);
    CharaBurst_InitModel(burst);
    CharaBurst_InitRings(burst);
}

void CharaBurst_Update(EftTask *task) {
    CharaBurst *burst = task->work;

    if (task->state == 0) {
        CharaBurst_AddModel(burst);
        CharaBurst_AddRings(burst);
        task->state = 1;
    }
    if (!CharaBurst_MoveModel(burst)) {
        func_001E7078(&burst->model);
    }
    CharaBurst_MoveRings(burst);
    if (burst->flags == BURST_ENDS) {
        do {
            func_001F3638(task);
        } while (0);
    }
}

void CharaBurst_PostUpdate(EftTask *task) {
    CharaBurst *burst = task->work;

    if (task->state == 1) {
        if (!CharaBurst_MoveModel(burst) && !CharaBurst_MoveRings(burst)) {
            burst->flags = BURST_ENDS;
        }
    }
}

void CharaBurst_Reset(EftTask *task) {
    CharaBurst *burst = task->work;

    CharaBurst_EndModel(burst);
    CharaBurst_EndRings(burst);
    func_001F3638(task);
}

void CharaBurst_Term(EftTask *task) {
}

void CharaBurst_InitModel(CharaBurst *burst) {
    if (burst->modelFile != NULL && burst->modelTex != NULL) {
        func_001E7070(&burst->model);
    }
}

void CharaBurst_AddModel(CharaBurst *burst) {
    if (burst->modelFile == NULL || burst->modelTex == NULL) {
        return;
    }
    if (!(burst->flags & BURST_10)) {
        func_001E70B0(&burst->model, burst->modelFile, burst->modelScale, 0, 0, 0, burst->pos, burst->modelTex, burst->side);
    } else {
        func_001E70B0(&burst->model, burst->modelFile, burst->modelScale, 0, 0, 1, burst->pos, burst->modelTex, burst->side);
    }
}

void CharaBurst_EndModel(CharaBurst *burst) {
    func_001E71D8(&burst->model, 0);
}

s32 CharaBurst_MoveModel(CharaBurst *burst) {
    if (burst->modelFile == NULL) {
        return 0;
    }
    if (burst->modelTex == NULL) {
        return 0;
    }
    {
        s32 isAlive = 0;

        isAlive |= func_001E7178(&burst->model);
        return isAlive;
    }
}

void CharaBurst_InitRings(CharaBurst *burst) {
    burst->ring[0] = NULL;
    burst->ring[1] = NULL;
    burst->ring[2] = NULL;
}

#ifdef NON_MATCHING
/* Only registers around the clearing of `param`; LimbFx_AddRings and others match with the same code. */
s32 CharaBurst_AddRings(CharaBurst *burst) {
    s32 i;

    if (burst->desc == NULL) {
        return 0;
    }
    if (burst->color == NULL) {
        return 0;
    }
    if (burst->ringTex == NULL) {
        return 0;
    }
    if (burst->ringTex->num == 0) {
        return 0;
    }
    for (i = 0; i < burst->ringNum; i++) {
        RingParam param;

        param = (RingParam){ burst->rate[i], burst->size[i], { 0.0f }, { 0.0f }, burst->texIdx[i], burst->ringTex,
                             &burst->desc[i], &burst->color[i], burst->side };
        Vec4_Copy(param.pos, burst->pos);
        Vec4_Copy(param.dir, burst->dir);
        if (burst->isTurned[i]) {
            Vec3_Scale(param.dir, param.dir, -1.0f);
        }
        burst->ring[i] = func_001BC440(&param);
        if (burst->flags & BURST_GUARD) {
            func_001BC918(burst->ring[i], burst->ringTex, burst->texIdx[i], burst->colorIdx);
        }
        if (burst->flags & BURST_10) {
            func_001BC970(burst->ring[i]);
        }
        func_001BCA90(burst->ring[i], 2);
    }
    return 1;
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/chara_burst", CharaBurst_AddRings);
#endif

void CharaBurst_EndRings(CharaBurst *burst) {
    s32 i;

    if (burst->desc == NULL || burst->color == NULL || burst->ringTex == NULL || burst->ringTex->num == 0) {
        return;
    }
    for (i = 0; i < burst->ringNum; i++) {
        func_001BC4B8(burst->ring[i]);
    }
}

s32 CharaBurst_MoveRings(CharaBurst *burst) {
    s32 isAlive = 0;
    s32 i;

    if (burst->desc == NULL) {
        return 0;
    }
    if (burst->color == NULL) {
        return 0;
    }
    if (burst->ringTex == NULL) {
        return 0;
    }
    if (burst->ringTex->num == 0) {
        return 0;
    }
    for (i = 0; i < burst->ringNum; i++) {
        if (func_001BC558(burst->ring[i])) {
            isAlive = 1;
        } else {
            burst->ring[i] = NULL;
        }
    }
    return isAlive;
}

#ifdef NON_MATCHING
/* The original has the 0 and the angle in registers earlier. */
EftTask *CharaBurst_Start(u8 kind, f32 *pos, s32 side) {
    BurstParam param;
    VuVec angles;
    VuMtx mtx;
    f32 angle;

    memset(&param, 0, sizeof(BurstParam));
    if (gCharaBurst == NULL) {
        return NULL;
    }
    param.pos[0] = pos[0];
    param.pos[1] = pos[1];
    param.pos[2] = pos[2];
    param.pos[3] = pos[3];
    param.dir[0] = param.dir[1] = angle = 0.0f;
    param.dir[2] = 1.0f;
    param.dir[3] = 1.0f;
    param.side = side;
    param.kind = kind;
    param.mode = MODE_KIND;
    angle = 0.87266463f;
    if (kind == KIND_TILTED) {
        param.dir[1] = -sinf(angle);
        param.dir[2] = cosf(angle);
    }
    memset(angles, 0, sizeof(VuVec));
    func_002088F0(side, angles);
    sceVu0UnitMatrix(mtx);
    func_003129D8(mtx, mtx, angles);
    sceVu0ApplyMatrix(param.dir, mtx, param.dir);
    return func_001F3398(gCharaBurst->group, &gCharaBurstClass, &param);
}
#else
__asm__(".section .lit4\n"
        ".globl D_00384E88\nD_00384E88: .word 0x3F5F66F1\n"
        ".section .text");
INCLUDE_ASM("asm/nonmatchings/battle/chara_burst", CharaBurst_Start);
#endif

/* `to`, `from`: where the effect is and where it was before. */
s32 CharaBurst_StartGuard(f32 *pos, s32 side, s32 colorIdx, f32 scale, f32 *to, f32 *from) {
    BurstParam param;

    memset(&param, 0, sizeof(BurstParam));
    if (gCharaBurst == NULL) {
        return 0;
    }
    param.pos[0] = pos[0];
    param.pos[1] = pos[1];
    param.pos[2] = pos[2];
    param.pos[3] = pos[3];
    param.kind = KIND_GUARD;
    param.side = side;
    param.mode = MODE_GUARD;
    param.colorIdx = colorIdx;
    sceVu0SubVector(param.dir, to, from);
    sceVu0Normalize(param.dir, param.dir);
    func_001F3398(gCharaBurst->group, &gCharaBurstClass, &param);
    return 1;
}

CharaBurstSet *CharaBurst_GetSet(void) {
    return gCharaBurst;
}

void CharaBurst_Nop(void) {
}

f32 CharaBurst_GetScale(void) {
    return gCharaBurst->scale;
}

/* Brings the data into the present form, meant to leave out the kinds that are gone; but it takes the first 19. */
void CharaBurst_Convert(BurstData *out, OldBurstData *in) {
    s32 gone[4] = { 3, 11, 18, 20 };
    s32 num = 0;
    s32 i;
    s32 j;

    memset(out, 0, sizeof(BurstData));
    out->guardModelScale = in->guardModelScale;
    out->guardSize = in->guardSize;
    out->isGuardTurned = in->isGuardTurned;
    out->guardRate = in->guardRate;
    for (i = 0; i < OLD_KIND_NUM; i++) {
        if (i == gone[0] || i == gone[1] || i == gone[2] || i == gone[3]) {
            continue;
        }
        for (j = 0; j < RING_NUM; j++) {
            out->texIdx[num][j] = in->texIdx[num][j];
            out->size[num][j] = in->size[num][j];
            out->rate[num][j] = in->rate[num][j];
            out->isTurned[num][j] = in->isTurned[num][j];
        }
        out->unk39[num] = in->unk45[num];
        out->unk130[num] = in->unk170[num];
        out->modelScale[num] = in->modelScale[num];
        out->unk2B8[num] = in->unk348[num];
        out->unk33D[num] = in->unk3E9[num];
        num++;
    }
}
