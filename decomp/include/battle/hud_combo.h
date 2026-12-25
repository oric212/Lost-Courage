#ifndef BATTLE_HUD_COMBO_H
#define BATTLE_HUD_COMBO_H

#include "battle/battle_hud.h"

s32 HudNumber_Set(Sprite *dst, u32 value, s32 digits);
s32 HudNumber_SetSmall(Sprite *dst, u32 value, s32 digits);
s32 HudMessage_Update(Sprite *dst, HudMessage *msg);
void HudMessage_Start(HudCombo *combo, s32 fighter, s32 side, s32 kind);
void HudMessage_Draw(Sprite *sprite);
s32 HudMessage_Run(Sprite *dst, HudCombo *combo, s32 fighter, s32 side);
f32 HudCombo_DrawDamage(u8 isLeft, HudCombo *combo, s32 fighter);
f32 HudCombo_DrawHits(u8 isLeft, HudCombo *combo, s32 fighter);
f32 HudCombo_DrawPresses(u8 isLeft, HudCombo *combo, s32 fighter);
s32 HudCombo_Run(void);

#endif
