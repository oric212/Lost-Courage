#ifndef GFX_DEPTH_BLUR_H
#define GFX_DEPTH_BLUR_H

#include "gfx/screen_fx.h"
#include "gfx/tone_curve.h"

/* Blurs the picture by its depth. */
typedef struct {
    DepthPalette palette; /* how much is blurred at each depth */
    ToneCurve curve;      /* 0x4C0 */
    u8 isOn;              /* 0x590 */
    u8 isNearSharp;       /* 0x591: the nearest depth is left as it is */
    u8 unk592[0x2E];
} DepthBlur; /* 0x5C0 */

void DepthBlur_MakePalette(u8 *color, DepthBlur *blur);
void func_0027C2D8(void);
void DepthBlur_Init(DepthBlur *blur, u16 block);
void DepthBlur_Draw(DepthBlur *blur);
void DepthBlur_Set(DepthBlur *blur, u8 *data);

#endif
