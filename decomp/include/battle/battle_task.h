#ifndef BATTLE_BATTLE_TASK_H
#define BATTLE_BATTLE_TASK_H

#include "battle/battle_work.h"

/* A change made over several frames. File numbers are negative where nothing is to be loaded. */
typedef struct {
    s32 state;
    s32 unk4; /* stage, or what ModelLoad_StartChange / ModelLoad_Start load */
    s32 unk8;
    s32 unkC;
    s32 voiceFile; /* guess */
    s32 faceFile;  /* guess */
    s32 side;
} BattleTask;

BattleMember *Battle_GetCurrentMember(s32 idx);
s32 Battle_ChangeStage(s32 stage);
s32 Battle_ReloadStage(s32 stage);
void Battle_CheckChangeFighter(s32 side);
void Battle_CheckSwitchMember(s32 side);
void Battle_CheckLoadItem(s32 side);
void Battle_CheckReloadFighter(s32 side);
void Battle_RestoreFighter(s32 side, s32 chara);
void Battle_LoadSounds(s32 stage, s32 chara0, s32 chara1);
void Battle_LoadAll(void);

#endif
