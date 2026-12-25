#include "common.h"
#include "gfx/depth_alpha.h"
#include "gfx/depth_draw.h"
#include "gfx/tex_file.h"
#include "sys/vif_list.h"

/* A copy of the picture with the depth as its alpha, for the effects that blur what is far. */

#define DEPTH_FRAME 0xE0
#define DEPTH_BLOCK 0x1C00

void DepthAlpha_MakePalette(u8 *color) {
    s32 i;

    for (i = 0; i < 256; i++) {
        s32 idx = CLUT_IDX(i);

        idx *= 4;
        color[idx] = 0;
        color[idx + 1] = 0;
        color[idx + 2] = 0;
        color[idx + 3] = 255 - i;
    }
}

/* Every second strip of 8 points, drawn one strip further to the right. */
void DepthAlpha_CopyScreen(s32 frame, s32 tex, s32 h) {
    QuadVtx vtx;
    u64 *pkt;
    u64 *tag;
    s32 w = 8;
    s32 u = 0;
    s32 step;
    s32 num;
    s32 i;

    pkt = VifList_Begin();
    PUT(0x100000000000800B, PKT_AD);
    PUT((u64)(frame | 0x2080000) | 0x3FFF00000000, GS_FRAME_1);
    PUT(0x30000, GS_TEST_1);
    PUT(((u64)(h - 1) << 48) | 0x1FF0000, GS_SCISSOR_1);
    PUT(0, GS_TEXFLUSH);
    PUT(0x8000000000, GS_TEXA);
    PUT(0, GS_TEX1_1);
    PUT((u64)(tex | 0x2B220000) | 0xE80000000, GS_TEX0_1);
    PUT(0x116, GS_PRIM);
    PUT(0x3F80000080808080, GS_RGBAQ_REG);
    PUT(0, GS_FBA_1);
    PUT(0x720800007000, GS_XYOFFSET_1);
    tag = pkt;
    pkt += 2;
    step = 8;
    num = 512 / step;
    for (i = 0; i < num; i += 2) {
        QuadVtx_Set(&vtx, 0x700, 0x720, u, 0, u + w, h, i * w + w, 0, w, h, 0);
        pkt[0] = (u64)vtx.uv[0][0] | ((u64)vtx.uv[0][1] << 16);
        pkt[1] = (u64)vtx.pos[0][0] | ((u64)vtx.pos[0][1] << 16);
        pkt += 2;
        pkt[0] = (u64)vtx.uv[1][0] | ((u64)vtx.uv[1][1] << 16);
        pkt[1] = (u64)vtx.pos[1][0] | ((u64)vtx.pos[1][1] << 16);
        pkt += 2;
        u += w * 2;
    }
    tag[0] = 0x2400000000008040;
    tag[1] = 0x53;
    PUT(0x1000000000008002, PKT_AD);
    PUT(0x1BF000001FF0000, GS_SCISSOR_1);
    PUT(0x720000007000, GS_XYOFFSET_1);
    VifList_End(pkt);
}

void DepthAlpha_Init(DepthPalette *palette, u16 block) {
    DepthPalette_Init(palette, block);
    DepthAlpha_MakePalette(palette->color);
}

void DepthAlpha_Draw(DepthPalette *palette) {
    VifList_Add(palette->call, 0x10);
    GsReg_FlushTex();
    GsReg_SetZbuf(DEPTH_FRAME, 1);
    DepthAlpha_CopyScreen(DRAW_BUFFER, DEPTH_BLOCK, 0x380);
    GsReg_SetFrame(DEPTH_FRAME, 8, 0xFFFFFF);
    GsReg_FillRect(0x700, 0x720, 512, 448, 1, 0x3F80000000000000);
    DepthDraw_Palette(1, (D_003B0850.frame & 1) ? 0 : 0xE00, palette->block, 0x44);
    GsReg_SetFrame(DRAW_BUFFER, 8, 0);
}
