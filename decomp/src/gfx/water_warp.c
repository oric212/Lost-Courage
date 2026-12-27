#include "common.h"
#include "battle/battle_work.h"
#include "gfx/screen_fx.h"
#include "gfx/water_warp.h"
#include "sys/file.h"
#include "sys/lib.h"
#include "sys/vif_list.h"
#include "sys/vu0.h"
#ifdef BT2_PC
#include "pc_settings.h"
#endif

/* The picture is copied at half its height and drawn again as a net whose points sway around two centres. */

#define ROWS 6
#define COLUMNS_MAX 10
#define PI 3.1415926f

typedef struct {
    f32 phase[2]; /* of the two waves */
    f32 speed[2];
    u32 color; /* 0x10: r, g, b, a */
} WaterWarp; /* 0x14 */

WaterWarp *gWaterWarp = NULL;

u8 *Stage_GetFx(s32 kind);
void WaterWarp_SetColor(s32 side, u8 r, u8 g, u8 b, s32 a);

void WaterWarp_Reset(void) {
    s32 i;

    for (i = 0; i < 2; i++) {
        gWaterWarp[i].speed[0] = 0.06f;
        gWaterWarp[i].speed[1] = 0.04f;
    }
}

void WaterWarp_Init(void) {
    gWaterWarp = Mem_Alloc(sizeof(WaterWarp) * 2);
    memset(gWaterWarp, 0, sizeof(WaterWarp) * 2);
    WaterWarp_Reset();
}

void WaterWarp_Term(void) {
    if (gWaterWarp) {
        Mem_Free(gWaterWarp);
        gWaterWarp = NULL;
    }
}

void WaterWarp_Draw(u8 isHalf, s32 side) {
    s32 px[ROWS][COLUMNS_MAX];
    s32 py[ROWS][COLUMNS_MAX];
    s32 w;
    s32 h = 0x1C0;
    s32 texW;
    s32 texH = 0xE0;
    s32 left;
    s32 right;
    s32 cols;
    s32 i;
    s32 j;
    s32 num;
    s32 step;
    u64 *pkt;
    u8 *fx;

    if (gBattle->flags & 0x2000) {
        return;
    }
    fx = Stage_GetFx(7);
    WaterWarp_SetColor(side, fx[1], fx[2], fx[3], fx[4]);
    if (!(gBattle->flags & 0x100)) {
        gWaterWarp[side].phase[0] += gWaterWarp[side].speed[0];
        if (gWaterWarp[side].phase[0] > PI) {
            gWaterWarp[side].phase[0] -= 2.0f * PI;
        }
        gWaterWarp[side].phase[1] += gWaterWarp[side].speed[1];
        if (gWaterWarp[side].phase[1] > PI) {
            gWaterWarp[side].phase[1] -= 2.0f * PI;
        }
    }
    if (isHalf) {
        w = 256;
        texW = 256;
        cols = 5;
        if (side == 0) {
            left = 0;
            right = 256;
        } else {
            left = 256;
            right = 512;
        }
    } else {
        w = 512;
        texW = 512;
        left = 0;
        right = 512;
        cols = 10;
    }
    for (i = 0; i < ROWS; i++) {
        for (j = 0; j < cols; j++) {
            s32 x = j * texW / (cols - 1);
            s32 y = i * texH / (ROWS - 1);
            f32 dx;
            f32 dy;
            f32 len;

            px[i][j] = x << 4;
            py[i][j] = y << 4;
            dx = x - texW * 0.2f;
            dy = y - texH * 0.2f;
            len = sqrtf(dx * dx + dy * dy);
            px[i][j] += (s32)(cosf(gWaterWarp[side].phase[0] + len * 0.2f) * (dx / len) * 3.0f * 16.0f);
            py[i][j] += (s32)(cosf(gWaterWarp[side].phase[0] + len * 0.2f) * (dy / len) * 3.0f * 16.0f);
            dx = x - texW * 0.8f;
            dy = y - texH * 0.8f;
            len = sqrtf(dx * dx + dy * dy);
            px[i][j] += (s32)(cosf(gWaterWarp[side].phase[1] + len * 0.2f) * (dx / len) * 3.0f * 16.0f);
            py[i][j] += (s32)(cosf(gWaterWarp[side].phase[1] + len * 0.2f) * (dy / len) * 3.0f * 16.0f);
            if (px[i][j] < 0) {
                px[i][j] = 0;
            }
            if (px[i][j] > texW << 4) {
                px[i][j] = texW << 4;
            }
            if (py[i][j] < 0) {
                py[i][j] = 0;
            }
            if (py[i][j] > texH << 4) {
                py[i][j] = texH << 4;
            }
        }
    }
    pkt = VifList_Begin();
    PUT(0x1000000000000009, PKT_AD);
    PUT(0x30000, GS_TEST_1);
    PUT(0, GS_FBA_1);
    PUT(0x60, GS_TEX1_1);
    PUT(!(gGfxState.frame & 1) ? 0x264020E00 : 0x264020000, GS_TEX0_1);
    PUT(0x80150, GS_FRAME_1);
    PUT(0x1310000E0, GS_ZBUF_1);
    PUT(((u64)(texW - 1) << 16) | ((u64)(texH - 1) << 48), GS_SCISSOR_1);
    PUT(0xA | ((u64)left << 4) | ((u64)right << 14) | ((u64)h << 34), GS_CLAMP_1);
    PUT(0x44, GS_ALPHA_1);
    PUT(0x1000000000000002, PKT_AD);
    PUT(0x116, GS_PRIM);
#ifdef BT2_PC
    PUT(PC_SHARP_COPY, GS_RGBAQ_REG);
#else
    PUT(0x3F80000080808080, GS_RGBAQ_REG);
#endif
    num = w / 32;
    step = texW / num;
    PUT((u64)num | 0x4400000000000000, PKT_UV_XYZ2);
    for (i = 0; i < num; i++) {
        s32 u = left + i * 32;

        pkt[0] = u << 4;
        pkt[1] = (u64)GS_X(i * step) | 0x72000000;
        pkt += 2;
        pkt[0] = (u64)((u + 32) << 4) | 0x1C000000;
        pkt[1] = (u64)GS_X((i + 1) * step) | 0x80000000;
        pkt += 2;
    }
    PUT(0x1000000000000004, PKT_AD);
    PUT(0x264022A00, GS_TEX0_1);
    PUT(!(gGfxState.frame & 1) ? 0x80070 : 0x80000, GS_FRAME_1);
    PUT((u64)left | ((u64)(right - 1) << 16) | ((u64)(h - 1) << 48), GS_SCISSOR_1);
    PUT(((u64)texW << 14) | ((u64)texH << 34) | 0xA, GS_CLAMP_1);
    for (i = 0; i < ROWS - 1; i++) {
        PUT(0x2400000000000001, 0x10);
        PUT(0x114, (u64)gWaterWarp[side].color | 0x3F80000000000000);
        PUT((u64)cols | 0x4400000000000000, PKT_UV_XYZ2);
        for (j = 0; j < cols; j++) {
            s32 x = left + j * w / (cols - 1);
            s32 y = h * i / (ROWS - 1);

            pkt[0] = (u64)px[i][j] | ((u64)py[i][j] << 16);
            pkt[1] = (u64)GS_X(x) | ((u64)GS_Y(y) << 16);
            pkt += 2;
            y = h * (i + 1) / (ROWS - 1);
            pkt[0] = (u64)px[i + 1][j] | ((u64)py[i + 1][j] << 16);
            pkt[1] = (u64)GS_X(x) | ((u64)GS_Y(y) << 16);
            pkt += 2;
        }
    }
    PUT(0x1000000000008002, PKT_AD);
    PUT(0x310000E0, GS_ZBUF_1);
    PUT(0x1BF000001FF0000, GS_SCISSOR_1);
    VifList_End(pkt);
}

void WaterWarp_SetColor(s32 side, u8 r, u8 g, u8 b, s32 a) {
    gWaterWarp[side].color = (r | (a << 24)) | ((b << 16) | (g << 8));
}
