#ifndef GFX_DEPTH_TINT_H
#define GFX_DEPTH_TINT_H

#include "gfx/screen_fx.h"
#include "gfx/tone_curve.h"

/* Colours the picture by its depth: the haze of a stage. */
typedef struct {
    DepthPalette palette;
    f32 color[3]; /* 0x4C0 */
    f32 strength;
    ToneCurve curve;  /* 0x4D0: how strong at each depth */
    u8 isOn;          /* 0x5A0 */
    u8 isNearClear;   /* 0x5A1: the nearest depth keeps its colour */
    u8 isAdded;       /* 0x5A2: the colour is added; 0: it covers the picture */
    u8 unk5A3[0x1D];
} DepthTint; /* 0x5C0 */

void DepthTint_MakePalette(u8 *color, DepthTint *tint);
void func_00280938(DepthTint *tint);
void DepthTint_Init(DepthTint *tint, u16 block);
void DepthTint_Draw(DepthTint *tint);
void DepthTint_Set(DepthTint *tint, u8 *data, s32 unused); /* 13 bytes of the stage; none: a setting that is off */

#endif
