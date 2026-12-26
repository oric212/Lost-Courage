#ifndef GFX_PICTURE_H
#define GFX_PICTURE_H

#include "types.h"

/* A picture of an archive, as ScreenTex in screen_list.h and DrawTex in chara_draw.h see it too. */
typedef struct {
    u8 unk0[0x10];
    s32 blocks; /* that the picture takes in the graphics chip's memory; the palette goes behind it */
    u8 unk14[0x1C];
    u64 tex0; /* 0x30 */
    u8 *pixels;
    u8 *clut;
} PictureEntry; /* 0x40 */

typedef struct {
    s32 num;
    s32 unk4[3];
    PictureEntry *entry; /* 0x10 */
} PictureTex;

#define PIC_SPRITE_USED 1
#define PIC_SPRITE_END 2   /* behind the last one of a list */
#define PIC_SPRITE_PLAIN 4 /* no texture */

typedef struct {
    s32 flags;
    s32 x0;
    s32 y0;
    s32 x1;
    s32 y1;
    s32 u0;
    s32 v0;
    s32 u1;
    s32 v1;
    s32 tex; /* number of the picture */
    s32 color[4];
} PicSprite; /* 0x38 */

/* A packet that sends pictures to the graphics chip. */
typedef struct {
    s32 unk0;
    void *data;
    s32 size; /* in units of 16 bytes */
} PicPacket;

s32 Picture_GetY(s32 y); /* returns it unchanged */
/* These draw a whole picture of the screen, made of 2 rows of 4 tiles of 128 x 256. */
void Picture_Draw(PictureTex *tex, s32 x, s32 alpha);
void Picture_DrawColor(PictureTex *tex, s32 x, s32 r, s32 g, s32 b, s32 a);
void Picture_DrawAt(PictureTex *tex, s32 x, s32 y, s32 alpha);
u64 *PicSprite_Write(u64 *pkt, PicSprite *list, u64 *tex0);
u64 *PicSprite_WriteAt(u64 *pkt, PicSprite *list, u64 *tex0, s32 x, s32 y, f32 alpha);
void PicSprite_Draw(PicPacket *pic, u64 *tex0, PicSprite *list);
void PicSprite_DrawAt(PicPacket *pic, u64 *tex0, PicSprite *list, s32 x, s32 y, f32 alpha);
void PicSprite_DrawTex(PictureTex *tex, PicSprite *list);

#endif
