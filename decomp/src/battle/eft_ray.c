#include "common.h"
#include "battle/battle_scene.h"
#include "battle/eft_ray.h"
#include "battle/eft_task.h"
#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/*
 * Rays of light around one point: up to thirty long pictures that turn around it, each growing in length, then in
 * width. A bundle of rays belongs to one task and is described by a table.
 */

#define RAY_NUM 30
#define TEX_NUM 3
#define RAY_TASK_NUM 30
#define BUNDLE_TASK_NUM 10

#define PI 3.1415927f

/* Bits of a ray. */
#define RAY_SHOWN 1
#define RAY_FADES 2
#define RAY_END 4
#define RAY_FULL 8 /* long enough: now it grows in width */

/* Bits of a bundle. */
#define BUNDLE_FADES 2
#define BUNDLE_END 4

typedef struct {
    VuVec pos;
    f32 angle; /* 0x10 */
    f32 turn;
    f32 alpha;
    f32 alphaStep;
    f32 grown; /* 0x20: 0 to 1 */
    f32 widthRate;
    f32 size;
    f32 width;
    f32 widthSpeed; /* 0x30 */
    f32 widthMax;
    f32 length;
    f32 speed;
    f32 fullAt; /* 0x40 */
    f32 slowDown;
    s32 flags;
    u8 kind;
    s32 layer; /* 0x50 */
    s32 delay;
    s32 side;
    u8 color[4];
    TexEntry *tex; /* 0x60 */
} Ray; /* 0x70 */

typedef struct {
    EftTask *ray[RAY_NUM];
    s32 texIdx; /* 0x78 */
    TexEntry *tex;
} RaySet; /* 0x80 */

typedef struct {
    TexEntry *tex[TEX_NUM]; /* sent to the graphics chip in every picture */
    EftGroup *group;
} RayWork;

typedef struct {
    f32 x;
    f32 y;
    f32 z;
    f32 w;
} __attribute__((aligned(16))) RayVec;

typedef struct {
    s32 x;
    s32 y;
    s32 z;
    s32 w;
} RayPos;

typedef struct {
    RaySet set;
    RayBundleParam param; /* 0x80 */
    VuVec pos __attribute__((aligned(16))); /* 0xA0 */
    f32 size; /* 0xB0 */
    s32 time;
    s32 flags;
} RayBundle; /* 0xC0 */

typedef struct {
    EftGroup *group;
} RayBundleWork;

void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
s32 EftHeap_GetCur(void);
extern VuMtx *D_00387A34; /* the camera: from the world to the view */

void func_0029D920(VuMtx mtx);

s32 EftRay_AddTex(TexEntry *tex);
void EftRay_RemoveTex(s32 idx);
void EftRay_TaskUpdate(EftTask *task);
void EftRay_TaskInit(EftTask *task, void *param);
void EftRay_TaskTerm(EftTask *task);
void EftRay_TaskReset(EftTask *task);
void EftRay_TaskDraw(EftTask *task);
void EftRay_Init(EftTask *task, void *param);
void EftRay_Term(EftTask *task);
void EftRay_Update(EftTask *task);
void EftRay_Draw(Ray *ray);
void EftRay_DrawQuad(VuVec *quad, VuVec *st, u8 rA, u8 gA, u8 bA, u8 aA, u8 rB, u8 gB, u8 bB, u8 aB, VuMtx mtx, s32 layer,
                     TexEntry *tex, f32 unused);
void EftRay_DrawPoly(PolyVtx *poly, VuMtx mtx, TexEntry *tex, s32 layer, s32 z, s32 clut);
void EftRayBundle_TaskUpdate(EftTask *task);
void EftRayBundle_TaskInit(EftTask *task, void *param);
void EftRayBundle_TaskTerm(EftTask *task);
void EftRayBundle_TaskReset(EftTask *task);
void EftRayBundle_TaskDraw(EftTask *task);
void EftRayBundle_Init(EftTask *task, void *param);
void EftRayBundle_Term(EftTask *task);
void EftRayBundle_Update(EftTask *task);
void EftRaySet_AddTable(RaySet *set, RayParam *table, s32 num, s32 side, s32 kind);

EftClass gEftRayGroupClass = { EftRay_Update, EftRay_Init, EftRay_Term, NULL, NULL, NULL };
EftClass gEftRayClass = { EftRay_TaskUpdate, EftRay_TaskInit, EftRay_TaskTerm, NULL, EftRay_TaskReset, EftRay_TaskDraw };
EftClass gEftRayBundleGroupClass = { EftRayBundle_Update, EftRayBundle_Init, EftRayBundle_Term, NULL, NULL, NULL };
EftClass gEftRayBundleClass = {
    EftRayBundle_TaskUpdate, EftRayBundle_TaskInit, EftRayBundle_TaskTerm, NULL, EftRayBundle_TaskReset, EftRayBundle_TaskDraw,
};

RayWork *gEftRay = NULL;
RayBundleWork *gEftRayBundle = NULL;

void EftRaySet_Init(RaySet *set, TexEntry *tex) {
    memset(set, 0, sizeof(RaySet));
    set->tex = tex;
    set->texIdx = EftRay_AddTex(tex);
}

void EftRaySet_Term(RaySet *set) {
    Ray *ray;
    s32 i;

    for (i = 0; i < RAY_NUM; i++) {
        if (set->ray[i] != NULL) {
            ray = set->ray[i]->work;
            ray->flags |= RAY_END;
        }
    }
    EftRay_RemoveTex(set->texIdx);
    memset(set, 0, sizeof(RaySet));
}

void EftRaySet_Add(RaySet *set, RayParam *param) {
    EftTask *task;

    param->tex = set->tex;
    task = func_001F3398(gEftRay->group, &gEftRayClass, param);
    if (task != NULL) {
        set->ray[*(u16 *)task->unk2] = task;
    }
}

void EftRaySet_SetPos(RaySet *set, f32 *pos) {
    s32 i;

    for (i = 0; i < RAY_NUM; i++) {
        if (set->ray[i] != NULL) {
            Vec4_Copy(((Ray *)set->ray[i]->work)->pos, pos);
        }
    }
}

void EftRaySet_SetSize(RaySet *set, f32 size) {
    s32 i;

    for (i = 0; i < RAY_NUM; i++) {
        if (set->ray[i] != NULL) {
            ((Ray *)set->ray[i]->work)->size = size;
        }
    }
}

s32 EftRaySet_IsShown(RaySet *set) {
    s32 i;

    for (i = 0; i < RAY_NUM; i++) {
        if (set->ray[i] != NULL) {
            if (((Ray *)set->ray[i]->work)->flags & RAY_SHOWN) {
                return 1;
            }
        }
    }
    return 0;
}

void EftRaySet_FadeOut(RaySet *set, s32 time) {
    Ray *ray;
    s32 i;

    for (i = 0; i < RAY_NUM; i++) {
        if (set->ray[i] != NULL) {
            ray = set->ray[i]->work;
            if (!(ray->flags & RAY_FADES)) {
                ray->flags |= RAY_FADES;
                ray->alphaStep = 1.0f / time;
            }
        }
    }
}

s32 EftRay_AddTex(TexEntry *tex) {
    s32 ret = -1;
    s32 i;

    for (i = 0; i < TEX_NUM; i++) {
        if (gEftRay->tex[i] == NULL) {
            gEftRay->tex[i] = tex;
            ret = i;
            break;
        }
    }
    return ret;
}

void EftRay_RemoveTex(s32 idx) {
    if ((u32)idx >= TEX_NUM) {
        idx = 0;
    }
    gEftRay->tex[idx] = NULL;
}

void EftRay_Init(EftTask *task, void *param) {
    gEftRay = EftHeap_Alloc(EftHeap_GetCur(), sizeof(RayWork));
    memset(gEftRay, 0, sizeof(RayWork));
    gEftRay->group = func_001F3048(task, RAY_TASK_NUM, sizeof(Ray));
}

void EftRay_Term(EftTask *task) {
    if (gEftRay != NULL) {
        EftHeap_Free(EftHeap_GetCur(), gEftRay);
        gEftRay = NULL;
    }
}

void EftRay_Update(EftTask *task) {
    s32 i;

    if (task->group->first != NULL) {
        for (i = 0; i < TEX_NUM; i++) {
            if (gEftRay->tex[i] != NULL) {
                gEftRay->tex[i]->tex0 = func_001F3830(gEftRay->tex[i], 1, 0);
            }
        }
    }
}

void EftRay_TaskInit(EftTask *task, void *arg) {
    Ray *ray = task->work;
    RayParam *param = arg;

    memset(ray, 0, sizeof(Ray));
    ray->flags = RAY_SHOWN;
    ray->angle = param->angle / 180.0f * PI;
    ray->turn = param->turn;
    ray->alpha = 1.0f;
    ray->grown = 0.0f;
    ray->widthRate = 1.0f;
    ray->size = 1.0f;
    ray->tex = param->tex;
    ray->width = param->width;
    ray->widthSpeed = param->widthSpeed;
    ray->widthMax = param->widthMax;
    ray->length = param->length;
    ray->speed = param->speed;
    ray->fullAt = param->fullAt;
    ray->slowDown = param->slowDown;
    ray->delay = param->delay;
    ray->color[0] = param->color[0];
    ray->color[1] = param->color[1];
    ray->color[2] = param->color[2];
    ray->color[3] = param->color[3];
    ray->layer = param->layer;
    ray->side = param->side;
    ray->kind = param->kind;
}

void EftRay_TaskTerm(EftTask *task) {
    Ray *ray = task->work;

    ray->flags &= ~RAY_SHOWN;
}

void EftRay_TaskUpdate(EftTask *task) {
    Ray *ray = task->work;

    if (BtlScene_IsEffectStopped(ray->side, ray->kind)) {
        return;
    }
    ray->delay--;
    if (ray->delay > 0) {
        return;
    }
    ray->delay = 0;
    ray->grown += ray->speed;
    if (ray->grown > 1.0f) {
        ray->grown = 1.0f;
    }
    if (ray->grown >= ray->fullAt && !(ray->flags & RAY_FULL)) {
        ray->flags |= RAY_FULL;
        ray->speed *= ray->slowDown;
    }
    if (ray->flags & RAY_FULL) {
        ray->widthRate += ray->widthSpeed;
        if (ray->widthRate <= ray->widthMax) {
            ray->widthRate = ray->widthMax;
        }
    }
    ray->angle += ray->turn;
    ray->angle = Mathf_WrapAngle(ray->angle);
    if (ray->flags & RAY_FADES) {
        ray->alpha -= ray->alphaStep;
        if (ray->alpha <= 0.0f) {
            ray->flags &= ~RAY_SHOWN;
        }
    }
    if (ray->flags & RAY_END) {
        func_001F3638(task);
    }
}

void EftRay_TaskReset(EftTask *task) {
    func_001F3638(task);
}

void EftRay_TaskDraw(EftTask *task) {
    Ray *ray = task->work;

    if (BtlScene_IsEffectHidden(ray->side, ray->kind)) {
        return;
    }
    if (ray->flags & RAY_SHOWN) {
        EftRay_Draw(ray);
    }
}

void EftRay_Draw(Ray *ray) {
    VuMtx mtx;
    VuMtx screen;
    VuMtx view;
    RayVec quad[4];
    RayVec corner[4] = {
        { -1.0f, -1.0f, 1.0f, 1.0f },
        { 1.0f, -1.0f, 1.0f, 1.0f },
        { -1.0f, 0.01f, 0.0f, 1.0f },
        { 1.0f, 0.01f, 0.0f, 1.0f },
    };
    RayVec st[4] = {
        { 0.0f, 0.05f, 1.0f, 1.0f },
        { 1.0f, 0.05f, 1.0f, 1.0f },
        { 0.0f, 1.0f, 1.0f, 1.0f },
        { 1.0f, 1.0f, 1.0f, 1.0f },
    };
    RayVec pos;
    VuVec out;
    RayVec scale;
    s32 i;

    if (ray->delay > 0) {
        return;
    }
    func_0029D920(screen);
    Mtx_StoreIdentity(mtx);
    Mtx_StoreIdentity(view);
    Mtx_InverseRT(mtx, *D_00387A34);
    mtx[3][0] = 0.0f;
    mtx[3][1] = 0.0f;
    mtx[3][2] = 0.0f;
    Mtx_Mul(view, view, mtx);
    view[3][0] = view[3][1] = view[3][2] = 0.0f;
    for (i = 0; i < 4; i++) {
        pos.x = *(f32 *)((u32)&corner[0].x + (i << 4));
        pos.y = *(f32 *)((u32)&corner[0].y + (i << 4));
        pos.z = *(f32 *)((u32)&corner[0].z + (i << 4));
        pos.w = *(f32 *)((u32)&corner[0].w + (i << 4));
        Mtx_StoreIdentity(mtx);
        scale.x = (ray->width * ray->widthRate + 0.0f) * ray->size;
        scale.y = (ray->length * ray->grown + 0.0f) * ray->size;
        scale.z = ray->grown * -10.0f * ray->size;
        scale.w = 1.0f;
        Mtx_ScaleDiag(mtx, mtx, &scale.x);
        Mtx_RotateZ(mtx, mtx, ray->angle);
        Mtx_MulVec4(out, mtx, &pos.x);
        Mtx_MulVec4(&quad[i].x, view, out);
        Vec4_Add(&quad[i].x, &quad[i].x, ray->pos);
        *(f32 *)((u32)&quad[0].w + (i << 4)) = 1.0f;
    }
    EftRay_DrawQuad((VuVec *)quad, (VuVec *)st, ray->color[0], ray->color[1], ray->color[2], ray->color[3] * ray->alpha, ray->color[0],
                    ray->color[1], ray->color[2], ray->color[3] * ray->alpha, screen, ray->layer, ray->tex, 4.0f);
}

void EftRay_DrawQuad(VuVec *quad, VuVec *st, u8 rA, u8 gA, u8 bA, u8 aA, u8 rB, u8 gB, u8 bB, u8 aB, VuMtx mtx, s32 layer,
                     TexEntry *tex, f32 unused) {
    PolyVtx poly;
    VuVec colorA;
    VuVec colorB;
    IVec4 pos[4];
    s32 z;

    Mtx_ProjectPoints((s32 *)pos, mtx, quad, 4, 1);
    z = (pos[0][2] + pos[2][2] + (pos[3][2] + pos[1][2])) >> 10;
    Vec4_Set(colorA, rA, gA, bA, aA);
    Vec4_Set(colorB, rB, gB, bB, aB);
    Vec4_Copy(poly.pos[0], quad[0]);
    Vec4_Copy(poly.pos[1], quad[1]);
    Vec4_Copy(poly.pos[2], quad[2]);
    Vec4_Copy(poly.st[0], st[0]);
    Vec4_Copy(poly.st[1], st[1]);
    Vec4_Copy(poly.st[2], st[2]);
    Vec4_Copy(poly.color[0], colorA);
    Vec4_Copy(poly.color[1], colorA);
    Vec4_Copy(poly.color[2], colorB);
    EftRay_DrawPoly(&poly, mtx, tex, layer, z, 0);
    Vec4_Copy(poly.pos[0], quad[1]);
    Vec4_Copy(poly.pos[1], quad[2]);
    Vec4_Copy(poly.pos[2], quad[3]);
    Vec4_Copy(poly.st[0], st[1]);
    Vec4_Copy(poly.st[1], st[2]);
    Vec4_Copy(poly.st[2], st[3]);
    Vec4_Copy(poly.color[0], colorA);
    Vec4_Copy(poly.color[1], colorB);
    Vec4_Copy(poly.color[2], colorB);
    EftRay_DrawPoly(&poly, mtx, tex, layer, z, 0);
}

static __inline__ PacketLink *EftRay_GetOrder(s32 z, s32 layer) {
    if (z < 0) {
        return &gPacketOrder[0][layer];
    }
    if (z >= ORDER_NUM) {
        return &gPacketOrder[ORDER_NUM - 1][layer];
    }
    return &gPacketOrder[z][layer];
}

/* One register of the graphics chip as a packet of its own. */
#define RAY_ADD_REG(regValue, regNum, z, layer) \
    { \
        PacketLink *order = EftRay_GetOrder(z, layer); \
        PacketReg *packet = (PacketReg *)gPacketCur; \
\
        gPacketCur += sizeof(PacketReg); \
        packet->tag = PACKET_TAG(2); \
        packet->gifTag = PACKET_GIF_REG; \
        packet->gifRegs = 0xE; \
        packet->value = regValue; \
        packet->reg = regNum; \
        order->next->next = (PacketLink *)packet; \
        order->next = (PacketLink *)packet; \
    }

void EftRay_DrawPoly(PolyVtx *poly, VuMtx mtx, TexEntry *tex, s32 layer, s32 z, s32 clut) {
    RayPos pos[POLY_MAX];
    VuVec st[POLY_MAX];
    PacketTri *tri;
    VuVec *plane;
    s32 num;
    s32 i;
    u64 blend;

    num = 3;
    plane = ViewClip_GetPlanes();
    if (z < 0) {
        z = ORDER_Z_MAX;
    }
    for (i = 0; i < VIEW_PLANE_NUM; i++) {
        num = PolyVtx_ClipPlane(plane[i], num, poly);
    }
    if (num == 0) {
        return;
    }
    Mtx_ProjectPointsStq((s32 *)pos, st, mtx, poly->pos, poly->st, num);
    for (i = 2; i < num; i++) {
        blend = 0x48;
        if (pos[0].z > ORDER_Z_MAX) {
            pos[0].z = ORDER_Z_MAX;
        }
        if (pos[i - 1].z > ORDER_Z_MAX) {
            pos[i - 1].z = ORDER_Z_MAX;
        }
        if (pos[i].z > ORDER_Z_MAX) {
            pos[i].z = ORDER_Z_MAX;
        }
        tri = (PacketTri *)gPacketCur;
        gPacketCur += sizeof(PacketTri);
        tri->prim = 0x1B | POLY_ALPHA_BLEND;
        tri->tag = PACKET_TAG(7);
        tri->gifTag = PACKET_GIF_TRI;
        tri->gifRegs = PACKET_TRI_REGS;
        tri->vtx[0].r = poly->color[0][0];
        tri->vtx[0].g = poly->color[0][1];
        tri->vtx[0].b = poly->color[0][2];
        tri->vtx[0].a = poly->color[0][3];
        tri->vtx[0].q = st[0][2];
        tri->vtx[1].r = poly->color[i - 1][0];
        tri->vtx[1].g = poly->color[i - 1][1];
        tri->vtx[1].b = poly->color[i - 1][2];
        tri->vtx[1].a = poly->color[i - 1][3];
        tri->vtx[1].q = st[i - 1][2];
        tri->vtx[2].r = poly->color[i][0];
        tri->vtx[2].g = poly->color[i][1];
        tri->vtx[2].b = poly->color[i][2];
        tri->vtx[2].a = poly->color[i][3];
        tri->vtx[2].q = st[i][2];
        tri->vtx[0].x = pos[0].x;
        tri->vtx[0].y = pos[0].y;
        tri->vtx[0].z = pos[0].z;
        tri->vtx[0].f = 0xFF;
        tri->vtx[1].x = pos[i - 1].x;
        tri->vtx[1].y = pos[i - 1].y;
        tri->vtx[1].z = pos[i - 1].z;
        tri->vtx[1].f = 0xFF;
        tri->vtx[2].x = pos[i].x;
        tri->vtx[2].y = pos[i].y;
        tri->vtx[2].z = pos[i].z;
        tri->vtx[2].f = 0xFF;
        tri->vtx[0].s = st[0][0];
        tri->vtx[0].t = st[0][1];
        tri->vtx[1].s = st[i - 1][0];
        tri->vtx[1].t = st[i - 1][1];
        tri->vtx[2].s = st[i][0];
        tri->vtx[2].t = st[i][1];
        tri->tex0 = tex->tex0 + ((u64)(tex->image->clutBlocks * clut) << 37);
        if (layer == 2) {
            RAY_ADD_REG(0x42, 0x42, z, 1);
            Packet_Add(tri, z, 1);
            RAY_ADD_REG(blend, 0x42, z, 1);
        } else {
            Packet_Add(tri, z, layer);
        }
    }
}

void EftRayBundle_Clear(EftTask **slot) {
    *slot = NULL;
}

void EftRayBundle_Start(EftTask **slot, RayBundleParam *param) {
    if (*slot == NULL) {
        *slot = func_001F3398(gEftRayBundle->group, &gEftRayBundleClass, param);
    }
}

void EftRayBundle_FadeOut(EftTask **slot, s32 time) {
    RayBundle *bundle;

    if (*slot != NULL) {
        bundle = (*slot)->work;
        bundle->time = time;
        bundle->flags |= BUNDLE_FADES;
    }
}

void EftRayBundle_End(EftTask **slot) {
    RayBundle *bundle;

    if (*slot != NULL) {
        bundle = (*slot)->work;
        bundle->flags |= BUNDLE_END;
    }
}

void EftRayBundle_SetPos(EftTask **slot, f32 *pos) {
    if (*slot != NULL) {
        Vec4_Copy(((RayBundle *)(*slot)->work)->pos, pos);
    }
}

void EftRayBundle_SetSize(EftTask **slot, f32 size) {
    if (*slot != NULL) {
        ((RayBundle *)(*slot)->work)->size = size;
    }
}

void EftRayBundle_Init(EftTask *task, void *param) {
    gEftRayBundle = EftHeap_Alloc(EftHeap_GetCur(), sizeof(RayBundleWork));
    gEftRayBundle->group = NULL;
    gEftRayBundle->group = func_001F3048(task, BUNDLE_TASK_NUM, sizeof(RayBundle));
}

void EftRayBundle_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gEftRayBundle);
    gEftRayBundle = NULL;
}

void EftRayBundle_Update(EftTask *task) {
}

void EftRayBundle_TaskInit(EftTask *task, void *arg) {
    RayBundle *bundle = task->work;
    RayBundleParam *param = arg;

    memset(bundle, 0, sizeof(RayBundle));
    bundle->param = *param;
    bundle->size = 1.0f;
    EftRaySet_Init(&bundle->set, param->tex);
    EftRaySet_AddTable(&bundle->set, param->table->ray, param->table->num, param->side, param->kind);
}

void EftRayBundle_TaskTerm(EftTask *task) {
    EftRaySet_Term(task->work);
}

void EftRayBundle_TaskReset(EftTask *task) {
    func_001F3638(task);
}

void EftRayBundle_TaskUpdate(EftTask *task) {
    RayBundle *bundle = task->work;

    EftRaySet_SetSize(&bundle->set, bundle->size);
    EftRaySet_SetPos(&bundle->set, bundle->pos);
    if (bundle->flags & BUNDLE_FADES) {
        EftRaySet_FadeOut(&bundle->set, bundle->time);
    }
    if (bundle->flags & BUNDLE_END) {
        func_001F3638(task);
    }
}

void EftRayBundle_TaskDraw(EftTask *task) {
}

void EftRaySet_AddTable(RaySet *set, RayParam *table, s32 num, s32 side, s32 kind) {
    RayParam param;
    s32 i;

    for (i = 0; i < num; i++, table++) {
        param.angle = table->angle;
        param.turn = table->turn;
        param.length = table->length;
        param.width = table->width;
        param.speed = table->speed;
        param.widthSpeed = table->widthSpeed;
        param.widthMax = table->widthMax;
        param.fullAt = table->fullAt;
        param.slowDown = table->slowDown;
        param.layer = table->layer;
        param.delay = table->delay;
        param.color[0] = table->color[0];
        param.color[1] = table->color[1];
        param.color[2] = table->color[2];
        param.color[3] = table->color[3];
        param.side = side;
        param.kind = kind;
        EftRaySet_Add(set, &param);
    }
}
