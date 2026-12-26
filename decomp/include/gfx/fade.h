#ifndef GFX_FADE_H
#define GFX_FADE_H

#include "sys/timer.h"
#include "sys/vu0.h"

/* One colour over the whole screen that turns into another: r, g, b, a, 255 and 128 (alpha) at most. */
typedef struct {
    VuVec color; /* now */
    VuVec from;  /* 0x10 */
    VuVec to;    /* 0x20 */
    VuVec diff;  /* 0x30 */
    Timer timer; /* 0x40: from 0 to 1 */
    u8 state;    /* 0x58 */
} Fade; /* 0x60 */

#define FADE_ON 1
#define FADE_TO_COLOR 2
#define FADE_TO_CLEAR 4
#define FADE_DONE 8

/* fx_fade.c: the flashes and fades of a fight, part of the effects' work. */
#define FX_FADE_MAX 4

typedef struct {
    Fade fade[FX_FADE_MAX];
    s32 unk180;
    s32 unk184[3];
} FxFadeWork; /* 0x190 */

void FxFade_Reset(FxFadeWork *work);
void FxFade_Init(FxFadeWork *work);
void FxFade_Update(FxFadeWork *work);
void FxFade_ClearDone(FxFadeWork *work);
void FxFade_Draw(FxFadeWork *work);
void func_00282260(FxFadeWork *work);
void FxFade_DrawLast(FxFadeWork *work);
void FxFade_Start(u32 idx, s32 isClearing, f32 seconds); /* 0: black, 1 and 2: white, 3: black that starts dark */
void FxFade_GetColor(s32 *color); /* of the first one */
FxFadeWork *FxFade_GetWork(void);
s32 FxFade_IsOn(u32 idx);

/* curtain.c: over everything, menus and loading too. */
#define CURTAIN_MAX 3

void Curtain_Reset(void);
void Curtain_Init(void);
void Curtain_Step(void);
void Curtain_StepLast(void);
s32 Curtain_IsOn(u32 idx);
s32 Curtain_IsDone(u32 idx);
void Curtain_Start(u32 idx, s32 isClearing, f32 seconds); /* 0: black, 1 and 2: white */

#endif
