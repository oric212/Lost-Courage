#ifndef GFX_WEATHER_H
#define GFX_WEATHER_H

#include "battle/eft_task.h"

extern EftClass gWeatherClass;

void Weather_Sub(f32 *out, f32 *a, f32 *b);
void Weather_Add(f32 *out, f32 *a, f32 *b);
s32 Weather_ClipCode(f32 *pos);
void Weather_SetNum(s32 num);
s32 Weather_GetNum(void);
void Weather_SetFlags(s32 flags);
s32 Weather_GetFlags(void);
f32 *Weather_GetWindPtr(void);
void Weather_SetSize(f32 size);
f32 Weather_GetSize(void);
void Weather_SetColor(u8 r, u8 g, u8 b);
void Weather_GetColor(s32 *color);
void Weather_SetWind(f32 x, f32 y, f32 z);
void Weather_GetWind(f32 *wind);
void Weather_SetNum2(s32 num);
s32 Weather_GetNum2(void);
void Weather_SetFlags2(s32 flags);
s32 Weather_GetFlags2(void);
void Weather_SetEnabled(u8 isEnabled);

#endif
