#ifndef GFX_POST_FX_H
#define GFX_POST_FX_H

#include "gfx/cross_fade.h"
#include "gfx/depth_blur.h"
#include "gfx/depth_tint.h"
#include "gfx/fade.h"
#include "gfx/motion_blur.h"
#include "gfx/outline.h"
#include "gfx/part_glow.h"
#include "gfx/sun_glare.h"

/* All effects that work on the finished picture of a fight. */
typedef struct {
    DepthPalette alphaPalette; /* depth_alpha.c */
    DepthBlur blur;            /* 0x4C0 */
    DepthTint tint;            /* 0xA80 */
    DepthTint tintWater;       /* 0x1040: with the camera under water */
    SunGlare glare;            /* 0x1600 */
    Outline outline;           /* 0x1B40 */
    DepthPalette nearPalette;  /* 0x2040: depth_near.c */
    PartGlow glow;             /* 0x2500 */
    FxFadeWork fade;           /* 0x2F00 */
    CrossFade cross;           /* 0x3090 */
    MotionBlur motion;         /* 0x3100 */
    DepthPalette palette;      /* 0x3800 (guess: not used) */
    u8 hasGlow;                /* 0x3CC0: the models glowed in this picture */
    u8 hasWater;
    f32 waterHeight; /* 0x3CC4 */
    u8 clearMain;    /* 0x3CC8: the trail of the glow begins anew */
    u8 clearOther;
    u8 isOff; /* 0x3CCA */
} PostFx;     /* 0x3D00 */

void PostFx_ResetGlare(void);
void PostFx_SetOff(u8 isOff);
void PostFx_Reset(void);
void PostFx_Init(void);
void PostFx_Term(void);
void PostFx_Update(void);
void PostFx_DrawModels(void);
void PostFx_DrawStage(void);
void PostFx_UpdateFade(void);
void PostFx_DrawViews(void);
void PostFx_DrawLast(void);
void PostFx_ClearTrail(s32 isMain);

#endif
