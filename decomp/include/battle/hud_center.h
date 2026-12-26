#ifndef BATTLE_HUD_CENTER_H
#define BATTLE_HUD_CENTER_H

#include "types.h"

/* These return 1 when they are over. */
s32 HudCenter_Ready(void);
s32 HudCenter_Fight(void);
s32 HudCenter_Ko(void);
s32 HudCenter_Ko2(void);
s32 HudCenter_TimeUp(void);
s32 HudCenter_RingOut(void);
s32 HudCenter_Win(void);
s32 HudCenter_Lose(void);
s32 HudCenter_Unk119630(void);
s32 HudWarning_Run(void);

#endif
