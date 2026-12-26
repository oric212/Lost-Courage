#include "common.h"
#include "battle/battle_view.h"
#include "gfx/depth_draw.h"
#include "gfx/motion_blur.h"
#include "gfx/tex_file.h"
#include "sys/lib.h"

/*
 * While the camera moves or turns fast, a small copy of the picture is laid over it, larger and shifted to the side.
 * What is near stays sharp: the palette turns the depth into the picture's alpha.
 */

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag;
    u64 gifRegs;
    u64 prim; /* 0x20 */
    u64 tex0;
    u8 r;
    u8 g;
    u8 b;
    u8 a;
    f32 q;
    struct {
        u16 u;
        u16 v;
        u32 unk4;
        u64 x : 16;
        u64 y : 16;
        u64 z : 24;
        u64 f : 8;
    } vtx[2];
    u64 unused;
} PacketSprite; /* 0x60 */

f32 Vec_Length(f32 *v);

void MotionBlur_Init(MotionBlur *blur, s32 block) {
    memset(blur, 0, sizeof(MotionBlur));
    DepthPalette_Init(&blur->palette, block);
    MotionBlur_MakePalette(blur->palette.color);
    blur->view[0].side = 0;
    blur->view[0].alpha = 101.0f;
    blur->view[1].alpha = 101.0f;
    blur->view[1].side = 1;
    if (gBattle->flags & BATTLE_FLAG_SPLIT) {
        blur->isSplit = 1;
        blur->view[0].x = 0;
        blur->view[0].y = 0;
        blur->view[0].w = 256;
        blur->view[0].h = 448;
        blur->view[1].x = 256;
        blur->view[1].y = 0;
        blur->view[1].w = 256;
        blur->view[1].h = 448;
    } else {
        blur->isSplit = 0;
        blur->view[0].x = 0;
        blur->view[0].y = 0;
        blur->view[0].w = 512;
        blur->view[0].h = 448;
        blur->view[1].x = 0;
        blur->view[1].y = 0;
        blur->view[1].w = 512;
        blur->view[1].h = 448;
    }
}

void MotionBlur_Draw(MotionBlur *blur) {
    s32 isOn = 1;
    s32 isOn2 = 1;

    if (gBattle->flags & BATTLE_FLAG_SPLIT) {
        if (!(gBattle->flags & BATTLE_FLAG_100)) {
            isOn = MotionBlur_UpdateView(&blur->view[0]);
            isOn2 = MotionBlur_UpdateView(&blur->view[1]);
        }
        if (isOn || isOn2) {
            VifList_Add(blur->palette.call, 0x10);
            GsReg_FlushTex();
            GsReg_SetFrame(DRAW_BUFFER, 8, 0xFFFFFF);
            DepthDraw_Palette(0, 0x1C00, blur->palette.block, 0x44);
            MotionBlur_CopyScreen();
            if (isOn) {
                MotionBlur_DrawView(&blur->view[0], blur->isSplit);
            }
            if (isOn2) {
                MotionBlur_DrawView(&blur->view[1], blur->isSplit);
            }
            MotionBlur_ResetRegs();
        }
    } else {
        if (!(gBattle->flags & BATTLE_FLAG_100)) {
            isOn = MotionBlur_UpdateView(&blur->view[0]);
        }
        if (isOn) {
            VifList_Add(blur->palette.call, 0x10);
            GsReg_FlushTex();
            GsReg_SetFrame(DRAW_BUFFER, 8, 0xFFFFFF);
            DepthDraw_Palette(0, 0x1C00, blur->palette.block, 0x44);
            MotionBlur_CopyScreen();
            MotionBlur_DrawView(&blur->view[0], blur->isSplit);
            MotionBlur_ResetRegs();
        }
    }
}

void func_00279668(void) {
}

/* The nearer (larger depth), the less is seen of the copy. */
void MotionBlur_MakePalette(u8 *color) {
    s32 i;

    for (i = 0; i < 256; i++) {
        u8 *entry = &color[CLUT_IDX(i) * 4];
        s32 alpha;

        entry[0] = 0x80;
        entry[1] = 0x80;
        entry[2] = 0x80;
        alpha = 0x80 - (i >> 1);
        if (alpha < 0) {
            entry[3] = 0;
        } else {
            entry[3] = alpha;
        }
    }
}

/* Compares the camera with the last picture's; 0: nothing to draw. */
s32 MotionBlur_UpdateView(BlurView *view) {
    VuVec turn;
    VuVec move;
    VuVec dir;
    VuVec lastDir;
    f32 *pos = view->camera[3];
    f32 *lastPos = view->last[3];
    BattleView *source;
    f32 dist;
    s32 i;

    memset(turn, 0, sizeof(VuVec));
    turn[3] = 1.0f;
    memset(move, 0, sizeof(VuVec));
    move[3] = 1.0f;
    memset(dir, 0, sizeof(VuVec));
    dir[3] = 1.0f;
    memset(lastDir, 0, sizeof(VuVec));
    lastDir[3] = 1.0f;
    source = &gBattleView->view[view->side];
    dist = 0.0f;
    sceVu0CopyMatrix(view->last, view->camera);
    sceVu0InversMatrix(view->camera, source->camera.view);
    view->camera[3][1] = 0.0f;
    view->last[3][1] = 0.0f;
    sceVu0Normalize(dir, pos);
    sceVu0Normalize(lastDir, lastPos);
    sceVu0OuterProduct(turn, lastDir, dir);
    sceVu0SubVector(move, lastPos, pos);
    dist = Vec_Length(move);
    if (dist >= 1.0f) {
        if (dist < 2.5f) {
            view->rate += 0.1f;
        }
        if (dist >= 2.5f && dist < 4.0f) {
            view->rate -= 0.15f;
        }
        if (dist > 4.0f) {
            view->rate += 0.1f;
        }
    } else {
        view->rate -= 0.15f;
    }
    if (view->rate > 1.0f) {
        view->rate = 1.0f;
    }
    if (view->rate < 0.0f) {
        view->rate = 0.0f;
        return 0;
    }
    view->shift = turn[1] * 100.0f;
    if (view->shift > 1.0f) {
        view->shift = 1.0f;
    }
    if (view->shift < -1.0f) {
        view->shift = -1.0f;
    }
    for (i = 0; i < 2; i++) {
        s32 alpha = view->alpha * view->rate - (f32)(i * 32);

        if (alpha < 0) {
            alpha = 0;
        }
        view->copy[i].pos[0] = (i + 1) * view->shift;
        view->copy[i].pos[1] = 0.0f;
        view->copy[i].pos[2] = 0.0f;
        view->copy[i].pos[3] = 1.0f;
        view->copy[i].color[0] = 128.0f;
        view->copy[i].color[1] = 128.0f;
        view->copy[i].color[2] = 128.0f;
        view->copy[i].color[3] = alpha;
    }
    return 1;
}

/* Copies the picture at half its size to block 0x2A00. */
void MotionBlur_CopyScreen(void) {
    u64 *pkt = VifList_Begin();
    s32 i;

    PUT(0x1000000000000009, PKT_AD);
    PUT(1, GS_COLCLAMP);
    PUT(0, GS_FBA_1);
    PUT(0x40150, GS_FRAME_1);
    PUT(0x1310000E0, GS_ZBUF_1);
    PUT(0x780000007800, GS_XYOFFSET_1);
    PUT(0xFF000000FF0000, GS_SCISSOR_1);
    PUT(0x6FC007FC00A, GS_CLAMP_1);
    PUT(0x60, GS_TEX1_1);
    PUT(0x30000, GS_TEST_1);
    PUT(0x1000000000000006, PKT_AD);
    PUT(0, GS_TEXFLUSH);
    PUT(!(gGfxState.frame & 1) ? 0x2000000664020E00 : 0x2000000664020000, GS_TEX0_1);
    PUT(0x44, GS_ALPHA_1);
    PUT(0x30000, GS_TEST_1);
    PUT(0x116, GS_PRIM);
    PUT(0x3F80000080808080, GS_RGBAQ_REG);
    PUT(0x4400000000000010, PKT_UV_XYZ2);
    for (i = 0; i < 16; i++) {
        pkt[0] = i * 0x200;
        pkt[1] = (u64)(0x7800 + i * 0x100) | 0x78000000;
        pkt += 2;
        pkt[0] = (u64)((i * 32 + 32) << 4) | 0x1C000000;
        pkt[1] = ((u64)(i * 16 + 0x790) << 4) | 0x88000000;
        pkt += 2;
    }
    VifList_End(pkt);
}

void MotionBlur_DrawView(BlurView *view, u8 isSplit) {
    PacketSprite packet;
    u64 *pkt;
    s32 shift = 0;
    s32 left = 0;
    s32 texW;
    s32 texH;

    if (isSplit) {
        shift = 1;
        left = view->side ? 128 : 0;
    }
    pkt = VifList_Begin();
    PUT(0x1000000000000009, PKT_AD);
    PUT(0x1310000E0, GS_ZBUF_1);
    PUT(0x20170, GS_FRAME_1);
    PUT(0x7C0000007C00, GS_XYOFFSET_1);
    PUT(0x7F0000007F0000, GS_SCISSOR_1);
    PUT(0x3FC003FC00A, GS_CLAMP_1);
    PUT(0, GS_TEXFLUSH);
    texW = TexSize_GetLog2(256);
    texH = TexSize_GetLog2(256);
    PUT(((u64)texW << 26) | ((u64)texH << 30) | 0x400012A00, GS_TEX0_1);
    PUT(0x116, GS_PRIM);
    PUT(((u64)(view->alpha * view->rate) << 24) | 0x3F80000000808080, GS_RGBAQ_REG);
    {
        s32 num = (256 >> shift) / 32;
        s32 step = 128 / num;
        s32 i;

        PUT((u64)num | 0x4400000000000000, PKT_UV_XYZ2);
        for (i = 0; i < num; i++) {
            pkt[0] = (left + i * 32) << 4;
            pkt[1] = (u64)(((i * step) << 4) + 0x7C00) | 0x7C000000;
            pkt += 2;
            pkt[0] = (u64)((left + i * 32 + 32) << 4) | 0x10000000;
            pkt[1] = (u64)((((i + 1) * step) << 4) + 0x7C00) | 0x84000000;
            pkt += 2;
        }
    }
    {
        s32 strip = 256 >> shift;
        s32 num;
        s32 step;
        s32 i;

        PUT(0x1000000000000001, PKT_AD);
        PUT(0xFF00000000020170, GS_FRAME_1);
        num = strip / strip;
        step = 128 / num;
        for (i = 0; i < 2; i++) {
            s32 x;
            s32 y;
            s32 size;
            s32 j;

            PUT(0x2400000000008001, 0x10);
            pkt[0] = 0x156;
            pkt[1] = ((u64)view->copy[i].color[3] << 24) | 0x3F80000000808080;
            pkt += 2;
            PUT((u64)num | 0x4400000000000000, PKT_UV_XYZ2);
            x = view->copy[i].pos[0];
            y = view->copy[i].pos[1];
            size = view->copy[i].size;
            for (j = 0; j < num; j++) {
                pkt[0] = (u64)(((left + j * strip) << 4) + 8) | 0x80000;
                pkt[1] = (u64)(((j * step + x - size) << 4) + 0x7C00) | ((u64)(((y - size) << 4) + 0x7C00) << 16);
                pkt += 2;
                pkt[0] = (u64)(((left + (j + 1) * strip) << 4) + 8) | 0x10080000;
                pkt[1] = (u64)((((j + 1) * step + size + x) << 4) + 0x7C00) | ((u64)((y + size + 0x840) << 4) << 16);
                pkt += 2;
            }
        }
    }
    PUT(0x1000000000000008, PKT_AD);
    PUT(!(gGfxState.frame & 1) ? 0xFF00000000080070 : 0xFF00000000080000, GS_FRAME_1);
    PUT(0x720000007000, GS_XYOFFSET_1);
    PUT(0x44, GS_ALPHA_1);
    PUT(0x3F80000080808080, GS_RGBAQ_REG);
    PUT(0, GS_TEXFLUSH);
    PUT(0x5DC00AE00, GS_TEX0_1);
    PUT((u64)view->x | ((u64)(view->x + view->w - 1) << 16) | ((u64)view->y << 32) |
            ((u64)(view->y + view->h - 1) << 48),
        GS_SCISSOR_1);
    PUT(0x156, GS_PRIM);
    {
        s32 x = view->x;
        s32 num = view->w / 32;
        s32 step = 128 / num;
        s32 u = 0;
        s32 i;

        packet.prim = 0x156;
        packet.tag = PACKET_TAG(5);
        packet.gifTag = 0x8400000000008001;
        packet.gifRegs = 0xF4343160;
        packet.tex0 = 0x5DC00AE00;
        packet.r = 0x80;
        packet.g = 0x80;
        packet.b = 0x80;
        packet.a = 0x80;
        packet.q = 1.0f;
        for (i = 0; i < num; i++) {
            s32 next = u + step;

            packet.vtx[0].u = (u << 4) + 8;
            packet.vtx[0].v = 8;
            packet.vtx[0].x = (x << 4) + 0x7000;
            packet.vtx[0].y = 0x7200;
            packet.vtx[0].z = 0;
            packet.vtx[1].u = (next << 4) + 8;
            packet.vtx[1].v = 0x808;
            packet.vtx[0].f = 0xFF;
            packet.vtx[1].x = ((x + 32) << 4) + 0x7000;
            packet.vtx[1].y = 0x8E00;
            packet.vtx[1].z = 0;
            packet.vtx[1].f = 0xFF;
            u = next;
            x += 32;
            memcpy(pkt, &packet.gifTag, *(u16 *)&packet * 16);
            pkt = (u64 *)((u8 *)pkt + *(u16 *)&packet * 16);
        }
    }
    VifList_End(pkt);
}

/* Back to drawing onto the screen. */
void MotionBlur_ResetRegs(void) {
    u64 *pkt = VifList_Begin();

    PUT(0x1000000000008006, PKT_AD);
    PUT(0x80000 | DRAW_BUFFER, GS_FRAME_1);
    PUT(0x720000007000, GS_XYOFFSET_1);
    PUT(0x1BF000001FF0000, GS_SCISSOR_1);
    PUT(0x70000, GS_TEST_1);
    PUT(GS_ZBUF_DRAW, GS_ZBUF_1);
    PUT(0, GS_CLAMP_1);
    VifList_End(pkt);
}
