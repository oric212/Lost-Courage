#ifndef BATTLE_SCREEN_FADE_H
#define BATTLE_SCREEN_FADE_H

#include "types.h"

void ScreenFade_Draw(void);
void ScreenFade_Update(void);
void ScreenFade_In(s32 r, s32 g, s32 b);
void ScreenFade_InTime(s32 r, s32 g, s32 b, s32 time);
void ScreenFade_Out(s32 r, s32 g, s32 b);
void ScreenFade_OutTime(s32 r, s32 g, s32 b, s32 time);
s32 ScreenFade_IsInOver(void);
s32 ScreenFade_IsOutOver(void);
s32 ScreenFade_IsOut(void);

#endif
