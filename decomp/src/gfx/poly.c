/* Triangles cut off at the edges of the view, for what lies partly behind the camera. */
#include "common.h"
#include "patched.h"
#include "gfx/poly.h"
#include "sys/lib.h"

#define VIEW_ANGLE 0.5235987008f

typedef struct {
    u8 unk0[0x14];
    s32 clutStep; /* from one palette to the next */
} PolyTexInfo;

typedef struct {
    u64 tex0;
    PolyTexInfo *info;
} PolyTex;

extern VuVec gViewClipPlane[VIEW_PLANE_NUM];
extern VuMtx *gCamera; /* the camera: from the world to the view */

VuVec *ViewClip_GetPlanes(void) {
    return gViewClipPlane;
}

/* Below, above, right, left, and what is too near. */
void ViewClip_Init(void) {
    VuMtx mtx;
    VuVec pos;
    VuVec *plane = gViewClipPlane;
    f32 sine;
    f32 cosine;
    f32 one = 1.0f;
    f32 angle;
    f32 aspect = PATCHED_LUI(0x12BA08, 0.75f);
    s32 i;

    sine = sinf(VIEW_ANGLE);
    cosine = cosf(VIEW_ANGLE);
    plane[0][0] = 0.0f;
    plane[0][1] = cosine;
    plane[0][2] = sine;
    plane[0][3] = one;
    plane[1][0] = 0.0f;
    plane[1][1] = -cosine;
    plane[1][2] = sine;
    plane[1][3] = one;
    angle = atanf(sine / (cosine * aspect));
    sine = sinf(angle);
    cosine = cosf(angle);
    plane[2][0] = -cosine;
    plane[2][1] = 0.0f;
    plane[2][2] = sine;
    plane[2][3] = one;
    plane[3][0] = cosine;
    plane[3][1] = 0.0f;
    plane[3][2] = sine;
    plane[3][3] = one;
    plane[4][0] = 0.0f;
    plane[4][1] = 0.0f;
    plane[4][2] = one;
    plane[4][3] = -one;
    Mtx_InverseRT(mtx, *gCamera);
    Vec4_Copy(pos, mtx[3]);
    mtx[3][0] = mtx[3][1] = mtx[3][2] = 0.0f;
    for (i = 0; i < VIEW_PLANE_NUM; i++) {
        Mtx_MulVec4(plane[i], mtx, plane[i]);
        plane[i][3] = -Vec3_Dot(plane[i], pos);
    }
    plane[4][3] -= 0.299999997f;
}

/* Cuts off what lies behind a plane; returns the new number of corners. */
s32 PolyVtx_ClipPlaneSce(f32 *plane, s32 num, PolyVtx *poly) {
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

s32 PolyVtx_ClipPlane(f32 *plane, s32 num, PolyVtx *poly) {
    VuVec local;
    PolyVtx out;
    VuVec diff;
    s32 isOutside[POLY_MAX];
    s32 numOutside = 0;
    s32 num2;
    s32 next;
    s32 i;
    f32 dist;
    f32 rate = 0.0f;

    ((u64 *)local)[0] = ((u64 *)plane)[0];
    ((u64 *)local)[1] = ((u64 *)plane)[1];
    plane = local;
    for (i = 0; i < num; i++) {
        dist = Vec3_Dot(plane, poly->pos[i]) + plane[3];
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
            Vec4_Copy(out.pos[num2], poly->pos[i]);
            Vec4_Copy(out.st[num2], poly->st[i]);
            Vec4_Copy(out.color[num2], poly->color[i]);
            num2++;
            if (isOutside[next]) {
                Vec4_Sub(diff, poly->pos[i], poly->pos[next]);
                rate = (Vec3_Dot(plane, poly->pos[i]) + plane[3]) / Vec3_Dot(plane, diff);
                Vec4_Lerp(out.pos[num2], poly->pos[i], poly->pos[next], 1.0f - rate);
                Vec4_Lerp(out.st[num2], poly->st[i], poly->st[next], 1.0f - rate);
                Vec4_Lerp(out.color[num2], poly->color[i], poly->color[next], 1.0f - rate);
                num2++;
            }
        } else {
            if (!isOutside[next]) {
                Vec4_Sub(diff, poly->pos[i], poly->pos[next]);
                rate = (Vec3_Dot(plane, poly->pos[i]) + plane[3]) / Vec3_Dot(plane, diff);
                Vec4_Lerp(out.pos[num2], poly->pos[i], poly->pos[next], 1.0f - rate);
                Vec4_Lerp(out.st[num2], poly->st[i], poly->st[next], 1.0f - rate);
                Vec4_Lerp(out.color[num2], poly->color[i], poly->color[next], 1.0f - rate);
                num2++;
            }
        }
    }
    *poly = out;
    return num2;
}

void PolyVtx_Draw(PolyVtx *poly, VuMtx mtx, s32 layer, u8 isClamped, u8 writesDepth, u8 isFarFirst, u64 tex0,
                  s32 offset) {
    IVec4 pos[POLY_MAX];
    VuVec st[POLY_MAX];
    VuVec *plane;
    s32 num;
    s32 z;
    s32 i;

    num = 3;
    plane = ViewClip_GetPlanes();
    for (i = 0; i < VIEW_PLANE_NUM; i++) {
        num = PolyVtx_ClipPlaneSce(plane[i], num, poly);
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
        if (!PolyVtx_IsOffScreen(pos[0]) || !PolyVtx_IsOffScreen(pos[i - 1]) || !PolyVtx_IsOffScreen(pos[i])) {
            PolyVtx_DrawTri(pos[0], pos[i - 1], pos[i], poly->color[0], poly->color[i - 1], poly->color[i], st[0],
                             st[i - 1], st[i], isClamped, writesDepth, layer, z + offset, tex0);
        }
    }
}

s32 PolyVtx_DrawTex(PolyVtx *poly, VuMtx mtx, PolyTex *tex, s32 layer, s32 z, s32 clut) {
    IVec4 pos[POLY_MAX];
    VuVec st[POLY_MAX];
    PacketTri *tri;
    VuVec *plane;
    s32 num;
    s32 i;

    num = 3;
    plane = ViewClip_GetPlanes();
    if (z < 0) {
        z = ORDER_Z_MAX;
    }
    for (i = 0; i < VIEW_PLANE_NUM; i++) {
        num = PolyVtx_ClipPlaneSce(plane[i], num, poly);
    }
    if (num == 0) {
        return -1;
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
        tri->vtx[0].x = pos[0][0];
        tri->vtx[0].y = pos[0][1];
        tri->vtx[0].z = pos[0][2];
        tri->vtx[0].f = 0xFF;
        tri->vtx[1].x = pos[i - 1][0];
        tri->vtx[1].y = pos[i - 1][1];
        tri->vtx[1].z = pos[i - 1][2];
        tri->vtx[1].f = 0xFF;
        tri->vtx[2].x = pos[i][0];
        tri->vtx[2].y = pos[i][1];
        tri->vtx[2].z = pos[i][2];
        tri->vtx[2].f = 0xFF;
        tri->vtx[0].s = st[0][0];
        tri->vtx[0].t = st[0][1];
        tri->vtx[1].s = st[i - 1][0];
        tri->vtx[1].t = st[i - 1][1];
        tri->vtx[2].s = st[i][0];
        tri->vtx[2].t = st[i][1];
        tri->tex0 = tex->tex0 + ((u64)(tex->info->clutStep * clut) << 37);
        Packet_Add(tri, z, layer);
    }
    return 0;
}

void PolyVtx_DrawFixedZ(PolyVtx *poly, VuMtx mtx, PolyTex *tex, s32 layer, u32 depth) {
    IVec4 pos[POLY_MAX];
    VuVec st[POLY_MAX];
    PacketTri *tri;
    VuVec *plane;
    s32 num;
    s32 i;

    num = 3;
    plane = ViewClip_GetPlanes();
    for (i = 0; i < VIEW_PLANE_NUM; i++) {
        num = PolyVtx_ClipPlaneSce(plane[i], num, poly);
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
        tri->vtx[0].x = pos[0][0];
        tri->vtx[0].y = pos[0][1];
        tri->vtx[0].z = depth;
        tri->vtx[0].f = 0xFF;
        tri->vtx[1].x = pos[i - 1][0];
        tri->vtx[1].y = pos[i - 1][1];
        tri->vtx[1].z = depth;
        tri->vtx[1].f = 0xFF;
        tri->vtx[2].x = pos[i][0];
        tri->vtx[2].y = pos[i][1];
        tri->vtx[2].z = depth;
        tri->vtx[2].f = 0xFF;
        tri->vtx[0].s = st[0][0];
        tri->vtx[0].t = st[0][1];
        tri->vtx[1].s = st[i - 1][0];
        tri->vtx[1].t = st[i - 1][1];
        tri->vtx[2].s = st[i][0];
        tri->vtx[2].t = st[i][1];
        tri->tex0 = tex->tex0;
        Packet_Add(tri, (pos[0][2] + pos[i - 1][2] + pos[i][2]) / 3 >> 8, layer);
    }
}

void ClipPoly_DrawMtx(ClipVtx *poly, VuMtx mtx, s32 layer, u8 isClamped, u8 writesDepth, u8 isFarFirst, u64 tex0,
                  s32 offset) {
    IVec4 pos[POLY_MAX];
    VuVec st[POLY_MAX];
    VuVec *plane;
    s32 num;
    s32 z;
    s32 i;
    s32 j;
    s32 k;

    num = 3;
    plane = ViewClip_GetPlanes();
    for (i = 0; i < VIEW_PLANE_NUM; i++) {
        num = ClipPoly_ClipPlane((s32)poly, poly, plane[i], num);
    }
    if (num == 0) {
        return;
    }
    ClipPoly_ProjectMtx(pos, st, mtx, poly, num);
    for (i = 2; i < num; i++) {
        s32 last = pos[i][2];

        z = (pos[0][2] + pos[i - 1][2] + last) / 3 >> 8;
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
        for (j = 0; j < 1; j++) {
            if (!ClipPoly_IsOffScreen(pos[0]) || !ClipPoly_IsOffScreen(pos[i - 1]) || !ClipPoly_IsOffScreen(pos[i])) {
                for (k = 0; k < 1; k++) {
                    ClipPoly_DrawTri(pos[0], pos[i - 1], pos[i], poly[0].color, poly[i - 1].color, poly[i].color, st[0],
                                     st[i - 1], st[i], isClamped, writesDepth, layer, z + offset, tex0);
                }
            }
        }
    }
}

void ClipPoly_DrawCur(ClipVtx *poly, s32 layer, u8 isClamped, u8 writesDepth, u8 isFarFirst, u64 tex0,
                  s32 offset) {
    IVec4 pos[POLY_MAX];
    VuVec st[POLY_MAX];
    VuVec *plane;
    s32 num;
    s32 z;
    s32 i;
    s32 j;
    s32 k;

    num = 3;
    plane = ViewClip_GetPlanes();
    for (i = 0; i < VIEW_PLANE_NUM; i++) {
        num = ClipPoly_ClipPlane((s32)poly, poly, plane[i], num);
    }
    if (num == 0) {
        return;
    }
    ClipPoly_ProjectCur(pos, st, poly, num);
    for (i = 2; i < num; i++) {
        s32 last = pos[i][2];

        z = (pos[0][2] + pos[i - 1][2] + last) / 3 >> 8;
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
        for (j = 0; j < 1; j++) {
            if (!ClipPoly_IsOffScreen(pos[0]) || !ClipPoly_IsOffScreen(pos[i - 1]) || !ClipPoly_IsOffScreen(pos[i])) {
                for (k = 0; k < 1; k++) {
                    ClipPoly_DrawTri(pos[0], pos[i - 1], pos[i], poly[0].color, poly[i - 1].color, poly[i].color, st[0],
                                     st[i - 1], st[i], isClamped, writesDepth, layer, z + offset, tex0);
                }
            }
        }
    }
}
