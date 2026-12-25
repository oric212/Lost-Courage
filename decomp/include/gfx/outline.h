#ifndef GFX_OUTLINE_H
#define GFX_OUTLINE_H

#include "gfx/screen_fx.h"

/* Darkens the edges of what is drawn, found by the depth. */
typedef struct {
    u8 unk0[0x40];
    DepthPalette palette; /* 0x40 */
} Outline;

void Outline_MakePalette(u8 *color);
void Outline_SetFrame(s32 block, s32 mask);
void Outline_ResetRegs(void);
void Outline_DrawDepth(u8 isSmooth, s32 block, s32 palette, u64 alpha, s32 x, s32 y);
void Outline_DrawEdges(s32 block, u64 alpha, u8 limit);
void Outline_FillPicture(u64 alpha, u64 color);
void Outline_ClearFrame(s32 block, s32 mask);
void Outline_SetOffset(s32 x, s32 y);
void Outline_Init(Outline *outline, u16 block);
void Outline_Draw(Outline *outline);

#endif
