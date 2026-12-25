#ifndef GFX_DASH_BLUR_H
#define GFX_DASH_BLUR_H

#include "sys/vu0.h"

/* While a fighter dashes the picture is smeared in the direction of the movement. One for each side. */
typedef struct {
    VuVec dir;
    f32 scale; /* 0x10: of the smear */
    f32 scaleX;
    f32 scaleY;
    u32 color[3];   /* 0x1C: r, g, b, a of the middle, the ring around it and the edge of the picture */
    u8 isInView;    /* 0x28: `dir` is seen from the camera already */
    u8 unk29[7];
} DashBlur; /* 0x30 */

void DashBlur_Reset(void);
void DashBlur_Init(void);
void DashBlur_Term(void);
void DashBlur_Draw(u8 isHalf, s32 side);
void DashBlur_SetDir(s32 side, f32 *dir, u8 isInView);
void DashBlur_SetColorMiddle(s32 side, u8 r, u8 g, u8 b, s32 a);
void DashBlur_SetColorRing(s32 side, u8 r, u8 g, u8 b, s32 a);
void DashBlur_SetColorEdge(s32 side, u8 r, u8 g, u8 b, s32 a);

#endif
