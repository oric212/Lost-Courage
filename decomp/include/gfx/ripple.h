#ifndef GFX_RIPPLE_H
#define GFX_RIPPLE_H

#include "gfx/screen_fx.h"
#include "gfx/tone_curve.h"

#define RIPPLE_ROWS 32
#define RIPPLE_COLS 12

/* Lets the picture waver: a copy is drawn as a net whose points move at random. */
typedef struct {
    s8 aimX[RIPPLE_ROWS][RIPPLE_COLS]; /* where each point goes to */
    s8 aimY[RIPPLE_ROWS][RIPPLE_COLS]; /* 0x180 */
    s8 x[RIPPLE_ROWS][RIPPLE_COLS];    /* 0x300: where it is; 16 are a point of the copy */
    s8 y[RIPPLE_ROWS][RIPPLE_COLS];    /* 0x480 */
    s32 period; /* 0x600: pictures between two aims */
    s32 count;
    f32 speed; /* 0x608: the share of the way in each picture */
    s32 cols;
    s32 rows; /* 0x610 */
    s32 rangeX;
    s32 rangeY;
    u8 r; /* 0x61C */
    u8 g;
    u8 b;
    u8 a;
    ToneCurve curve;      /* 0x620: how much is seen of it at each depth */
    u8 unk6F0[0x10];
    DepthPalette palette; /* 0x700 */
} Ripple; /* 0xBC0 */

void Ripple_MakePalette(u8 *color, ToneCurve *curve, f32 rate);
void Ripple_Reset(void);
void Ripple_Init(u16 block);
void Ripple_Term(void);
void Ripple_UpdatePalette(Ripple *ripple, u8 isHalf, s32 side);
void Ripple_Move(Ripple *ripple, u8 isHalf, s32 side);
void Ripple_DrawDepth(Ripple *ripple, u8 isHalf, s32 side);
void Ripple_DrawNet(Ripple *ripple, u8 isHalf, s32 side);
void Ripple_DrawHalf(Ripple *ripple, u8 isHalf, s32 side);
void Ripple_Draw(void);
void Ripple_SetSize(s32 side, s32 cols, s32 rows);
void Ripple_SetRange(s32 side, s32 x, s32 y);
void Ripple_SetColor(s32 side, s32 r, s32 g, s32 b, s32 a);
void Ripple_SetSpeed(s32 side, s32 period, f32 speed);

#endif
