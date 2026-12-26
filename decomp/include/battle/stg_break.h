#ifndef BATTLE_STG_BREAK_H
#define BATTLE_STG_BREAK_H

#include "battle/eft_task.h"

void StgBreak_Start(void);
s32 StgBreak_IsRunning(void);
void StgBreak_Stop(void);

extern EftClass gStgBreakClass;

#endif
