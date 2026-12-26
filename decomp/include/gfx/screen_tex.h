#ifndef GFX_SCREEN_TEX_H
#define GFX_SCREEN_TEX_H

#include "sys/vu0.h"

typedef struct {
    VuMtx mtx; /* from the world to the small picture */
    f32 scale;
    u8 unk44[0xC];
} ScreenTexWork; /* 0x50 */

void ScreenTex_Init(void);
void ScreenTex_Term(void);
void ScreenTex_Update(void);
ScreenTexWork *ScreenTex_GetWork(void);
void ScreenTex_AddTest(void);
void ScreenTex_AddAlpha(u64 alpha);
void ScreenTex_Shrink(void);
void ScreenTex_DrawBack(void);
void ScreenTex_Clear(void);
void ScreenTex_AddTarget(u32 addr, u32 width, u32 height, u32 format, u32 mask);
void ScreenTex_AddFrame(u32 addr, u32 width, u32 format, u32 mask);

#endif
