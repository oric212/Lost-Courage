#include "common.h"
#include "battle/battle_work.h"
#include "gfx/bloom.h"
#include "gfx/depth_draw.h"
#include "gfx/tex_file.h"
#include "pc_settings.h"

/*
 * The picture is made smaller in three steps (256, 128, 64 points), its bright parts are added to themselves and blurred,
 * and the result is laid over the screen. A second small buffer keeps the glow of the frame before.
 */

#define GS_TEX0_2 0x07

/* Width and height of a square texture. */
#define TEX0_SIZE(size) ((u64)TexSize_GetLog2(size) << 26) | ((u64)TexSize_GetLog2(size) << 30)

void Bloom_Draw(s32 unused, s32 level, u8 hasTrail, s32 alpha, s32 isMain, u8 hasColor, s32 *color) {
    s32 trailFrame;
    s32 trailBlock;
    u64 *pkt;
    s32 i;

    if (!isMain) {
        trailFrame = 0x1FA;
        trailBlock = 0x3F40;
    } else {
        trailFrame = 0x1FC;
        trailBlock = 0x3F80;
    }
    pkt = VifList_Begin();
#ifdef BT2_PC
    if (PC_SETTINGS->isBloomNative && !hasColor) {
        s32 flags = (isMain ? 1 : 0) | (hasTrail ? 2 : 0) | (hasTrail && !(gBattle->flags & 0x100) ? 4 : 0);

        /* One sprite says it all: the level, the trail's share and the flags are its colour, 0xB5 marks it. */
        PUT(0x100000000000000B, PKT_AD);
        PUT(1, GS_COLCLAMP);
        PUT(0, GS_FBA_1);
        PUT(0, GS_FBA_2);
        PUT((!(gGfxState.frame & 1) ? 0x80070 : 0x80000) | 0xFFFFFF00000000, GS_FRAME_1);
        PUT(0x1310000E0, GS_ZBUF_1);
        PUT(0x720000007000, GS_XYOFFSET_1);
        PUT(0x1BF000001FF0000, GS_SCISSOR_1);
        PUT(0x30000, GS_TEST_1);
        PUT(0xB500000068, GS_ALPHA_1);
        PUT(0x46, GS_PRIM);
        PUT(GS_RGBAQ(level, alpha, flags, 0x80, 0x3F800000), GS_RGBAQ_REG);
        PUT(0x2400000000000001, PKT_XYZ2_XYZ2);
        PUT(0x72007000, 0x8E009000);
        PUT(0x1000000000008006, PKT_AD);
        PUT(!(gGfxState.frame & 1) ? 0x80070 : 0x80000, GS_FRAME_1);
        PUT(0x8000000068, GS_ALPHA_1);
        PUT(0x60, GS_TEX1_1);
        PUT(0x70000, GS_TEST_1);
        PUT(0, GS_CLAMP_1);
        PUT(0, GS_TEXFLUSH);
        VifList_End(pkt);
        return;
    }
#endif
    PUT(0x100000000000000D, PKT_AD);
    PUT(1, GS_COLCLAMP);
    PUT(0, GS_FBA_1);
    PUT(0, GS_FBA_2);
    PUT(0x40150, GS_FRAME_1);
    PUT(0x1310000E0, GS_ZBUF_1);
    PUT(0x780000007800, GS_XYOFFSET_1);
    PUT(0xFF000000FF0000, GS_SCISSOR_1);
    PUT(0x6FC007FC00A, GS_CLAMP_1);
    PUT(0x8000000064, GS_ALPHA_1);
    PUT(0x60, GS_TEX1_1);
    PUT(0x30000, GS_TEST_1);
    PUT(0x46, GS_PRIM);
    PUT(0x3F80000080000000, GS_RGBAQ_REG);
    PUT(0x2400000000000001, PKT_XYZ2_XYZ2);
    PUT(0x78007800, 0x88008800);
    PUT(0x1000000000000006, PKT_AD);
    PUT(0, GS_TEXFLUSH);
    PUT(!(gGfxState.frame & 1) ? 0x2000000664020E00 : 0x2000000664020000, GS_TEX0_1);
    PUT(0x44, GS_ALPHA_1);
    PUT(0x30000, GS_TEST_1);
    PUT(0x156, GS_PRIM);
    PUT(0x3F80000080808080, GS_RGBAQ_REG);
    PUT(0x4400000000000010, PKT_UV_XYZ2);
    for (i = 0; i < 16; i++) {
        pkt[0] = i * 32 << 4;
        pkt[1] = (u64)((0x780 + i * 16) << 4) | 0x78000000;
        pkt += 2;
        pkt[0] = (u64)((i + 1) * 32 << 4) | 0x1C000000;
        pkt[1] = (u64)((0x780 + (i + 1) * 16) << 4) | 0x88000000;
        pkt += 2;
    }
    PUT(0x1000000000000009, PKT_AD);
    PUT(0x1310000E0, GS_ZBUF_1);
    PUT(0x20170, GS_FRAME_1);
    PUT(0x7C0000007C00, GS_XYOFFSET_1);
    PUT(0x7F0000007F0000, GS_SCISSOR_1);
    PUT(0x3FC003FC00A, GS_CLAMP_1);
    PUT(0, GS_TEXFLUSH);
    PUT(TEX0_SIZE(256) | 0x12A00, GS_TEX0_1);
    PUT(0x156, GS_PRIM);
    PUT(0x3F80000080808080, GS_RGBAQ_REG);
    PUT(0x4400000000000008, PKT_UV_XYZ2);
    for (i = 0; i < 8; i++) {
        pkt[0] = i * 32 << 4;
        pkt[1] = (u64)((0x7C0 + i * 16) << 4) | 0x7C000000;
        pkt += 2;
        pkt[0] = (u64)((i + 1) * 32 << 4) | 0x10000000;
        pkt[1] = (u64)((0x7C0 + (i + 1) * 16) << 4) | 0x84000000;
        pkt += 2;
    }
    PUT(0x100000000000000A, PKT_AD);
    PUT(0x1310000E0, GS_ZBUF_1);
    PUT(0x101F6, GS_FRAME_1);
    PUT(0x7E0000007E00, GS_XYOFFSET_1);
    PUT(0x3F0000003F0000, GS_SCISSOR_1);
    PUT(0x1FC001FC00A, GS_CLAMP_1);
    PUT(0x44, GS_ALPHA_1);
    PUT(0, GS_TEXFLUSH);
    PUT(TEX0_SIZE(128) | 0xAE00, GS_TEX0_1);
    PUT(0x156, GS_PRIM);
    PUT(0x3F80000080808080, GS_RGBAQ_REG);
    PUT(0x4400000000000002, PKT_UV_XYZ2);
    PUT(0, 0x7E007E00);
    PUT(0x8000800, 0x82008200);
    PUT(0x100010, 0x7E007E00);
    PUT(0x8100810, 0x82008200);
    PUT(0x100000000000000F, PKT_AD);
    PUT(0x101F8, GS_FRAME_2);
    PUT(0x1310000E0, GS_ZBUF_2);
    PUT(0x3F0000003F0000, GS_SCISSOR_2);
    PUT(0x7E0000007E00, GS_XYOFFSET_2);
    PUT(0x8000000064, GS_ALPHA_2);
    PUT(TEX0_SIZE(64) | 0x7F00, GS_TEX0_1);
    PUT(TEX0_SIZE(64) | 0x7EC0, GS_TEX0_2);
    PUT(0xFC000FC00A, GS_CLAMP_1);
    PUT(0xFC000FC00A, GS_CLAMP_2);
    PUT(0x60, GS_TEX1_2);
    PUT(0x60, GS_TEX1_1);
    PUT(0x8000000064, GS_ALPHA_1);
    PUT(0x8000000064, GS_ALPHA_2);
    PUT(0x30000, GS_TEST_1);
    PUT(0x30000, GS_TEST_2);
    PUT(0x640000000000000A, 0x535310);
    for (i = 0; i < 10; i++) {
        s32 u;
        s32 v;

        if (i & 1) {
            u = 0;
            v = 0;
        } else {
            u = 16;
            v = 16;
        }
        pkt[0] = !(i & 1) ? 0x356 : 0x156;
        pkt[1] = 0x3F80000080808080;
        pkt += 2;
        pkt[0] = (u64)u | ((u64)v << 16);
        pkt[1] = 0x7E007E00;
        pkt += 2;
        pkt[0] = (u64)(u + 0x400) | ((u64)(v + 0x400) << 16);
        pkt[1] = 0x82008200;
        pkt += 2;
    }
    PUT(0x100000000000000A, PKT_AD);
    PUT(0x20170, GS_FRAME_1);
    PUT(0x1310000E0, GS_ZBUF_1);
    PUT(0x7C0000007C00, GS_XYOFFSET_1);
    PUT(0x7F0000007F0000, GS_SCISSOR_1);
    PUT(0xFC000FC00A, GS_CLAMP_1);
    PUT(0x30000, GS_TEST_1);
    PUT(0x8000000064, GS_ALPHA_1);
    PUT(GS_RGBAQ(level, level, level, 0x80, 0x3F800000), GS_RGBAQ_REG);
    PUT(0x60, GS_TEX1_1);
    PUT(0x156, GS_PRIM);
    PUT(0x4400000000000001, PKT_UV_XYZ2);
    PUT(0x40004, 0x7C007C00);
    PUT(0x4040404, 0x84008400);
    if (hasTrail) {
        PUT(0x1000000000000005, PKT_AD);
        PUT(0x156, GS_PRIM);
        PUT(0x3F80000080808080, GS_RGBAQ_REG);
        PUT(((u64)alpha << 32) | 0x64, GS_ALPHA_1);
        PUT(0, GS_TEXFLUSH);
        PUT(trailBlock | 0x4000 | TEX0_SIZE(64), GS_TEX0_1);
        PUT(0x4400000000000001, PKT_UV_XYZ2);
        PUT(0x40004, 0x7C007C00);
        PUT(0x4040404, 0x84008400);
    }
    if (hasColor) {
        PUT(0x1000000000000003, PKT_AD);
        PUT(0x46, GS_PRIM);
        PUT(0x44, GS_ALPHA_1);
        PUT(GS_RGBAQ(color[0], color[1], color[2], color[3], 0x3F800000), GS_RGBAQ_REG);
        PUT(0x2400000000000001, PKT_XYZ2_XYZ2);
        PUT(0x7C007C00, 0x84008400);
    }
    if (!(gBattle->flags & 0x100) && hasTrail) {
        PUT(0x100000000000000B, PKT_AD);
        PUT(trailFrame | 0x10000, GS_FRAME_1);
        PUT(0x7E0000007E00, GS_XYOFFSET_1);
        PUT(0x3F0000003F0000, GS_SCISSOR_1);
        PUT(0x1FC001FC00A, GS_CLAMP_1);
        PUT(0, GS_TEXFLUSH);
        PUT(TEX0_SIZE(128) | 0xAE00, GS_TEX0_1);
        PUT(0x30000, GS_TEST_1);
        PUT(0x8000000064, GS_ALPHA_1);
        PUT(0x3F80000080808080, GS_RGBAQ_REG);
        PUT(0x60, GS_TEX1_1);
        PUT(0x156, GS_PRIM);
        PUT(0x4400000000000001, PKT_UV_XYZ2);
        PUT(0x100010, 0x7E007E00);
        PUT(0x8100810, 0x82008200);
    }
    PUT(0x100000000000000C, PKT_AD);
    PUT(0x40150, GS_FRAME_1);
    PUT(0x1310000E0, GS_ZBUF_1);
    PUT(0x780000007800, GS_XYOFFSET_1);
    PUT(0xFF000000FF0000, GS_SCISSOR_1);
    PUT(0x1FC001FC00A, GS_CLAMP_1);
    PUT(0x30000, GS_TEST_1);
    PUT(0x8000000064, GS_ALPHA_1);
    PUT(0x3F80000080808080, GS_RGBAQ_REG);
    PUT(0x60, GS_TEX1_1);
    PUT(0x156, GS_PRIM);
    PUT(0, GS_TEXFLUSH);
    PUT(TEX0_SIZE(128) | 0xAE00, GS_TEX0_1);
    PUT(0x4400000000000004, PKT_UV_XYZ2);
    for (i = 0; i < 4; i++) {
        u64 u = (i * 32 << 4) + 8;

        pkt[0] = u | 0x80000;
        pkt[1] = (u64)((0x780 + i * 64) << 4) | 0x78000000;
        pkt += 2;
        pkt[0] = (((u64)((i + 1) * 32) << 4) + 8) | 0x8080000;
        pkt[1] = (u64)((0x780 + (i + 1) * 64) << 4) | 0x88000000;
        pkt += 2;
    }
    PUT(0x100000000000000A, PKT_AD);
    PUT(0x3F80000080808080, GS_RGBAQ_REG);
    PUT(!(gGfxState.frame & 1) ? 0x80070 : 0x80000, GS_FRAME_1);
    PUT(0x1310000E0, GS_ZBUF_1);
    PUT(0x720000007000, GS_XYOFFSET_1);
    PUT(0x1BF000001FF0000, GS_SCISSOR_1);
    PUT(0x30000, GS_TEST_1);
    PUT(0x3FC003FC00A, GS_CLAMP_1);
    PUT(TEX0_SIZE(256) | 0x12A00, GS_TEX0_1);
    PUT(0, GS_TEXFLUSH);
    PUT(0x8000000068, GS_ALPHA_1);
    PUT(0x4400000000000008, PKT_UV_XYZ2);
    for (i = 0; i < 8; i++) {
        u64 u = (i * 32 << 4) + 8;

        pkt[0] = u | 0x80000;
        pkt[1] = (u64)((0x700 + i * 64) << 4) | 0x72000000;
        pkt += 2;
        pkt[0] = (((u64)((i + 1) * 32) << 4) + 8) | 0x10080000;
        pkt[1] = (u64)((0x700 + (i + 1) * 64) << 4) | 0x8E000000;
        pkt += 2;
    }
    PUT(0x1000000000008006, PKT_AD);
    PUT(!(gGfxState.frame & 1) ? 0x80070 : 0x80000, GS_FRAME_1);
    PUT(0x720000007000, GS_XYOFFSET_1);
    PUT(0x1BF000001FF0000, GS_SCISSOR_1);
    PUT(0x70000, GS_TEST_1);
    PUT(0x1310000E0, GS_ZBUF_1);
    PUT(0, GS_CLAMP_1);
    VifList_End(pkt);
}

void Bloom_ClearTrail(s32 isMain) {
    s32 frame = !isMain ? 0x1FA : 0x1FC;
    u64 *pkt = VifList_Begin();

    PUT(0x1000000000000008, PKT_AD);
    PUT(frame | 0x10000, GS_FRAME_1);
    PUT(0x7E0000007E00, GS_XYOFFSET_1);
    PUT(0x3F0000003F0000, GS_SCISSOR_1);
    PUT(0x1FC001FC00A, GS_CLAMP_1);
    PUT(0x30000, GS_TEST_1);
    PUT(0x44, GS_ALPHA_1);
    PUT(0x3F80000080000000, GS_RGBAQ_REG);
    PUT(0x46, GS_PRIM);
    PUT(0x2400000000000001, PKT_XYZ2_XYZ2);
    PUT(0x7C007C00, 0x84008400);
    PUT(0x1000000000008006, PKT_AD);
    PUT(!(gGfxState.frame & 1) ? 0x80070 : 0x80000, GS_FRAME_1);
    PUT(0x720000007000, GS_XYOFFSET_1);
    PUT(0x1BF000001FF0000, GS_SCISSOR_1);
    PUT(0x70000, GS_TEST_1);
    PUT(0x1310000E0, GS_ZBUF_1);
    PUT(0, GS_CLAMP_1);
    VifList_End(pkt);
}

void Bloom_DrawTexture(u32 block, u64 alpha) {
    QuadVtx vtx;
    u64 *pkt;
    u64 *tag;
    s32 w = 32;
    s32 step = 32;
    s32 num = 512 / step;
    s32 h = 448;
    s32 x0 = 0;
    s32 u = 0;
    s32 i;

    pkt = VifList_Begin();
    PUT(0x1000000000008008, PKT_AD);
    PUT(0x30000, GS_TEST_1);
    PUT(alpha, GS_ALPHA_1);
    PUT(0, GS_TEXFLUSH);
    PUT(0x8000000080, GS_TEXA);
    PUT(0, GS_TEX1_1);
    PUT((u64)(u32)(block | 0x24220000) | 0xE40000000, GS_TEX0_1);
    PUT(0x156, GS_PRIM);
    PUT(0x3F80000080808080, GS_RGBAQ_REG);
    tag = pkt;
    pkt += 2;
    for (i = 0; i < num; i++) {
        QuadVtx_Set(&vtx, 0x700, 0x720, u, 0, u + w, h, x0, 0, w, h, 1);
        pkt[0] = (u64)vtx.uv[0][0] | ((u64)vtx.uv[0][1] << 16);
        pkt[1] = (u64)vtx.pos[0][0] | ((u64)(vtx.pos[0][1] - 16) << 16);
        pkt += 2;
        pkt[0] = (u64)vtx.uv[1][0] | ((u64)vtx.uv[1][1] << 16);
        pkt[1] = (u64)vtx.pos[1][0] | ((u64)(vtx.pos[1][1] - 16) << 16);
        pkt += 2;
        u += w;
        x0 += w;
    }
    tag[0] = 0x4400000000008010;
    tag[1] = PKT_UV_XYZ2;
    VifList_End(pkt);
}
