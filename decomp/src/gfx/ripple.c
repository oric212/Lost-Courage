#include "common.h"
#include "battle/cam_anim.h"
#include "battle/battle_view.h"
#include "gfx/depth_draw.h"
#include "gfx/ripple.h"
#include "gfx/stage.h"
#include "gfx/tex_file.h"
#include "sys/file.h"
#include "sys/lib.h"
#ifdef BT2_PC
#include "pc_settings.h"
#endif

/*
 * The picture wavers, as in hot air or under water. A copy at half its size is drawn as a net of strips; each point of
 * the net takes its part of the copy from a place that moves at random. The palette sets how much is seen at each
 * depth. In a match with two halves of the screen each has its own.
 */

Ripple *gRipple = NULL;

void Ripple_MakePalette(u8 *color, ToneCurve *curve, f32 rate) {
    f32 table[256];
    s32 i;

    memset(table, 0, sizeof(table));
    ToneCurve_Make(curve, table);
    for (i = 0; i < 256; i++) {
        s32 idx = CLUT_IDX(i);

        idx *= 4;
        color[idx] = 0;
        color[idx + 1] = 0;
        color[idx + 2] = 0;
        color[idx + 3] = table[i] * 128.0f * rate;
    }
}

void Ripple_Reset(void) {
    s32 i;

    if (gBattle->flags & 3) {
        for (i = 0; i < 2; i++) {
            Ripple *ripple = &gRipple[i];

            ripple->cols = RIPPLE_COLS;
            ripple->rows = RIPPLE_ROWS;
            ripple->rangeX = 0x80;
            ripple->rangeY = 0x80;
            ripple->r = 0x80;
            ripple->g = 0x80;
            ripple->b = 0x80;
            ripple->a = 0xC0;
            ripple->period = 1;
            ripple->count = 0;
            ripple->speed = 0.1f;
            ripple->curve.point[0].pos[0] = 0.0f;
            ripple->curve.point[0].pos[1] = 0.0f;
            ripple->curve.point[0].pos[2] = 128.0f;
            ripple->curve.point[0].pos[3] = 1.0f;
            ripple->curve.point[1].pos[0] = 200.0f;
            ripple->curve.point[1].pos[1] = 0.0f;
            ripple->curve.point[1].pos[2] = 128.0f;
            ripple->curve.point[1].pos[3] = 1.0f;
            ripple->curve.point[2].pos[0] = 255.0f;
            ripple->curve.point[2].pos[1] = 0.0f;
            ripple->curve.point[2].pos[2] = 255.0f;
            ripple->curve.point[2].pos[3] = 1.0f;
        }
    }
}

void Ripple_Init(u16 block) {
    if (gBattle->flags & 3) {
        gRipple = Mem_Alloc(sizeof(Ripple) * 2);
        memset(gRipple, 0, sizeof(Ripple) * 2);
        DepthPalette_Init(&gRipple[0].palette, block);
        DepthPalette_Init(&gRipple[1].palette, block);
        Ripple_Reset();
    }
}

void Ripple_Term(void) {
    if ((gBattle->flags & 3) && gRipple != NULL) {
        Mem_Free(gRipple);
        gRipple = NULL;
    }
}

/* The higher the camera, the less is seen. */
void Ripple_UpdatePalette(Ripple *ripple, u8 isHalf, s32 side) {
    f32 top = -Stage_GetTop();
    f32 height = -gBattleView->view[side].pos[1];
    f32 rate = height / top * 0.5f;

    Ripple_MakePalette(ripple->palette.color, &ripple->curve, ripple->a / 255.0f * (1.0f - rate));
}

void Ripple_Move(Ripple *ripple, u8 isHalf, s32 side) {
    s32 cols = ripple->cols;
    s32 rows = ripple->rows;
    s8 *aimX;
    s8 *aimY;
    s32 i;
    s32 j;

    if (isHalf) {
        cols /= 2;
    }
    if (ripple->count % ripple->period == 0) {
        for (i = 0; i < rows; i++) {
            aimX = ripple->aimX[i];
            aimY = ripple->aimY[i];
            for (j = 0; j < cols; j++) {
                *aimX++ = rand() % (ripple->rangeX * 2) - ripple->rangeX;
                *aimY++ = rand() % (ripple->rangeY * 2) - ripple->rangeY;
            }
        }
    }
    for (i = 0; i < rows; i++) {
        s8 *x;
        s8 *y;

        aimX = ripple->aimX[i];
        aimY = ripple->aimY[i];
        x = ripple->x[i];
        y = ripple->y[i];
        for (j = 0; j < cols; j++) {
            *x += (s32)((*aimX++ - *x) * ripple->speed);
            x++;
            *y += (s32)((*aimY++ - *y) * ripple->speed);
            y++;
        }
    }
    ripple->count++;
}

/* The depth through the palette into the picture's alpha. */
void Ripple_DrawDepth(Ripple *ripple, u8 isHalf, s32 side) {
    VifList_Add(ripple->palette.call, 0x10);
    GsReg_FlushTex();
    GsReg_SetFrame(DRAW_BUFFER, 8, 0xFFFFFF);
    GsReg_SetZbuf(0xE0, 1);
    DepthDraw_Palette(0, 0x1C00, ripple->palette.block, 0x44);
    GsReg_SetZbuf(0xE0, 0);
}

#define CLAMP(value, max) ((value) < 0 ? 0 : ((value) > (max) ? (max) : (value)))

void Ripple_DrawNet(Ripple *ripple, u8 isHalf, s32 side) {
    s32 w = 512;
    s32 texW = 512;
    s32 right = 512;
    s32 bottom = 448;
    s32 texH = 224;
    s32 left = 0;
    s32 cols = ripple->cols;
    s32 rows = ripple->rows;
    s32 strip;
    s32 num;
    s32 step;
    u64 *pkt;
    s32 k;
    s32 i;
    s32 j;

    if (isHalf) {
        texW = 256;
        cols /= 2;
        left = side == 1 ? right / 2 : 0;
        w = 256;
    }
    pkt = VifList_Begin();
    PUT(0x1000000000000008, PKT_AD);
    PUT(0x30000, GS_TEST_1);
    PUT(0, GS_FBA_1);
    PUT(0x60, GS_TEX1_1);
    PUT(!(gGfxState.frame & 1) ? 0x264020E00 : 0x264020000, GS_TEX0_1);
    PUT(0x80150, GS_FRAME_1);
    PUT(0x1310000E0, GS_ZBUF_1);
    PUT(((u64)(texW - 1) << 16) | ((u64)(texH - 1) << 48), GS_SCISSOR_1);
    PUT(((u64)left << 4) | ((u64)right << 14) | 0xA | ((u64)bottom << 34), GS_CLAMP_1);
    PUT(0x1000000000000002, PKT_AD);
    PUT(0x116, GS_PRIM);
#ifdef BT2_PC
    PUT(PC_SHARP_COPY, GS_RGBAQ_REG);
#else
    PUT(0x3F80000080808080, GS_RGBAQ_REG);
#endif
    strip = 32;
    num = w / strip;
    step = texW / num;
    PUT((u64)num | 0x4400000000000000, PKT_UV_XYZ2);
    for (k = 0; k < num; k++) {
        u64 y;

        pkt[0] = (left + k * strip) << 4;
        pkt[1] = (u64)(((k * step >> 1) << 4) + 0x6FF8) | 0x71F80000;
        pkt += 2;
        y = (((k + 1) * step >> 1) << 4) + 0x6FF8;
        pkt[0] = (u64)((left + (k + 1) * strip) << 4) | 0x1C000000;
        pkt[1] = y | 0x7FF80000;
        pkt += 2;
    }
    PUT(0x1000000000000006, PKT_AD);
    PUT(0x60, GS_TEX1_1);
    PUT(0x264022A00, GS_TEX0_1);
    PUT(!(gGfxState.frame & 1) ? 0x80070 : 0x80000, GS_FRAME_1);
    PUT((u64)left | ((u64)(right - 1) << 16) | ((u64)(bottom - 1) << 48), GS_SCISSOR_1);
    PUT(((u64)texW << 14) | ((u64)texH << 34) | 0xA, GS_CLAMP_1);
    PUT(0x54, GS_ALPHA_1);
    for (i = 0; i < rows - 1; i++) {
        s8 *netX = ripple->x[i];
        s8 *netY = ripple->y[i];
        s8 *nextX = ripple->x[i + 1];
        s8 *nextY = ripple->y[i + 1];

        PUT(0x2400000000000001, 0x10);
        PUT(0x154, (u64)ripple->r | ((u64)ripple->g << 8) | ((u64)ripple->b << 16)
                       | ((u64)ripple->a << 24) | ((u64)0x3F800000 << 32));
        PUT((u64)cols | 0x4400000000000000, PKT_UV_XYZ2);
        for (j = 0; j < cols; j++) {
            s32 u = (j * texW / (cols - 1) << 4) + *netX;
            s32 v = (texH * i / (rows - 1) << 4) + *netY;
            s32 x = j * w / (cols - 1) + left;
            s32 y = bottom * i / (rows - 1);
            s32 next;

            u = CLAMP(u, texW << 4);
            v = CLAMP(v, texH << 4);
            pkt[0] = (u64)(u >> 1) | ((u64)v << 16);
            pkt[1] = (u64)(((x + 0x700) << 4) - 8) | ((u64)((y << 4) + 0x71F8) << 16);
            pkt += 2;
            u = (j * texW / (cols - 1) << 4) + *nextX;
            v = (texH * (i + 1) / (rows - 1) << 4) + *nextY;
            next = i + 1;
            y = bottom * next / (rows - 1);
            u = CLAMP(u, texW << 4);
            v = CLAMP(v, texH << 4);
            pkt[0] = (u64)(u >> 1) | ((u64)v << 16);
            pkt[1] = (u64)(((x + 0x700) << 4) - 8) | ((u64)((y << 4) + 0x71F8) << 16);
            pkt += 2;
            netX++;
            nextX++;
            netY++;
            nextY++;
        }
    }
    PUT(0x1000000000008005, PKT_AD);
    PUT(GS_ZBUF_DRAW, GS_ZBUF_1);
    PUT(0x1BF000001FF0000, GS_SCISSOR_1);
    PUT(0x70000, GS_TEST_1);
    PUT(0, GS_CLAMP_1);
    PUT(0x44, GS_ALPHA_1);
    VifList_End(pkt);
}

void Ripple_DrawHalf(Ripple *ripple, u8 isHalf, s32 side) {
    Ripple_UpdatePalette(ripple, isHalf, side);
    if (!(gBattle->flags & BATTLE_FLAG_100)) {
        Ripple_Move(ripple, isHalf, side);
    }
    Ripple_DrawDepth(ripple, isHalf, side);
    Ripple_DrawNet(ripple, isHalf, side);
}

void Ripple_Draw(void) {
    if (gBattle->flags & 3) {
        if (gBattle->flags & BATTLE_FLAG_SPLIT) {
            do {
            if (CamAnim_CheckOn()) {
                Ripple_DrawHalf(&gRipple[0], 0, 0);
            } else if (!gBattleView->cur->isHalf) {
                Ripple_DrawHalf(&gRipple[0], 0, gBattleView->cur->idx);
            } else {
                Ripple_DrawHalf(&gRipple[0], 1, 0);
                Ripple_DrawHalf(&gRipple[1], 1, 1);
            }
            } while (0);
        } else {
            do {
                Ripple_DrawHalf(&gRipple[0], 0, 0);
            } while (0);
        }
    }
}

void Ripple_SetSize(s32 side, s32 cols, s32 rows) {
    if (gBattle->flags & 3) {
        gRipple[side].cols = cols;
        gRipple[side].rows = rows;
    }
}

void Ripple_SetRange(s32 side, s32 x, s32 y) {
    if (gBattle->flags & 3) {
        gRipple[side].rangeX = x;
        gRipple[side].rangeY = y;
    }
}

void Ripple_SetColor(s32 side, s32 r, s32 g, s32 b, s32 a) {
    if (gBattle->flags & 3) {
        gRipple[side].r = r;
        gRipple[side].g = g;
        gRipple[side].b = b;
        gRipple[side].a = a;
    }
}

void Ripple_SetSpeed(s32 side, s32 period, f32 speed) {
    if (gBattle->flags & 3) {
        gRipple[side].period = period;
        gRipple[side].speed = speed;
    }
}
