#ifndef GFX_SURFACE_H
#define GFX_SURFACE_H

#include "battle/eft_task.h"
#include "sys/vu0.h"

/* How light falls on a surface that is lit through its palettes. */
typedef struct {
    f32 color[4];
    f32 diffuse[4]; /* 0x10: 0 to 255 */
    f32 light[4];   /* 0x20: direction */
    f32 strength;   /* 0x30: of the reflection */
    s32 animSpeed;
    f32 fadeDist;
    s32 unk3C;
} SurfaceParam; /* 0x40 */

void Surface_DrawEffectView(void);
void Surface_BuildPalettes(void);
void Surface_SetColor(f32 *color);
void Surface_SetDiffuse(f32 *color);
void Surface_SetLight(f32 *dir);
void Surface_SetAnimSpeed(f32 speed);
void Surface_SetStrength(f32 strength);
SurfaceParam *Surface_GetParam(void);

extern EftClass gSurfaceClass;

#endif
