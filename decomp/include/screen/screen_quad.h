#ifndef SCREEN_SCREEN_QUAD_H
#define SCREEN_SCREEN_QUAD_H

#include "gfx/movie.h"
#include "screen/screen_list.h"

/* A picture on the screen, kept in a file of the menus. */
typedef struct {
    s32 isShown;
    s32 x0;
    s32 y0;
    s32 x1;
    s32 y1;         /* 0x10 */
    MovieRect cell; /* its part of the texture */
    u8 unk28[0xC];
    s32 alpha; /* 0x34 */
} ScreenQuad;  /* 0x38 */

void PicSprite_Draw(s32 x, s32 y, ScreenQuad *quad);       /* draws one without a texture (guess) */
void PicSprite_DrawTex(ScreenTex *tex, ScreenQuad *quad);

#endif
