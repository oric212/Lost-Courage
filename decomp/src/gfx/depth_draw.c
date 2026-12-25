#include "common.h"
#include "gfx/depth_draw.h"
#include "gfx/screen_fx.h"
#include "sys/vif_list.h"

/* Rectangles over the whole screen, among them the depth buffer drawn as a picture. */

#define SCREEN_W 512
#define SCREEN_H 448

void QuadVtx_SetColor(QuadVtx *quad, s32 r, s32 g, s32 b, s32 a) {
    quad->color[0] = r;
    quad->color[1] = g;
    quad->color[2] = b;
    quad->color[3] = a;
}

void QuadVtx_Set(QuadVtx *quad, s32 left, s32 top, s16 u0, s16 v0, s16 u1, s16 v1, s32 x, s32 y, s32 w, s32 h,
                 s16 isHalf) {
    quad->uv[0][0] = u0 << 4;
    quad->uv[0][1] = v0 << 4;
    quad->uv[1][0] = u1 << 4;
    quad->uv[1][1] = v1 << 4;
    if (isHalf) {
        quad->uv[0][0] += 8;
        quad->uv[1][0] += 8;
        quad->uv[0][1] += 8;
        quad->uv[1][1] += 8;
    }
    quad->at[0] = x << 4;
    quad->at[1] = y << 4;
    quad->size[0] = w << 4;
    quad->size[1] = h << 4;
    quad->pos[0][0] = (left << 4) + quad->at[0];
    quad->pos[0][1] = (top << 4) + quad->at[1];
    quad->pos[1][0] = quad->pos[0][0] + quad->size[0];
    quad->pos[1][1] = quad->pos[0][1] + quad->size[1];
    quad->color[0] = 0x80;
    quad->color[1] = 0x80;
    quad->color[2] = 0x80;
    quad->color[3] = 0x80;
}

void DepthDraw_Palette(u8 isTested, s32 block, s32 palette, u64 alpha) {
    QuadVtx vtx;
    u64 *pkt;
    u64 *tag;
    s32 w = 32;
    s32 step = 32;
    s32 num = SCREEN_W / step;
    s32 h = SCREEN_H;
    s32 u = 0;
    s32 x0 = 0;
    s32 i;
    u64 z;

    pkt = VifList_Begin();
    PUT(0x1000000000008008, PKT_AD);
    z = 0xFFA8;
    if (isTested) {
        pkt[0] = 0x70000;
    } else {
        pkt[0] = 0x30000;
        z = 0;
    }
    pkt[1] = GS_TEST_1;
    pkt += 2;
    PUT(alpha, GS_ALPHA_1);
    PUT(0, GS_TEXFLUSH);
    PUT(0x8000000000, GS_TEXA);
    PUT(0, GS_TEX1_1);
    PUT((u64)(u32)(block | 0x25B20000) | ((u64)palette << 37) | 0x2000000E40000000, GS_TEX0_1);
    PUT(0x156, GS_PRIM);
    PUT(0x3F80000080808080, GS_RGBAQ_REG);
    tag = pkt;
    pkt += 2;
    for (i = 0; i < num; i++) {
        QuadVtx_Set(&vtx, 0x700, 0x720, u, 0, u + w, h, x0, 0, w, h, 1);
        pkt[0] = (u64)vtx.uv[0][0] | ((u64)vtx.uv[0][1] << 16);
        pkt[1] = (u64)vtx.pos[0][0] | ((u64)vtx.pos[0][1] << 16) | (z << 32);
        pkt += 2;
        pkt[0] = (u64)vtx.uv[1][0] | ((u64)vtx.uv[1][1] << 16);
        pkt[1] = (u64)vtx.pos[1][0] | ((u64)vtx.pos[1][1] << 16) | (z << 32);
        pkt += 2;
        u += w;
        x0 += w;
    }
    tag[0] = 0x4400000000008010;
    tag[1] = PKT_UV_XYZ2;
    VifList_End(pkt);
}

void DepthDraw_CopyBack(void) {
    QuadVtx vtx;
    u64 *pkt;
    u64 *tag;
    s32 w = 32;
    s32 step = 32;
    s32 num = SCREEN_W / step;
    s32 h = SCREEN_H;
    s32 x0 = 0;
    s32 u = 0;
    s32 i;

    pkt = VifList_Begin();
    PUT(0x1000000000008009, PKT_AD);
    PUT(0xFFFFFF000800E0, GS_FRAME_1);
    PUT(0x1310000E0, GS_ZBUF_1);
    PUT(0x30000, GS_TEST_1);
    PUT(0x8000000044, GS_ALPHA_1);
    PUT(0, GS_TEX1_1);
    PUT(0, GS_TEXFLUSH);
    PUT(!(D_003B0850.frame & 1) ? 0xE64020E00 : 0xE64020000, GS_TEX0_1);
    PUT(0x156, GS_PRIM);
    PUT(0x3F80000080808080, GS_RGBAQ_REG);
    tag = pkt;
    pkt += 2;
    for (i = 0; i < num; i++) {
        QuadVtx_Set(&vtx, 0x700, 0x720, u, 0, u + w, h, x0, 0, w, h, 1);
        pkt[0] = (u64)vtx.uv[0][0] | ((u64)vtx.uv[0][1] << 16);
        pkt[1] = (u64)vtx.pos[0][0] | ((u64)vtx.pos[0][1] << 16);
        pkt += 2;
        pkt[0] = (u64)vtx.uv[1][0] | ((u64)vtx.uv[1][1] << 16);
        pkt[1] = (u64)vtx.pos[1][0] | ((u64)vtx.pos[1][1] << 16);
        pkt += 2;
        u += w;
        x0 += w;
    }
    tag[0] = 0x4400000000008010;
    tag[1] = PKT_UV_XYZ2;
    PUT(0x1000000000008001, PKT_AD);
    PUT(!(D_003B0850.frame & 1) ? 0x80070 : 0x80000, GS_FRAME_1);
    VifList_End(pkt);
}

void DepthDraw_Clear(s32 frame, s32 *color) {
    u64 *pkt = VifList_Begin();

    PUT(0x100000000000000A, PKT_AD);
    PUT((u64)frame | 0xFF00000000000000, GS_FRAME_1);
    PUT(0x1310000E0, GS_ZBUF_1);
    PUT(0x7F0000007F00, GS_XYOFFSET_1);
    PUT(0x1F0000001F0000, GS_SCISSOR_1);
    PUT(0x7C0007C00A, GS_CLAMP_1);
    PUT(0x30000, GS_TEST_1);
    PUT(0x44, GS_ALPHA_1);
    PUT(0, GS_TEX1_1);
    PUT(0x46, GS_PRIM);
    PUT((u64)color[0] | ((u64)color[1] << 8) | ((u64)color[2] << 16) | ((u64)color[3] << 24) | 0x3F80000000000000,
        GS_RGBAQ_REG);
    PUT(0x2400000000000001, PKT_XYZ2_XYZ2);
    PUT(0x7F007F00, 0x81008100);
    PUT(0x1000000000000006, PKT_AD);
    PUT(!(D_003B0A80.frame & 1) ? 0x80070 : 0x80000, GS_FRAME_1);
    PUT(0x1310000E0, GS_ZBUF_1);
    PUT(0x720000007000, GS_XYOFFSET_1);
    PUT(0x1BF000001FF0000, GS_SCISSOR_1);
    PUT(5, GS_CLAMP_1);
    PUT(0x60, GS_TEX1_1);
    VifList_End(pkt);
}
