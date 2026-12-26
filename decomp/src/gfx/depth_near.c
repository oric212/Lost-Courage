#include "common.h"
#include "gfx/depth_alpha.h"
#include "gfx/depth_draw.h"
#include "gfx/tex_file.h"
#include "sys/vif_list.h"

/* Marks the nearest depth (255), where the effects laid something in front of everything. */

#define DEPTH_FRAME 0xE0
#define DEPTH_BLOCK 0x1C00

void DepthNear_MakePalette(u8 *color) {
    s32 i;

    color[0] = 0;
    color[1] = 0;
    color[2] = 0;
    color[3] = 0;
    for (i = 0; i < 256; i++) {
        s32 idx = CLUT_IDX(i);

        idx *= 4;
        if (i != 255) {
            color[idx] = 0;
            color[idx + 1] = 0;
            color[idx + 2] = 0;
            color[idx + 3] = 0;
        } else {
            color[idx] = 0x40;
            color[idx + 1] = 0x40;
            color[idx + 2] = 0x40;
            color[idx + 3] = 0x40;
        }
    }
}

void DepthNear_Init(DepthPalette *palette, u16 block) {
    DepthPalette_Init(palette, block);
    DepthNear_MakePalette(palette->color);
}

void DepthNear_Draw(DepthPalette *palette) {
    VifList_Add(palette->call, 0x10);
    GsReg_FlushTex();
    GsReg_SetZbuf(DEPTH_FRAME, 1);
    GsReg_SetScissor(0, 511, 0, 447);
    DepthDraw_Palette(0, DEPTH_BLOCK, palette->block, 0x44);
    GsReg_SetZbuf(DEPTH_FRAME, 0);
}
