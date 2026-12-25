#include "common.h"
#include "battle/battle_work.h"
#include "gfx/cross_fade.h"
#include "sys/file.h"
#include "sys/lib.h"

/* Saves the picture on the screen and lets it fade out over the next ones, so that one view turns into another. */

#define IMAGE_SIZE 0x60090 /* half of the screen with 3 bytes for a point, and the packet around it */
#define IMAGE_BLOCK 0x1C00
#define AREA(w, h) ((u64)(w) | ((u64)(h) << 32))
#define TARGET(block, width) (((u64)(block) << 32) | ((u64)(width) << 48) | 0x100000001000000)

typedef struct {
    u32 word[28];
} __attribute__((aligned(16))) sceGsStoreImage;

void sceGsSetDefStoreImage(sceGsStoreImage *image, s16 block, s16 width, s16 format, s16 x, s16 y, s16 w, s16 h);
s32 sceGsExecStoreImage(sceGsStoreImage *image, void *out);

CrossFade *gCrossFade = NULL;

/* Reads a part of the graphics chip's memory back and puts a packet around it that sends it again. */
void CrossFade_SaveHalf(CrossFade *fade, s32 from, u16 w, u16 h, s32 half) {
    sceGsStoreImage store;
    s32 size;

    sceGsSetDefStoreImage(&store, from, w / 64, 1, 0, 0, w, h);
    FlushCache(0);
    sceGsExecStoreImage(&store, fade->image[half] + 28);
    sceGsSyncPath(0, 0);
    size = w * h * 3;
    fade->image[half][0] = 0;
    fade->image[half][1] = 0;
    fade->image[half][2] = 0;
    fade->image[half][3] = 0x50000008 + size / 16;
    fade->image[half][4] = 0x8004;
    fade->image[half][5] = 0x10000000;
    fade->image[half][6] = 0xE;
    fade->image[half][7] = 0;
    fade->image[half][8] = 0;
    fade->image[half][9] = 0;
    fade->image[half][10] = 0x50; /* BITBLTBUF, set when it is sent */
    fade->image[half][11] = 0;
    fade->image[half][12] = 0;
    fade->image[half][13] = 0;
    fade->image[half][14] = 0x51; /* TRXPOS */
    fade->image[half][15] = 0;
    fade->image[half][16] = AREA(w, h);
    fade->image[half][17] = AREA(w, h) >> 32;
    fade->image[half][18] = 0x52; /* TRXREG */
    fade->image[half][19] = 0;
    fade->image[half][20] = 0;
    fade->image[half][21] = 0;
    fade->image[half][22] = 0x53; /* TRXDIR */
    fade->image[half][23] = 0;
    fade->image[half][24] = (size / 16) | 0x8000;
    fade->image[half][25] = 0x8000000;
    fade->image[half][26] = 0;
    fade->image[half][27] = 0;
    fade->image[half][size / 4 + 28] = 0x8001;
    fade->image[half][size / 4 + 29] = 0x10000000;
    fade->image[half][size / 4 + 30] = 0xE;
    fade->image[half][size / 4 + 31] = 0;
    fade->image[half][size / 4 + 32] = 0;
    fade->image[half][size / 4 + 33] = 0;
    fade->image[half][size / 4 + 34] = GS_TEXFLUSH;
    fade->image[half][size / 4 + 35] = 0;
    fade->call[half].tag[0] = 0x30000000 + (size + 0x90) / 16;
    fade->call[half].tag[1] = (u32)fade->mem[half];
    fade->call[half].tag[2] = 0;
    fade->call[half].tag[3] = 0;
    fade->call[half].next[0] = 0x70000000;
    fade->call[half].next[1] = 0;
    fade->call[half].next[2] = 0;
    fade->call[half].next[3] = 0;
}

/* Sends the saved picture to `block` and draws it over the screen. */
void CrossFade_DrawImage(CrossFade *fade, s32 unused, u32 block, u8 alpha) {
    s32 width = 8;
    u64 tbp = block;
    u64 *pkt;

    fade->image[0][8] = TARGET(tbp, width);
    fade->image[0][9] = TARGET(tbp, width) >> 32;
    VifList_Add(&fade->call[0], 0x10);
    fade->image[1][8] = TARGET(block + 0x700, width);
    fade->image[1][9] = TARGET(block + 0x700, width) >> 32;
    VifList_Add(&fade->call[1], 0x10);
    pkt = VifList_Begin();
    PUT(0x1000000000008007, PKT_AD);
    PUT(0x30000, GS_TEST_1);
    PUT(0x44, GS_ALPHA_1);
    PUT(0x1310000E0, GS_ZBUF_1);
    PUT(5, GS_CLAMP_1);
    PUT(0, GS_TEX1_1);
    PUT(0, GS_TEXFLUSH);
    PUT(tbp | ((u64)width << 14) | 0xA64100000, GS_TEX0_1);
    PUT(0x6400000000008001, 0x535310);
    pkt[0] = 0x156;
    pkt[1] = ((u64)alpha << 24) | 0x3F80000000808080;
    pkt += 2;
    pkt[0] = 0x80008;
    pkt[1] = 0x72007000;
    pkt += 2;
    pkt[0] = 0x1C082008;
    pkt[1] = 0x8E009000;
    pkt += 2;
    VifList_End(pkt);
}

void CrossFade_Save(CrossFade *fade) {
    s32 from = (D_003B0850.frame & 1) ? 0xE00 : 0;

    sceGsSyncPath(0, 0);
    CrossFade_SaveHalf(fade, from, 512, 224, 0);
    CrossFade_SaveHalf(fade, from + 0x700, 512, 224, 1);
}

void CrossFade_Reset(CrossFade *fade) {
    if (gBattle->flags & 3) {
        fade->alpha = 0;
        fade->isWanted = 0;
        Timer_Stop(&fade->timer);
    }
}

void CrossFade_Init(CrossFade *fade) {
    if (gBattle->flags & 3) {
        memset(fade, 0, sizeof(CrossFade));
        fade->mem[0] = Mem_Alloc(IMAGE_SIZE);
        fade->mem[1] = Mem_Alloc(IMAGE_SIZE);
        fade->image[0] = fade->mem[0];
        fade->image[1] = fade->mem[1];
        gCrossFade = fade;
        CrossFade_Reset(fade);
    }
}

void CrossFade_Term(CrossFade *fade) {
    if (gBattle->flags & 3) {
        Mem_Free(fade->mem[0]);
        Mem_Free(fade->mem[1]);
        gCrossFade = NULL;
    }
}

void CrossFade_Draw(CrossFade *fade) {
    if (gBattle->flags & 3) {
        if (!(gBattle->flags & BATTLE_FLAG_100)) {
            if (Timer_Step(&fade->timer) == 1) {
                fade->alpha = 0;
                fade->isWanted = 0;
            } else {
                fade->alpha = 0x80 - (s32)(fade->timer.value * 128.0f);
            }
        }
        if (fade->alpha != 0) {
            do {
                CrossFade_DrawImage(fade, 0, IMAGE_BLOCK, fade->alpha);
            } while (0);
        }
    }
}

/* Saves the picture if a fade was started. */
void CrossFade_Update(CrossFade *fade) {
    if (gBattle->flags & 3) {
        if (gCrossFade->isWanted == 1) {
            CrossFade_Save(fade);
            fade->isWanted = 0;
        }
    }
}

void CrossFade_Start(f32 seconds) {
    if (gBattle->flags & 3) {
        Timer_Start(&gCrossFade->timer, seconds, 0.0f, 1.0f);
        gCrossFade->isWanted = 1;
    }
}
