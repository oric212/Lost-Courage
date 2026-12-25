#include "common.h"
#include "battle/battle_view.h"
#include "battle/battle_work.h"
#include "gfx/screen_fx.h"
#include "gfx/shock_wave.h"
#include "sys/lib.h"
#include "sys/mtx_stack.h"
#include "sys/vif_list.h"

/* Waves that bend the picture: a copy of it is drawn again through a texture that stands in the scene. */

#define IMAGE_BLOCK 0x2F00
#define CLUT_BLOCK 0x2E00

void func_00312518(VuMtx out, VuMtx in);
void func_00312700(s32 *out, f32 *in); /* to whole numbers with 4 fraction bits (guess) */

extern ShockWaveWork D_00388DA0;

void ShockWave_Init(void) {
    u32 *file;

    memset(&D_00388DA0, 0, sizeof(ShockWaveWork));
    file = gBattle->files.unkC;
    D_00388DA0.tex = (TexFile *)(file + (file[0x60] >> 2));
    TexFile_Fix(&D_00388DA0.tex, (u32 *)D_00388DA0.tex, (u32 *)D_00388DA0.tex);
}

void ShockWave_Term(void) {
}

void ShockWave_Reset(void) {
    memset(D_00388DA0.wave, 0, sizeof(D_00388DA0.wave));
}

s32 ShockWave_Add(f32 *pos, s32 time, s32 color, f32 size, s32 kind) {
    s32 i;

    for (i = 0; i < SHOCK_WAVE_MAX; i++) {
        ShockWave *wave = &D_00388DA0.wave[i];

        if (wave->time == 0) {
            wave->timeMax = time;
            wave->time = time;
            wave->color = color;
            wave->kind = kind;
            wave->size = size;
            sceVu0CopyVector(wave->pos, pos);
            return i;
        }
    }
    return SHOCK_WAVE_NONE;
}

void ShockWave_Remove(u32 idx) {
    if (idx < SHOCK_WAVE_MAX) {
        D_00388DA0.wave[idx].time = 0;
    }
}

void ShockWave_SetStopped(u32 idx, s32 isStopped) {
    if (idx < SHOCK_WAVE_MAX) {
        D_00388DA0.wave[idx].isStopped = isStopped;
    }
}

void ShockWave_SetPos(u32 idx, f32 *pos) {
    if (idx < SHOCK_WAVE_MAX) {
        sceVu0CopyVector(D_00388DA0.wave[idx].pos, pos);
    }
}

#define RAW(f) (*(u32 *)&(f))

/* point: the four corners, the middle, and the two corners of the part of the picture that is shown. */
void ShockWave_DrawOne(IVec4 *point, u8 isHalf, s32 side, u32 color, s32 kind) {
    u64 *pkt = VifList_Begin();
    f32 s;
    f32 t;
    s32 i;

    PUT(0x1000000000008001, PKT_AD);
    switch (kind) {
    case 0:
    default:
        pkt[0] = 0x54;
        break;
    case 1:
        pkt[0] = 0x58;
        break;
    case 2:
        pkt[0] = 0x52;
        break;
    }
    pkt[1] = GS_ALPHA_1;
    pkt += 2;
    PUT(0x4400000000008001, 0x5510);
    PUT(0x246, 0x3F80000000000000);
    PUT(0x72007000, 0x8E009000);
    PUT(0x6400000000008004, 0x535310);
    for (i = 0; i < 4; i++) {
        pkt[0] = 0x356;
        pkt[1] = 0x3F80000020808080;
        pkt += 2;
        pkt[0] = 0;
        pkt[1] = (u64)point[i][0] | ((u64)point[i][1] << 16);
        pkt += 2;
        pkt[0] = 0xFF00FF0;
        pkt[1] = (u64)point[4][0] | ((u64)point[4][1] << 16);
        pkt += 2;
    }
    PUT(0x6400000000008001, 0x525210);
    PUT(0x56, (u64)color | 0x3F80000000000000);
    s = (point[5][0] - 0x7000) * (1.0f / 512.0f) * (1.0f / 16.0f);
    t = (point[5][1] - 0x7200) * (1.0f / 448.0f) * (1.0f / 16.0f);
    if (isHalf) {
        s *= 2.0f;
        if (side) {
            s -= 1.0f;
        }
    }
    pkt[0] = (u64)RAW(s) | ((u64)RAW(t) << 32);
    pkt[1] = (u64)point[0][0] | ((u64)point[0][1] << 16);
    pkt += 2;
    s = (point[6][0] - 0x7000) * (1.0f / 512.0f) * (1.0f / 16.0f);
    t = (point[6][1] - 0x7200) * (1.0f / 448.0f) * (1.0f / 16.0f);
    if (isHalf) {
        s *= 2.0f;
        if (side) {
            s -= 1.0f;
        }
    }
    pkt[0] = (u64)RAW(s) | ((u64)RAW(t) << 32);
    pkt[1] = (u64)point[3][0] | ((u64)point[3][1] << 16);
    pkt += 2;
    VifList_End(pkt);
}

/* 1 if the square lies on the screen, or on both sides of it, in both directions. */
static inline s32 ShockWave_IsSeen(IVec4 *point) {
    s32 seen = 0;

    if (point[4][2] <= 0) {
        return 0;
    }
    if (point[0][0] >= 0x7000 && point[0][0] <= 0x9000) {
        seen |= 1;
    }
    if (point[3][0] >= 0x7000 && point[3][0] <= 0x9000) {
        seen |= 1;
    }
    if (point[0][0] <= 0x7000 && point[3][0] >= 0x9000) {
        seen |= 1;
    }
    if (point[3][0] <= 0x7000 && point[0][0] >= 0x9000) {
        seen |= 1;
    }
    if (point[0][1] >= 0x7200 && point[0][1] <= 0x8E00) {
        seen |= 2;
    }
    if (point[3][1] >= 0x7200 && point[3][1] <= 0x8E00) {
        seen |= 2;
    }
    if (point[0][1] <= 0x7200 && point[3][1] >= 0x8E00) {
        seen |= 2;
    }
    if (point[3][1] <= 0x7200 && point[0][1] >= 0x8E00) {
        seen |= 2;
    }
    return seen == 3;
}

void ShockWave_DrawAll(Camera *camera, u8 isHalf, s32 side) {
    VuMtx inverse;
    VuVec corner[7] = {
        { -1.0f, -1.0f, 0.0f, 0.0f }, { 1.0f, -1.0f, 0.0f, 0.0f }, { -1.0f, 1.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 0.0f, 0.0f },
        { 0.0f, 0.0f, 0.0f, 0.0f },   { -1.0f, -1.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 0.0f, 0.0f },
    };
    VuVec pos[7];
    IVec4 point[7];
    VuVec screen;
    VuMtx mtx;
    s32 i;
    s32 j;

    Mtx24_Get(mtx);
    func_00312518(inverse, camera->view);
    for (i = 0; i < SHOCK_WAVE_MAX; i++) {
        ShockWave *wave = &D_00388DA0.wave[i];
        f32 size;
        f32 half;

        if (wave->time == 0) {
            continue;
        }
        if (!wave->isStopped) {
            wave->time--;
        }
        size = (f32)wave->time / (f32)wave->timeMax * wave->size;
        half = wave->size * 0.5f;

        for (j = 0; j < 7; j++) {
            if (j < 5) {
                sceVu0ScaleVector(pos[j], corner[j], size);
            } else {
                sceVu0ScaleVector(pos[j], corner[j], half + size * 0.5f);
            }
            sceVu0ApplyMatrix(pos[j], inverse, pos[j]);
            sceVu0AddVector(pos[j], wave->pos, pos[j]);
            pos[j][3] = 1.0f;
        }
        for (j = 0; j < 7; j++) {
            sceVu0ApplyMatrix(screen, mtx, pos[j]);
            sceVu0DivVector(screen, screen, screen[3]);
            func_00312700(point[j], screen);
        }
        if (ShockWave_IsSeen(point)) {
            ShockWave_DrawOne(point, isHalf, side, wave->color, wave->kind);
        }
    }
}

#ifdef NON_MATCHING
/* The picture at half its size to block 0x2A00. */
/* 33 of 310 instructions differ, nearly all in registers: isHalf and the constant 1 have each other's, `first * 32` is kept beside
   `u`, and the choice between the two places in the texture is the other way round. */
u64 *ShockWave_CopyScreen(u64 *pkt, u8 isHalf, s32 side) {
    s32 shift = 4;
    s32 first = 0;
    s32 i;

    PUT(0x100000000000800D, PKT_AD);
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
    PUT(0x20000, GS_TEST_1);
    PUT(0x46, GS_PRIM);
    PUT(0x3F80000080000000, GS_RGBAQ_REG);
    PUT(0x1000000000008006, PKT_AD);
    PUT(0, GS_TEXFLUSH);
    PUT(!(D_003B0850.frame & 1) ? 0x2000000664020E00 : 0x2000000664020000, GS_TEX0_1);
    PUT(0x44, GS_ALPHA_1);
    PUT(0, GS_TEST_1);
    PUT(0x116, GS_PRIM);
    PUT(0x3F80000080808080, GS_RGBAQ_REG);
    if (isHalf) {
        first = side == 1 ? 16 : 0;
        shift = 3;
    }
    PUT(0x4400000000008010, PKT_UV_XYZ2);
    for (i = 0; i < 16; i++) {
        s32 u = first * 32 + i * 32;

        if (i == 0) {
            if (side != 1) {
                pkt[0] = first * 32 << shift;
            } else {
                pkt[0] = (first * 32 + 3) << shift;
            }
            pkt[1] = (u64)(0x7800 + i * 0x100) | 0x78000000;
            pkt += 2;
            pkt[0] = (u64)((first * 32 + i * 32 + 32) << shift) | 0x1C000000;
            pkt[1] = (u64)((i * 16 + 0x790) << 4) | 0x88000000;
            pkt += 2;
        } else if (i == 15) {
            pkt[0] = u << shift;
            pkt[1] = 0x78008700;
            pkt += 2;
            pkt[0] = (u64)((u + 31) << shift) | 0x1C000000;
            pkt[1] = 0x88008800;
            pkt += 2;
        } else {
            pkt[0] = u << shift;
            pkt[1] = (u64)(0x7800 + i * 0x100) | 0x78000000;
            pkt += 2;
            pkt[0] = (u64)((u + 32) << shift) | 0x1C000000;
            pkt[1] = (u64)((i * 16 + 0x790) << 4) | 0x88000000;
            pkt += 2;
        }
    }
    PUT(0x1000000000008006, PKT_AD);
    PUT(!(D_003B0850.frame & 1) ? 0x80070 : 0x80000, GS_FRAME_1);
    PUT(0x720000007000, GS_XYOFFSET_1);
    if (isHalf) {
        if (side == 0) {
            pkt[0] = 0x1BF000001000000;
        } else {
            pkt[0] = 0x1BF000001FF0100;
        }
    } else {
        pkt[0] = 0x1BF000001FF0000;
    }
    pkt[1] = GS_SCISSOR_1;
    pkt += 2;
    PUT(0x70000, GS_TEST_1);
    PUT(0x1310000E0, GS_ZBUF_1);
    PUT(0, GS_CLAMP_1);
    return pkt;
}
#else
INCLUDE_ASM("asm/nonmatchings/gfx/shock_wave", ShockWave_CopyScreen);
#endif

void ShockWave_Draw(u8 isHalf, s32 side) {
    ShockWave *wave;
    TexFileEntry *entry;
    u64 *pkt;
    s32 i;

    for (i = 0; i < SHOCK_WAVE_MAX; i++) {
        wave = &D_00388DA0.wave[i];
        if (wave->time != 0) {
            break;
        }
    }
    if (i == SHOCK_WAVE_MAX) {
        return;
    }
    TexFile_SendAll(D_00388DA0.tex, IMAGE_BLOCK, CLUT_BLOCK);
    GsReg_FlushTex();
    if (isHalf) {
        BattleView_Select(side);
        BattleView_Load();
    }
    entry = D_00388DA0.tex->entry;
    pkt = VifList_Begin();
    pkt = ShockWave_CopyScreen(pkt, isHalf, side);
    PUT(0x100000000000800A, PKT_AD);
    PUT(0x54, GS_ALPHA_1);
    PUT(0x4A, GS_ALPHA_2);
    PUT(0, GS_FBA_1);
    PUT(0, GS_FBA_2);
    PUT(0x2000C, GS_TEST_1);
    PUT(0x2000C, GS_TEST_2);
    PUT(5, GS_CLAMP_1);
    PUT(5, GS_CLAMP_2);
    PUT((TexSize_GetLog2(256) << 26) | (TexSize_GetLog2(256) << 30) | 0x12A00, GS_TEX0_1);
    PUT(entry->tex0 | 0x5C00400002F00, 7);
    VifList_End(pkt);
    ShockWave_DrawAll(&gBattleView->cur->camera, isHalf, side);
}
