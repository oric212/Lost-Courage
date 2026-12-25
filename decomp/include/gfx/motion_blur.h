#ifndef GFX_MOTION_BLUR_H
#define GFX_MOTION_BLUR_H

#include "gfx/poly.h"
#include "gfx/screen_fx.h"
#include "sys/vu0.h"

/* What one camera's part of the screen needs. */
typedef struct {
    VuMtx camera; /* from the view to the world */
    VuMtx last;   /* 0x40: in the picture before */
    f32 alpha;    /* 0x80 */
    f32 rate;     /* 0x84: 0 to 1: how strong it is */
    f32 shift;    /* 0x88: -1 to 1: from the camera's turning */
    s32 unk8C;
    s32 side; /* 0x90 */
    s32 x;    /* 0x94: its part of the screen */
    s32 y;
    s32 w;
    s32 h;
    s32 unkA4[3];
    struct {
        f32 pos[4];
        f32 color[4];
        f32 size; /* 0x20: how much larger than the picture */
        s32 unk24[3];
    } copy[2]; /* 0xB0 */
} BlurView; /* 0x110 */

typedef struct {
    DepthPalette palette;
    BlurView view[2]; /* 0x4C0 */
    u8 isSplit;       /* 0x6E0 */
} MotionBlur; /* 0x700 */

void MotionBlur_Init(MotionBlur *blur, s32 block);
void MotionBlur_Draw(MotionBlur *blur);
void MotionBlur_MakePalette(u8 *color);
s32 MotionBlur_UpdateView(BlurView *view);
void MotionBlur_CopyScreen(void);
void MotionBlur_DrawView(BlurView *view, u8 isSplit);
void MotionBlur_ResetRegs(void);

#endif
