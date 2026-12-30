#include "common.h"
#include "gfx/depth_blur.h"
#include "gfx/depth_draw.h"
#include "gfx/tex_file.h"
#include "pc_settings.h"
#include "sys/lib.h"

/* Depth of field: a copy of the picture at half its size is laid over it, stronger or weaker by the depth. */

/* Makes the copy and draws it where the alpha of the picture, drawn before by the depth, allows it. */
void DepthBlur_DrawCopy(void) {
    u64 *pkt = VifList_Begin();

    PUT(0x100000000000000A, PKT_AD);
    PUT(0x40150, GS_FRAME_1);
    PUT(5, GS_CLAMP_1);
    PUT(0x1310000E0, GS_ZBUF_1);
    PUT(0x30000, GS_TEST_1);
    PUT(0x8000000064, GS_ALPHA_1);
    PUT(0x60, GS_TEX1_1);
    PUT(0x3F80000080808080, GS_RGBAQ_REG);
    PUT(0, GS_TEXFLUSH);
    PUT(!(gGfxState.frame & 1) ? 0xA64020E00 : 0xA64020000, GS_TEX0_1);
    PUT(0x116, GS_PRIM);
    PUT(0x4400000000008001, PKT_UV_XYZ2);
    PUT(0, 0x72007000);
    PUT(0x1C002000, 0x80008000);
    PUT(0x1000000000000006, PKT_AD);
    PUT(!(gGfxState.frame & 1) ? 0xFF00000000080070 : 0xFF00000000080000, GS_FRAME_1);
    PUT(0x30000, GS_TEST_1);
    PUT(0x8000000054, GS_ALPHA_1);
    PUT(0, GS_TEXFLUSH);
    PUT(((u64)TexSize_GetLog2(256) << 26) | ((u64)TexSize_GetLog2(224) << 30) | 0x12A00, GS_TEX0_1);
    PUT(0x156, GS_PRIM);
    PUT(0x4400000000008001, PKT_UV_XYZ2);
    PUT(0x80008, 0x72007000);
    PUT(0xE081008, 0x8E009000);
    PUT(0x1000000000008003, PKT_AD);
    PUT(!(gGfxState.frame & 1) ? 0x80070 : 0x80000, GS_FRAME_1);
    PUT(0x70000, GS_TEST_1);
    PUT(0, GS_CLAMP_1);
    VifList_End(pkt);
}

#ifdef BT2_PC
static s32 sBlur; /* PC_BLUR_...: what the palette is made for */
#endif

void DepthBlur_MakePalette(u8 *color, DepthBlur *blur) {
    f32 table[256];
    s32 i;

    memset(table, 0, sizeof(table));
    ToneCurve_Make(&blur->curve, table);
    for (i = 0; i < 256; i++) {
        s32 idx = CLUT_IDX(i) * 4;

        if (blur->isNearSharp && i == 255) {
            color[idx + 0] = 0; color[idx + 1] = 0; color[idx + 2] = 0; color[idx + 3] = 0;
        } else {
            color[idx + 0] = 0;
            color[idx + 1] = 0;
            color[idx + 2] = 0;
            color[idx + 3] = table[i] * 128.0f;
        }
#ifdef BT2_PC
        if (PC_SETTINGS->blur == PC_BLUR_LIGHT) {
            color[idx + 3] = (color[idx + 3] + 2) / 4;
        }
#endif
    }
#ifdef BT2_PC
    sBlur = PC_SETTINGS->blur;
#endif
}

void func_0027C2D8(void) {
}

void DepthBlur_Init(DepthBlur *blur, u16 block) {
    memset(blur, 0, sizeof(DepthBlur));
    DepthPalette_Init(&blur->palette, block);
}

void DepthBlur_Draw(DepthBlur *blur) {
    if (blur->isOn) {
#ifdef BT2_PC
        if (PC_SETTINGS->blur == PC_BLUR_OFF) {
            return;
        }
        if (sBlur != PC_SETTINGS->blur) {
            DepthBlur_MakePalette(blur->palette.color, blur);
        }
#endif
        VifList_Add(blur->palette.call, 0x10);
        GsReg_FlushTex();
        GsReg_SetFrame(DRAW_BUFFER, 8, 0xFFFFFF);
        DepthDraw_Palette(0, 0x1C00, blur->palette.block, 0x8000000048);
        DepthBlur_DrawCopy();
    }
}

/* `data`: 8 bytes of the stage, isOn, isNearSharp and the points; none: a setting that is off. */
void DepthBlur_Set(DepthBlur *blur, u8 *data) {
    if (data == NULL) {
        blur->isOn = 0;
        blur->isNearSharp = 1;
        blur->curve.point[0].pos[0] = 0.0f;
        blur->curve.point[0].pos[1] = 0.0f;
        blur->curve.point[0].pos[2] = 0.0f;
        blur->curve.point[0].pos[3] = 1.0f;
        blur->curve.point[1].pos[0] = 222.0f;
        blur->curve.point[1].pos[1] = 0.0f;
        blur->curve.point[1].pos[2] = 23.0f;
        blur->curve.point[1].pos[3] = 1.0f;
        blur->curve.point[2].pos[0] = 255.0f;
        blur->curve.point[2].pos[1] = 0.0f;
        blur->curve.point[2].pos[2] = 255.0f;
        blur->curve.point[2].pos[3] = 1.0f;
    } else {
        blur->isOn = data[0];
        blur->isNearSharp = data[1];
        blur->curve.point[0].pos[0] = data[2];
        blur->curve.point[0].pos[1] = 0.0f;
        blur->curve.point[0].pos[2] = data[3];
        blur->curve.point[0].pos[3] = 1.0f;
        blur->curve.point[1].pos[0] = data[4];
        blur->curve.point[1].pos[1] = 0.0f;
        blur->curve.point[1].pos[2] = data[5];
        blur->curve.point[1].pos[3] = 1.0f;
        blur->curve.point[2].pos[0] = data[6];
        blur->curve.point[2].pos[1] = 0.0f;
        blur->curve.point[2].pos[2] = data[7];
        blur->curve.point[2].pos[3] = 1.0f;
    }
    DepthBlur_MakePalette(blur->palette.color, blur);
}
