#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/eft_root.h"
#include "battle/stg_break.h"
#include "battle/stg_col.h"
#include "gfx/poly.h"
#include "gfx/surface.h"
#include "gfx/tex_set.h"
#include "sys/gs.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/*
 * Surfaces of a stage that move or are lit, such as water (guess): parts of a model whose picture scrolls or sways.
 * A lit part is drawn twice, with palettes that are calculated from a palette of normals.
 */

#define SURFACE_VERSION 4
#define SURFACE_TEX_MAX 34
#define PALETTE_SIZE 0x400
#define PI_2 6.2831852f

#define PART_BLEND1 0x8
#define PART_BLEND2 0x10
#define PART_HIDDEN 0x60
#define PART_SWAYS 0x80
#define PART_PULSES 0x100
#define PART_FADES 0x200
#define PART_DIRECT 0x400 /* not sorted by depth */
#define PART_LIT 0x800

#define SURFACE_IS_USED 0x1
#define SURFACE_IS_ANIMATED 0x2
#define SURFACE_HAS_PALETTES 0x4
#define SURFACE_IS_READY 0x8

#define REG_PACKED_AD 0xE
#define PACKET_GIF_AD(count) (0x1000000000008000 | (count))

#define WRITE_REG(value, reg) \
    packet[0] = (value); \
    packet[1] = (reg); \
    packet += 2

typedef struct {
    s32 imageOffset;
    s32 clutOffset;
    u8 unk8[8];
    s32 blocks; /* 0x10 */
    s32 clutBlocks;
    u8 unk18[0x10];
    u64 tex0; /* 0x28 */
    u64 tex0File;
    void *image; /* 0x38 */
    u8 *clut;
} SurfaceTex; /* 0x40 */

typedef struct {
    VuVec pos;
    VuVec st;
    VuVec color;
} SurfaceVtx; /* 0x30 */

typedef struct {
    SurfaceVtx vtx[3];
} SurfaceTri; /* 0x90 */

typedef struct {
    s32 tex;
    s32 triNum;
    SurfaceTri *tri; /* 0x8 */
    f32 speedU;
    f32 speedV; /* 0x10 */
    f32 u;
    f32 v;
    s32 depthOffset;
    s32 flags; /* 0x20 */
    s32 unk24[3];
    VuVec min; /* 0x30 */
    VuVec max;
    VuVec center;
} SurfacePart; /* 0x60 */

typedef struct {
    s32 unk0;
    s32 version;
    s32 unk8;
    s32 unkC;
    s32 texNum; /* 0x10 */
    SurfaceTex *tex;
    s32 partNum; /* 0x18 */
    SurfacePart *part;
} SurfaceModel;

typedef struct {
    u64 tex0;
    SurfaceTex *tex;
} SurfaceTexEntry; /* 0x10 */

typedef struct {
    SurfaceTexEntry entry[SURFACE_TEX_MAX];
    s32 num;
} SurfaceTexSet; /* 0x228 */

typedef struct {
    u8 packet[0x490];
    u8 *data;
} __attribute__((aligned(64))) SurfacePalette; /* 0x4C0 */

typedef struct {
    SurfacePalette normal;
    SurfacePalette diffuse;
    SurfacePalette specular;
    VuVec localLight;  /* 0xE40 */
    SurfaceTexSet set; /* 0xE50 */
    SurfaceTexEntry *tex; /* 0x1078 */
    SurfaceParam param __attribute__((aligned(16))); /* 0x1080 */
    VuMtx tangent;     /* 0x10C0 */
    s32 frame;         /* 0x1100 */
    s32 frameNum;
    s32 diffuseTex;
    s32 specularTex;
    s32 buffer; /* 0x1110: 0 or 1 */
    s32 flags;
    f32 timer;
} SurfaceLight; /* 0x1140 */

typedef struct {
    void *settings;
    SurfaceModel *model;
    s32 size;
    s32 unkC;
    VuVec *planes; /* 0x10 */
    SurfaceTexSet set;
    SurfaceLight light; /* 0x240 */
} SurfaceWork; /* 0x1380 */

/* The stage's settings of a lit surface. */
typedef struct {
    f32 light[3];
    f32 strength;
    f32 fadeDist; /* 0x10 */
    u16 animSpeed;
    u8 unk16;
    u8 color[4];
    u8 diffuse[4];
} StageSurface;

/* A place on the screen. As a structure, not an IVec4: that is what the original code shows. */
typedef struct {
    s32 x;
    s32 y;
    s32 z;
    s32 w;
} IPos;

typedef struct {
    u8 unk0[0x100];
    VuMtx mtx;
    u8 unk140[0xB0];
    VuVec pos; /* 0x1F0 */
    s32 left;  /* 0x200 */
    s32 right;
    s32 top;
    s32 bottom;
} SurfaceCamera;

typedef struct {
    u64 gifTag;
    u64 gifRegs;
    u64 prim;
    u64 tex0;
    PacketVtx vtx[3];
    u64 unused;
} DirectTri; /* 0x70 */

void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
s32 EftHeap_GetCur(void);
u64 EftTex_AddImage(SurfaceTexEntry *entry, s32 arg1, s32 arg2);
s32 EftTex_AddClut(SurfaceTexEntry *entry);
void TexSet_Read34(SurfaceTexSet *set, void *file);
void func_00276478(f32 *height);
StageSurface *func_002768D8(s32 kind);
s32 func_00276D00(void);
void func_00286FD0(SurfacePalette *palette, s32 block);
u64 *func_0028B1A8(void);
void func_0028B1C0(u64 *end);
void func_0029D920(VuMtx mtx);
void Break_ApplyMtx(f32 *out, VuMtx mtx, f32 *in);
f32 sinf(f32 angle);

extern SurfaceCamera *D_00387A34;

void Surface_Init(EftTask *task, void *param);
void Surface_Term(EftTask *task);
void Surface_Update(EftTask *task);
void Surface_Draw(EftTask *task);
void Surface_Stub1(EftTask *task);
void Surface_Stub2(EftTask *task);
void Surface_FixModel(SurfaceModel *model);
void Surface_UnfixModel(SurfaceModel *model);
void Surface_LoadTextures(SurfaceModel *model);
void Surface_Scroll(SurfaceModel *model);
s32 Surface_IsBoxVisible(VuMtx mtx, f32 *min, f32 *max);
void Surface_DrawParts(void);
void Surface_WriteTri(s32 *posA, s32 *posB, s32 *posC, f32 *stA, f32 *stB, f32 *stC, f32 *colorA, f32 *colorB,
                      f32 *colorC, u64 tex0);
void Surface_WriteBegin(s32 mode, u8 isHidden);
void Surface_WriteEnd(u8 isRepeated);
void Surface_WriteBlend(s32 mode);
void Surface_DrawTri(ClipVtx *poly, u64 tex0);
void Surface_DrawTriClipped(ClipVtx *poly, u64 tex0);
void Surface_DrawLitTri(ClipVtx *poly, u64 *tex0, VuVec *fade);
void Surface_DrawLitTriClipped(ClipVtx *poly, u64 *tex0, VuVec *fade);
void Surface_QueueTriClipped(ClipVtx *poly, s32 layer, u8 unused, u8 isFarFirst, u64 tex0, s32 offset);
void Surface_SendTextures(s64 hasAlpha, s64 function);
void Surface_StepAnim(void);
void Surface_RenderPalettes(void);
void Surface_QueueLitTriClipped(ClipVtx *poly, s32 unused, u64 *tex0, VuVec *fade, s32 offset);
void Surface_QueueLitTri(ClipVtx *poly, s32 unused, u64 *tex0, VuVec *fade, s32 offset);
void Surface_AddLitTri(s32 *posA, s32 *posB, s32 *posC, f32 *colorA, f32 *colorB, f32 *colorC, f32 *stA, f32 *stB,
                       f32 *stC, s32 unused, s32 z, u64 *tex0, VuVec *fade, s32 num);
void Surface_WriteLitTri(s32 *posA, s32 *posB, s32 *posC, f32 *colorA, f32 *colorB, f32 *colorC, f32 *stA, f32 *stB,
                         f32 *stC, s32 layer, u64 *tex0, VuVec *fade, s32 num);

EftClass gSurfaceClass = {
    Surface_Update, Surface_Init, Surface_Term, Surface_Stub1, Surface_Stub2, Surface_Draw,
};
SurfaceWork *gSurface = NULL;

void Surface_Init(EftTask *task, void *param) {
    u32 *file;
    u32 *settings0;
    s32 size;
    s32 partNum;
    s32 i;
    SurfaceLight *light;
    SurfacePart *part;
    StageSurface *settings;

    if (gBattle->flags & 0x4000000000000000) {
        file = (u32 *)gBattle->unk4 + 16;
    } else {
        file = gBattle->unk4;
    }
    settings0 = file + (file[0xD] >> 2);
    size = file[0xE] - file[0xD];
    gSurface = EftHeap_Alloc(EftHeap_GetCur(), sizeof(SurfaceWork));
    memset(gSurface, 0, sizeof(SurfaceWork));
    gSurface->settings = settings0;
    gSurface->model = (SurfaceModel *)(settings0 + 16);
    gSurface->size = size;
    light = &gSurface->light;
    Surface_FixModel(gSurface->model);
    partNum = gSurface->model->partNum;
    part = gSurface->model->part;
    for (i = 0; i < partNum; i++, part++) {
        if ((part->flags & PART_LIT) && !(light->flags & SURFACE_IS_USED)) {
            TexSet_Read34(&light->set, file + (file[0xA] >> 2));
            func_00286FD0(&light->normal, 0x3E80);
            func_00286FD0(&light->diffuse, 0x3E84);
            func_00286FD0(&light->specular, 0x3E88);
            light->frameNum = light->set.num - 4;
            light->diffuseTex = light->set.num - 4;
            light->specularTex = light->set.num - 2;
            memcpy(&light->param, gSurface->settings, sizeof(SurfaceParam));
            settings = func_002768D8(8);
            light->param.color[0] = settings->color[0];
            light->param.color[1] = settings->color[1];
            light->param.color[2] = settings->color[2];
            light->param.color[3] = settings->color[3];
            light->param.diffuse[0] = settings->diffuse[0];
            light->param.diffuse[1] = settings->diffuse[1];
            light->param.diffuse[2] = settings->diffuse[2];
            light->param.diffuse[3] = settings->diffuse[3];
            light->param.light[0] = settings->light[0];
            light->param.light[1] = settings->light[1];
            light->param.light[2] = settings->light[2];
            light->param.light[3] = 1.0f;
            light->param.strength = settings->strength;
            light->param.animSpeed = settings->animSpeed;
            light->param.fadeDist = settings->fadeDist;
            if (light->param.fadeDist == 0.0f) {
                light->param.fadeDist = 1000.0f;
            }
            light->tex = light->set.entry;
            light->flags |= SURFACE_IS_READY | SURFACE_IS_USED;
        }
    }
}

void Surface_Term(EftTask *task) {
    Surface_UnfixModel(gSurface->model);
    EftHeap_Free(EftHeap_GetCur(), gSurface);
    gSurface = NULL;
}

void Surface_Update(EftTask *task) {
    if (!(gBattle->flags & 0x100)) {
        Surface_Scroll(gSurface->model);
    }
    if (!func_00276D00()) {
        Surface_LoadTextures(gSurface->model);
    }
}

void Surface_Draw(EftTask *task) {
    if (!(D_00387AB0->flags & 1) && StageEft_IsVisible() && !func_00276D00()) {
        Surface_DrawParts();
    }
}

void Surface_Stub1(EftTask *task) {
}

void Surface_Stub2(EftTask *task) {
}

/* Offsets in the file become addresses. */
void Surface_FixModel(SurfaceModel *model) {
    SurfaceTex *tex;
    SurfacePart *part;
    s32 i;

    model->unkC += (s32)model;
    model->tex = (SurfaceTex *)((s32)model->tex + (s32)model);
    model->part = (SurfacePart *)((s32)model->part + (s32)model);
    if (model->version != SURFACE_VERSION) {
        model->partNum = 0;
        model->texNum = 0;
        return;
    }
    tex = model->tex;
    for (i = 0; i < model->texNum; i++, tex++) {
        tex->image = (void *)(tex->imageOffset + (s32)model);
        tex->clut = (u8 *)(tex->clutOffset + (s32)model);
    }
    part = model->part;
    for (i = 0; i < model->partNum; i++, part++) {
        part->tri = (SurfaceTri *)((s32)part->tri + (s32)model);
    }
}

/* And back. */
void Surface_UnfixModel(SurfaceModel *model) {
    SurfaceTex *tex;
    SurfacePart *part;
    s32 i;

    tex = model->tex;
    for (i = 0; i < model->texNum; i++, tex++) {
        tex->image = (void *)((s32)model - tex->imageOffset);
        tex->clut = (u8 *)((s32)model - tex->clutOffset);
    }
    part = model->part;
    for (i = 0; i < model->partNum; i++, part++) {
        part->tri = (SurfaceTri *)((s32)part->tri - (s32)model);
    }
    model->unkC -= (s32)model;
    model->tex = (SurfaceTex *)((s32)model->tex - (s32)model);
    model->part = (SurfacePart *)((s32)model->part - (s32)model);
    if (model->version != SURFACE_VERSION) {
        model->partNum = 0;
        model->texNum = 0;
    }
}

void Surface_LoadTextures(SurfaceModel *model) {
    SurfaceTex *tex = model->tex;
    SurfaceLight *light = &gSurface->light;
    s32 i;

    for (i = 0; i < model->texNum; i++, tex++) {
        gSurface->set.entry[i].tex = tex;
        gSurface->set.entry[i].tex0 = tex->tex0File;
        tex->tex0 = EftTex_Add((TexEntry *)&gSurface->set.entry[i], 1, 0);
    }
    if (light->flags & SURFACE_IS_READY) {
        light->flags &= ~SURFACE_HAS_PALETTES;
    }
}

void Surface_Scroll(SurfaceModel *model) {
    SurfaceLight *light = &gSurface->light;
    SurfacePart *part;
    s32 partNum;
    s32 i;

    partNum = model->partNum;
    part = model->part;
    light->flags &= ~SURFACE_IS_ANIMATED;
    for (i = 0; i < partNum; i++, part++) {
        if (part->flags & PART_PULSES) {
            part->v += part->speedV;
            if (part->speedV == 0.0f) {
                part->speedV = -0.001f;
                part->v = 1.0f;
            }
            if (part->v > 1.0f) {
                part->v = 1.0f;
                part->speedV = -part->speedV;
            }
            if (part->v < 0.95f) {
                part->v = 0.95f;
                part->speedV = -part->speedV;
            }
            part->u += part->speedU;
            if (part->u < 0.0f) {
                part->u = 0.0f;
            }
            if (part->u > PI_2) {
                part->u = -PI_2;
            }
        } else if (part->flags & PART_SWAYS) {
            part->v += part->speedV;
            part->u += part->speedU;
            if (part->v > 1.0f) {
                part->v -= 1.0f;
            }
            if (part->u > PI_2) {
                part->u = -PI_2;
            }
        } else if (part->flags & PART_LIT) {
            if (!(light->flags & SURFACE_IS_ANIMATED)) {
                Surface_StepAnim();
                light->flags |= SURFACE_IS_ANIMATED;
            }
        } else {
            part->u += part->speedU;
            part->v += part->speedV;
            if (part->u > 1.0f) {
                part->u -= 1.0f;
            }
            if (part->v > 1.0f) {
                part->v -= 1.0f;
            }
        }
    }
}

s32 Surface_IsBoxVisible(VuMtx mtx, f32 *min, f32 *max) {
    VuVec corner[8];
    VuVec pos;
    s32 count[5];
    s32 sides = 0;
    s32 side;
    s32 i;

    memset(count, 0, sizeof(count));
    Vec4_Set(corner[0], min[0], min[1], min[2], 1.0f);
    Vec4_Set(corner[1], max[0], min[1], min[2], 1.0f);
    Vec4_Set(corner[2], min[0], max[1], min[2], 1.0f);
    Vec4_Set(corner[3], max[0], max[1], min[2], 1.0f);
    Vec4_Set(corner[4], min[0], min[1], max[2], 1.0f);
    Vec4_Set(corner[5], max[0], min[1], max[2], 1.0f);
    Vec4_Set(corner[6], min[0], max[1], max[2], 1.0f);
    Vec4_Set(corner[7], max[0], max[1], max[2], 1.0f);
    for (i = 0; i < 8; i++) {
        Break_ApplyMtx(pos, mtx, corner[i]);
        pos[0] -= 1792.0f;
        pos[1] -= 1824.0f;
        if (pos[2] < 0.0f) {
            side = 0x10;
            count[4]++;
        } else {
            side = 0x20;
            if (pos[0] < D_00387A34->left) {
                side |= 1;
                count[0]++;
            }
            if (pos[0] > D_00387A34->right + 1) {
                side |= 2;
                count[1]++;
            }
            if (pos[1] < D_00387A34->top) {
                side |= 4;
                count[2]++;
            }
            if (pos[1] > D_00387A34->bottom + 1) {
                side |= 8;
                count[3]++;
            }
        }
        sides |= side;
        if (!(side & ~0x20)) {
            return 1;
        }
    }
    if ((sides & 1) + ((sides & 2) >> 1) + ((sides & 4) >> 2) + ((sides & 8) >> 3) >= 2) {
        return 1;
    }
    return (sides & 0x30) == 0x30;
}

/* Only a sum of integers gives the order of the original's additions. */
#define LIT_TEX0(light, index) (*(u64 *)((u32)(light)->tex + (((index) + (light)->buffer) << 4)))

void Surface_DrawParts(void) {
    VuMtx mtx;
    ClipVtx poly[POLY_MAX];
    VuVec diff;
    VuVec eye;
    u64 litTex0[2] __attribute__((aligned(16)));
    f32 dist[3] __attribute__((aligned(16)));
    VuVec fade[3];
    VuVec color;
    f32 height;
    SurfaceWork *work = gSurface;
    SurfaceLight *light = &work->light;
    f32 fadeDist = light->param.fadeDist * light->param.fadeDist;
    f32 fadeRate = 1.0f / fadeDist;
    SurfaceTex *tex = work->model->tex;
    SurfacePart *part = work->model->part;
    s32 partNum = work->model->partNum;
    f32 bright;
    s32 i;
    s32 j;
    s32 k;

    memset(litTex0, 0, sizeof(litTex0));
    ViewClip_Init();
    gSurface->planes = ViewClip_GetPlanes();
    Vec4_Copy(eye, D_00387A34->pos);
    func_00276478(&height);
    eye[1] = height;
    bright = Stage_GetBrightness();
    Surface_WriteBegin(0, 0);
    sceVu0ScaleVectorXYZ(color, work->light.param.color, bright);
    color[3] = light->param.color[3] * 0.0078125f;
    if (light->tex != NULL) {
        litTex0[0] = LIT_TEX0(light, light->diffuseTex);
        litTex0[1] = LIT_TEX0(light, light->specularTex);
    }
    Vu0Cur_Push();
    func_0029D920(mtx);
    Vu0Cur_LoadMtx(mtx);
    for (i = 0; i < partNum; i++, part++) {
        u64 tex0 = tex[part->tex].tex0;
        s32 flags = part->flags;
        f32 u = part->u;
        f32 v = part->v;
        s32 offset = part->depthOffset;
        SurfaceTri *tri = part->tri;
        s32 triNum = part->triNum;
        f32 alpha = 1.0f;
        s32 isNear;
        s32 layer;

        if (flags & PART_HIDDEN) {
            continue;
        }
        if (!Surface_IsBoxVisible(mtx, part->min, part->max)) {
            continue;
        }
        if (flags & PART_FADES) {
            f32 distSq;

            Vec4_Sub(diff, part->center, eye);
            distSq = Vec3_Dot(diff, diff);
            if (distSq > 160000.0f) {
                continue;
            }
            if (distSq > 40000.0f) {
                alpha -= (distSq - 40000.0f) / 120000.0f;
            }
        }
        layer = 1;
        if (!(flags & PART_BLEND1)) {
            layer = (flags & PART_BLEND2) ? 2 : 0;
        }
        for (j = 0; j < triNum; j++, tri++) {
            dist[0] = Vec4_DistSq(tri->vtx[0].pos, eye);
            dist[1] = Vec4_DistSq(tri->vtx[1].pos, eye);
            dist[2] = Vec4_DistSq(tri->vtx[2].pos, eye);
            isNear = 1;
            for (k = 0; k < 3; k++) {
                ClipVtx_Set(&poly[k], tri->vtx[k].pos, tri->vtx[k].st, tri->vtx[k].color);
                poly[k].pos[3] = 1.0f;
                poly[k].st[2] = 1.0f;
                poly[k].st[3] = 1.0f;
                if (flags & PART_SWAYS) {
                    if (poly[k].st[1] < 0.5f) {
                        poly[k].st[0] += sinf(u) * 0.05f;
                    } else {
                        poly[k].st[0] -= sinf(u) * 0.05f;
                    }
                    poly[k].st[1] += v;
                } else if (flags & PART_LIT) {
                    sceVu0CopyVector(poly[k].color, color);
                    poly[k].color[3] *= tri->vtx[k].color[3];
                    if (dist[k] > fadeDist) {
                        dist[k] = fadeDist;
                    }
                    if (dist[k] > 202500.0f) {
                        isNear = 0;
                    }
                    fade[k][3] = 1.0f - dist[k] * fadeRate;
                    if (fade[k][3] > 1.0f) {
                        fade[k][3] = 1.0f;
                    } else if (fade[k][3] < 0.0f) {
                        fade[k][3] = 0.0f;
                    }
                } else {
                    poly[k].st[0] += u;
                    poly[k].st[1] += v;
                    poly[k].color[3] *= alpha;
                }
                Vec3_Scale(poly[k].color, poly[k].color, bright);
            }
            if ((flags & (PART_LIT | PART_DIRECT)) == (PART_LIT | PART_DIRECT)) {
                if (isNear) {
                    Surface_DrawLitTriClipped(poly, litTex0, fade);
                } else {
                    Surface_DrawLitTri(poly, litTex0, fade);
                }
            } else if (flags & PART_DIRECT) {
                if (isNear) {
                    Surface_DrawTriClipped(poly, tex0);
                } else {
                    Surface_DrawTri(poly, tex0);
                }
            } else if (flags & PART_LIT) {
                if (isNear) {
                    Surface_QueueLitTriClipped(poly, 0, litTex0, fade, offset);
                } else {
                    Surface_QueueLitTri(poly, 0, litTex0, fade, offset);
                }
            } else {
                Surface_QueueTriClipped(poly, layer, 1, 0, tex0, offset);
            }
        }
    }
    Surface_WriteEnd(0);
    Vu0Cur_Pop();
}

/* All parts at once, for the stages where func_00276D00 is set. */
void Surface_DrawEffectView(void) {
    VuMtx mtx;
    ClipVtx poly[POLY_MAX];
    VuVec diff;
    VuVec eye;
    VuMtx view;
    SurfaceTex *tex;
    SurfacePart *part;
    s32 partNum;
    s32 i;
    s32 j;
    s32 k;
    f32 bright = 1.0f;

    if (gSurface == NULL || !func_00276D00()) {
        return;
    }
    tex = gSurface->model->tex;
    part = gSurface->model->part;
    partNum = gSurface->model->partNum;
    if (D_00387A34 != NULL) {
        Mtx_InverseRT(view, *(VuMtx *)D_00387A34);
        Vec4_Copy(eye, view[3]);
    }
    ViewClip_Init();
    gSurface->planes = ViewClip_GetPlanes();
    func_0029D920(mtx);
    Vu0Cur_Push();
    Vu0Cur_LoadMtx(mtx);
    Surface_SendTextures(1, 0);
    Surface_WriteBegin(0, 1);
    for (i = 0; i < partNum; i++, part++) {
        u64 tex0 = tex[part->tex].tex0;
        f32 u = part->u;
        f32 v = part->v;
        s32 flags = part->flags;
        SurfaceTri *tri = part->tri;
        s32 triNum = part->triNum;
        f32 alpha = 1.0f;
        f32 distSq;

        if (!Surface_IsBoxVisible(mtx, part->min, part->max)) {
            continue;
        }
        Vec4_Sub(diff, part->center, eye);
        distSq = Vec3_Dot(diff, diff);
        if (distSq > 36000000.0f) {
            continue;
        }
        if (distSq > 16000000.0f) {
            alpha -= (distSq - 16000000.0f) / 20000000.0f;
        }
        if (flags & PART_BLEND1) {
            Surface_WriteBlend(1);
        }
        if (flags & PART_BLEND2) {
            Surface_WriteBlend(2);
        }
        for (j = 0; j < triNum; j++, tri++) {
            for (k = 0; k < 3; k++) {
                ClipVtx_Set(&poly[k], tri->vtx[k].pos, tri->vtx[k].st, tri->vtx[k].color);
                poly[k].pos[3] = 1.0f;
                poly[k].st[0] += u;
                poly[k].st[1] += v;
                poly[k].st[2] = 1.0f;
                poly[k].st[3] = 1.0f;
                poly[k].color[3] *= alpha;
                Vec3_Scale(poly[k].color, poly[k].color, bright);
            }
            Surface_DrawTriClipped(poly, tex0);
        }
    }
    Surface_WriteEnd(1);
    Vu0Cur_Pop();
}

#define WRITE_RGBA(color) \
    ((s64)(s32)(color)[0] | ((s64)(s32)(color)[2] << 16) | (((s64)(s32)(color)[3] << 24) | ((s64)(s32)(color)[1] << 8)))

void Surface_WriteTri(s32 *posA, s32 *posB, s32 *posC, f32 *stA, f32 *stB, f32 *stC, f32 *colorA, f32 *colorB,
                      f32 *colorC, u64 tex0) {
    u64 *packet = func_0028B1A8();

    WRITE_REG(PACKET_GIF_TRI, 0xF52152152160);
    WRITE_REG(0x5B, tex0);
    ((s32 *)packet)[0] = WRITE_RGBA(colorA);
    ((s32 *)packet)[1] = ((s32 *)stA)[2];
    ((s32 *)packet)[2] = ((s32 *)stA)[0];
    ((s32 *)packet)[3] = ((s32 *)stA)[1];
    packet += 2;
    ((s32 *)packet)[0] = posA[0] | (posA[1] << 16);
    ((s32 *)packet)[1] = posA[2];
    ((s32 *)packet)[2] = WRITE_RGBA(colorB);
    ((s32 *)packet)[3] = ((s32 *)stB)[2];
    packet += 2;
    ((s32 *)packet)[0] = ((s32 *)stB)[0];
    ((s32 *)packet)[1] = ((s32 *)stB)[1];
    ((s32 *)packet)[2] = posB[0] | (posB[1] << 16);
    ((s32 *)packet)[3] = posB[2];
    packet += 2;
    ((s32 *)packet)[0] = WRITE_RGBA(colorC);
    ((s32 *)packet)[1] = ((s32 *)stC)[2];
    ((s32 *)packet)[2] = ((s32 *)stC)[0];
    ((s32 *)packet)[3] = ((s32 *)stC)[1];
    packet += 2;
    ((s32 *)packet)[0] = posC[0] | (posC[1] << 16);
    ((s32 *)packet)[1] = posC[2];
    packet[1] = 0;
    packet += 2;
    func_0028B1C0(packet);
}

/* `mode`: how the colours are mixed with the picture. */
void Surface_WriteBegin(s32 mode, u8 isHidden) {
    s32 test = 3;
    u64 *packet;

    if (isHidden) {
        test = 1;
    }
    packet = func_0028B1A8();

    WRITE_REG(PACKET_GIF_AD(14), REG_PACKED_AD);
    if (mode == 0) {
        WRITE_REG(0x44, GS_ALPHA_1);
    } else if (mode == 1) {
        WRITE_REG(0x48, GS_ALPHA_1);
    } else if (mode == 2) {
        WRITE_REG(0x42, GS_ALPHA_1);
    }
    WRITE_REG(0x60, GS_TEX1_1);
    WRITE_REG(((s64)test << 17) | 0x10000, GS_TEST_1);
    WRITE_REG(0, GS_CLAMP_1);
    WRITE_REG(0x1310000E0, GS_ZBUF_1);
    WRITE_REG(1, GS_COLCLAMP);
    WRITE_REG(0x48, GS_ALPHA_2);
    WRITE_REG(0x60, GS_TEX1_2);
    WRITE_REG(((s64)test << 17) | 0x10000, GS_TEST_2);
    WRITE_REG(0, GS_CLAMP_2);
    WRITE_REG(0x1310000E0, GS_ZBUF_2);
    WRITE_REG(GS_FRAME_DRAW, GS_FRAME_2);
    WRITE_REG(0x720000007000, GS_XYOFFSET_2);
    WRITE_REG(0x1BF000001FF0000, GS_SCISSOR_2);
    func_0028B1C0(packet);
}

void Surface_WriteEnd(u8 isRepeated) {
    s32 clamp = !isRepeated;
    u64 *packet = func_0028B1A8();

    WRITE_REG(PACKET_GIF_AD(11), REG_PACKED_AD);
    WRITE_REG(0x44, GS_ALPHA_1);
    WRITE_REG(0x60, GS_TEX1_1);
    WRITE_REG(0x50000, GS_TEST_1);
    WRITE_REG((s64)clamp | ((s64)clamp << 2), GS_CLAMP_1);
    WRITE_REG(GS_ZBUF_DRAW, GS_ZBUF_1);
    WRITE_REG(0, GS_COLCLAMP);
    WRITE_REG(0x44, GS_ALPHA_2);
    WRITE_REG(0x60, GS_TEX1_2);
    WRITE_REG(0x50000, GS_TEST_2);
    WRITE_REG((s64)clamp | ((s64)clamp << 2), GS_CLAMP_2);
    WRITE_REG(GS_ZBUF_DRAW, GS_ZBUF_2);
    func_0028B1C0(packet);
}

void Surface_WriteBlend(s32 mode) {
    u64 *packet = func_0028B1A8();

    WRITE_REG(PACKET_GIF_AD(1), REG_PACKED_AD);
    if (mode == 0) {
        WRITE_REG(0x44, GS_ALPHA_1);
    } else if (mode == 1) {
        WRITE_REG(0x48, GS_ALPHA_1);
    } else if (mode == 2) {
        WRITE_REG(0x42, GS_ALPHA_1);
    }
    func_0028B1C0(packet);
}

/* 1 if it is not in the own half of a divided screen. */
static __inline__ s32 Surface_IsOffScreen(s32 *pos) {
    s32 min = 0x6F0;
    s32 max = 0x910;
    s32 top = 0x710;
    s32 bottom = 0x8F0;
    s32 isOff;

    if (!BtlScene_IsSingleView()) {
        if (!BtlScene_IsSecondView()) {
            max = 0x810;
        } else {
            min = 0x7F0;
        }
    }
    isOff = 1;
    if (pos[2] > 0 && pos[0] < max << 4 && pos[0] > min << 4 && pos[1] < bottom << 4 && pos[1] > top << 4) {
        isOff = 0;
    }
    return isOff;
}

void Surface_DrawTri(ClipVtx *poly, u64 tex0) {
    IVec4 pos[3];
    VuVec st[3];

    ClipPoly_ProjectCur(pos, st, poly, 3);
    if (!Surface_IsOffScreen(pos[0]) || !Surface_IsOffScreen(pos[1]) || !Surface_IsOffScreen(pos[2])) {
        Surface_WriteTri(pos[0], pos[1], pos[2], st[0], st[1], st[2], poly[0].color, poly[1].color, poly[2].color, tex0);
    }
}

void Surface_DrawTriClipped(ClipVtx *poly, u64 tex0) {
    IPos pos[POLY_MAX];
    VuVec st[POLY_MAX];
    VuVec *plane = gSurface->planes;
    s32 num = 3;
    s32 i;

    for (i = 0; i < VIEW_PLANE_NUM; i++) {
        num = ClipPoly_ClipPlane((s32)poly, poly, plane[i], num);
    }
    if (num == 0) {
        return;
    }
    ClipPoly_ProjectCur((IVec4 *)pos, st, poly, num);
    for (i = 2; i < num; i++) {
        if (pos[0].z > ORDER_Z_MAX) {
            pos[0].z = ORDER_Z_MAX;
        }
        if (pos[i - 1].z > ORDER_Z_MAX) {
            pos[i - 1].z = ORDER_Z_MAX;
        }
        if (pos[i].z > ORDER_Z_MAX) {
            pos[i].z = ORDER_Z_MAX;
        }
        Surface_WriteTri(&pos[0].x, &pos[i - 1].x, &pos[i].x, st[0], st[i - 1], st[i], poly[0].color, poly[i - 1].color,
                         poly[i].color, tex0);
    }
}

void Surface_DrawLitTri(ClipVtx *poly, u64 *tex0, VuVec *fade) {
    IVec4 pos[3];
    VuVec st[3];

    ClipPoly_ProjectCur(pos, st, poly, 3);
    if (!Surface_IsOffScreen(pos[0]) || !Surface_IsOffScreen(pos[1]) || !Surface_IsOffScreen(pos[2])) {
        Surface_WriteLitTri(pos[0], pos[1], pos[2], poly[0].color, poly[1].color, poly[2].color, st[0], st[1], st[2], 0,
                            tex0, fade, 2);
    }
}

void Surface_DrawLitTriClipped(ClipVtx *poly, u64 *tex0, VuVec *fade) {
    IVec4 pos[POLY_MAX];
    VuVec st[POLY_MAX];
    VuVec *plane = gSurface->planes;
    s32 num = 3;
    s32 i;

    for (i = 0; i < VIEW_PLANE_NUM; i++) {
        num = ClipPoly_ClipPlane((s32)poly, poly, plane[i], num);
    }
    if (num == 0) {
        return;
    }
    ClipPoly_ProjectCur(pos, st, poly, num);
    for (i = 2; i < num; i++) {
        Surface_WriteLitTri(pos[0], pos[i - 1], pos[i], poly[0].color, poly[i - 1].color, poly[i].color, st[0],
                            st[i - 1], st[i], 0, tex0, fade, 2);
    }
}

#define FILL_TRI(tri, colorA, colorB, colorC, tex0Value) \
    (tri)->vtx[0].r = (colorA)[0]; \
    (tri)->vtx[0].g = (colorA)[1]; \
    (tri)->vtx[0].b = (colorA)[2]; \
    (tri)->vtx[0].a = (colorA)[3]; \
    (tri)->vtx[0].q = stA[2]; \
    (tri)->vtx[1].r = (colorB)[0]; \
    (tri)->vtx[1].g = (colorB)[1]; \
    (tri)->vtx[1].b = (colorB)[2]; \
    (tri)->vtx[1].a = (colorB)[3]; \
    (tri)->vtx[1].q = stB[2]; \
    (tri)->vtx[2].r = (colorC)[0]; \
    (tri)->vtx[2].g = (colorC)[1]; \
    (tri)->vtx[2].b = (colorC)[2]; \
    (tri)->vtx[2].a = (colorC)[3]; \
    (tri)->vtx[2].q = stC[2]; \
    (tri)->tex0 = (tex0Value); \
    (tri)->vtx[0].s = stA[0]; \
    (tri)->vtx[0].t = stA[1]; \
    (tri)->vtx[1].s = stB[0]; \
    (tri)->vtx[1].t = stB[1]; \
    (tri)->vtx[2].s = stC[0]; \
    (tri)->vtx[2].t = stC[1]; \
    (tri)->vtx[0].x = posA[0]; \
    (tri)->vtx[0].y = posA[1]; \
    (tri)->vtx[0].z = posA[2]; \
    (tri)->vtx[0].f = 0xFF; \
    (tri)->vtx[1].x = posB[0]; \
    (tri)->vtx[1].y = posB[1]; \
    (tri)->vtx[1].z = posB[2]; \
    (tri)->vtx[1].f = 0xFF; \
    (tri)->vtx[2].x = posC[0]; \
    (tri)->vtx[2].y = posC[1]; \
    (tri)->vtx[2].z = posC[2]; \
    (tri)->vtx[2].f = 0xFF

static __inline__ void Surface_QueueTri(s32 *posA, s32 *posB, s32 *posC, f32 *colorA, f32 *colorB, f32 *colorC, f32 *stA,
                                        f32 *stB, f32 *stC, s32 layer, s32 z, u64 tex0) {
    PacketTri *tri;
    u64 isBlended = 1;

    if (colorA[3] < 0.1f && colorB[3] < 0.1f && colorC[3] < 0.1f) {
        return;
    }
    if (layer < 0) {
        layer = 0;
        isBlended = 0;
    }
    tri = (PacketTri *)gPacketCur;
    gPacketCur += sizeof(PacketTri);
    tri->prim = 0x1B | (isBlended << 6);
    tri->tag = PACKET_TAG(7);
    tri->gifTag = PACKET_GIF_TRI;
    tri->gifRegs = PACKET_TRI_REGS;
    FILL_TRI(tri, colorA, colorB, colorC, tex0);
    Packet_Add(tri, z, layer);
}

void Surface_QueueTriClipped(ClipVtx *poly, s32 layer, u8 unused, u8 isFarFirst, u64 tex0, s32 offset) {
    IPos pos[POLY_MAX];
    VuVec st[POLY_MAX];
    VuVec *plane = gSurface->planes;
    s32 num = 3;
    s32 z;
    s32 i;

    for (i = 0; i < VIEW_PLANE_NUM; i++) {
        num = ClipPoly_ClipPlane((s32)poly, poly, plane[i], num);
    }
    if (num == 0) {
        return;
    }
    ClipPoly_ProjectCur((IVec4 *)pos, st, poly, num);
    for (i = 2; i < num; i++) {
        z = pos[0].z >> 8;
        if (isFarFirst) {
            z = ORDER_NUM - z;
        }
        if (pos[0].z > ORDER_Z_MAX) {
            pos[0].z = ORDER_Z_MAX;
        }
        if (pos[i - 1].z > ORDER_Z_MAX) {
            pos[i - 1].z = ORDER_Z_MAX;
        }
        if (pos[i].z > ORDER_Z_MAX) {
            pos[i].z = ORDER_Z_MAX;
        }
        Surface_QueueTri(&pos[0].x, &pos[i - 1].x, &pos[i].x, poly[0].color, poly[i - 1].color, poly[i].color, st[0], st[i - 1],
                         st[i], layer, z - offset, tex0);
    }
}

#define TEX0_KEEP 0xFFF80003FFFFC000 /* all but the two addresses, the use of alpha and the function */

void Surface_SendTextures(s64 hasAlpha, s64 function) {
    SurfaceModel *model = gSurface->model;
    SurfaceTex *tex = model->tex;
    s32 block = 0x2A80;
    s32 clutBlock = 0x2A00;
    s32 i;

    for (i = 0; i < model->texNum; i++, tex++) {
        u64 tex0 = tex->tex0File & TEX0_KEEP;

        tex0 |= (u64)clutBlock << 37;
        tex0 |= ((u64)hasAlpha << 34) | (u32)block;
        tex0 |= function << 35;
        tex->tex0File = tex0;
        tex->tex0 = tex0;
        func_002868A8((TexImage *)tex, block, clutBlock);
        block += tex->blocks;
        clutBlock += tex->clutBlocks;
    }
}

void Surface_BuildPalettes(void) {
    SurfaceLight *light;
    s32 hasPalettes;
    s32 flags;

    if (gSurface == NULL) {
        return;
    }
    light = &gSurface->light;
    flags = light->flags;
    hasPalettes = flags & SURFACE_HAS_PALETTES;
    flags &= SURFACE_IS_READY;
    if (flags && !hasPalettes) {
        light->buffer = (light->buffer + 1) & 1;
        Surface_RenderPalettes();
        light->flags |= SURFACE_HAS_PALETTES;
    }
}

/* The light's direction as the texture sees it, and the next picture of normals. */
void Surface_StepAnim(void) {
    SurfaceLight *light = &gSurface->light;
    f32 speed = (f32)light->param.animSpeed / (f32)light->frameNum;
    VuVec pos[3] = { { 0.0f, 0.0f, 0.0f, 1.0f }, { 10.0f, 0.0f, 0.0f, 1.0f }, { 0.0f, 0.0f, 10.0f, 1.0f } };
    VuVec st[3] = { { 0.0f, 0.0f, 0.0f, 1.0f }, { 10.0f, 0.0f, 0.0f, 1.0f }, { 0.0f, 10.0f, 0.0f, 1.0f } };
    VuVec dir = { -light->param.light[0], -light->param.light[1], -light->param.light[2], 1.0f };

    Mtx_MakeTangent(light->tangent, pos, st);
    light->localLight[0] = sceVu0InnerProduct(dir, light->tangent[0]);
    light->localLight[1] = sceVu0InnerProduct(dir, light->tangent[1]);
    light->localLight[2] = sceVu0InnerProduct(dir, light->tangent[2]);
    light->localLight[3] = 1.0f;
    light->timer += speed;
    if (light->timer >= 1.0f) {
        light->timer = 0.0f;
        light->frame++;
    }
    if (light->frame > light->frameNum - 1) {
        light->frame = 0;
    }
}

#define TEX0_SET_CLUT(tex0, block) (((tex0) & 0xFFF8001FFFFFFFFF) | ((u64)(block) << 37))

void Surface_RenderPalettes(void) {
    VuMtx mtx;
    SurfaceLight *light;
    SurfaceTexEntry *normal;
    SurfaceTexEntry *out;
    SurfaceTexEntry *out2;

    if (gSurface == NULL) {
        return;
    }
    light = &gSurface->light;
    if (!(light->flags & SURFACE_IS_READY)) {
        return;
    }
    normal = &light->tex[light->frame];
    memcpy(light->normal.data, normal->tex->clut + 0x60, PALETTE_SIZE);
    memset(light->diffuse.data, 0, PALETTE_SIZE);
    Clut_AddDiffuse(light->diffuse.data, light->normal.data, light->localLight, light->param.diffuse[0],
                    light->param.diffuse[1], light->param.diffuse[2]);
    memset(light->specular.data, 0, PALETTE_SIZE);
    sceVu0UnitMatrix(mtx);
    if (!(gBattle->flags & 2)) {
        sceVu0CopyMatrix(mtx, *(VuMtx *)D_00387A34);
    } else {
        mtx[1][2] = 0.5f;
    }
    Clut_AddSpecular(light->specular.data, light->normal.data, mtx, light->tangent, light->localLight,
                     light->param.strength);
    normal->tex0 = EftTex_AddImage(normal, 1, 0);
    out = &light->tex[light->diffuseTex + light->buffer];
    memcpy(out->tex->clut + 0x60, light->diffuse.data, PALETTE_SIZE);
    out->tex0 = TEX0_SET_CLUT(normal->tex0, EftTex_AddClut(out));
    out2 = &light->tex[light->specularTex + light->buffer];
    memcpy(out2->tex->clut + 0x60, light->specular.data, PALETTE_SIZE);
    out2->tex0 = TEX0_SET_CLUT(normal->tex0, EftTex_AddClut(out2));
}

/* The colours without the reflection, then the reflection above them if any corner is near enough. */
__inline__ void Surface_AddLitTri(s32 *posA, s32 *posB, s32 *posC, f32 *colA, f32 *colB, f32 *colC, f32 *stA, f32 *stB,
                                  f32 *stC, s32 unused, s32 z, u64 *tex0Pair, VuVec *fade, s32 num) {
    VuVec color[2][3];
    s32 layer;
    s32 i;

    if (colA[3] <= 0.0f && colB[3] <= 0.0f && colC[3] <= 0.0f) {
        return;
    }
    if (fade[0][3] <= 0.01f && fade[1][3] <= 0.01f && fade[2][3] <= 0.01f) {
        num = 1;
    }
    layer = 0;
    Vec4_Copy(color[0][0], colA);
    Vec4_Copy(color[0][1], colB);
    Vec4_Copy(color[0][2], colC);
    Vec4_Copy(color[1][0], colA);
    Vec4_Copy(color[1][1], colB);
    Vec4_Copy(color[1][2], colC);
    color[1][0][3] *= fade[0][3];
    color[1][1][3] *= fade[1][3];
    color[1][2][3] *= fade[2][3];
    for (i = 0; i < num; i++) {
        PacketTri *tri = (PacketTri *)gPacketCur;
        u64 prim = 0x5B;

        gPacketCur += sizeof(PacketTri);
        tri->tag = PACKET_TAG(7);
        tri->gifTag = PACKET_GIF_TRI;
        tri->gifRegs = PACKET_TRI_REGS;
        tri->prim = prim;
        FILL_TRI(tri, color[i][0], color[i][1], color[i][2], tex0Pair[i]);
        Packet_Add(tri, z, layer);
        layer++;
    }
}

void Surface_QueueLitTriClipped(ClipVtx *poly, s32 unused, u64 *tex0, VuVec *fade, s32 offset) {
    IVec4 pos[POLY_MAX];
    VuVec st[POLY_MAX];
    VuVec *plane = gSurface->planes;
    s32 num = 3;
    s32 i;

    for (i = 0; i < VIEW_PLANE_NUM; i++) {
        num = ClipPoly_ClipPlane((s32)poly, poly, plane[i], num);
    }
    if (num == 0) {
        return;
    }
    ClipPoly_ProjectCur(pos, st, poly, num);
    for (i = 2; i < num; i++) {
        Surface_AddLitTri(pos[0], pos[i - 1], pos[i], poly[0].color, poly[i - 1].color, poly[i].color, st[0], st[i - 1],
                          st[i], 0, (pos[0][2] >> 8) - offset, tex0, fade, 2);
    }
}

void Surface_SetColor(f32 *color) {
    sceVu0CopyVector(gSurface->light.param.color, color);
}

void Surface_SetDiffuse(f32 *color) {
    sceVu0CopyVector(gSurface->light.param.diffuse, color);
}

void Surface_SetLight(f32 *dir) {
    sceVu0CopyVector(gSurface->light.param.light, dir);
}

void Surface_SetAnimSpeed(f32 speed) {
    gSurface->light.param.animSpeed = speed;
}

void Surface_SetStrength(f32 strength) {
    gSurface->light.param.strength = strength;
}

SurfaceParam *Surface_GetParam(void) {
    if (gSurface == NULL) {
        return NULL;
    }
    return &gSurface->light.param;
}

void Surface_QueueLitTri(ClipVtx *poly, s32 unused, u64 *tex0, VuVec *fade, s32 offset) {
    IVec4 pos[3];
    VuVec st[3];

    ClipPoly_ProjectCur(pos, st, poly, 3);
    if (!Surface_IsOffScreen(pos[0]) || !Surface_IsOffScreen(pos[1]) || !Surface_IsOffScreen(pos[2])) {
        Surface_AddLitTri(pos[0], pos[1], pos[2], poly[0].color, poly[1].color, poly[2].color, st[0], st[1], st[2], 0,
                          (pos[0][2] >> 8) - offset, tex0, fade, 2);
    }
}

/* The same without the sorting by depth: written straight into the packet. */
__inline__ void Surface_WriteLitTri(s32 *posA, s32 *posB, s32 *posC, f32 *colA, f32 *colB, f32 *colC, f32 *stA, f32 *stB,
                                    f32 *stC, s32 layer, u64 *tex0Pair, VuVec *fade, s32 num) {
    u64 tex0Copy[2];
    IVec4 color[2][3];
    s32 isBlended = 1;
    s32 i;

    if (colA[3] <= 0.0f && colB[3] <= 0.0f && colC[3] <= 0.0f) {
        return;
    }
    if (fade[0][3] <= 0.01f && fade[1][3] <= 0.01f && fade[2][3] <= 0.01f) {
        num = 1;
    }
    tex0Copy[0] = tex0Pair[0];
    tex0Copy[1] = tex0Pair[1];
    if (layer < 0) {
        layer = 0;
        isBlended = 0;
    }
    Vec4_ToInt(color[0][0], colA);
    Vec4_ToInt(color[0][1], colB);
    Vec4_ToInt(color[0][2], colC);
    Vec4_ToInt(color[1][0], colA);
    Vec4_ToInt(color[1][1], colB);
    Vec4_ToInt(color[1][2], colC);
    color[1][0][3] = color[1][0][3] * fade[0][3];
    color[1][1][3] = color[1][1][3] * fade[1][3];
    color[1][2][3] = color[1][2][3] * fade[2][3];
    for (i = 0; i < num; i++) {
        DirectTri *tri = (DirectTri *)func_0028B1A8();
        s8 context = i;

        tri->prim = 0x1B | ((u64)isBlended << 6) | ((s64)context << 9);
        tri->gifTag = PACKET_GIF_TRI;
        tri->gifRegs = PACKET_TRI_REGS + (context << 4);
        FILL_TRI(tri, color[i][0], color[i][1], color[i][2], tex0Copy[i]);
        func_0028B1C0((u64 *)(tri + 1));
    }
}
