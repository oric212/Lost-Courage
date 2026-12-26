#ifndef GFX_DEPTH_DRAW_H
#define GFX_DEPTH_DRAW_H

#include "types.h"

/* A rectangle as the graphics chip wants it: 4 fraction bits, counted from the corner of its drawing area. */
typedef struct {
    s32 color[4];
    s32 pos[2][2]; /* 0x10: the first and the last corner */
    s32 uv[2][2];  /* 0x20 */
    s32 size[2];   /* 0x30 */
    s32 at[2];     /* 0x38: the first corner on the screen */
} QuadVtx; /* 0x40 */

void QuadVtx_SetColor(QuadVtx *quad, s32 r, s32 g, s32 b, s32 a);
/* isHalf: the texture is read half a point further */
void QuadVtx_Set(QuadVtx *quad, s32 left, s32 top, s16 u0, s16 v0, s16 u1, s16 v1, s32 x, s32 y, s32 w, s32 h, s16 isHalf);
/* Draws the depth (`block`) over the whole screen, its upper 8 bits as colours of `palette`. */
void DepthDraw_Palette(u8 isTested, s32 block, s32 palette, u64 alpha);
void DepthDraw_CopyBack(void); /* the finished picture over the buffer of the depth */
void DepthDraw_Clear(s32 frame, s32 *color); /* fills a small buffer of 32 points with a colour */

#endif
