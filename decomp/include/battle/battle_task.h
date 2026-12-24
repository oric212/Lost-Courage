#ifndef BATTLE_BATTLE_TASK_H
#define BATTLE_BATTLE_TASK_H

#include "battle/battle_work.h"

/* A change made over several frames. File numbers are negative where nothing is to be loaded. */
typedef struct {
    s32 state;
    s32 unk4; /* stage, or what func_002621B8 / func_00261F38 load */
    s32 unk8;
    s32 unkC;
    s32 voiceFile; /* guess */
    s32 faceFile;  /* guess */
    s32 side;
} BattleTask;

BattleMember *Battle_GetCurrentMember(s32 idx);
s32 Battle_ChangeStage(s32 stage);

#endif
