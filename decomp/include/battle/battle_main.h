#ifndef BATTLE_BATTLE_MAIN_H
#define BATTLE_BATTLE_MAIN_H

#include "battle/battle_work.h"

void Battle_InitWork(void);
s32 Battle_Main(void);
void Battle_LoadFaces(void);
void Battle_SetResult(s32 flags, s32 flags2);
void Battle_ClearSetup(void);
void Battle_SetSetup(s32 mode, s32 bgm, s32 c, s32 d, s32 rule, s32 stage);
BattleSide *Battle_GetSide(s32 side);
void Battle_SetSide(s32 side, s32 memberNum, u8 c, s32 current);
void Battle_SetMember(BattleMember *member, s32 chara, s32 a2, s32 a3, s32 a4, s32 a5, s32 a6, s32 a7, s32 a8, s32 a9,
                      s32 a10, s32 a11, s32 a12, s32 a13, s64 a14, s32 a15, s32 a16, s32 a17);
void Battle_SetSideCpu(s32 side, u8 player, s32 level);
void Battle_GetSideCpu(s32 side, u8 *player, s32 *level);

#endif
