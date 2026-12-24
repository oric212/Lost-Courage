#ifndef BATTLE_HUD_GAUGE_H
#define BATTLE_HUD_GAUGE_H

#include "battle/battle_hud.h"

/* guess: the names of the last four */
typedef struct {
    s32 health;
    s32 unk4;
    s32 unk8;
    s32 ki;
    s32 kiMax;
    s32 blast; /* 100000 for each number */
    s32 blastMax;
    s32 power; /* fills the energy bars a second time */
} FighterStats;

FighterStats *func_00203CC0(s32 fighter);

void HudState_Reset(BattleHudState *state, s32 unused);
void *Battle_GetFaceFile(s32 side, s32 member);
void *Battle_GetFace(s32 side, s32 member);
void HudShake_Update(HudShake *shake);
void HudShake_Start(HudShake *shake, f32 power);
void HudClock_Draw(void);
s32 HudClock_Update(void);
void HudHealth_Draw(s32 side);
void HudHealth_SetBar(Sprite *dst, Sprite *frame, BattleHudState *state, s32 value, s32 shown, s32 fade, s32 shownFade,
                      s32 flags);
void HudHealth_Update(BattleHud *hud, s32 side, s32 fighter);
void HudKi_Draw(s32 side);
void HudKi_SetBar(Sprite *dst, BattleHudState *state, s32 value, s32 shown, s32 blast, s32 x, s32 y, s32 max,
                  s32 blastMax, s32 flags);

#endif
