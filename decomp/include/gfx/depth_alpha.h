#ifndef GFX_DEPTH_ALPHA_H
#define GFX_DEPTH_ALPHA_H

#include "gfx/screen_fx.h"

/* depth_near.c: brings the alpha of what is nearest into the picture. */
void DepthNear_MakePalette(u8 *color);
void DepthNear_Init(DepthPalette *palette, u16 block);
void DepthNear_Draw(DepthPalette *palette);

/* depth_alpha.c: a small copy of the picture, and the depth as its alpha: the farther, the more. */
void DepthAlpha_MakePalette(u8 *color);
void DepthAlpha_CopyScreen(s32 frame, s32 tex, s32 w);
void DepthAlpha_Init(DepthPalette *palette, u16 block);
void DepthAlpha_Draw(DepthPalette *palette);

#endif
