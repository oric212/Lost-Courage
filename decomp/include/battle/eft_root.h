#ifndef BATTLE_EFT_ROOT_H
#define BATTLE_EFT_ROOT_H

#include "battle/eft_task.h"

void StageEft_Restart(void);
void StageEft_Clear(void);
s32 StageEft_IsVisible(void);
void StageEft_SetVisible(u8 isVisible);
void StageEft_Init(EftTask *parent, void *param);
void StageEft_Term(EftTask *task);
void StageEft_Update(EftTask *task);
void StageEft_FreeTasks(void);
void StageEft_CreateTasks(void);
s32 StageEft_IsKindUsed(s32 kind);
void Stage_GetStartPos(s32 side, f32 *pos);
f32 Stage_GetBrightness(void);

extern EftClass gStageEftClass;

#endif
