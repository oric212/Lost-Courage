#include "common.h"
#include "battle/battle_work.h"
#include "gfx/depth_draw.h"
#include "gfx/outline.h"
#include "gfx/tex_file.h"

/*
 * Edges by depth: the depth is drawn three times to a buffer of its own, each time with one colour moved by a point.
 * Where the three differ stands an edge; the buffer is laid over the picture.
 */

#define SCREEN_W 512
#define SCREEN_H 448
#define STRIP 32
#define EDGE_FRAME 0x150  /* the buffer, in pages */
#define EDGE_BLOCK 0x2A00 /* the same in blocks */
#define DEPTH_BLOCK 0x1C00

typedef struct {
    GS_PACKET_HEAD;
    GS_REG(a);
} GsPacket1;

typedef struct {
    GS_PACKET_HEAD;
    GS_REG(a);
    GS_REG(b);
} GsPacket2;

/* The lower bits of the depth as red and green. */
void Outline_MakePalette(u8 *color) {
    s32 i;

    color[0] = 0;
    color[1] = 0;
    color[2] = 0;
    color[3] = 0;
    for (i = 0; i < 256; i++) {
        s32 idx = CLUT_IDX(i);

        idx *= 4;
        if (idx != 0) {
            if (i == 255) {
                color[idx] = 0;
                color[idx + 1] = 0;
                color[idx + 2] = 0;
                color[idx + 3] = 0;
            } else {
                u8 value = i * 8;

                if (value == 0) {
                    value = 0x80;
                }
                color[idx] = value;
                color[idx + 1] = value;
                color[idx + 2] = 0;
                color[idx + 3] = 0x80;
            }
        }
    }
}

void Outline_SetFrame(s32 block, s32 mask) {
    GsPacket1 packet = { GS_HEAD(2), GS_SET64(GS_FRAME_1, (u64)(block | 0x2080000) | ((u64)mask << 32)) };

    VifList_Add(&packet, sizeof(packet));
}

void Outline_ResetRegs(void) {
    GsPacket2 packet;

    packet = (GsPacket2){ GS_HEAD(3), GS_SET(GS_FRAME_1, !(D_003B0850.frame & 1) ? 0x80070 : 0x80000, 0),
                          GS_SET(GS_XYOFFSET_1, 0x7000, 0x7200) };
    VifList_Add(&packet, sizeof(packet));
}

/* Draws the depth through the palette, moved by x and y (4 fraction bits). */
void Outline_DrawDepth(u8 isSmooth, s32 block, s32 palette, u64 alpha, s32 x, s32 y) {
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
    PUT(0x100000000000800A, PKT_AD);
    PUT(0x30000, GS_TEST_1);
    PUT(0, GS_COLCLAMP);
    PUT(alpha, GS_ALPHA_1);
    PUT(0, GS_TEXFLUSH);
    PUT(0x8000, GS_TEXA);
    PUT((u64)(x + 0x7000) | ((u64)(y + 0x7200) << 32), GS_XYOFFSET_1);
    if (isSmooth) {
        PUT(0x60, GS_TEX1_1);
    } else {
        PUT(0, GS_TEX1_1);
    }
    PUT((u64)(u32)(block | 0x25B20000) | ((u64)palette << 37) | 0x2000000E40000000, GS_TEX0_1);
    PUT(0x156, GS_PRIM);
    PUT(0x3F80000080808080, GS_RGBAQ_REG);
    tag = pkt;
    pkt += 2;
    for (i = 0; i < num; i++) {
        QuadVtx_Set(&vtx, 0x700, 0x720, u, 0, u + w, h, x0, 0, w, h, isSmooth);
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
    VifList_End(pkt);
}

/* Draws the buffer over the picture where its alpha is not 0. */
void Outline_DrawEdges(s32 block, u64 alpha, u8 texAlpha) {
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
    PUT(0x1000000000008008, PKT_AD);
    PUT(0x3000F, GS_TEST_1);
    PUT(alpha, GS_ALPHA_1);
    PUT(0, GS_TEXFLUSH);
    PUT((u64)texAlpha | 0x8000, GS_TEXA);
    PUT(0x60, GS_TEX1_1);
    PUT((u64)(u32)(block | 0x24220000) | 0xE40000000, GS_TEX0_1);
    PUT(0x156, GS_PRIM);
    PUT(0x3F80000080808080, GS_RGBAQ_REG);
    tag = pkt;
    pkt += 2;
    for (i = 0; i < num; i++) {
        QuadVtx_Set(&vtx, 0x700, 0x720, u, 0, u + w, h, x0, 0, w, h, 1);
        pkt[0] = (u64)vtx.uv[0][0] | ((u64)vtx.uv[0][1] << 16);
        pkt[1] = (u64)vtx.pos[0][0] | ((u64)(vtx.pos[0][1] - 0x10) << 16);
        pkt += 2;
        pkt[0] = (u64)vtx.uv[1][0] | ((u64)vtx.uv[1][1] << 16);
        pkt[1] = (u64)vtx.pos[1][0] | ((u64)(vtx.pos[1][1] - 0x10) << 16);
        pkt += 2;
        u += w;
        x0 += w;
    }
    tag[0] = 0x4400000000008010;
    tag[1] = PKT_UV_XYZ2;
    VifList_End(pkt);
}

#define PUT_STRIPS()                                                        \
    {                                                                       \
        u64 *tag = pkt;                                                     \
        s32 x = 0;                                                          \
        s32 i;                                                              \
                                                                            \
        pkt += 2;                                                           \
        for (i = 0; i < SCREEN_W / STRIP; i++) {                            \
            pkt[0] = (u64)((x + 0x700) << 4) | 0x72000000;                  \
            pkt[1] = (u64)((x + 0x700 + STRIP) << 4) | 0x8E000000;          \
            pkt += 2;                                                       \
            x += STRIP;                                                     \
        }                                                                   \
        tag[0] = 0x2400000000008010;                                        \
        tag[1] = PKT_XYZ2_XYZ2;                                             \
    }

void Outline_FillPicture(u64 alpha, u64 color) {
    u64 *pkt = VifList_Begin();

    PUT(0x1000000000000006, PKT_AD);
    PUT(1, GS_COLCLAMP);
    PUT(alpha, GS_ALPHA_1);
    PUT(0x30000, GS_TEST_1);
    PUT(0, GS_FBA_1);
    PUT(0x46, GS_PRIM);
    PUT(color, GS_RGBAQ_REG);
    PUT_STRIPS();
    VifList_End(pkt);
}

void Outline_ClearFrame(s32 block, s32 mask) {
    u64 *pkt = VifList_Begin();

    PUT(0x1000000000000008, PKT_AD);
    PUT((u64)(block | 0x2080000), GS_FRAME_1);
    PUT(0x1310000E0, GS_ZBUF_1);
    PUT(0x720000007000, GS_XYOFFSET_1);
    PUT(0x8000000064, GS_ALPHA_1);
    PUT(0x30000, GS_TEST_1);
    PUT(0, GS_FBA_1);
    PUT(0x46, GS_PRIM);
    PUT(0x3F80000000000000, GS_RGBAQ_REG);
    PUT_STRIPS();
    PUT(0x1000000000000001, PKT_AD);
    PUT((u64)(block | 0x2080000) | ((u64)mask << 32), GS_FRAME_1);
    VifList_End(pkt);
}

void Outline_SetOffset(s32 x, s32 y) {
    GsPacket1 packet = { GS_HEAD(2), GS_SET64(GS_XYOFFSET_1, (u64)x | ((u64)y << 32)) };

    VifList_Add(&packet, sizeof(packet));
}

void Outline_Init(Outline *outline, u16 block) {
    DepthPalette_Init(&outline->palette, block);
    Outline_MakePalette(outline->palette.color);
}

void Outline_Draw(Outline *outline) {
    VifList_Add(outline->palette.call, 0x10);
    GsReg_FlushTex();
    Outline_ClearFrame(EDGE_FRAME, 0xFF000000);
    Outline_DrawDepth(0, DEPTH_BLOCK, outline->palette.block, 0x8000000044, 0, 0);
    Outline_SetFrame(EDGE_FRAME, 0xFFFFFF00);
    Outline_DrawDepth(0, DEPTH_BLOCK, outline->palette.block, 0x8000000062, 0, 8);
    Outline_SetFrame(EDGE_FRAME, 0xFFFF00FF);
    Outline_DrawDepth(0, DEPTH_BLOCK, outline->palette.block, 0x8000000062, 16, 0);
    Outline_ResetRegs();
    GsReg_SetFrame(DRAW_BUFFER, 8, 0xFFFFFF);
    GsReg_SetScissor(0, SCREEN_W - 1, 0, SCREEN_H - 1);
    GsReg_SetZbuf(0xE0, 1);
    GsReg_FillRect(0x700, 0x720, SCREEN_W, SCREEN_H, 1, 0x3F80000000000000);
    GsReg_SetZbuf(0xE0, 1);
    GsReg_SetFrame(DRAW_BUFFER, 8, 0);
    GsReg_SetFrame(DRAW_BUFFER, 8, 0xFFFFFF);
    GsReg_SetColclamp(1);
    if (!(gBattle->flags & 0x2000000000000000)) {
        Outline_SetOffset(0x7000, 0x7210);
        Outline_DrawEdges(EDGE_BLOCK, 0x8000000064, 0x30);
        Outline_SetOffset(0x7000, 0x71F0);
        Outline_DrawEdges(EDGE_BLOCK, 0x8000000064, 0x30);
    }
    Outline_SetOffset(0x7000, 0x7200);
    Outline_DrawEdges(EDGE_BLOCK, 0x44, 0x80);
    GsReg_SetFrame(DRAW_BUFFER, 8, 0);
    if (gBattle->flags & 0x2000000000000000) {
        Outline_FillPicture(0x52, 0x3F80000080808080);
    } else {
        Outline_FillPicture(0x52, 0x3F80000080505050);
    }
}
