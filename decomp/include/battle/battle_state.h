#ifndef BATTLE_BATTLE_STATE_H
#define BATTLE_BATTLE_STATE_H

#include "battle/battle_work.h"

/* The phases of a battle. The numbers index the phase tables. */
#define BATTLE_PHASE_EXIT 99

void BattleState_Reset(void);
void BattleState_Init(void);
void BattleState_Exit(void);
void BattleState_Update(void);
s32 BattleState_Next(void);
s32 BattleState_GetPhase(void);
BattleTime *Battle_GetTime(void);
BattleResult *Battle_GetResult(void);
s32 BattleState_IsPhase3(void);
s32 Battle_IsMode0(void);
void Battle_DecideWinner(BattleResult *result);
void Battle_SetWinner(s32 flags, s32 flags2);
s32 Battle_CheckEnd(void);
s32 BattleResult_IsQuit(void);
s32 BattleResult_IsRetry(void);
s32 BattleResult_HasWinner(void);
s32 BattleResult_PlayerWon(void);
s32 BattleResult_Side1Won(void);
s32 BattleResult_IsKo(void);
s32 BattleResult_IsTimeUp(void);
s32 BattleResult_IsRingOut(void);
s32 BattleResult_IsGivenUp(void);
void BattleTime_Reset(BattleTime *time);
s32 BattleTime_Update(BattleTime *time);
s32 Battle_GetTimeLeft(void);

#endif
