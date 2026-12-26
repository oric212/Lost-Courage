#include "common.h"
#include "gfx/text_icon.h"
#include "sys/gs.h"

/* Pictures of the controller's buttons inside of texts: signs of the wide character set stand for them. */

#define ICON_CLUT_BLOCK 0x40 /* the palettes lie behind the pictures */

TexFile *gTextIconTex = NULL;

/* From the running place to the left side, and how far the place moves on (3 are added). */
s8 gTextIconPlace[19][2] = {
    { -9, 16 }, { -10, 10 }, { -11, 9 }, { -11, 9 }, { -8, 16 }, { -8, 16 }, { -8, 16 }, { -8, 16 }, { -6, 20 },
    { -6, 20 }, { -6, 20 },  { -6, 20 }, { -1, 29 }, { -1, 29 }, { -3, 26 }, { -1, 29 }, { -1, 29 }, { -3, 26 }, { -6, 54 },
};

u64 TextIcon_GetTex0(TexFile *tex, s32 idx, s32 block, s32 clutBlock) {
    TexFileEntry *image = &tex->entry[idx];
    s32 first = image->block;
    u64 tex0 = image->tex0 | ((u64)(image->clutBlock + clutBlock) << 37);

    tex0 |= first + block;
    return tex0 | 0x400000000;
}

u64 *TextIcon_Write(struct TextEntry *entry, u64 *pkt, s32 x, s32 y, s32 width, s32 height, s32 idx, s32 block) {
    s32 x0 = GS_X(x);
    s32 y0 = GS_Y(y);
    s32 x1 = GS_X(x + width);
    s32 y1 = GS_Y(y + height);

#ifdef BT2_PC
    x0 += TextEntry_GetFractionX(entry);
    y0 += TextEntry_GetFractionY(entry);
    x1 += TextEntry_GetFractionX(entry);
    y1 += TextEntry_GetFractionY(entry);
#endif
    if (x0 > 0 && x1 <= 0xFFFF && y0 > 0 && y1 <= 0xFFFF) {
        s32 u = width << 4;
        s32 v = height << 4;

        PUT(TextIcon_GetTex0(gTextIconTex, idx, block + ICON_CLUT_BLOCK, block), 0x3F80000080808080);
        PUT(0, GS_XYZ(x0, y0, 0xFFFFFFF));
        PUT(GS_UV(u, v), GS_XYZ(x1, y1, 0xFFFFFFF));
    }
    return pkt;
}

void TextIcon_SetTex(TexFile *tex) {
    gTextIconTex = tex;
}

s32 TextIcon_Begin(s32 block) {
    TexFile_PlaceAll(gTextIconTex, block + ICON_CLUT_BLOCK, block);
    return 0;
}

/* Draws all icons that stand at the running place of the text. */
void TextIcon_Step(struct TextEntry *entry, u64 **pkt, s32 *x, s32 *y, u16 **text, s32 block) {
    s32 icon;
    s32 width;
    s32 step;

    while (**text != 0) {
        icon = -1;
        width = 32;
        switch (**text) {
        case 0xFF0B:
            icon = 0;
            *text += 1;
            break;
        case 0xFF0F:
            icon = 1;
            *text += 1;
            break;
        case 0xFF08:
            icon = 2;
            *text += 1;
            break;
        case 0xFF09:
            icon = 3;
            *text += 1;
            break;
        case 0x2191: /* arrows */
            icon = 4;
            *text += 1;
            break;
        case 0x2193:
            icon = 5;
            *text += 1;
            break;
        case 0x2190:
            icon = 6;
            *text += 1;
            break;
        case 0x2192:
            icon = 7;
            *text += 1;
            break;
        case 0x25CB: /* circle */
            icon = 8;
            *text += 1;
            break;
        case 0x25A1: /* square */
            icon = 9;
            *text += 1;
            if ((*text)[1] == 0xFF0A) {
                icon = 18;
                width = 64;
                *text += 2;
            }
            break;
        case 0xD7: /* cross */
            icon = 10;
            *text += 1;
            break;
        case 0x25B3: /* triangle */
            icon = 11;
            *text += 1;
            break;
        case 0xFF2C: /* L and a digit */
            switch ((*text)[1]) {
            case 0xFF11:
                icon = 12;
                *text += 2;
                break;
            case 0xFF12:
                icon = 13;
                *text += 2;
                break;
            case 0xFF13:
                icon = 14;
                *text += 2;
                break;
            }
            break;
        case 0xFF32: /* R and a digit */
            switch ((*text)[1]) {
            case 0xFF11:
                icon = 15;
                *text += 2;
                break;
            case 0xFF12:
                icon = 16;
                *text += 2;
                break;
            case 0xFF13:
                icon = 17;
                *text += 2;
                break;
            }
            break;
        }
        if (icon < 0) {
            break;
        }
        *pkt = TextIcon_Write(entry, *pkt, *x + gTextIconPlace[icon][0], *y - 6, width, 32, icon, block);
        step = gTextIconPlace[icon][1];
        step += 3;
        *x += step;
    }
}
