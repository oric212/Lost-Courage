#ifndef BATTLE_BATTLE_MAIN_H
#define BATTLE_BATTLE_MAIN_H

#include "battle/battle_work.h"

void Battle_InitWork(void);
s32 Battle_Main(void);
void Battle_LoadFaces(void);
void Battle_SetResult(s32 flags, s32 flags2);
void Battle_SetSideCpu(s32 side, u8 player, s32 level);
void Battle_GetSideCpu(s32 side, u8 *player, s32 *level);

#endif
