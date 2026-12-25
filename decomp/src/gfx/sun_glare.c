#include "common.h"
#include "gfx/camera.h"
#include "gfx/depth_draw.h"
#include "gfx/stage.h"
#include "gfx/sun_glare.h"
#include "gfx/tex_file.h"
#include "sys/lib.h"
#include "sys/mtx_stack.h"

void Stage_GetVec30(f32 *out); /* stage_info.c */

/* The glare of the sun: the bright parts of the picture glow, most in the moment the sun comes into view. */

#define SCREEN_LEFT 1792.0f /* the screen's place in the graphics chip's coordinates */
#define SCREEN_TOP 1824.0f

void SunGlare_MakePalette(SunGlare *glare, u8 *color) {
    s32 i;

    for (i = 0; i < 256; i++) {
        s32 idx = CLUT_IDX(i);

        idx *= 4;
        if (i == 255) {
            color[idx] = 0xFF;
            color[idx + 1] = 0xFF;
            color[idx + 2] = 0xFF;
            color[idx + 3] = 0x80;
        } else {
            color[idx] = 0xFF;
            color[idx + 1] = 0xFF;
            color[idx + 2] = 0xFF;
            color[idx + 3] = glare->nearness;
        }
    }
}

void func_0027E9E8(void) {
}

void SunGlare_Update(SunGlare *glare) {
    VuMtx mtx;
    VuVec sun;
    VuVec screen;
    VuVec pos;

    if (glare->isOn) {
        if (glare->isBySun) {
            Stage_GetVec30(sun);
            Mtx24_Get(mtx);
            Mtx_ProjectVec(screen, mtx, sun);
            pos[0] = screen[0] - SCREEN_LEFT;
            pos[1] = screen[1] - SCREEN_TOP;
            pos[2] = screen[2];
            if (pos[2] > 0.0f && pos[0] >= gCamera->left && pos[0] <= gCamera->right + 1 && pos[1] >= gCamera->top
                && pos[1] <= gCamera->bottom + 1) {
                if (glare->state == 0 || glare->state == 1) {
                    glare->state = 1;
                    glare->level += glare->step;
                    if (glare->level > glare->max) {
                        glare->level = glare->max;
                        glare->state = 2;
                    }
                } else {
                    glare->level -= glare->step;
                    if (glare->level < glare->seenMin) {
                        glare->level = glare->seenMin;
                    }
                }
            } else {
                glare->state = 0;
                glare->level--;
                if (glare->level < glare->awayMin) {
                    glare->level = glare->awayMin;
                }
                glare->unk50C = glare->step;
            }
        } else {
            glare->level = glare->max;
            glare->unk50C = glare->step;
        }
        if (glare->isReset) {
            glare->level = glare->max;
            glare->unk50C = glare->step;
        }
        glare->isReset = 0;
    }
}

void SunGlare_Reset(SunGlare *glare) {
    if (!glare->isOn) {
        glare->level = glare->step;
        glare->state = 0;
        glare->isReset = 0;
    }
}

void SunGlare_Init(SunGlare *glare, u16 block) {
    memset(glare, 0, sizeof(SunGlare));
    DepthPalette_Init(&glare->palette, block);
    SunGlare_Reset(glare);
}

void SunGlare_Draw(SunGlare *glare) {
    if (glare->isOn) {
        VifList_Add(glare->palette.call, 0x10);
        GsReg_FlushTex();
        GsReg_SetFrame(DRAW_BUFFER, 8, 0xFFFFFF);
        GsReg_FillRect(0x700, 0x720, 512, 448, 1, 0x3F80000000000000);
        GsReg_SetFrame(DRAW_BUFFER, 8, 0xFFFFFF);
        DepthDraw_Palette(0, 0x1C00, glare->palette.block, 0x44);
        GsReg_FlushTex();
        Bloom_Draw(10, glare->level, glare->unk502, glare->alpha, 0, 0, NULL);
    }
}

/* `data`: 9 bytes of the stage; none: a setting that is off. */
void SunGlare_Set(SunGlare *glare, u8 *data) {
    if (data == NULL) {
        glare->isOn = 0;
        glare->isBySun = 0;
        glare->unk502 = 1;
        glare->alpha = 0x78;
        glare->step = 0x20;
        glare->max = 0x80;
        glare->seenMin = 0x50;
        glare->awayMin = 4;
        glare->nearness = 0x40;
    } else {
        glare->isOn = data[0];
        glare->isBySun = data[1];
        glare->unk502 = data[2];
        glare->alpha = data[4];
        glare->step = data[3];
        glare->max = data[5];
        glare->seenMin = data[6];
        glare->awayMin = data[7];
        glare->nearness = data[8];
    }
    SunGlare_MakePalette(glare, glare->palette.color);
}
