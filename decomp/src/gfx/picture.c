#include "common.h"
#include "gfx/gfx_reg.h"
#include "gfx/picture.h"
#include "sys/gs.h"
#include "sys/vif_list.h"

/* Pictures of the whole screen, and lists of flat sprites. */

#define PIC_BLOCK 0x3000 /* where the pictures are put in the chip's memory */
#define PIC_ROW_NUM 2
#define PIC_COL_NUM 4
#define GS_RGBAQ_REG 0x01
#define GS_REG_LIST 0x535306E1 /* colour, nothing, texture, form, and two corners */

void TexFile_SendOne(PictureTex *tex, s32 idx, s32 block, s32 clutBlock); /* sends one to the chip */

s32 Picture_GetY(s32 y) {
    return y;
}

#define PUT(lo, hi)                                                                               \
    pkt[0] = lo;                                                                                  \
    pkt[1] = hi;                                                                                  \
    pkt += 2

#define PUT_TILES_BEGIN(color)                                                                    \
    pkt = VifList_Begin();                                                                        \
    PUT(0x1000000000008005, 0xE);                                                                 \
    PUT(0x44, GS_ALPHA_1);                                                                        \
    PUT(0, GS_FBA_1);                                                                             \
    PUT(0x30000, GS_TEST_1);                                                                      \
    PUT(color, GS_RGBAQ_REG);                                                                     \
    PUT(5, GS_CLAMP_1);                                                                           \
    VifList_End(pkt)

#define PIC_TEX0(entry, extra)                                                                     \
    ((entry).tex0 | ((u64)((entry).blocks + PIC_BLOCK + (extra)) << 37) | 0x400000000 | PIC_BLOCK)

#define DRAW_TILES(left, top)                                                                     \
    for (row = 0; row < PIC_ROW_NUM; row++) {                                                     \
        for (col = 0; col < PIC_COL_NUM; col++) {                                                 \
            s32 idx = col + row * PIC_COL_NUM;                                                    \
                                                                                                  \
            TexFile_SendOne(tex, idx, PIC_BLOCK, tex->entry[idx].blocks + PIC_BLOCK);               \
            GsReg_FlushTex();                                                                     \
            pkt = VifList_Begin();                                                                \
            PUT(0x6400000000008001, 0x535306);                                                    \
            PUT(PIC_TEX0(tex->entry[idx], 0), 0x156);                                             \
            PUT(0, GS_XYZ(GS_X(left + col * 128), GS_X(top + row * 256), 0));                     \
            PUT(GS_UV(128 << 4, 256 << 4),                                                        \
                GS_XYZ(GS_X(left + (col + 1) * 128), GS_X(top + (row + 1) * 256), 0));            \
            VifList_End(pkt);                                                                     \
        }                                                                                         \
    }

void Picture_Draw(PictureTex *tex, s32 x, s32 alpha) {
    u64 *pkt;
    s32 row;
    s32 col;

    PUT_TILES_BEGIN(0x808080 | ((u64)alpha << 24));
    DRAW_TILES(x, 0)
}

void Picture_DrawColor(PictureTex *tex, s32 x, s32 r, s32 g, s32 b, s32 a) {
    u64 *pkt;
    s32 row;
    s32 col;

    PUT_TILES_BEGIN(GS_RGBAQ(r, g, b, a, 0));
    DRAW_TILES(x, 0)
}

void Picture_DrawAt(PictureTex *tex, s32 x, s32 y, s32 alpha) {
    u64 *pkt;
    s32 row;
    s32 col;

    PUT_TILES_BEGIN(0x808080 | ((u64)alpha << 24));
    DRAW_TILES(x, y)
}

#define PIC_COLOR(sprite, a) GS_RGBAQ((sprite).color[0], (sprite).color[1], (sprite).color[2], a, 0)

u64 *PicSprite_Write(u64 *pkt, PicSprite *list, u64 *tex0) {
    u64 *head = pkt;
    s32 num = 0;
    s32 i;

    *(u128 *)pkt = 0;
    pkt += 2;
    for (i = 0; !(list[i].flags & PIC_SPRITE_END); i++) {
        if (list[i].flags & PIC_SPRITE_USED) {
            PUT(PIC_COLOR(list[i], list[i].color[3]), 0);
            if (list[i].flags & PIC_SPRITE_PLAIN) {
                pkt[0] = 0;
                pkt[1] = 0x46;
            } else {
                pkt[0] = tex0[list[i].tex];
                pkt[1] = 0x156;
            }
            pkt += 2;
            PUT(GS_UV(list[i].u0 << 4, list[i].v0 << 4),
                GS_XYZ(GS_X(list[i].x0), GS_Y(Picture_GetY(list[i].y0)), 0));
            PUT(GS_UV(list[i].u1 << 4, list[i].v1 << 4),
                GS_XYZ(GS_X(list[i].x1), GS_Y(Picture_GetY(list[i].y1)), 0));
            num++;
        }
    }
    head[0] = num | 0x8000 | 0x8400000000000000;
    head[1] = GS_REG_LIST;
    return pkt;
}

u64 *PicSprite_WriteAt(u64 *pkt, PicSprite *list, u64 *tex0, s32 x, s32 y, f32 alpha) {
    u64 *head = pkt;
    s32 num = 0;
    s32 i;

    *(u128 *)pkt = 0;
    pkt += 2;
    for (i = 0; !(list[i].flags & PIC_SPRITE_END); i++) {
        if (list[i].flags & PIC_SPRITE_USED) {
            PUT(PIC_COLOR(list[i], (s32)(list[i].color[3] * alpha)), 0);
            if (list[i].flags & PIC_SPRITE_PLAIN) {
                pkt[0] = 0;
                pkt[1] = 0x46;
            } else {
                pkt[0] = tex0[list[i].tex];
                pkt[1] = 0x156;
            }
            pkt += 2;
            PUT(GS_UV(list[i].u0 << 4, list[i].v0 << 4),
                GS_XYZ(GS_X(list[i].x0 + x), GS_Y(Picture_GetY(list[i].y0 + y)), 0));
            PUT(GS_UV(list[i].u1 << 4, list[i].v1 << 4),
                GS_XYZ(GS_X(list[i].x1 + x), GS_Y(Picture_GetY(list[i].y1 + y)), 0));
            num++;
        }
    }
    head[0] = num | 0x8000 | 0x8400000000000000;
    head[1] = GS_REG_LIST;
    return pkt;
}

#define PUT_SPRITES_BEGIN()                                                                       \
    pkt = VifList_Begin();                                                                        \
    PUT(0x1000000000008003, 0xE);                                                                 \
    PUT(0x44, GS_ALPHA_1);                                                                        \
    PUT(0x60, GS_TEX1_1);                                                                         \
    PUT(0x30000, GS_TEST_1)

void PicSprite_Draw(PicPacket *pic, u64 *tex0, PicSprite *list) {
    u64 *pkt;

    if (pic != NULL) {
        VifList_Add(pic->data, pic->size << 4);
        GsReg_FlushTex();
    }
    PUT_SPRITES_BEGIN();
    pkt = PicSprite_Write(pkt, list, tex0);
    VifList_End(pkt);
}

void PicSprite_DrawAt(PicPacket *pic, u64 *tex0, PicSprite *list, s32 x, s32 y, f32 alpha) {
    u64 *pkt;

    if (pic != NULL) {
        VifList_Add(pic->data, pic->size << 4);
        GsReg_FlushTex();
    }
    PUT_SPRITES_BEGIN();
    pkt = PicSprite_WriteAt(pkt, list, tex0, x, y, alpha);
    VifList_End(pkt);
}

/* As PicSprite_Draw, but sends the picture of each sprite just before it. */
void PicSprite_DrawTex(PictureTex *tex, PicSprite *list) {
    u64 *pkt;
    s32 i;

    PUT_SPRITES_BEGIN();
    VifList_End(pkt);
    for (i = 0; !(list[i].flags & PIC_SPRITE_END); i++) {
        if (list[i].flags & PIC_SPRITE_USED) {
            TexFile_SendOne(tex, list[i].tex, PIC_BLOCK,
                          tex->entry[list[i].tex].blocks + PIC_BLOCK + 0x40);
            GsReg_FlushTex();
            pkt = VifList_Begin();
            PUT(0x8400000000008001, GS_REG_LIST);
            PUT(PIC_COLOR(list[i], list[i].color[3]), 0);
            if (list[i].flags & PIC_SPRITE_PLAIN) {
                pkt[0] = 0;
                pkt[1] = 0x46;
            } else {
                pkt[0] = PIC_TEX0(tex->entry[list[i].tex], 0x40);
                pkt[1] = 0x156;
            }
            pkt += 2;
            PUT(GS_UV(list[i].u0 << 4, list[i].v0 << 4),
                GS_XYZ(GS_X(list[i].x0), GS_Y(Picture_GetY(list[i].y0)), 0));
            PUT(GS_UV(list[i].u1 << 4, list[i].v1 << 4),
                GS_XYZ(GS_X(list[i].x1), GS_Y(Picture_GetY(list[i].y1)), 0));
            VifList_End(pkt);
        }
    }
}
