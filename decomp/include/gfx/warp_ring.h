#ifndef GFX_WARP_RING_H
#define GFX_WARP_RING_H

#include "gfx/screen_fx.h"
#include "sys/vu0.h"

#define WARP_RING_MAX 10
#define WARP_RING_POINTS 20
#define WARP_RING_LINES 3 /* inner edge, middle, outer edge */

/* A ring that spreads over the screen and shows a smaller copy of the picture behind it, as a wave of pressure. */
typedef struct {
    s32 flags; /* 1: in use, 2: its place on the screen is known */
    s32 side;  /* the half of the screen */
    struct {
        f32 time;   /* 0x8: pictures that are left */
        f32 radius; /* 0xC: in points of the screen */
        f32 speed;
        f32 accel;
        f32 width; /* 0x18 */
        f32 widthStep;
        f32 alpha; /* 0x20 */
        f32 alphaStep;
        f32 noise[WARP_RING_POINTS];                 /* 0x28: how far out the middle line is, 0 to 1 */
        f32 pos[WARP_RING_LINES][WARP_RING_POINTS][2]; /* 0x78 */
        f32 tex[WARP_RING_LINES][WARP_RING_POINTS][2]; /* 0x258 */
    } shape;
    f32 center[2]; /* 0x438 */
    VuVec pos;     /* 0x440: in the stage */
    VuVec texPos;  /* 0x450: the center in the copy */
} WarpRing; /* 0x460 */

void WarpRing_UpdateShape(WarpRing *ring);
void WarpRing_CopyScreen(u8 isSplit, s32 side);
void WarpRing_DrawAll(u8 isSplit, s32 side);
void WarpRing_Init(void);
void WarpRing_Term(void);
void WarpRing_Reset(void);
void WarpRing_Update(void);
void WarpRing_Draw(void);
s32 WarpRing_Add(s32 side, f32 *pos, f32 seconds, f32 radius, f32 speed, f32 width, f32 noise);

#endif
