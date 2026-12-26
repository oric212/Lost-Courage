#ifndef BATTLE_BATTLE_PHASE_H
#define BATTLE_BATTLE_PHASE_H

#include "types.h"

typedef struct {
    s32 playerNum;
    s32 pausedBy; /* the player whose controller the open menu listens to */
} BattlePlayers;

typedef struct {
    f32 unk0[4];
} BattleTimer; /* guess: only its address is used */

typedef union {
    u8 step;
    struct {
        u8 step;
        BattleTimer timer;
    } wait;
    struct {
        u8 step;
        u8 side[2];  /* who speaks first, who answers */
        u16 line[2];
        u16 chara[2];
        BattleTimer timer;
    } talk;
    u8 unk0[0xF8];
} BattlePhaseWork;

typedef struct {
    s32 (*check)(BattlePlayers *players); /* the phase's fifth function */
    BattlePlayers *players;
    BattlePhaseWork work;
} BattlePhaseArg;

s32 BattlePhaseDemo_Begin(BattlePhaseArg *arg);
s32 BattlePhaseDemo_Update(BattlePhaseArg *arg);
s32 BattlePhaseDemo_Next(BattlePhaseArg *arg);
s32 BattlePhaseDemo_End(BattlePhaseArg *arg);
s32 BattlePhaseTalk_Begin(BattlePhaseArg *arg);
s32 BattlePhaseTalk_Update(BattlePhaseArg *arg);
s32 BattlePhaseTalk_Next(BattlePhaseArg *arg);
s32 BattlePhaseTalk_End(BattlePhaseArg *arg);
s32 BattlePhaseWin_Begin(BattlePhaseArg *arg);
s32 BattlePhaseWin_Update(BattlePhaseArg *arg);
s32 BattlePhaseWin_Next(BattlePhaseArg *arg);
s32 BattlePhaseWin_End(BattlePhaseArg *arg);
s32 BattlePhaseFight_Begin(BattlePhaseArg *arg);
s32 BattlePhaseFight_Update(BattlePhaseArg *arg);
s32 BattlePhaseFight_Next(BattlePhaseArg *arg);
s32 BattlePhaseFight_End(BattlePhaseArg *arg);
s32 BattlePhaseOver_Begin(BattlePhaseArg *arg);
s32 BattlePhaseOver_Update(BattlePhaseArg *arg);
s32 BattlePhaseOver_Next(BattlePhaseArg *arg);
s32 BattlePhaseOver_End(BattlePhaseArg *arg);
s32 BattlePhaseReady_Begin(BattlePhaseArg *arg);
s32 BattlePhaseReady_Update(BattlePhaseArg *arg);
s32 BattlePhaseReady_Next(BattlePhaseArg *arg);
s32 BattlePhaseReady_End(BattlePhaseArg *arg);
s32 BattlePhaseMenu_Begin(BattlePhaseArg *arg);
s32 BattlePhaseMenu_Update(BattlePhaseArg *arg);
s32 BattlePhaseMenu_Next(BattlePhaseArg *arg);
s32 BattlePhaseMenu_End(BattlePhaseArg *arg);
s32 BattlePlayers_CheckPause(BattlePlayers *players);
s32 BattlePlayers_CheckSkip(BattlePlayers *players);
s32 BattlePlayers_ChooseWinner(BattlePlayers *players);

#endif
