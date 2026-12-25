#include "common.h"
#include "battle/battle_scene.h"
#include "battle/eft_task.h"
#include "battle/shot_fx.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/*
 * What is seen at the hand of a fighter who prepares an attack (guess): three rings, a light and a glow that follow
 * the hand. It ends when the fighter's state is over, or from outside.
 */

#define CHARGE_MAX 10
#define SIDE_NUM 2
#define RING_NUM 3

#define FILE_SIZES 0xA4
#define FILE_RING_TEX 0xA5
#define FILE_RING_DESC 0xA8
#define FILE_RING_COLOR 0xAB
#define FILE_LIGHT_TEX 0xAE
#define FILE_LIGHT_DESC 0xAF
#define FILE_LIGHT_COLOR 0xB0
#define FILE_GLOW_TEX 0xB1
#define FILE_GLOW_DESC 0xB2
#define FILE_GLOW_COLOR 0xB3

/* ChargeFxWork.flags */
#define CHARGE_ENDS 0x1
#define CHARGE_OVER 0x2

/* The file. */
typedef struct {
    f32 ring[RING_NUM];
    f32 light;
    f32 glow;
} ChargeSizes;

typedef struct {
    u8 unk0[0x50];
} RingColor;

typedef struct {
    u8 unk0[0x40];
} LightColor;

typedef struct {
    u8 unk0[0x10];
} GlowColor;

typedef struct {
    void *texFile;
    FxTexD tex; /* 0x8 */
    void *desc; /* 0x118 */
    void *color;
} ChargeLight; /* 0x120 */

typedef struct {
    ChargeSizes *sizes;
    ShotFxTexD ringTex[RING_NUM]; /* 0x8 */
    void *ringDesc[RING_NUM]; /* 0x350 */
    RingColor *ringColor[RING_NUM];
    ChargeLight light; /* 0x368 */
    ChargeLight glow; /* 0x488 */
    EftTask *task[SIDE_NUM]; /* 0x5A8 */
} ChargeFxFiles; /* 0x5B0 */

typedef struct {
    VuVec unk0;
    s32 side; /* 0x10 */
    s32 node;
    s32 color;
    f32 size;
} ChargeFxParam; /* 0x20 */

typedef struct {
    ChargeFxParam param;
    s32 flags; /* 0x20 */
    s32 color;
    f32 size;
    VuVec pos; /* 0x30 */
    VuVec dir;
    void *ring[RING_NUM]; /* 0x50 */
    void *glow;
    void *light; /* 0x60 */
} ChargeFxWork; /* 0x70 */

typedef struct {
    f32 rate;
    f32 size;
    VuVec pos; /* 0x10 */
    VuVec dir;
    s32 texIdx; /* 0x30 */
    void *tex;
    void *desc;
    RingColor *color;
    s32 side; /* 0x40 */
} RingParam; /* 0x50 */

typedef struct {
    s32 side;
    s32 color;
    f32 rate;
    f32 size;
    VuVec pos; /* 0x10 */
    VuVec dir;
    s32 texIdx; /* 0x30 */
    void *tex;
    void *desc;
    LightColor *colors;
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
    GlowColor *color;
} GlowParam; /* 0x40 */

s32 func_001264F0(s32 side);
void *func_001B3378(LightParam *param);
s32 func_001B33E8(void *task);
s32 func_001B34E0(void *task, f32 *pos);
s32 func_001B3778(void *task, FxTexD *tex, s32 texIdx, s32 color);
s32 func_001B3828(void *task, s32 kind);
void *func_001BC440(RingParam *param);
s32 func_001BC4B8(void *task);
s32 func_001BC598(void *task, f32 *pos);
s32 func_001BC778(void *task, f32 *dir);
s32 func_001BC918(void *task, FxTexD *tex, s32 texIdx, s32 color);
s32 func_001BCA90(void *task, s32 kind);
void *func_001CC978(GlowParam *param);
s32 func_001CC9E8(void *task);
s32 func_001CCAC8(void *task, f32 *pos);
s32 func_001CCB20(void *task, f32 *dir);
s32 func_001CCC68(void *task, FxTexD *tex, s32 texIdx, s32 color);
s32 func_001CCD10(void *task, s32 kind);
s32 func_001EBFD8(void);
void *func_001EBEB8(s32 heap, s32 size);
void func_001EBF50(s32 heap, void *ptr);
void func_001F3FD8(FxTexD *tex, void *file);
void func_00208DE8(s32 side, f32 *pos, s32 node);
s32 func_0020AC48(s32 side); /* still in the state that prepares the attack */

void ChargeFx_Update(EftTask *task);
void ChargeFx_Init(EftTask *task, void *param);
void ChargeFx_Term(EftTask *task);
void ChargeFx_PostUpdate(EftTask *task);
void ChargeFx_Reset(EftTask *task);
void ChargeFx_Draw(EftTask *task);
void ChargeFxSet_Update(EftTask *task);
void ChargeFxSet_Init(EftTask *task, void *param);
void ChargeFxSet_Term(EftTask *task);

EftClass gChargeFxSetClass = { ChargeFxSet_Update, ChargeFxSet_Init, ChargeFxSet_Term };
EftClass gChargeFxClass = {
    ChargeFx_Update, ChargeFx_Init, ChargeFx_Term, ChargeFx_PostUpdate, ChargeFx_Reset, ChargeFx_Draw,
};

ChargeFxFiles *gChargeFx = NULL;
EftGroup *gChargeFxGroup = NULL;

/* Registers in the parameter of a ring. */
#ifdef NON_MATCHING
void ChargeFx_Init(EftTask *task, void *arg) {
    ChargeFxFiles *files = gChargeFx;
    ChargeFxParam *param = arg;
    ChargeFxWork *work = task->work;
    s32 i;

    memset(work, 0, sizeof(ChargeFxWork));
    work->param = *param;
    func_00208DE8(param->side, work->pos, param->node);
    Vec4_Copy(work->dir, (f32 *)&work->param);
    work->size = param->size;
    work->color = work->param.color;
    for (i = 0; i < RING_NUM; i++) {
        RingParam p;

        p = (RingParam){ 0.0f, files->sizes->ring[i], { 0.0f }, { 0.0f }, 0, &files->ringTex[i].tex,
                         files->ringDesc[i], &files->ringColor[i][work->color], param->side };
        Vec4_Copy(p.pos, work->pos);
        Vec4_Copy(p.dir, work->dir);
        work->ring[i] = func_001BC440(&p);
        func_001BC918(work->ring[i], &files->ringTex[i].tex, 0, work->color);
        func_001BCA90(work->ring[i], 2);
    }
    {
        LightParam p;

        p = (LightParam){ work->param.side, work->color, 0.0f, files->sizes->light, { 0.0f }, { 0.0f }, 0,
                          &files->light.tex, files->light.desc, (LightColor *)files->light.color + work->color };
        Vec4_Copy(p.dir, work->pos);
        Vec4_Copy(p.pos, work->dir);
        work->light = func_001B3378(&p);
        func_001B3778(work->light, &files->light.tex, 0, work->color);
        func_001B3828(work->light, 2);
    }
    {
        GlowParam p;

        p = (GlowParam){ work->param.side, 0, 0.0f, files->sizes->glow, { 0.0f }, { 0.0f }, &files->glow.tex,
                         files->glow.desc, (GlowColor *)files->glow.color + work->color };
        Vec4_Copy(p.pos, work->pos);
        Vec4_Copy(p.dir, work->dir);
        work->glow = func_001CC978(&p);
        func_001CCC68(work->glow, &files->glow.tex, 0, work->color);
        func_001CCD10(work->glow, 2);
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/charge_fx", ChargeFx_Init);
#endif

void ChargeFx_Term(EftTask *task) {
    ChargeFxWork *work = task->work;

    gChargeFx->task[work->param.side] = NULL;
}

void ChargeFx_Update(EftTask *task) {
    ChargeFxWork *work = task->work;
    s32 i;

    if (!func_001264F0(work->param.side)) {
        func_00208DE8(work->param.side, work->pos, work->param.node);
        for (i = 0; i < RING_NUM; i++) {
            func_001BC598(work->ring[i], work->pos);
            func_001BC778(work->ring[i], work->dir);
        }
        func_001B34E0(work->light, work->pos);
        func_001CCAC8(work->glow, work->pos);
        func_001CCB20(work->glow, work->dir);
        if (!func_0020AC48(work->param.side)) {
            work->flags |= CHARGE_ENDS;
        }
    }
    if (work->flags & CHARGE_OVER) {
        func_001F3638(task);
        return;
    }
    if (work->flags & CHARGE_ENDS) {
        for (i = 0; i < RING_NUM; i++) {
            func_001BC4B8(work->ring[i]);
            work->ring[i] = NULL;
        }
        func_001B33E8(work->light);
        work->light = NULL;
        func_001CC9E8(work->glow);
        work->glow = NULL;
        work->flags |= CHARGE_OVER;
    }
}

void ChargeFx_Reset(EftTask *task) {
    func_001F3638(task);
}

void ChargeFx_PostUpdate(EftTask *task) {
}

void ChargeFx_Draw(EftTask *task) {
}

void ChargeFxSet_Init(EftTask *task, void *param) {
    ChargeFxFiles *files;
    s32 i;

    gChargeFx = func_001EBEB8(func_001EBFD8(), sizeof(ChargeFxFiles));
    memset(gChargeFx, 0, sizeof(ChargeFxFiles));
    files = gChargeFx;
    files->sizes = BtlScene_GetCommonEntry(FILE_SIZES);
    for (i = 0; i < RING_NUM; i++) {
        files->ringTex[i].texFile = BtlScene_GetCommonEntry(FILE_RING_TEX + i);
        func_001F3FD8(&files->ringTex[i].tex, files->ringTex[i].texFile);
        files->ringDesc[i] = BtlScene_GetCommonEntry(FILE_RING_DESC + i);
        files->ringColor[i] = BtlScene_GetCommonEntry(FILE_RING_COLOR + i);
    }
    files->light.texFile = BtlScene_GetCommonEntry(FILE_LIGHT_TEX);
    func_001F3FD8(&files->light.tex, files->light.texFile);
    files->light.desc = BtlScene_GetCommonEntry(FILE_LIGHT_DESC);
    files->light.color = BtlScene_GetCommonEntry(FILE_LIGHT_COLOR);
    files->glow.texFile = BtlScene_GetCommonEntry(FILE_GLOW_TEX);
    func_001F3FD8(&files->glow.tex, files->glow.texFile);
    files->glow.desc = BtlScene_GetCommonEntry(FILE_GLOW_DESC);
    files->glow.color = BtlScene_GetCommonEntry(FILE_GLOW_COLOR);
    gChargeFxGroup = func_001F3048(task, CHARGE_MAX, sizeof(ChargeFxWork));
}

void ChargeFxSet_Term(EftTask *task) {
    func_001EBF50(func_001EBFD8(), gChargeFx);
    gChargeFx = NULL;
}

void ChargeFxSet_Update(EftTask *task) {
    ChargeFxFiles *files = gChargeFx;
    s32 i;

    for (i = 0; i < RING_NUM; i++) {
        files->ringTex[i].tex.isSent = 0;
    }
    files->light.tex.isSent = 0;
    files->glow.tex.isSent = 0;
}

s32 ChargeFx_Create(ChargeFxParam *param) {
    ChargeFxParam p;
    s32 side;

    if (param == NULL) {
        return 0;
    }
    side = param->side;
    if (gChargeFx->task[side] != NULL) {
        return 0;
    }
    p = *param;
    gChargeFx->task[side] = func_001F3398(gChargeFxGroup, &gChargeFxClass, &p);
    return 1;
}

s32 ChargeFx_Stop(s32 side) {
    EftTask *task = gChargeFx->task[side];
    ChargeFxWork *work;

    if (task == NULL) {
        return 0;
    }
    work = task->work;
    work->flags |= CHARGE_ENDS;
    return 1;
}
