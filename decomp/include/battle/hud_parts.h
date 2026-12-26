#ifndef BATTLE_HUD_PARTS_H
#define BATTLE_HUD_PARTS_H

#include "battle/battle_hud.h"

void HudKi_Update(BattleHud *hud, s32 side, s32 fighter);
void HudBlast_Draw(s32 side);
void HudBlast_SetNumber(Sprite *sprite, s32 num, s32 unused, s32 x, s32 y);
void HudBlast_SetBar(Sprite *sprite, f32 part);
void HudBlast_Update(BattleHud *hud, s32 side, s32 fighter);
void HudState_Slide(BattleHudState *state, s32 fighter);
void HudState_GetSigns(BattleHudState *state, s32 fighter);
void HudState_WarnHealth(BattleHudState *state, s32 fighter);
void HudShake_Hit(HudShake *shake, s32 fighter);
void HudFrame_SetFlames(Sprite *dst, Sprite *frame, f32 alpha, f32 alpha2);
void HudFrame_Draw(s32 side);
void HudFrame_Update(BattleHud *hud, s32 side, s32 fighter);
void HudPortrait_Draw(s32 side, s32 fighter);
s32 HudPortrait_Update(BattleHud *hud, s32 side, s32 fighter);
void HudTeam_Slide(BattleHudState *state, s32 fighter);
void HudTeam_Draw(s32 side);
void HudTeam_Update(BattleHud *hud, s32 side, s32 unused);
void HudFace_Draw(s32 side, s32 fighter);
s32 HudFace_Update(BattleHud *hud, s32 side, s32 unused);
void HudSign_Draw(s32 side);
void HudSign_SetBar(Sprite *dst, s32 kind, s32 x, s32 y, f32 part);
void HudSign_Update(BattleHud *hud, s32 side, s32 fighter);
void HudArrow_Draw(s32 side);
void HudArrow_Update(BattleHud *hud, s32 side, s32 unused);
void HudState_Update(BattleHudState *state, s32 fighter);
s32 HudParts_Update(void);
s32 HudParts_Draw(void);
s32 HudParts_Run(void);
s32 HudPause_Draw(void);

#endif
