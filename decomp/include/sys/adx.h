#ifndef SYS_ADX_H
#define SYS_ADX_H

#include "types.h"

void Adx_StopAll(void);
void Bgm_Play(s32 id);
void AdxSe_Play(s32 side, s32 chara, s32 line, s32 volume, s32 pan);
void AdxSe_Stop(s32 side);
s32 AdxSe_GetStat(s32 side);
void Adx_PauseVoices(void);
void Adx_ResumeVoices(void);

#endif
