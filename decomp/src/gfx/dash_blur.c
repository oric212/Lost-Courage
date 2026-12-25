#include "common.h"
#include "battle/battle_view.h"
#include "battle/battle_work.h"
#include "gfx/dash_blur.h"
#include "gfx/screen_fx.h"
#include "sys/file.h"
#include "sys/lib.h"
#include "sys/vif_list.h"

/* The picture is copied at half its size, smeared three times, each time twice as far as before, and laid over the screen. */

#define PASSES 3
#define ALPHA_MASK 0xFF000000

DashBlur *gDashBlur = NULL;

extern VuVec gVecZeroPoint; /* 0, 0, 0, 1 */

void DashBlur_Reset(void) {
    s32 i;

    for (i = 0; i < 2; i++) {
        gDashBlur[i].dir[0] = 0.0f;
        gDashBlur[i].dir[1] = 0.0f;
        gDashBlur[i].dir[2] = 1.0f;
        gDashBlur[i].dir[3] = 0.0f;
        gDashBlur[i].scale = 2.0f;
        gDashBlur[i].scaleX = 2.0f;
        gDashBlur[i].scaleY = 2.0f;
        gDashBlur[i].isInView = 1;
        DashBlur_SetColorMiddle(i, 0x80, 0x80, 0x80, 0);
        DashBlur_SetColorRing(i, 0x80, 0x80, 0x80, 0);
        DashBlur_SetColorEdge(i, 0x80, 0x80, 0x80, 0);
    }
}

void DashBlur_Init(void) {
    gDashBlur = Mem_Alloc(sizeof(DashBlur) * 2);
    memset(gDashBlur, 0, sizeof(DashBlur) * 2);
    DashBlur_Reset();
}

void DashBlur_Term(void) {
    if (gDashBlur) {
        Mem_Free(gDashBlur);
        gDashBlur = NULL;
    }
}

/* The next word of a packet; `count` counts them. */
#define PUSH(value)                \
    {                              \
        u64 *to = pkt + count % 2; \
                                   \
        *to = (value);             \
        count++;                   \
        if (!(count & 1)) {        \
            pkt += 2;              \
        }                          \
    }

void DashBlur_Draw(u8 isHalf, s32 side) {
    VuVec dir;
    VuMtx mtx;
    s32 last;
    s32 w;
    s32 h;
    s32 texW;
    s32 texH;
    s32 left;
    s32 right;
    s32 image;
    s32 i;
    s32 count;
    s32 midX;
    s32 midY;
    u64 *pkt;

    if (!(gDashBlur[side].color[0] & ALPHA_MASK) && !(gDashBlur[side].color[1] & ALPHA_MASK) &&
        !(gDashBlur[side].color[2] & ALPHA_MASK)) {
        return;
    }
    h = 0x1C0;
    texH = 0xE0;
    if (isHalf) {
        w = 256;
        texW = 128;
        if (side == 0) {
            image = !(D_003B0850.frame & 1) ? 0xE00 : 0;
            left = 0;
            right = 256;
        } else {
            image = !(D_003B0850.frame & 1) ? 0xE80 : 0x80;
            left = 256;
            right = 512;
        }
    } else {
        w = 512;
        texW = 256;
        image = !(D_003B0850.frame & 1) ? 0xE00 : 0;
        left = 0;
        right = 512;
    }
    if (gDashBlur[side].isInView) {
        sceVu0CopyVector(dir, gDashBlur[side].dir);
    } else {
        if (gBattle->flags & 3) {
            sceVu0CopyMatrix(mtx, gBattleView->view[side].camera.view);
        } else {
            sceVu0CopyMatrix(mtx, gCamera->view);
        }
        sceVu0CopyVector(mtx[3], gVecZeroPoint);
        sceVu0ApplyMatrix(dir, mtx, gDashBlur[side].dir);
    }
    pkt = VifList_Begin();
    PUT(0x1000000000000008, PKT_AD);
    PUT(0x30000, GS_TEST_1);
    PUT(0, GS_FBA_1);
    PUT(0x60, GS_TEX1_1);
    PUT((u64)image | 0x24020000 | ((u64)9 << 30), GS_TEX0_1);
    PUT(0x40150, GS_FRAME_1);
    PUT(0x1310000E0, GS_ZBUF_1);
    PUT(((u64)(texW - 1) << 16) | ((u64)(texH - 1) << 48), GS_SCISSOR_1);
    PUT(((u64)(w - 1) << 14) | ((u64)(h - 1) << 34) | 0xA, GS_CLAMP_1);
    PUT(0x1000000000000003, PKT_AD);
    PUT(0x44, GS_ALPHA_1);
    PUT(0x116, GS_PRIM);
    PUT(0x3F80000080808080, GS_RGBAQ_REG);
    {
        s32 num = w / 32;
        s32 step = texW / num;

        PUT((u64)num | 0x8000 | 0x4400000000000000, PKT_UV_XYZ2);
        for (i = 0; i < num; i++) {
            s32 u = i * 32;

            pkt[0] = u << 4;
            pkt[1] = (u64)GS_X(i * step) | 0x72000000;
            pkt += 2;
            pkt[0] = (u64)((u + 32) << 4) | 0x1C000000;
            pkt[1] = (u64)GS_X((i + 1) * step) | ((u64)GS_Y(texH) << 16);
            pkt += 2;
        }
    }
    {
        s32 mul = 1;

        for (i = 0; i < PASSES; i++) {
            s32 size;
            s32 x;
            s32 y;
            s32 x1;
            s32 y1;
            f32 grow;

            if (!(i & 1)) {
                PUT(0x1000000000000002, PKT_AD);
                PUT(0x220012A00, GS_TEX0_1);
                PUT(0x4016C, GS_FRAME_1);
                last = 0x2D80;
            } else {
                PUT(0x1000000000000002, PKT_AD);
                PUT(0x220012D80, GS_TEX0_1);
                PUT(0x40150, GS_FRAME_1);
                last = 0x2A00;
            }
            size = mul * gDashBlur[side].scale * 16.0f;
            x = mul * gDashBlur[side].scaleX * dir[0] * 16.0f;
            x1 = 0;
            if (x < 0) {
                x1 = -x;
                x = 0;
            }
            y = mul * gDashBlur[side].scaleY * dir[1] * 16.0f;
            y1 = 0;
            if (y < 0) {
                y1 = -y;
                y = 0;
            }
            PUT(0x1000000000000002, PKT_AD);
            PUT(0x156, GS_PRIM);
            PUT(0x3F80000080808080, GS_RGBAQ_REG);
            {
                s32 j;
                s32 num = texW / 32;
                s32 step = texW / num;

                PUT((u64)num | 0x8000 | 0x4400000000000000, PKT_UV_XYZ2);
                for (j = 0; j < num; j++) {
                    s32 u = j * 32;

                    pkt[0] = (u64)((u << 4) + 8) | 0x80000;
                    pkt[1] = (u64)GS_X(j * step) | 0x72000000;
                    pkt += 2;
                    pkt[0] = (u64)(((u + 32) << 4) + 8) | ((u64)((texH << 4) + 8) << 16);
                    pkt[1] = (u64)GS_X((j + 1) * step) | ((u64)GS_Y(texH) << 16);
                    pkt += 2;
                }
            }
            PUT(0x1000000000000002, PKT_AD);
            PUT(0x156, GS_PRIM);
            PUT(0x3F80000040808080, GS_RGBAQ_REG);
            {
                s32 j;
                s32 num = texW / 32;
                s32 step = texW / num;

                PUT((u64)num | 0x8000 | 0x4400000000000000, PKT_UV_XYZ2);
                grow = (f32)((size + x) + (x1 + size)) / num;
                for (j = 0; j < num; j++) {
                    s32 u = j * 32;

                    pkt[0] = (u64)((u << 4) + 8) | 0x80000;
                    pkt[1] = (u64)(GS_X(j * step) + ((-size - x) + (s32)(grow * j))) | ((u64)(0x7200 + (-size - y)) << 16);
                    pkt += 2;
                    pkt[0] = (u64)(((u + 32) << 4) + 8) | ((u64)((texH << 4) + 8) << 16);
                    pkt[1] = (u64)(GS_X((j + 1) * step) + ((-size - x) + (s32)(grow * (j + 1)))) | ((u64)(GS_Y(texH) + (size + y1)) << 16);
                    pkt += 2;
                }
            }
            mul *= 2;
        }
    }
    PUT(0x1000000000000006, PKT_AD);
    PUT(!(D_003B0850.frame & 1) ? 0x80070 : 0x80000, GS_FRAME_1);
    PUT((u64)left | ((u64)(right - 1) << 16) | ((u64)(h - 1) << 48), GS_SCISSOR_1);
    PUT((u64)last | 0x20010000 | ((u64)8 << 30), GS_TEX0_1);
    PUT(((u64)(texW - 1) << 14) | ((u64)(texH - 1) << 34) | 0xA, GS_CLAMP_1);
    PUT(0x60, GS_TEX1_1);
    PUT(0x44, GS_ALPHA_1);
    midX = (dir[0] * 0.5f + 0.5f) * 16.0f * w;
    midY = (dir[1] * 0.5f + 0.5f) * 16.0f * h;
    {
        s32 x = midX >> 4;
        s32 y = midY >> 4;
        s32 u = (midX / 2) >> 4;
        s32 v = (midY / 2) >> 4;
        s32 xs[4];
        s32 ys[4];
        s32 us[4];
        s32 vs[4];

        xs[0] = x / 2;
        ys[0] = y / 2;
        xs[1] = x + (w - x) / 2;
        ys[1] = y / 2;
        xs[2] = x + (w - x) / 2;
        ys[2] = y + (h - y) / 2;
        xs[3] = x / 2;
        ys[3] = y + (h - y) / 2;
        us[0] = u / 2;
        vs[0] = v / 2;
        us[1] = u + (texW - u) / 2;
        vs[1] = v / 2;
        us[2] = u + (texW - u) / 2;
        vs[2] = v + (texH - v) / 2;
        us[3] = u / 2;
        vs[3] = v + (texH - v) / 2;
        PUT(0x1000000000000001, PKT_AD);
        PUT(0x15D, GS_PRIM);
        PUT(0x3400000000008006, 0x531);
        count = 0;
        PUSH((u64)gDashBlur[side].color[0] | 0x3F80000000000000);
        PUSH((u64)(midX / 2) | ((u64)(midY / 2) << 16));
        count = 0;
        PUSH((u64)(GS_X(left) + midX) | ((u64)(midY + 0x7200) << 16));
        for (i = 0; i < 5; i++) {
            PUSH((u64)gDashBlur[side].color[1] | 0x3F80000000000000);
            PUSH((u64)(us[i % 4] << 4) | ((u64)(vs[i % 4] << 4) << 16));
            PUSH((u64)GS_X(left + xs[i % 4]) | ((u64)GS_Y(ys[i % 4]) << 16));
        }
        {
            s32 screen[4][8] = {
                { 0, 0, w, 0, xs[1], ys[1], xs[0], ys[0] },
                { w, 0, w, h, xs[2], ys[2], xs[1], ys[1] },
                { w, h, 0, h, xs[3], ys[3], xs[2], ys[2] },
                { 0, h, 0, 0, xs[0], ys[0], xs[3], ys[3] },
            };
            s32 tex[4][8] = {
                { 0, 0, texW, 0, us[1], vs[1], us[0], vs[0] },
                { texW, 0, texW, texH, us[2], vs[2], us[1], vs[1] },
                { texW, texH, 0, texH, us[3], vs[3], us[2], vs[2] },
                { 0, texH, 0, 0, us[0], vs[0], us[3], vs[3] },
            };
            u32 color[4][4] = {
                { gDashBlur[side].color[2], gDashBlur[side].color[2], gDashBlur[side].color[1], gDashBlur[side].color[1] },
                { gDashBlur[side].color[2], gDashBlur[side].color[2], gDashBlur[side].color[1], gDashBlur[side].color[1] },
                { gDashBlur[side].color[2], gDashBlur[side].color[2], gDashBlur[side].color[1], gDashBlur[side].color[1] },
                { gDashBlur[side].color[2], gDashBlur[side].color[2], gDashBlur[side].color[1], gDashBlur[side].color[1] },
            };

            count = 0;
            for (i = 0; i < 4; i++) {
                s32 j;

                PUT(0x1000000000000001, PKT_AD);
                PUT(0x15D, GS_PRIM);
                PUT(0x3400000000008004, 0x531);
                for (j = 0; j < 4; j++) {
                    PUSH((u64)color[i][j] | 0x3F80000000000000);
                    PUSH((u64)(tex[i][j * 2] << 4) | ((u64)(tex[i][j * 2 + 1] << 4) << 16));
                    PUSH((u64)GS_X(left + screen[i][j * 2]) | ((u64)GS_Y(screen[i][j * 2 + 1]) << 16));
                }
            }
        }
    }
    PUT(0x1000000000008002, PKT_AD);
    PUT(0x310000E0, GS_ZBUF_1);
    PUT(0x1BF000001FF0000, GS_SCISSOR_1);
    VifList_End(pkt);
}

void DashBlur_SetDir(s32 side, f32 *dir, u8 isInView) {
    sceVu0Normalize(gDashBlur[side].dir, dir);
    gDashBlur[side].isInView = isInView;
}

void DashBlur_SetColorMiddle(s32 side, u8 r, u8 g, u8 b, s32 a) {
    gDashBlur[side].color[0] = (r | (a << 24)) | ((b << 16) | (g << 8));
}

void DashBlur_SetColorRing(s32 side, u8 r, u8 g, u8 b, s32 a) {
    gDashBlur[side].color[1] = (r | (a << 24)) | ((b << 16) | (g << 8));
}

void DashBlur_SetColorEdge(s32 side, u8 r, u8 g, u8 b, s32 a) {
    gDashBlur[side].color[2] = (r | (a << 24)) | ((b << 16) | (g << 8));
}
