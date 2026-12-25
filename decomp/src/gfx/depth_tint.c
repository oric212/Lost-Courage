#include "common.h"
#include "gfx/depth_draw.h"
#include "gfx/depth_tint.h"
#include "gfx/tex_file.h"
#include "sys/lib.h"
#include "sys/vif_list.h"

/* The haze of a stage: a colour over the picture, stronger or weaker by the depth. */

void DepthTint_MakePalette(u8 *color, DepthTint *tint) {
    f32 table[256];
    s32 i;

    memset(table, 0, sizeof(table));
    ToneCurve_Make(&tint->curve, table);
    if (tint->isAdded) {
        for (i = 0; i < 256; i++) {
            s32 idx = CLUT_IDX(i);
            s32 value[3];

            idx *= 4;
            if (tint->isNearClear && i == 255) {
                color[idx] = 0;
                color[idx + 1] = 0;
                color[idx + 2] = 0;
                color[idx + 3] = 0;
            } else {
                f32 r = tint->color[0];
                f32 g = tint->color[1];
                f32 b = tint->color[2];
                f32 strength = tint->strength;

                value[0] = table[i] * r * 128.0f * strength;
                color[idx] = value[0];
                value[1] = table[i] * g * 128.0f * strength;
                color[idx + 1] = value[1];
                value[2] = table[i] * b * 128.0f * strength;
                color[idx + 2] = value[2];
                color[idx + 3] = 0x80;
            }
        }
    } else {
        for (i = 0; i < 256; i++) {
            s32 idx = CLUT_IDX(i);
            s32 value[3];

            idx *= 4;
            if (tint->isNearClear && i == 255) {
                color[idx] = 0;
                color[idx + 1] = 0;
                color[idx + 2] = 0;
                color[idx + 3] = 0;
            } else {
                value[0] = tint->color[0] * 255.0f;
                value[1] = tint->color[1] * 255.0f;
                value[2] = tint->color[2] * 255.0f;
                color[idx] = value[0];
                color[idx + 1] = value[1];
                color[idx + 2] = value[2];
                color[idx + 3] = table[i] * 128.0f * tint->strength;
            }
        }
    }
}

void func_00280938(DepthTint *tint) {
}

void DepthTint_Init(DepthTint *tint, u16 block) {
    memset(tint, 0, sizeof(DepthTint));
    block += 4;
    DepthPalette_Init(&tint->palette, block);
}

void DepthTint_Draw(DepthTint *tint) {
    VifList_Add(tint->palette.call, 0x10);
    GsReg_FlushTex();
    if (tint->isAdded) {
        DepthDraw_Palette(0, 0x1C00, tint->palette.block, 0x48);
    } else {
        DepthDraw_Palette(0, 0x1C00, tint->palette.block, 0x44);
    }
}

void DepthTint_Set(DepthTint *tint, u8 *data, s32 unused) {
    if (data == NULL) {
        tint->isOn = 0;
        tint->isAdded = 1;
        tint->isNearClear = 0;
        tint->color[0] = 0.5f;
        tint->color[1] = 0.5f;
        tint->color[2] = 0.5f;
        tint->strength = 1.0f;
        tint->curve.point[0].pos[0] = 0.0f;
        tint->curve.point[0].pos[1] = 0.0f;
        tint->curve.point[0].pos[2] = 0.0f;
        tint->curve.point[0].pos[3] = 1.0f;
        tint->curve.point[1].pos[0] = 128.0f;
        tint->curve.point[1].pos[1] = 0.0f;
        tint->curve.point[1].pos[2] = 128.0f;
        tint->curve.point[1].pos[3] = 1.0f;
        tint->curve.point[2].pos[0] = 255.0f;
        tint->curve.point[2].pos[1] = 0.0f;
        tint->curve.point[2].pos[2] = 255.0f;
        tint->curve.point[2].pos[3] = 1.0f;
    } else {
        tint->isOn = data[0];
        tint->isAdded = data[1];
        tint->isNearClear = data[2];
        tint->color[0] = data[3] / 255.0f;
        tint->color[1] = data[4] / 255.0f;
        tint->color[2] = data[5] / 255.0f;
        tint->strength = data[6] / 128.0f;
        tint->curve.point[0].pos[0] = data[7];
        tint->curve.point[0].pos[1] = 0.0f;
        tint->curve.point[0].pos[2] = data[8];
        tint->curve.point[0].pos[3] = 1.0f;
        tint->curve.point[1].pos[0] = data[9];
        tint->curve.point[1].pos[1] = 0.0f;
        tint->curve.point[1].pos[2] = data[10];
        tint->curve.point[1].pos[3] = 1.0f;
        tint->curve.point[2].pos[0] = data[11];
        tint->curve.point[2].pos[1] = 0.0f;
        tint->curve.point[2].pos[2] = data[12];
        tint->curve.point[2].pos[3] = 1.0f;
    }
    DepthTint_MakePalette(tint->palette.color, tint);
}
