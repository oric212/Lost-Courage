#include "common.h"
#include "gfx/eft_model.h"
#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "sys/gs.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/*
 * Draws the models of the effects, triangle by triangle: each corner's colour times the model's, its texture
 * coordinates scaled and moved. "Draw" sorts the triangles by depth, "Write" sends them at once.
 */

#define MODEL_CLAMPS 0x1
#define MODEL_WRITES_DEPTH 0x2
#define MODEL_FAR_FIRST 0x4
#define MODEL_CLIPS 0x8 /* cuts what crosses the edge of the view */
#define SCREEN_MAX 0xFFEF

void Mtx24_Get(VuMtx mtx);
void func_00312668(f32 *out, f32 *a, f32 *b); /* product of each part (guess) */

s32 ModelPoly_ClipPlane(f32 *plane, s32 num, PolyVtx *poly);
void ModelPoly_Draw(PolyVtx *poly, VuMtx mtx, u8 isTextured, s32 layer, u8 isClamped, u8 writesDepth, u8 isFarFirst,
                    u64 tex0, s32 offset);
void ModelPoly_Write(PolyVtx *poly, VuMtx mtx, u64 tex0, u8 isBlended);
void ModelTri_Draw(s32 *posA, s32 *posB, s32 *posC, f32 *colorA, f32 *colorB, f32 *colorC, f32 *stA, f32 *stB, f32 *stC,
                   u8 isClamped, u8 writesDepth, u8 isTextured, s32 layer, s32 z, u64 tex0);
void ModelTri_Write(s32 *posA, s32 *posB, s32 *posC, f32 *colorA, f32 *colorB, f32 *colorC, f32 *stA, f32 *stB,
                    f32 *stC, u64 tex0, u8 isBlended);
s32 ModelTri_IsOffScreen(s32 *pos);
void EftModel_DrawClipped(EftModel *model);
void EftModel_WriteClipped(EftModel *model, u8 isBlended);
void EftModel_DrawWhole(EftModel *model);
void EftModel_WriteWhole(EftModel *model, u8 isBlended);

void EftModel_Init(EftModel *model, void *arg) {
    EftModelFile *file = arg;

    memset(model, 0, sizeof(EftModel));
    model->file = file;
    model->mesh = file->mesh;
    model->tri = (ModelTri *)((u8 *)file + file->triOfs);
    model->vtx = (ModelVtx *)((u8 *)file + file->vtxOfs);
    model->r = 0x80;
    model->g = 0x80;
    model->b = 0x80;
    model->a = 0x80;
    model->range = 1.0f;
    sceVu0UnitMatrix(model->mtx);
}

void EftModel_SetTex(EftModel *model, TexSet *tex) {
    model->tex = tex;
}

void EftModel_SetMtx(EftModel *model, VuMtx mtx) {
    sceVu0CopyMatrix(model->mtx, mtx);
}

void EftModel_Copy(EftModel *model, EftModel *from) {
    *model = *from;
}

void EftModel_SetLayer(EftModel *model, s32 value) {
    model->layer = value;
}

void EftModel_SetFrame(EftModel *model, s32 value) {
    model->frame = value;
}

void EftModel_SetClip(EftModel *model, u8 isOn) {
    model->flags &= ~MODEL_CLIPS;
    if (isOn) {
        model->flags |= MODEL_CLIPS;
    }
}

void EftModel_SetClamp(EftModel *model, u8 isOn) {
    model->flags &= ~MODEL_CLAMPS;
    if (isOn) {
        model->flags |= MODEL_CLAMPS;
    }
}

void EftModel_SetDepthWrite(EftModel *model, u8 isOn) {
    model->flags &= ~MODEL_WRITES_DEPTH;
    if (isOn) {
        model->flags |= MODEL_WRITES_DEPTH;
    }
}

void EftModel_SetFarFirst(EftModel *model, u8 isOn) {
    model->flags &= ~MODEL_FAR_FIRST;
    if (isOn) {
        model->flags |= MODEL_FAR_FIRST;
    }
}

void EftModel_SetOffset(EftModel *model, s32 value) {
    model->offset = value;
}

void EftModel_SetScroll(EftModel *model, f32 s, f32 t) {
    model->scroll[0] = s;
    model->scroll[1] = t;
    model->scroll[2] = 1.0f;
    model->scroll[3] = 0.0f;
}

void EftModel_SetRange(EftModel *model, f32 range) {
    model->range = range;
}

void EftModel_SetColor(EftModel *model, u8 r, u8 g, u8 b, u8 a) {
    model->r = r;
    model->g = g;
    model->b = b;
    model->a = a;
}

void EftModel_Draw(EftModel *model) {
    if (model->flags & MODEL_CLIPS) {
        EftModel_DrawClipped(model);
    } else {
        EftModel_DrawWhole(model);
    }
}

void EftModel_Write(EftModel *model, u8 isBlended) {
    if (model->flags & MODEL_CLIPS) {
        EftModel_WriteClipped(model, isBlended);
    } else {
        EftModel_WriteWhole(model, isBlended);
    }
}

#define MODEL_SET_COLOR(color, model) \
    (color)[0] = (model)->r * (1.0f / 128.0f); \
    (color)[1] = (model)->g * (1.0f / 128.0f); \
    (color)[2] = (model)->b * (1.0f / 128.0f); \
    (color)[3] = (model)->a * (1.0f / 128.0f)

#define MODEL_SET_SCROLL(vec, model) \
    (vec)[0] = (model)->scroll[0]; \
    (vec)[1] = (model)->scroll[1]; \
    (vec)[2] = 0.0f; \
    (vec)[3] = 0.0f

/* Triangles that cross the edge of the view are cut. */
void EftModel_DrawClipped(EftModel *model) {
    PolyVtx poly;
    VuMtx mtx;
    VuVec color;
    VuVec scroll;
    f32 range;
    s32 meshNum;
    ModelMesh *mesh;
    ModelTri *tris;
    ModelVtx *vtx;
    TexSet *tex;
    s32 layer;
    s32 offset;
    u8 isClamped;
    u8 writesDepth;
    u8 isFarFirst;
    u64 tex0 = 0;
    s32 i;
    s32 j;

    MODEL_SET_COLOR(color, model);
    MODEL_SET_SCROLL(scroll, model);
    meshNum = model->file->meshNum;
    mesh = model->mesh;
    tris = model->tri;
    isClamped = model->flags & MODEL_CLAMPS;
    writesDepth = model->flags & MODEL_WRITES_DEPTH;
    isFarFirst = model->flags & MODEL_FAR_FIRST;
    vtx = model->vtx;
    tex = model->tex;
    layer = model->layer;
    offset = model->offset;
    range = model->range;
    Mtx24_Get(mtx);
    for (i = 0; i < meshNum; i++, mesh++) {
        ModelTri *tri = &tris[mesh->first];

        for (j = 0; j < mesh->triNum; j++, tri++) {
            ModelVtx *a = &vtx[tri->vtx[0]];
            ModelVtx *b = &vtx[tri->vtx[1]];
            ModelVtx *c = &vtx[tri->vtx[2]];
            u8 isTextured;

            sceVu0ApplyMatrix(poly.pos[0], model->mtx, a->pos);
            sceVu0ApplyMatrix(poly.pos[1], model->mtx, b->pos);
            sceVu0ApplyMatrix(poly.pos[2], model->mtx, c->pos);
            sceVu0ScaleVector(poly.st[0], a->st, range);
            sceVu0ScaleVector(poly.st[1], b->st, range);
            sceVu0ScaleVector(poly.st[2], c->st, range);
            sceVu0AddVector(poly.st[0], poly.st[0], scroll);
            sceVu0AddVector(poly.st[1], poly.st[1], scroll);
            sceVu0AddVector(poly.st[2], poly.st[2], scroll);
            func_00312668(poly.color[0], a->color, color);
            func_00312668(poly.color[1], b->color, color);
            func_00312668(poly.color[2], c->color, color);
            isTextured = 0;
            if (tri->tex >= 0 && tex != NULL) {
                isTextured = 1;
                tex0 = tex->entry[tri->tex + model->frame].tex0;
            }
            poly.st[0][2] = 1.0f;
            poly.st[0][3] = 0.0f;
            poly.st[1][2] = 1.0f;
            poly.st[1][3] = 0.0f;
            poly.st[2][2] = 1.0f;
            poly.st[2][3] = 0.0f;
            ModelPoly_Draw(&poly, mtx, isTextured, layer, isClamped, writesDepth, isFarFirst, tex0, offset);
        }
    }
}

void EftModel_WriteClipped(EftModel *model, u8 isBlended) {
    PolyVtx poly;
    VuMtx mtx;
    VuVec color;
    VuVec scroll;
    f32 range;
    s32 meshNum;
    ModelMesh *mesh;
    ModelTri *tris;
    ModelVtx *vtx;
    TexSet *tex;
    s32 i;
    s32 j;

    MODEL_SET_COLOR(color, model);
    MODEL_SET_SCROLL(scroll, model);
    meshNum = model->file->meshNum;
    mesh = model->mesh;
    tris = model->tri;
    vtx = model->vtx;
    tex = model->tex;
    range = model->range;
    Mtx24_Get(mtx);
    for (i = 0; i < meshNum; i++, mesh++) {
        ModelTri *tri = &tris[mesh->first];

        for (j = 0; j < mesh->triNum; j++, tri++) {
            ModelVtx *a = &vtx[tri->vtx[0]];
            ModelVtx *b = &vtx[tri->vtx[1]];
            ModelVtx *c = &vtx[tri->vtx[2]];
            u64 tex0;

            sceVu0ApplyMatrix(poly.pos[0], model->mtx, a->pos);
            sceVu0ApplyMatrix(poly.pos[1], model->mtx, b->pos);
            sceVu0ApplyMatrix(poly.pos[2], model->mtx, c->pos);
            sceVu0ScaleVector(poly.st[0], a->st, range);
            sceVu0ScaleVector(poly.st[1], b->st, range);
            sceVu0ScaleVector(poly.st[2], c->st, range);
            sceVu0AddVector(poly.st[0], poly.st[0], scroll);
            sceVu0AddVector(poly.st[1], poly.st[1], scroll);
            sceVu0AddVector(poly.st[2], poly.st[2], scroll);
            func_00312668(poly.color[0], a->color, color);
            func_00312668(poly.color[1], b->color, color);
            func_00312668(poly.color[2], c->color, color);
            tex0 = tex->entry[tri->tex + model->frame].tex0;
            poly.st[0][2] = 1.0f;
            poly.st[0][3] = 0.0f;
            poly.st[1][2] = 1.0f;
            poly.st[1][3] = 0.0f;
            poly.st[2][2] = 1.0f;
            poly.st[2][3] = 0.0f;
            ModelPoly_Write(&poly, mtx, tex0, isBlended);
        }
    }
}

/* Leaves out the triangles that cross the edge of the view. */
void EftModel_DrawWhole(EftModel *model) {
    VuMtx mtx;
    IVec4 screen[3];
    VuVec vtxColor[3];
    VuVec color;
    VuVec pos[3];
    VuVec st[3];
    VuVec outSt[3];
    VuVec scroll;
    f32 range;
    s32 meshNum;
    ModelMesh *mesh;
    ModelTri *tris;
    ModelVtx *vtx;
    TexSet *tex;
    s32 layer;
    s32 offset;
    u8 isClamped;
    u8 writesDepth;
    u8 isFarFirst;
    u64 tex0 = 0;
    s32 i;
    s32 j;

    MODEL_SET_COLOR(color, model);
    MODEL_SET_SCROLL(scroll, model);
    meshNum = model->file->meshNum;
    mesh = model->mesh;
    tris = model->tri;
    isClamped = model->flags & MODEL_CLAMPS;
    writesDepth = model->flags & MODEL_WRITES_DEPTH;
    isFarFirst = model->flags & MODEL_FAR_FIRST;
    vtx = model->vtx;
    tex = model->tex;
    layer = model->layer;
    offset = model->offset;
    range = model->range;
    Mtx24_Get(mtx);
    for (i = 0; i < meshNum; i++, mesh++) {
        ModelTri *tri = &tris[mesh->first];

        for (j = 0; j < mesh->triNum; j++, tri++) {
            ModelVtx *a = &vtx[tri->vtx[0]];
            ModelVtx *b = &vtx[tri->vtx[1]];
            ModelVtx *c = &vtx[tri->vtx[2]];
            s32 z;
            u8 isTextured;

            sceVu0ApplyMatrix(pos[0], model->mtx, a->pos);
            sceVu0ApplyMatrix(pos[1], model->mtx, b->pos);
            sceVu0ApplyMatrix(pos[2], model->mtx, c->pos);
            sceVu0ScaleVector(st[0], a->st, range);
            sceVu0ScaleVector(st[1], b->st, range);
            sceVu0ScaleVector(st[2], c->st, range);
            sceVu0AddVector(st[0], st[0], scroll);
            sceVu0AddVector(st[1], st[1], scroll);
            sceVu0AddVector(st[2], st[2], scroll);
            func_00312668(vtxColor[0], a->color, color);
            func_00312668(vtxColor[1], b->color, color);
            func_00312668(vtxColor[2], c->color, color);
            st[0][2] = 1.0f;
            st[0][3] = 0.0f;
            st[1][2] = 1.0f;
            st[1][3] = 0.0f;
            st[2][2] = 1.0f;
            st[2][3] = 0.0f;
            PolyVtx_Project(screen, mtx, pos, 3, outSt, st);
            z = screen[0][2] >> 8;
            if (isFarFirst) {
                z = ORDER_NUM - z;
            }
            if (z < 0 || z >= ORDER_NUM) {
                continue;
            }
            if (ModelTri_IsOffScreen(screen[0]) || ModelTri_IsOffScreen(screen[1]) || ModelTri_IsOffScreen(screen[2])) {
                continue;
            }
            isTextured = 0;
            if (tri->tex >= 0 && tex != NULL) {
                isTextured = 1;
                tex0 = tex->entry[tri->tex + model->frame].tex0;
            }
            ModelTri_Draw(screen[0], screen[1], screen[2], vtxColor[0], vtxColor[1], vtxColor[2], outSt[0], outSt[1],
                          outSt[2], isClamped, writesDepth, isTextured, layer, z + offset, tex0);
        }
    }
}

void EftModel_WriteWhole(EftModel *model, u8 isBlended) {
    VuMtx mtx;
    IVec4 screen[3];
    VuVec vtxColor[3];
    VuVec color;
    VuVec pos[3];
    VuVec st[3];
    VuVec outSt[3];
    VuVec scroll;
    f32 range;
    s32 meshNum;
    ModelMesh *mesh;
    ModelTri *tris;
    ModelVtx *vtx;
    TexSet *tex;
    s32 i;
    s32 j;

    MODEL_SET_COLOR(color, model);
    MODEL_SET_SCROLL(scroll, model);
    meshNum = model->file->meshNum;
    mesh = model->mesh;
    tris = model->tri;
    vtx = model->vtx;
    tex = model->tex;
    range = model->range;
    Mtx24_Get(mtx);
    for (i = 0; i < meshNum; i++, mesh++) {
        ModelTri *tri = &tris[mesh->first];

        for (j = 0; j < mesh->triNum; j++, tri++) {
            ModelVtx *a = &vtx[tri->vtx[0]];
            ModelVtx *b = &vtx[tri->vtx[1]];
            ModelVtx *c = &vtx[tri->vtx[2]];
            u64 tex0;

            sceVu0ApplyMatrix(pos[0], model->mtx, a->pos);
            sceVu0ApplyMatrix(pos[1], model->mtx, b->pos);
            sceVu0ApplyMatrix(pos[2], model->mtx, c->pos);
            sceVu0ScaleVector(st[0], a->st, range);
            sceVu0ScaleVector(st[1], b->st, range);
            sceVu0ScaleVector(st[2], c->st, range);
            sceVu0AddVector(st[0], st[0], scroll);
            sceVu0AddVector(st[1], st[1], scroll);
            sceVu0AddVector(st[2], st[2], scroll);
            func_00312668(vtxColor[0], a->color, color);
            func_00312668(vtxColor[1], b->color, color);
            func_00312668(vtxColor[2], c->color, color);
            st[0][2] = 1.0f;
            st[0][3] = 0.0f;
            st[1][2] = 1.0f;
            st[1][3] = 0.0f;
            st[2][2] = 1.0f;
            st[2][3] = 0.0f;
            PolyVtx_Project(screen, mtx, pos, 3, outSt, st);
            if (ModelTri_IsOffScreen(screen[0]) || ModelTri_IsOffScreen(screen[1]) || ModelTri_IsOffScreen(screen[2])) {
                continue;
            }
            tex0 = tex->entry[tri->tex + model->frame].tex0;
            ModelTri_Write(screen[0], screen[1], screen[2], vtxColor[0], vtxColor[1], vtxColor[2], outSt[0], outSt[1],
                           outSt[2], tex0, isBlended);
        }
    }
}

/* Cuts off what lies behind a plane; returns the new number of corners. */
s32 ModelPoly_ClipPlane(f32 *plane, s32 num, PolyVtx *poly) {
    PolyVtx out;
    VuVec diff;
    s32 isOutside[POLY_MAX];
    s32 numOutside = 0;
    s32 num2;
    s32 next;
    s32 i;
    f32 dist;
    f32 rate = 0.0f;

    for (i = 0; i < num; i++) {
        dist = sceVu0InnerProduct(plane, poly->pos[i]) + plane[3];
        isOutside[i] = dist < 0.0f ? 1 : 0;
        numOutside += dist < 0.0f ? 1 : 0;
    }
    if (numOutside == 0) {
        return num;
    }
    if (num == numOutside) {
        return 0;
    }
    num2 = 0;
    for (i = 0; i < num; i++) {
        next = i + 1 < num ? i + 1 : 0;
        if (!isOutside[i]) {
            sceVu0CopyVector(out.pos[num2], poly->pos[i]);
            sceVu0CopyVector(out.st[num2], poly->st[i]);
            sceVu0CopyVector(out.color[num2], poly->color[i]);
            num2++;
            if (isOutside[next]) {
                sceVu0SubVector(diff, poly->pos[i], poly->pos[next]);
                rate = (sceVu0InnerProduct(plane, poly->pos[i]) + plane[3]) / sceVu0InnerProduct(plane, diff);
                sceVu0InterVector(out.pos[num2], poly->pos[i], poly->pos[next], 1.0f - rate);
                sceVu0InterVector(out.st[num2], poly->st[i], poly->st[next], 1.0f - rate);
                sceVu0InterVector(out.color[num2], poly->color[i], poly->color[next], 1.0f - rate);
                num2++;
            }
        } else {
            if (!isOutside[next]) {
                sceVu0SubVector(diff, poly->pos[i], poly->pos[next]);
                rate = (sceVu0InnerProduct(plane, poly->pos[i]) + plane[3]) / sceVu0InnerProduct(plane, diff);
                sceVu0InterVector(out.pos[num2], poly->pos[i], poly->pos[next], 1.0f - rate);
                sceVu0InterVector(out.st[num2], poly->st[i], poly->st[next], 1.0f - rate);
                sceVu0InterVector(out.color[num2], poly->color[i], poly->color[next], 1.0f - rate);
                num2++;
            }
        }
    }
    *poly = out;
    return num2;
}

static __inline__ s32 ModelPoly_IsOff(s32 *pos) {
    if (pos[2] <= 0) {
        return 1;
    }
    if (pos[0] > SCREEN_MAX) {
        return 1;
    }
    if (pos[0] <= 0) {
        return 1;
    }
    if (pos[1] > SCREEN_MAX) {
        return 1;
    }
    if (pos[1] <= 0) {
        return 1;
    }
    return 0;
}

void ModelPoly_Draw(PolyVtx *poly, VuMtx mtx, u8 isTextured, s32 layer, u8 isClamped, u8 writesDepth, u8 isFarFirst,
                    u64 tex0, s32 offset) {
    IVec4 pos[POLY_MAX];
    VuVec st[POLY_MAX];
    VuVec *plane;
    s32 num;
    s32 z;
    s32 i;

    num = 3;
    plane = ViewClip_GetPlanes();
    for (i = 0; i < VIEW_PLANE_NUM; i++) {
        num = ModelPoly_ClipPlane(plane[i], num, poly);
    }
    if (num == 0) {
        return;
    }
    PolyVtx_Project(pos, mtx, poly->pos, num, st, poly->st);
    for (i = 2; i < num; i++) {
        z = (pos[0][2] + pos[i - 1][2] + pos[i][2]) / 3 >> 8;
        if (isFarFirst) {
            z = ORDER_NUM - z;
        }
        if (pos[0][2] > ORDER_Z_MAX) {
            pos[0][2] = ORDER_Z_MAX;
        }
        if (pos[i - 1][2] > ORDER_Z_MAX) {
            pos[i - 1][2] = ORDER_Z_MAX;
        }
        if (pos[i][2] > ORDER_Z_MAX) {
            pos[i][2] = ORDER_Z_MAX;
        }
        if (!ModelPoly_IsOff(pos[0]) || !ModelPoly_IsOff(pos[i - 1]) || !ModelPoly_IsOff(pos[i])) {
            ModelTri_Draw(pos[0], pos[i - 1], pos[i], poly->color[0], poly->color[i - 1], poly->color[i], st[0],
                          st[i - 1], st[i], isClamped, writesDepth, isTextured, layer, z + offset, tex0);
        }
    }
}

void ModelPoly_Write(PolyVtx *poly, VuMtx mtx, u64 tex0, u8 isBlended) {
    IVec4 pos[POLY_MAX];
    VuVec st[POLY_MAX];
    VuVec *plane;
    s32 num;
    s32 i;

    num = 3;
    plane = ViewClip_GetPlanes();
    for (i = 0; i < VIEW_PLANE_NUM; i++) {
        num = ModelPoly_ClipPlane(plane[i], num, poly);
    }
    if (num == 0) {
        return;
    }
    PolyVtx_Project(pos, mtx, poly->pos, num, st, poly->st);
    for (i = 2; i < num; i++) {
        if (pos[0][2] > ORDER_Z_MAX) {
            pos[0][2] = ORDER_Z_MAX;
        }
        if (pos[i - 1][2] > ORDER_Z_MAX) {
            pos[i - 1][2] = ORDER_Z_MAX;
        }
        if (pos[i][2] > ORDER_Z_MAX) {
            pos[i][2] = ORDER_Z_MAX;
        }
        /* Always looks at the first three corners. */
        if (!ModelPoly_IsOff(pos[0]) || !ModelPoly_IsOff(pos[1]) || !ModelPoly_IsOff(pos[2])) {
            ModelTri_Write(pos[0], pos[i - 1], pos[i], poly->color[0], poly->color[i - 1], poly->color[i], st[0],
                           st[i - 1], st[i], tex0, isBlended);
        }
    }
}
