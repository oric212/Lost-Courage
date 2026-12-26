#include "common.h"
#include "battle/chara_draw.h"
#include "gfx/depth_draw.h"
#include "gfx/part_glow.h"
#include "gfx/tex_file.h"
#include "sys/lib.h"

s32 CharaDraw_GetFlash(DrawChara *chara, f32 *rate); /* chara_draw.c */

/*
 * Models are drawn with the number of their palette in the picture's alpha: 20 numbers for each model. A palette turns
 * the numbers into brightness, and what is bright glows.
 */

#define COLORS_PER_MODEL 20

s32 gPartGlowLevel = 0x80;
s32 gPartGlowAlpha = 0x6E;

void PartGlow_MakePalette(u8 *color, u8 *value) {
    s32 i;

    for (i = 0; i < 256; i++) {
        s32 idx = CLUT_IDX(i);

        idx *= 4;
        if (idx == 255) { /* bug: meant i; this is never so */
            color[idx] = 0;
            color[idx + 1] = 0;
            color[idx + 2] = 0;
            color[idx + 3] = 0;
        } else {
            color[idx] = 0xFF;
            color[idx + 1] = 0xFF;
            color[idx + 2] = 0xFF;
            if (value[i] == 0x80) {
                color[idx + 3] = 0;
            } else {
                color[idx + 3] = value[i];
            }
        }
    }
}

void PartGlow_SetModel(u8 *value, DrawChara *chara) {
    CharaDraw *draw = &chara->draw;
    s32 first = draw->slot * COLORS_PER_MODEL;
    s32 i;

    if (draw->flags.all & DRAW_LIGHT_SIDE) {
        value[first] = 0;
        for (i = 1; i < COLORS_PER_MODEL; i++) {
            value[first + i] = 0xFF;
        }
    } else if (chara->draw.flags.all & DRAW_LIGHT_FADE) {
        f32 rate;
        u8 level;

        CharaDraw_GetFlash(chara, &rate);
        level = rate * 90.0f;
        value[first] = 0;
        for (i = 1; i < COLORS_PER_MODEL; i++) {
            value[first + i] = level;
        }
    } else {
        for (i = 0; i < COLORS_PER_MODEL; i++) {
            s64 unset = 0x80; /* 64 bits: only so the comparison comes out like the original's */
            s32 level;

            if (draw->unkA8 != 0.0f) {
                if (draw->unk94[i] == unset) {
                    level = draw->unkA8 * 160.0f;
                    if (level == 0x80) {
                        level = 0x81;
                    }
                    if (level > 255) {
                        level = 255;
                    }
                } else {
                    s32 old = draw->unk94[i];
                    s32 raised = draw->unkA8 * 160.0f;

                    if (raised < old) {
                        raised = old;
                    }
                    level = raised;
                    if (raised == 0x80) {
                        level = 0x81;
                    }
                    if (level > 255) {
                        level = 255;
                    }
                }
            } else {
                level = draw->unk94[i];
            }
            value[first + i] = level;
        }
    }
}

void PartGlow_Update(PartGlow *glow) {
    u8 value[256];
    s32 i;

    memset(value, 0, sizeof(value));
    for (i = 0; i < gCharaModels->charaNum; i++) {
        PartGlow_SetModel(value, &gCharaModels->chara[i].model);
    }
    for (i = 0; i < gCharaModels->modelNum; i++) {
        DrawChara *model = &gCharaModels->model[i];

        if (model->draw.flags.all & DRAW_2) {
            PartGlow_SetModel(value, model);
        }
    }
    PartGlow_MakePalette(glow->cur->color, value);
}

void PartGlow_Init(PartGlow *glow, u16 block) {
    memset(glow, 0, sizeof(PartGlow));
    DepthPalette_Init(&glow->palette[0], block);
    DepthPalette_Init(&glow->palette[1], block);
    glow->cur = &glow->palette[glow->idx];
    PartGlow_Update(glow);
    glow->idx ^= 1;
    glow->cur = &glow->palette[glow->idx];
}

void PartGlow_ResetRegs(void) {
    DepthDraw_CopyBack();
}

void PartGlow_Draw(PartGlow *glow) {
    PartGlow_Update(glow);
    VifList_Add(glow->cur->call, 0x10);
    GsReg_FlushTex();
    GsReg_SetFrame(DRAW_BUFFER, 8, 0xFFFFFF);
    DepthDraw_Palette(0, 0x1C00, glow->cur->block, 0x44);
    GsReg_SetFrame(DRAW_BUFFER, 8, 0);
    Bloom_Draw(10, gPartGlowLevel, 1, gPartGlowAlpha, 1, 0, NULL);
}
