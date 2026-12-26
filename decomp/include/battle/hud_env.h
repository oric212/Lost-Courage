#ifndef BATTLE_HUD_ENV_H
#define BATTLE_HUD_ENV_H

#include "types.h"

void HudEnv_BeginDestAlpha(void);
void HudEnv_EndDestAlpha(void);
void HudEnv_BeginCutAlpha(s32 ref);
void HudEnv_Unk10BCF8(void);
void HudEnv_BeginMarked(void);
void HudEnv_EndMarked(void);
void HudEnv_BeginMark(void);
void HudEnv_EndMark(void);
void HudEnv_BeginAlphaOnly(void);
void HudEnv_EndAlphaOnly(void);
void HudEnv_SetTarget(s32 width, s32 height);
void HudEnv_ResetTarget(void);
void HudEnv_SetTexture(u64 tex0);
void HudEnv_ResetBlend(void);
void HudEnv_LockColor(void);
void HudEnv_UnlockColor(void);
void HudEnv_SetBlendAdd(void);
void HudEnv_ResetBlendAdd(void);
void HudEnv_BeginCutAdd(s32 ref);
void HudEnv_EndCutAdd(void);

#endif
